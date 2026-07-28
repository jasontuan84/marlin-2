/**
 * Marlin 3D Printer Firmware
 * Copyright (c) 2021 MarlinFirmware [https://github.com/MarlinFirmware/Marlin]
 *
 * Based on Sprinter and grbl.
 * Copyright (c) 2011 Camiel Gubbels / Erik van der Zalm
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */

/**
 * Laser Status Screen for a 128x64 graphical display
 *
 * Replaces the printer status screen when LASER_STATUS_SCREEN is enabled. Based on the draft
 * in analysis/laser-machine/screen-main-draft-idea.png, keeping its band structure (header,
 * position, laser power, job progress, status line) but only the values this firmware can
 * actually produce. See analysis/laser-machine/07-status-screen.md for what was dropped.
 *
 *   +--------------------------------------------+
 *   | IDLE          R17:45                  255 |  state, time left, power (inverted firing)
 *   |--------------------------------------------|
 *   | X  123.45  |  B   12.34                   |  logical position, 0.01 mm
 *   | Y   67.89  |  F100%              AIR      |  bed height, feed override, air assist
 *   |--------------------------------------------|
 *   | PWR [##############----]           CONT   |  laser power bar, cutter mode
 *   | JOB [##########--------]            70%   |  job progress bar, percent
 *   | Marlin-2 Laser Ready.                      |  status message
 *   +--------------------------------------------+
 *
 * Layout notes:
 *  - Two bars sharing one left edge and one width is the whole point of the draft's right
 *    hand column. They are the only elements that read at a glance from across a bench.
 *  - X and Y share the left column because they are jogged as a pair when framing a job.
 *    The bed height and the feed override share the right column: both are set once and
 *    then left alone.
 *  - The third axis is the bed on this machine, so it is labelled 'B' to match the rest of
 *    the UI (see Z_AXIS_IS_BED). An axis that still needs homing shows '?' in place of its
 *    digits, the same convention the stock screen uses.
 *  - Marlin anchors the status message at STATUS_BASELINE, so the row pitch above it is
 *    fixed at 9 px and there is room for exactly six rows. That is the ceiling every
 *    decision here was made against.
 */

#include "../../inc/MarlinConfigPre.h"

#if ALL(HAS_MARLINUI_U8GLIB, LASER_STATUS_SCREEN) && DISABLED(LIGHTWEIGHT_UI)

#include "marlinui_DOGM.h"
#include "../marlinui.h"
#include "../lcdprint.h"
#include "../../libs/numtostr.h"
#include "../../libs/duration_t.h"

#include "../../module/motion.h"
#include "../../module/planner.h"
#include "../../MarlinCore.h"           // for printingIsActive/printingIsPaused

#if HAS_CUTTER
  #include "../../feature/spindle_laser.h"
#endif

//
// Geometry. Baselines are text baselines, as lcd_put_u8str expects.
//
#define LSR_TOP_BASELINE    (INFO_FONT_ASCENT)                        //  7
#define LSR_RULE1_Y         9
#define LSR_POS1_BASELINE   18
#define LSR_POS2_BASELINE   27
#define LSR_RULE2_Y         30
#define LSR_PWR_BASELINE    40
#define LSR_JOB_BASELINE    49
// STATUS_BASELINE lives in status_screen_DOGM.cpp, which is not a header, so repeat it
#define LSR_STATUS_BASELINE (LCD_PIXEL_HEIGHT - (INFO_FONT_DESCENT))  // 62

// Position rows: axis letter, a space, then a 7-character value from ftostr52sp
#define LSR_COL1_X          0
#define LSR_VALUE_OFFS      (2 * (INFO_FONT_WIDTH))                   // 12
#define LSR_SEP_X           58
#define LSR_COL2_X          62

// Bars: a 3-character label, then a bar, then right-aligned text
#define LSR_BAR_X           22
#define LSR_BAR_W           71
#define LSR_BAR_H           5
#define LSR_RIGHT_X(len)    ((LCD_PIXEL_WIDTH) - (len) * (INFO_FONT_WIDTH))

// Full-scale power in the configured cutter unit, for turning unitPower into a bar length
#if CUTTER_UNIT_IS(PWM255)
  #define LSR_PWR_FULL 255
#elif CUTTER_UNIT_IS(PERCENT)
  #define LSR_PWR_FULL 100
#else
  #define LSR_PWR_FULL (SPEED_POWER_MAX)
#endif

/**
 * Draw one position row: the axis letter, then the value with the homing convention applied.
 */
static void draw_pos_axis(const AxisEnum axis, const uint8_t colx, const uint8_t baseline,
                          const char label, const char *value, const bool blink) {
  lcd_moveto(colx, baseline);
  lcd_put_lchar(label);
  lcd_moveto(colx + (LSR_VALUE_OFFS), baseline);
  if (axis_should_home(axis) && blink)
    while (const char c = *value++) lcd_put_lchar(c <= '.' ? c : '?');
  else
    lcd_put_u8str(value);
}

/**
 * Draw a labelled bar: "PWR [########----]". Percent is clamped by the caller.
 */
static void draw_bar(const uint8_t baseline, const u8g_uint_t fill_width) {
  const uint8_t y = baseline - (LSR_BAR_H) - 1;
  if (PAGE_CONTAINS(y, y + (LSR_BAR_H) - 1)) {
    u8g.drawFrame(LSR_BAR_X, y, LSR_BAR_W, LSR_BAR_H);
    if (fill_width) u8g.drawBox(LSR_BAR_X + 1, y + 1, fill_width, (LSR_BAR_H) - 2);
  }
}

/**
 * Draw the laser status screen.
 *
 * Called once per display page. Use PAGE_CONTAINS to skip work outside the current stripe.
 */
void MarlinUI::draw_status_screen() {

  static char xstring[8], ystring[8], zstring[8];
  static char power_str[8];
  static u8g_uint_t power_bar_width = 0;
  static bool firing = false;
  #if ENABLED(AIR_ASSIST)
    static bool air_on = false;
  #endif
  #if HAS_PRINT_PROGRESS
    static char progress_str[5];
    static u8g_uint_t progress_bar_width = 0;
    static bool job_running = false;
  #endif
  #if ENABLED(SHOW_REMAINING_TIME)
    static char remain_str[10];
  #endif

  // Build the strings once per refresh rather than once per page
  if (first_page) {
    const xyz_pos_t lpos = current_position.asLogical();
    strcpy(xstring, ftostr52sp(lpos.x));
    strcpy(ystring, ftostr52sp(lpos.y));
    strcpy(zstring, ftostr52sp(lpos.z));

    #if HAS_CUTTER
      const uint16_t upwr = uint16_t(cutter.unitPower);
      firing = cutter.enabled() && upwr > 0;
      if (cutter.enabled())
        sprintf_P(power_str, PSTR("%u"), upwr);
      else
        strcpy_P(power_str, PSTR("OFF"));
      // Bar tracks the commanded power against full scale in the configured unit.
      const uint16_t pwr_pct = _MIN(uint16_t(100), uint16_t(upwr * 100UL / (LSR_PWR_FULL)));
      power_bar_width = u8g_uint_t(((LSR_BAR_W) - 2) * pwr_pct / 100);
      // air_assist_state() reads the pin, so sample it once here rather than once per page.
      TERN_(AIR_ASSIST, air_on = cutter.air_assist_state());
    #else
      power_str[0] = '\0';
      power_bar_width = 0;
      firing = false;
    #endif

    #if HAS_PRINT_PROGRESS
      job_running = printingIsActive() || printingIsPaused();
      const uint8_t pct = get_progress_percent();
      sprintf_P(progress_str, PSTR("%u%%"), pct);
      progress_bar_width = u8g_uint_t(((LSR_BAR_W) - 2) * pct / 100);
    #endif

    #if ENABLED(SHOW_REMAINING_TIME)
      remain_str[0] = '\0';
      if (TERN0(HAS_PRINT_PROGRESS, job_running)) {
        const uint32_t rem = get_remaining_time();
        if (rem) {
          remain_str[0] = 'R';
          duration_t(rem).toDigital(&remain_str[1]);
        }
      }
    #endif
  }

  set_font(FONT_STATUSMENU);

  const bool blink = get_blink();

  //
  // Header: machine state, time remaining, laser power
  //
  if (PAGE_CONTAINS(0, LSR_TOP_BASELINE - 1)) {

    // State is derived from what the machine is doing, so this needs no extra options.
    FSTR_P state;
    if (printingIsPaused())          state = F("HOLD");
    else if (printingIsActive())     state = F("RUN");
    else if (planner.movesplanned()) state = F("JOG");
    else                             state = F("IDLE");
    lcd_put_u8str(0, LSR_TOP_BASELINE, state);

    #if ENABLED(SHOW_REMAINING_TIME)
      if (remain_str[0]) {
        const uint8_t rlen = strlen(remain_str);
        lcd_put_u8str(((LCD_PIXEL_WIDTH) - rlen * (INFO_FONT_WIDTH)) / 2, LSR_TOP_BASELINE, remain_str);
      }
    #endif

    #if HAS_CUTTER
      const uint8_t plen = strlen(power_str);
      const u8g_uint_t px = LSR_RIGHT_X(plen);
      if (firing) {
        // Inverted while the laser is on. At this size a filled block reads across a room
        // where a small icon would not.
        u8g.drawBox(px - 2, 0, plen * (INFO_FONT_WIDTH) + 2, (INFO_FONT_ASCENT) + 1);
        u8g.setColorIndex(0);
        lcd_put_u8str(px - 1, LSR_TOP_BASELINE, power_str);
        u8g.setColorIndex(1);
      }
      else
        lcd_put_u8str(px, LSR_TOP_BASELINE, power_str);
    #endif
  }

  //
  // Position block
  //
  if (PAGE_CONTAINS(LSR_RULE1_Y, LSR_RULE1_Y))
    u8g.drawHLine(0, LSR_RULE1_Y, LCD_PIXEL_WIDTH);

  if (PAGE_CONTAINS(LSR_RULE1_Y + 2, LSR_RULE2_Y - 2))
    u8g.drawVLine(LSR_SEP_X, LSR_RULE1_Y + 2, (LSR_RULE2_Y) - (LSR_RULE1_Y) - 3);

  // Left column is the X/Y pair, which is what gets jogged together when framing a job.
  // Right column is the bed height and the feed override, the two things set once and left.
  if (PAGE_CONTAINS(LSR_POS1_BASELINE - INFO_FONT_ASCENT, LSR_POS1_BASELINE - 1)) {
    draw_pos_axis(X_AXIS, LSR_COL1_X, LSR_POS1_BASELINE, 'X', xstring, blink);
    // Z carries the bed on this machine, so it is labelled 'B' as it is everywhere else.
    draw_pos_axis(Z_AXIS, LSR_COL2_X, LSR_POS1_BASELINE,
                  TERN(Z_AXIS_IS_BED, 'B', 'Z'), zstring, blink);
  }

  if (PAGE_CONTAINS(LSR_POS2_BASELINE - INFO_FONT_ASCENT, LSR_POS2_BASELINE - 1)) {
    draw_pos_axis(Y_AXIS, LSR_COL1_X, LSR_POS2_BASELINE, 'Y', ystring, blink);

    lcd_moveto(LSR_COL2_X, LSR_POS2_BASELINE);
    lcd_put_lchar('F');
    lcd_put_u8str(i16tostr3rj(feedrate_percentage));
    lcd_put_lchar('%');

    #if ENABLED(AIR_ASSIST)
      // Inverted while the air is on, the same language the power block uses, so "something
      // is running" always reads as a filled block anywhere on this screen. Air assist is a
      // set-and-forget control, which is why it shares the right column with the feed override.
      const u8g_uint_t ax = LSR_RIGHT_X(3);
      if (air_on) {
        u8g.drawBox(ax - 2, (LSR_POS2_BASELINE) - (INFO_FONT_ASCENT), 3 * (INFO_FONT_WIDTH) + 2, (INFO_FONT_ASCENT) + 1);
        u8g.setColorIndex(0);
        lcd_put_u8str(ax - 1, LSR_POS2_BASELINE, F("AIR"));
        u8g.setColorIndex(1);
      }
      else
        lcd_put_u8str(ax, LSR_POS2_BASELINE, F("AIR"));
    #endif
  }

  if (PAGE_CONTAINS(LSR_RULE2_Y, LSR_RULE2_Y))
    u8g.drawHLine(0, LSR_RULE2_Y, LCD_PIXEL_WIDTH);

  //
  // Laser power: label, bar, cutter mode
  //
  #if HAS_CUTTER
    if (PAGE_CONTAINS(LSR_PWR_BASELINE - INFO_FONT_ASCENT, LSR_PWR_BASELINE - 1)) {
      lcd_put_u8str(0, LSR_PWR_BASELINE, F("PWR"));

      // Which mode the cutter is in decides whether power is applied directly or carried in
      // planner blocks, which is the difference between M3 and LightBurn's inline M106.
      FSTR_P mode;
      switch (cutter.cutter_mode) {
        case CUTTER_MODE_CONTINUOUS: mode = F("CONT"); break;
        case CUTTER_MODE_DYNAMIC:    mode = F("DYN");  break;
        case CUTTER_MODE_ERROR:      mode = F("ERR");  break;
        default:                     mode = F("STD");  break;
      }
      lcd_put_u8str(LSR_RIGHT_X(4), LSR_PWR_BASELINE, mode);
    }
    draw_bar(LSR_PWR_BASELINE, power_bar_width);
  #endif

  //
  // Job progress: label, bar, percent. Only while a job is loaded, because an empty bar on
  // an idle machine says nothing.
  //
  #if HAS_PRINT_PROGRESS
    if (job_running) {
      if (PAGE_CONTAINS(LSR_JOB_BASELINE - INFO_FONT_ASCENT, LSR_JOB_BASELINE - 1)) {
        lcd_put_u8str(0, LSR_JOB_BASELINE, F("JOB"));
        lcd_put_u8str(LSR_RIGHT_X(strlen(progress_str)), LSR_JOB_BASELINE, progress_str);
      }
      draw_bar(LSR_JOB_BASELINE, progress_bar_width);
    }
  #endif

  //
  // Status message
  //
  if (PAGE_CONTAINS(LSR_STATUS_BASELINE - INFO_FONT_ASCENT, LSR_STATUS_BASELINE + INFO_FONT_DESCENT)) {
    lcd_moveto(0, LSR_STATUS_BASELINE);
    draw_status_message(blink);
  }
}

#endif // HAS_MARLINUI_U8GLIB && LASER_STATUS_SCREEN && !LIGHTWEIGHT_UI
