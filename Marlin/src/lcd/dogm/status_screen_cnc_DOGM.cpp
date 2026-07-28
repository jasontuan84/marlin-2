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
 * CNC Status Screen for a 128x64 graphical display
 *
 * Replaces the printer status screen when CNC_STATUS_SCREEN is enabled. A mill has no
 * hotend, no bed and no fan, so the space those icons used goes to the things an operator
 * actually watches while cutting: where the tool is, whether the spindle is turning, and
 * how far along the job is.
 *
 *   +--------------------------------------------+
 *   | RUN                                 12.0K |  state, spindle RPM (inverted when on)
 *   |--------------------------------------------|
 *   |     X      |      Y      |      Z         |  axis letters at 2x, 10x14 px
 *   |   10.00    |    10.00    |    70.00       |  read-out, 0.01 mm
 *   |--------------------------------------------|
 *   | F100%  G54  [##########------]             |  feed override, work offset, progress
 *   | SimRap 1.4 Ready.                          |  status message
 *   +--------------------------------------------+
 *
 * Layout notes:
 *  - The read-out block has no side borders. Three 7-character values at the 6 px status
 *    font need all 126 px of width, so vertical rules go between the columns and the block
 *    is closed with horizontal rules instead of a full frame.
 *  - An axis that still needs homing shows '?' in place of its digits, the same convention
 *    the stock screen uses, because a DRO reading nobody has referenced is worse than none.
 *  - The read-out block is sized to its contents: letter block, gap, value row, rule. The
 *    gap left above the status line matches what the stock screen leaves there.
 */

#include "../../inc/MarlinConfigPre.h"

#if ALL(HAS_MARLINUI_U8GLIB, CNC_STATUS_SCREEN) && DISABLED(LIGHTWEIGHT_UI)

#include "marlinui_DOGM.h"
#include "../marlinui.h"
#include "../lcdprint.h"
#include "../../libs/numtostr.h"

#include "../../module/motion.h"
#include "../../module/planner.h"
#include "../../MarlinCore.h"           // for printingIsActive/printingIsPaused

#if HAS_CUTTER
  #include "../../feature/spindle_laser.h"
#endif

#if ENABLED(CNC_COORDINATE_SYSTEMS)
  #include "../../gcode/gcode.h"
#endif

//
// Geometry. Baselines are text baselines, as lcd_put_u8str expects.
//
#define CNC_TOP_BASELINE    (INFO_FONT_ASCENT)                    //  7
#define CNC_DRO_TOP         9
#define CNC_DRO_BOT         35
#define CNC_AXIS_Y          (CNC_DRO_TOP + 2)                      // 11, top row of the 2x letter
#define CNC_AXIS_H          14                                     // 7 rows at 2x
#define CNC_VALUE_BASELINE  (CNC_DRO_TOP + 24)                     // 33
#define CNC_COL_W           42                                    // 7 chars at INFO_FONT_WIDTH
#define CNC_COL1_X          0
#define CNC_COL2_X          (CNC_COL_W + 1)                       // 43
#define CNC_COL3_X          (2 * (CNC_COL_W) + 2)                 // 86
#define CNC_SEP1_X          (CNC_COL_W)                           // 42
#define CNC_SEP2_X          (2 * (CNC_COL_W) + 1)                 // 85
#define CNC_INFO_BASELINE   47
// STATUS_BASELINE lives in status_screen_DOGM.cpp, which is not a header, so repeat it
#define CNC_STATUS_BASELINE (LCD_PIXEL_HEIGHT - (INFO_FONT_DESCENT))  // 62
#define CNC_BAR_X           68
#define CNC_BAR_Y           (CNC_INFO_BASELINE - 5)               // 43
#define CNC_BAR_W           (LCD_PIXEL_WIDTH - (CNC_BAR_X))       // 60

// Column center for a string of the given length
#define CNC_CENTER(colx, len) ((colx) + ((CNC_COL_W) - (len) * (INFO_FONT_WIDTH)) / 2)

/**
 * Axis letters at double size.
 *
 * The status font is 6x9 and the menu font is barely larger, so a letter big enough to
 * anchor each column has to be plotted rather than printed. Only X, Y and Z are needed,
 * as 5x7 patterns scaled 2x into 10x14.
 */
static const uint8_t axis_glyph[3][7] PROGMEM = {
  { 0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001 },  // X
  { 0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100 },  // Y
  { 0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111 }   // Z
};
#define CNC_AXIS_GLYPH_W 10   // 5 columns at 2x

static void draw_axis_glyph(const AxisEnum axis, const uint8_t x, const uint8_t y) {
  if (axis > Z_AXIS) return;
  for (uint8_t r = 0; r < 7; ++r) {
    const uint8_t bits = pgm_read_byte(&axis_glyph[axis][r]);
    for (uint8_t c = 0; c < 5; ++c)
      if (TEST(bits, 4 - c)) u8g.drawBox(x + c * 2, y + r * 2, 2, 2);
  }
}

/**
 * Draw one axis column: the letter, then the value with the homing convention applied.
 */
static void draw_dro_axis(const AxisEnum axis, const uint8_t colx, const char *value, const bool blink) {
  if (PAGE_CONTAINS(CNC_AXIS_Y, CNC_AXIS_Y + CNC_AXIS_H - 1))
    draw_axis_glyph(axis, colx + ((CNC_COL_W) - (CNC_AXIS_GLYPH_W)) / 2, CNC_AXIS_Y);

  if (PAGE_CONTAINS(CNC_VALUE_BASELINE - INFO_FONT_ASCENT, CNC_VALUE_BASELINE - 1)) {
    lcd_moveto(colx, CNC_VALUE_BASELINE);
    if (axis_should_home(axis) && blink)
      while (const char c = *value++) lcd_put_lchar(c <= '.' ? c : '?');
    else
      lcd_put_u8str(value);
  }
}

/**
 * Draw the CNC status screen.
 *
 * Called once per display page. Use PAGE_CONTAINS to skip work outside the current stripe.
 */
void MarlinUI::draw_status_screen() {

  static char xstring[8], ystring[8], zstring[8];
  static char spindle_str[8];
  #if HAS_PRINT_PROGRESS
    static u8g_uint_t progress_bar_solid_width = 0;
    static bool job_running = false;
  #endif

  // Build the strings once per refresh rather than once per page
  if (first_page) {
    const xyz_pos_t lpos = current_position.asLogical();
    strcpy(xstring, ftostr52sp(lpos.x));
    strcpy(ystring, ftostr52sp(lpos.y));
    strcpy(zstring, ftostr52sp(lpos.z));

    #if HAS_CUTTER
      if (cutter.enabled()) {
        const uint16_t rpm = uint16_t(cutter.unitPower);
        // 12000 RPM reads as "12.0K"; anything under 1000 fits as-is.
        if (rpm >= 1000)
          sprintf_P(spindle_str, PSTR("%u.%uK"), rpm / 1000, (rpm % 1000) / 100);
        else
          sprintf_P(spindle_str, PSTR("%u"), rpm);
      }
      else
        strcpy_P(spindle_str, PSTR("OFF"));
    #else
      spindle_str[0] = '\0';
    #endif

    #if HAS_PRINT_PROGRESS
      job_running = printingIsActive() || printingIsPaused();
      const progress_t progress = TERN(HAS_PRINT_PROGRESS_PERMYRIAD, get_progress_permyriad, get_progress_percent)();
      progress_bar_solid_width = u8g_uint_t((CNC_BAR_W - 2) * (progress / (PROGRESS_SCALE)) * 0.01f);
    #endif
  }

  set_font(FONT_STATUSMENU);

  const bool blink = get_blink();

  //
  // Top strip: machine state on the left, spindle on the right
  //
  if (PAGE_CONTAINS(0, CNC_TOP_BASELINE - 1)) {

    // State is derived from what the machine is doing, so this needs no extra options.
    FSTR_P state;
    if (printingIsPaused())        state = F("HOLD");
    else if (printingIsActive())   state = F("RUN");
    else if (planner.movesplanned()) state = F("JOG");
    else                           state = F("IDLE");
    lcd_put_u8str(0, CNC_TOP_BASELINE, state);

    #if HAS_CUTTER
      const uint8_t slen = strlen(spindle_str),
                    sx = LCD_PIXEL_WIDTH - slen * (INFO_FONT_WIDTH);
      if (cutter.enabled()) {
        // Inverted while the spindle turns. At this size a filled block reads across the
        // room, where a small icon would not.
        u8g.drawBox(sx - 2, 0, slen * (INFO_FONT_WIDTH) + 2, INFO_FONT_ASCENT + 1);
        u8g.setColorIndex(0);
        lcd_put_u8str(sx - 1, CNC_TOP_BASELINE, spindle_str);
        u8g.setColorIndex(1);
      }
      else
        lcd_put_u8str(sx, CNC_TOP_BASELINE, spindle_str);
    #endif
  }

  //
  // Digital read-out block
  //
  if (PAGE_CONTAINS(CNC_DRO_TOP, CNC_DRO_TOP))
    u8g.drawHLine(0, CNC_DRO_TOP, LCD_PIXEL_WIDTH);

  if (PAGE_CONTAINS(CNC_DRO_TOP + 2, CNC_DRO_BOT - 2)) {
    u8g.drawVLine(CNC_SEP1_X, CNC_DRO_TOP + 2, (CNC_DRO_BOT) - (CNC_DRO_TOP) - 3);
    u8g.drawVLine(CNC_SEP2_X, CNC_DRO_TOP + 2, (CNC_DRO_BOT) - (CNC_DRO_TOP) - 3);
  }

  draw_dro_axis(X_AXIS, CNC_COL1_X, xstring, blink);
  draw_dro_axis(Y_AXIS, CNC_COL2_X, ystring, blink);
  draw_dro_axis(Z_AXIS, CNC_COL3_X, zstring, blink);

  if (PAGE_CONTAINS(CNC_DRO_BOT, CNC_DRO_BOT))
    u8g.drawHLine(0, CNC_DRO_BOT, LCD_PIXEL_WIDTH);

  //
  // Info row: feed override, active work offset, job progress
  //
  if (PAGE_CONTAINS(CNC_INFO_BASELINE - INFO_FONT_ASCENT, CNC_INFO_BASELINE - 1)) {
    lcd_moveto(0, CNC_INFO_BASELINE);
    lcd_put_lchar('F');
    lcd_put_u8str(i16tostr3rj(feedrate_percentage));
    lcd_put_lchar('%');

    #if ENABLED(CNC_COORDINATE_SYSTEMS)
      // Which work offset G-code is cutting against. Machine space shows as MCS.
      const int8_t cs = gcode.active_coordinate_system;
      if (cs < 0)
        lcd_put_u8str(38, CNC_INFO_BASELINE, F("MCS"));
      else {
        lcd_moveto(38, CNC_INFO_BASELINE);
        lcd_put_lchar('G');
        lcd_put_u8str(i16tostr3rj(54 + cs));
      }
    #endif
  }

  #if HAS_PRINT_PROGRESS
    // Only while a job is loaded. An empty bar on an idle machine says nothing.
    if (job_running) {
      if (PAGE_CONTAINS(CNC_BAR_Y, CNC_BAR_Y + 3))
        u8g.drawFrame(CNC_BAR_X, CNC_BAR_Y, CNC_BAR_W, 4);
      if (PAGE_CONTAINS(CNC_BAR_Y + 1, CNC_BAR_Y + 2))
        u8g.drawBox(CNC_BAR_X + 1, CNC_BAR_Y + 1, progress_bar_solid_width, 2);
    }
  #endif

  //
  // Status message
  //
  if (PAGE_CONTAINS(CNC_STATUS_BASELINE - INFO_FONT_ASCENT, CNC_STATUS_BASELINE + INFO_FONT_DESCENT)) {
    lcd_moveto(0, CNC_STATUS_BASELINE);
    draw_status_message(blink);
  }
}

#endif // HAS_MARLINUI_U8GLIB && CNC_STATUS_SCREEN && !LIGHTWEIGHT_UI
