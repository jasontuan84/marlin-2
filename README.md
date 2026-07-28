<p align="center">
  <img src="analysis/cnc/screenshot/Boot-Screen.png" width="480" alt="Marlin-2 CNC boot screen on a 128x64 ST7920 panel" />
</p>

<h1 align="center">Marlin&nbsp;2 for CNC Machines</h1>

<p align="center">
  A 3-axis CNC milling build of Marlin 2.1.2.8, with the 3D-printing stack removed and spindle control, work coordinate systems and a purpose-built DRO status screen in its place.
</p>

<p align="center">
  <a href="/LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-blue.svg"></a>
  <img alt="Base: Marlin 2.1.2.8" src="https://img.shields.io/badge/base-Marlin%202.1.2.8-brightgreen.svg">
  <img alt="Axes: X Y Z" src="https://img.shields.io/badge/axes-X%20Y%20Z-orange.svg">
  <img alt="Spindle: relay or VFD" src="https://img.shields.io/badge/spindle-relay%20%7C%20VFD-informational.svg">
  <img alt="Verified on simulator" src="https://img.shields.io/badge/verified-simulator-success.svg">
</p>

<p align="center">
  <b>Author:</b> Jason &nbsp;·&nbsp; <b>Web:</b> <a href="https://tuanquynh.com">tuanquynh.com</a>
</p>

---

## About this repository

This is **not** a fork of the upstream project in the "track every bugfix" sense. It is a purpose-built configuration of Marlin for a CNC router / milling machine, kept deliberately close to stock so it stays upgradeable.

For everything about the base firmware itself, its supported boards, its HAL, its community and its documentation, go to the source:

> **Upstream project:** [MarlinFirmware/Marlin](https://github.com/MarlinFirmware/Marlin) · [marlinfw.org](https://marlinfw.org/) · [Configurations repo](https://github.com/MarlinFirmware/Configurations)

The design goal here is a small, reviewable delta:

| | |
|---|---|
| **Base version** | Marlin 2.1.2.8 |
| **Source edits** | 4 files (one G-code handler, one status screen, two build-integration lines) |
| **Everything else** | `Configuration.h` / `Configuration_adv.h` only |
| **See the delta** | `git diff main` |

`main` holds the pristine upstream tree, so `git diff main -- Marlin/Configuration.h` shows exactly how this machine deviates from stock.

---

## The panel

A 128x64 ST7920 (RepRapDiscount Full Graphic Smart Controller) with a custom boot screen and a CNC status screen written for this build.

<table>
<tr>
  <th width="33%">Boot screen</th>
  <th width="33%">CNC status screen (DRO)</th>
  <th width="33%">Main menu</th>
</tr>
<tr>
  <td><img src="analysis/cnc/screenshot/Boot-Screen.png" alt="Custom CNC boot screen" /></td>
  <td><img src="analysis/cnc/screenshot/Start-Screen.png" alt="CNC status screen with 3-axis DRO" /></td>
  <td><img src="analysis/cnc/screenshot/Menu-Screen.png" alt="Main menu with Spindle Control" /></td>
</tr>
<tr>
  <td valign="top">Generated pixel art, 1024 bytes of flash. Regenerate with <code>make_bootscreen.py</code> rather than editing the header by hand.</td>
  <td valign="top">Machine state, live spindle RPM, a 3-column digital readout, feedrate override and the active work coordinate system.</td>
  <td valign="top">No temperature or filament entries at all. <b>Spindle Control</b> sits where the printer menus used to be.</td>
</tr>
</table>

### What the status screen shows

```
 IDLE                                    [12.0K]     state  ·  spindle RPM (inverted while spinning)
 ──────────────────────────────────────────────
     X       │      Y       │      Z              axis labels, drawn at 2x
   12.50     │    10.00     │    80.00            logical position, "?" and blinking if not homed
 ──────────────────────────────────────────────
 F100%  MCS   [█████████░░░░░░]                   feedrate override · work coordinate system · job progress
 Marlin-2 CNC Ready.                              status message
```

- **State** is derived, not configured: `RUN` while a job is running, `HOLD` when paused, `JOG` while the planner still holds moves, otherwise `IDLE`.
- **RPM** comes from `cutter.unitPower`; the block inverts while the spindle turns, which reads better at this size than a small icon.
- **Coordinate system** shows `G54`..`G59` or `MCS` for machine coordinates. Knowing which work offset is active matters on a mill.
- **Un-homed axes** show a blinking `?` instead of a number. An unreferenced coordinate is worse than no coordinate.
- **Progress bar** is drawn only while a job is actually running.

Implementation: `Marlin/src/lcd/dogm/status_screen_cnc_DOGM.cpp`, enabled by `CNC_STATUS_SCREEN`. The stock screen is untouched apart from two guard lines, so upstream updates stay easy to merge. Design notes and the trade-offs behind the layout are in [`analysis/cnc/05-status-screen.md`](analysis/cnc/05-status-screen.md).

---

## What changed from stock Marlin

### Removed

Verified by inspecting symbols in the linked binary, not by trusting that a `#define` was commented out:

| Subsystem | Evidence |
|---|---|
| Extrusion | `M104`, `M140`, `M600` symbols: 0 |
| Thermistors, heaters, PID | `menu_temperature`: 0 |
| All fans | `M106`: 0 (all eight `FAN*_PIN` set to `-1`) |
| Bed leveling | `G29`, `M420`, `menu_bed_leveling`: 0 |
| Z probe | `G30`, `M851`, `Probe::probe_at_point`: 0 |
| PWM speed control, in relay mode | `SpindleLaser::upower_to_ocr`: 0 |

Two things stay on purpose. `M105` remains as a host handshake (OctoPrint and friends poll it to test the serial link), and the `Temperature` class remains as an empty shell because removing it means forking deep into `MarlinCore.cpp` and the timer ISR. Details in [`analysis/cnc/02-removals.md`](analysis/cnc/02-removals.md).

### Added

| Option | Effect |
|---|---|
| `SPINDLE_FEATURE` | `M3` / `M4` / `M5` and the LCD Spindle Control menu |
| `CNC_COORDINATE_SYSTEMS` | `G54`..`G59` work coordinate systems |
| `CNC_WORKSPACE_PLANES` | `G17` / `G18` / `G19` arc plane selection |
| `EMERGENCY_PARSER` | `M112` is handled immediately, even with a full command queue |
| `CNC_STATUS_SCREEN` | The DRO status screen above |
| `SHOW_CUSTOM_BOOTSCREEN` | The generated boot screen above |
| `ARC_SUPPORT`, `SDSUPPORT` | `G2` / `G3`; run G-code from SD |

### Machine geometry

Z **homes to the top** (`Z_HOME_DIR 1`, via `USE_ZMAX_PLUG`). Homing down drives the cutter into the bed or the workpiece; every serious CNC homes Z up. X and Y home to MIN, origin at the front-left corner, following router convention.

Defaults below are sane starting points for an aluminium-extrusion router with 1204 ballscrews. **Tune them for your machine before cutting anything.**

| Parameter | Value | Note |
|---|---|---|
| `DEFAULT_AXIS_STEPS_PER_UNIT` | `{ 800, 800, 800 }` | 4 mm/rev screw, 200-step motor, 1/16 microstepping |
| `DEFAULT_MAX_FEEDRATE` | `{ 50, 50, 20 }` mm/s | 3000 mm/min on X/Y, 1200 mm/min on Z |
| `DEFAULT_MAX_ACCELERATION` | `{ 500, 500, 200 }` mm/s² | Far below printer values: the gantry carries the spindle |
| `DEFAULT_ACCELERATION` / `TRAVEL` | 500 / 800 | Cutting / rapid |
| Work area | 300 x 200 x 80 mm | `X_BED_SIZE`, `Y_BED_SIZE`, `Z_MAX_POS` |

Cartesian by default; CoreXY is one define away.

---

## Spindle control

Two hardware cases, selected by a single line in `Marlin/Configuration.h`:

```c
#define CNC_SPINDLE_WITH_VFD
//#define CNC_SPINDLE_RELAY_ONLY
```

| | `CNC_SPINDLE_RELAY_ONLY` | `CNC_SPINDLE_WITH_VFD` |
|---|---|---|
| Pins used | `SPINDLE_LASER_ENA_PIN` | `ENA` + `SPINDLE_LASER_PWM_PIN` |
| `M3 S12000` | spindle on, `S` ignored | spindle on at 12000 RPM |
| LCD menu | Toggle only | Toggle + RPM setpoint |
| PWM code in the binary | not compiled in | present |

**The G-code is identical in both cases.** A program written for the VFD machine runs unchanged on the relay machine, with speed set by the dial on the spindle instead.

### Wiring

```
Relay                                VFD
  ENA  ->  relay module IN             ENA  ->  FWD / RUN
  GND  ->  relay module GND            GND  ->  COM
                                       PWM  ->  PWM-to-0-10V module  ->  AVI / VI
                                                              module GND  ->  ACM
```

The 0-10V converter is not optional on a VFD: board PWM tops out at 5V (AVR) or 3.3V (ARM), so wiring it straight to the analog input caps the spindle at roughly half speed.

`SPINDLE_LASER_ACTIVE_STATE LOW` suits both common cases (opto relay modules, and a VFD FWD input closing to COM). Get it wrong and **the spindle starts the moment the board powers up**, before firmware initializes the pin. Always test with the spindle unplugged first.

Related settings, all in `Configuration_adv.h`:

| Parameter | Value |
|---|---|
| `CUTTER_POWER_UNIT` | `RPM`, so `M3 S12000` means 12000 rev/min, which is what CAM post-processors emit |
| `SPEED_POWER_MIN` / `MAX` / `STARTUP` | 6000 / 24000 / 12000 RPM |
| `SPINDLE_LASER_POWERUP_DELAY` / `POWERDOWN_DELAY` | 5000 / 5000 ms |
| `SPINDLE_LASER_FREQUENCY` | 2500 Hz |

The 5-second spin-up wait matters on a mill: cutting while the spindle is still accelerating breaks tools. Reduce the value if your spindle comes up faster, but do not remove it.

### Every path that stops the spindle

| Situation | Execution path |
|---|---|
| `M5` in the program | `M3-M5.cpp` → `cutter.set_enabled(false)` |
| STOP on the LCD | `menu_main.cpp` → `ui.abort_print` → `abortSDPrinting()` → `cutter.kill()` |
| Physical KILL button, or `M112` | `MarlinCore.cpp` → `cutter.kill()` |
| **Program ends without `M5`** | `M1001.cpp` → `cutter.disable()` &nbsp;**(added here)** |

That last row is the one real gap in stock Marlin for spindle use. Upstream kills the cutter on abort and on kill, but not at normal end of job. A laser is covered by `LASER_SAFETY_TIMEOUT_MS`; a spindle has no equivalent, so it would keep turning indefinitely if the post-processor omitted `M5`. This build always disables the cutter when an SD job finishes.

> **Firmware is not a safety device.** You still need a hardware emergency stop that cuts spindle power directly, without passing through the control board.

Full reasoning, VFD parameter setup and the manual LCD controls: [`analysis/cnc/01-spindle-control.md`](analysis/cnc/01-spindle-control.md).

---

## Build

Builds go through PlatformIO, exactly as upstream. The board is currently `BOARD_RAMPS_14_EFB`; change `MOTHERBOARD` in `Configuration.h` for real hardware.

```bash
make marlin                            # build for the board in Configuration.h
pio run -e mega2560                    # build one environment
pio run -e mega2560 -t upload          # build and flash
./buildroot/bin/mftest -a              # auto-detect the environment from MOTHERBOARD
```

### Run it on the simulator first

The whole machine, panel included, runs on the desktop. This is how the screenshots above were taken and how every claim in the docs was checked.

```bash
pio run -e simulator_macos_release
./.pio/build/simulator_macos_release/MarlinSimulator
```

Send G-code over the simulated serial port:

```bash
(sleep 1; printf 'G28\n'; sleep 8; printf 'M114\n'; sleep 2) | nc localhost 8099
```

### Verification results

Build passed on the first attempt with the full CNC config applied, with no sanity-check failures, in both spindle modes.

```
G28
M114  ->  X:0.00 Y:0.00 Z:80.00 Count X:0 Y:0 Z:64000
```

`Z:80.00` is `Z_MAX_POS`, confirming Z homes to the top; `Count Z:64000` = 80 mm x 800 steps/mm. `M503` reports three axes, no E axis, and not a single line about hotends, bed, PID or fans. See [`analysis/cnc/03-verification.md`](analysis/cnc/03-verification.md).

### Regenerating the boot screen

Edit the generator, never the generated header:

```bash
python3 analysis/cnc/tools/make_bootscreen.py     # writes Marlin/_Bootscreen.h
```

It carries its own 5x7 pixel font, draws the spindle art, and writes a PNG preview so you can check the result before flashing. TrueType rendered down to 7 px and thresholded just produces mush on a 128x64 panel.

---

## Documentation

| File | Contents |
|---|---|
| [`analysis/cnc/00-overview.md`](analysis/cnc/00-overview.md) | Requirements, design decisions and the reasoning behind each |
| [`analysis/cnc/01-spindle-control.md`](analysis/cnc/01-spindle-control.md) | Spindle design, wiring, VFD setup, safety |
| [`analysis/cnc/02-removals.md`](analysis/cnc/02-removals.md) | What was removed, with binary-symbol evidence |
| [`analysis/cnc/03-verification.md`](analysis/cnc/03-verification.md) | Simulator run results |
| [`analysis/cnc/05-status-screen.md`](analysis/cnc/05-status-screen.md) | Status screen design and layout trade-offs |
| [`analysis/cnc/progress.md`](analysis/cnc/progress.md) | Current state, open decisions, remaining work |
| [`CLAUDE.md`](CLAUDE.md) | Repository map, build/test notes, known gaps in this tree |

Upstream docs that stay relevant: [`docs/Cutter.md`](docs/Cutter.md), [`docs/Queue.md`](docs/Queue.md), [`docs/Serial.md`](docs/Serial.md), [`docs/Bresenham.md`](docs/Bresenham.md).

---

## Roadmap

Deliberately not enabled yet, each waiting on a hardware decision:

| Option | Blocked on |
|---|---|
| `COOLANT_CONTROL` (`M7`/`M8`/`M9`) | Whether there is a coolant pump, and which pin drives it |
| `G38_PROBE_TARGET` | A touch probe, for edge finding and tool length measurement |
| `SPINDLE_CHANGE_DIR` (`M4`) | Whether the VFD has a REV input and reverse is actually needed |
| `CNC_DRILLING_CYCLE` (`G81`) | Whether canned drilling cycles are wanted |
| Real board pinout | Target board not finalized; `ENA` and `PWM` pins move with it |

Also open: `POWER_LOSS_RECOVERY` is intentionally off, since resuming a milling job after a power cut is considerably riskier than resuming a print.

---

## Credits

Marlin is the work of a large community led by [Scott Lahteine](https://github.com/thinkyhead) and the Marlin team, built on [Erik van der Zalm](https://github.com/ErikZalm)'s original firmware, with the logo by [Ahmet Cem TURAN](https://github.com/ahmetcemturan). None of this repository would exist without them. If you want to support the firmware itself, do it [upstream](https://github.com/sponsors/thinkyhead).

CNC conversion, boot screen, status screen and documentation by **Jason** ([tuanquynh.com](https://tuanquynh.com)).

## License

Marlin is published under the [GPL-3.0 license](/LICENSE), and so is this work. The GPL comes with both rights and obligations: if you use this firmware in a product, open or closed source, you must keep it open and provide the corresponding source to end users on request.
