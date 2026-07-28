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

#include "../../inc/MarlinConfig.h"

#if ENABLED(M106_AS_LASER_POWER)

#include "../gcode.h"
#include "../../feature/spindle_laser.h"
#include "../../module/planner.h"
#include "../../module/stepper.h"

/**
 * M106: Set laser power (LightBurn "Marlin" device compatibility)
 *
 *  S<int> Power between 0-255. S0 is off. Missing S means full power.
 *
 * LightBurn drives the laser with M106/M107 and never emits M3/M4/M5, so on a machine with
 * no fans these commands are routed to the cutter instead. Power goes through the regular
 * laser path, which keeps inline power, LASER_POWER_TRAP and the safety timeout working.
 *
 * The first M106 switches the cutter into continuous inline mode (the same state as 'M3 I').
 * Power then travels with the planner blocks, so a raster job does not stall the motion
 * every time the power changes.
 */
void GcodeSuite::M106() {
  #if LASER_SAFETY_TIMEOUT_MS > 0
    reset_stepper_timeout();     // Allow this command to power the laser immediately
  #endif

  const uint8_t opwr = parser.byteval('S', 255);

  // Enter inline mode on the first power command, like 'M3 I' does.
  if (cutter.cutter_mode == CUTTER_MODE_STANDARD) {
    cutter.cutter_mode = CUTTER_MODE_CONTINUOUS;
    cutter.inline_power(0);
    cutter.set_enabled(true);
  }

  // LightBurn sends 0-255, which is what CUTTER_POWER_UNIT PWM255 expects.
  cutter.menuPower = cutter.unitPower = TERN(LASER_POWER_TRAP, cutter_power_t(opwr), cutter.power_to_range(cutter_power_t(opwr), _CUTTER_POWER(PWM255)));
  cutter.power = TERN(SPINDLE_LASER_USE_PWM, cutter.upower_to_ocr(cutter.unitPower), cutter.unitPower > 0 ? 255 : 0);

  planner.laser_inline.status.isPowered = true;
  #if ENABLED(LASER_POWER_SYNC)
    planner.buffer_sync_block(BLOCK_BIT_LASER_PWR);   // Queue the power change with the moves
  #else
    planner.synchronize();
    cutter.inline_power(cutter.power);
  #endif
}

/**
 * M107: Laser off
 *
 * Sets power to 0 but stays in inline mode, so the next M106 resumes without a mode change.
 * Use 'M5 I' to leave inline mode entirely.
 */
void GcodeSuite::M107() {
  cutter.menuPower = cutter.unitPower = cutter.power = 0;

  if (cutter.cutter_mode == CUTTER_MODE_CONTINUOUS || cutter.cutter_mode == CUTTER_MODE_DYNAMIC) {
    #if ENABLED(LASER_POWER_SYNC)
      planner.buffer_sync_block(BLOCK_BIT_LASER_PWR);
    #else
      planner.synchronize();
      cutter.inline_power(0);
    #endif
  }
  else
    cutter.apply_power(0);
}

#endif // M106_AS_LASER_POWER
