<p align="center">
  <img src="analysis/laser-machine/screenshot/Boot-Screen.png" width="480" alt="Marlin-2 Laser boot screen on a 128x64 ST7920 panel" />
</p>

<h1 align="center">Marlin&nbsp;2 for Laser Diode Machines</h1>

<p align="center">
  A laser engraver and cutter build of Marlin 2.1.2.8, with the 3D-printing stack removed and inline laser power control, LightBurn compatibility, air assist and a purpose-built status screen in its place.
</p>

<p align="center">
  <a href="/LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-blue.svg"></a>
  <img alt="Base: Marlin 2.1.2.8" src="https://img.shields.io/badge/base-Marlin%202.1.2.8-brightgreen.svg">
  <img alt="Board: BTT SKR v1.4 Turbo" src="https://img.shields.io/badge/board-BTT%20SKR%20v1.4%20Turbo-orange.svg">
  <img alt="CAM: LightBurn" src="https://img.shields.io/badge/CAM-LightBurn-informational.svg">
  <img alt="Flash 26.6%" src="https://img.shields.io/badge/LPC1769-flash%2026.6%25-success.svg">
</p>

<p align="center">
  <b>Author:</b> Jason &nbsp;·&nbsp; <b>Web:</b> <a href="https://tuanquynh.com">tuanquynh.com</a>
</p>

---

## About this repository

This is **not** a fork of the upstream project in the "track every bugfix" sense. It is a purpose-built configuration of Marlin for a diode laser engraver, kept deliberately close to stock so it stays upgradeable.

For everything about the base firmware itself, its supported boards, its HAL, its community and its documentation, go to the source:

> **Upstream project:** [MarlinFirmware/Marlin](https://github.com/MarlinFirmware/Marlin) · [marlinfw.org](https://marlinfw.org/) · [Configurations repo](https://github.com/MarlinFirmware/Configurations)

The design goal here is a small, reviewable delta:

| | |
|---|---|
| **Base version** | Marlin 2.1.2.8 |
| **Target board** | BigTreeTech SKR v1.4 Turbo (LPC1769) |
| **Source edits** | 12 files, of which only 2 are new |
| **Everything else** | `Configuration.h` / `Configuration_adv.h` only |
| **See the delta** | `git diff main` |

`main` holds the pristine upstream tree, so `git diff main -- Marlin/Configuration.h` shows exactly how this machine deviates from stock.

---

## The panel

A 128x64 ST7920 (RepRapDiscount Full Graphic Smart Controller) with a custom boot screen and a laser status screen written for this build.

<table>
<tr>
  <th width="33%">Boot screen</th>
  <th width="33%">Laser status screen</th>
  <th width="33%">Main menu</th>
</tr>
<tr>
  <td><img src="analysis/laser-machine/screenshot/Boot-Screen.png" alt="Custom laser boot screen" /></td>
  <td><img src="analysis/laser-machine/screenshot/Main-Screen.png" alt="Laser status screen with power bar and air assist" /></td>
  <td><img src="analysis/laser-machine/screenshot/Menu-Screen.png" alt="Main menu with Laser Control" /></td>
</tr>
<tr>
  <td valign="top">Generated pixel art, 1024 bytes of flash. Regenerate with <code>make_bootscreen.py</code> rather than editing the header by hand.</td>
  <td valign="top">Machine state, live power, a two-column readout, the laser power bar, the cutter mode and air assist. Shown here firing at 200 with air on.</td>
  <td valign="top">No temperature or filament entries at all. <b>Laser Control</b> sits where the printer menus used to be.</td>
</tr>
</table>

### Reading the status screen

```
 IDLE            R17:45              [200]    state · time left · power (inverted while firing)
 ──────────────────────────────────────────
 X  123.45     │  B    0.00                   logical position, 0.01 mm
 Y   67.89     │  F100%              [AIR]    feed override · air assist (inverted when on)
 ──────────────────────────────────────────
 PWR [##############------]          CONT     laser power bar · cutter mode
 JOB [##########----------]           70%     job progress (only while a job runs)
 Marlin-2 Laser Ready.                        status message
```

- **State** is derived, not configured: `RUN` while a job runs, `HOLD` when paused, `JOG` while the planner still holds moves, otherwise `IDLE`.
- **Power** is in the configured cutter unit. With `CUTTER_POWER_UNIT PWM255` that is 0 to 255, which is what LightBurn emits.
- **Cutter mode** shows `STD`, `CONT` or `DYN`. This matters on a laser: LightBurn's `M106` drives the machine into continuous inline mode, while `M4` is dynamic with power following feedrate. Knowing the mode explains why power behaves the way it does.
- **`B` is the bed**, not a Z tool axis. It raises and lowers the work surface for focus, and it never homes.
- **An inverted block always means "this is running"**, whether that is the laser or the air. One rule, applied everywhere on the screen.
- **Un-homed axes** show a blinking `?` instead of a number. An unreferenced coordinate is worse than none.

Implementation: `Marlin/src/lcd/dogm/status_screen_laser_DOGM.cpp`, enabled by `LASER_STATUS_SCREEN`. The stock screen is untouched apart from two guard lines, so upstream updates stay easy to merge. Design notes and every trade-off behind the layout are in [`analysis/laser-machine/07-status-screen.md`](analysis/laser-machine/07-status-screen.md).

---

## Laser power control

### One define selects the wiring model

```c
SPINDLE_LASER_PWM_PIN  P2_00   // SERVO0 header, hardware PWM, into the module's TTL input
SPINDLE_LASER_ENA_PIN  P2_07   // HE0 MOSFET, sinks a relay coil in the module's +12/24V line
AIR_ASSIST_PIN         P1_00   // PWR-DET header, plain GPIO, drives an air assist relay
```

PWM sets the optical power; the ENA line gives firmware a hard cut that does not depend on duty reaching zero. Both are needed, and they are not interchangeable. Full analysis of why in [`analysis/laser-machine/01-laser-power-control.md`](analysis/laser-machine/01-laser-power-control.md).

> **Never PWM the supply rail of a module that has a TTL input.** Duty cycle on the TTL pin is the optical power. Chopping the supply instead makes the module's internal driver run out of spec, gives non-linear dimming and shortens diode life.

> **The SKR outputs 3.3V logic.** Most diode modules label their TTL input 5V, and many accept 3.3V, but not all. Check the datasheet; if it needs a true 5V level, put a level shifter in the PWM line. The symptom of getting this wrong is a laser that never reaches full power or ignores small `S` values.

### LightBurn speaks M106, not M3/M4

This is the finding that nearly broke the design. LightBurn's **Marlin** device profile drives the laser with `M106 S<0-255>` and turns it off with `M107`. It never emits `M3`, `M4` or `M5`. And this build had just deleted the entire `M106` path along with the fans.

Three ways out were considered. The chosen one is a new option, `M106_AS_LASER_POWER`, implemented in `Marlin/src/gcode/control/M106_M107_laser.cpp`:

| Approach | Verdict |
|---|---|
| Keep the fans, use `LASER_SYNCHRONOUS_M106_M107` | Would mean restoring all the fan code just removed, and giving up inline power, `LASER_POWER_TRAP`, the safety timeout and the Laser menu |
| Switch LightBurn to its GRBL profile | GRBL profile also emits `$H` and `?`, which Marlin does not understand |
| **Route `M106`/`M107` to the cutter API** | Chosen. No fans, every laser feature retained, and `M3`/`M4`/`M5` keep working alongside |

How it behaves: the first `M106` switches the cutter into **continuous inline mode** (as `M3 I` would), so later power changes ride along in planner blocks instead of stalling motion. That is mandatory for raster engraving, which would otherwise stutter at every pixel. `M107` returns power to zero but keeps inline mode, so the next `M106` does not have to switch modes again. It also calls `reset_stepper_timeout()` so the safety timeout does not cut in spuriously.

**LightBurn setup:** device **Marlin**, and **S-Value Max = 255** to match `CUTTER_POWER_UNIT PWM255`. Its Home button sends `G28`, which this firmware answers by homing X and Y only.

### Safety

| Mechanism | Setting |
|---|---|
| `LASER_SAFETY_TIMEOUT_MS` | 1000 ms. Cuts power when motion stops, so a stall or a truncated file cannot leave the beam on |
| `EMERGENCY_PARSER` | `M112` is handled immediately, even with a full command queue |
| Physical KILL pin | Reaches `cutter.kill()`, a full shutdown including the ISR layer |
| `SPINDLE_LASER_ACTIVE_STATE` | `HIGH`, matching the HE0 MOSFET |

> **Firmware is not a safety device.** You still need a hardware emergency stop that cuts laser power directly without passing through the control board, and proper eyewear rated for your diode's wavelength.

### Also enabled

| Option | Effect |
|---|---|
| `LASER_POWER_SYNC` | Power changes stay synchronised with planner moves |
| `LASER_POWER_TRAP` | Power scales with velocity through accel and decel ramps, so corners do not over-burn |
| `SPINDLE_LASER_FREQUENCY` | 2500 Hz. Available because the LPC HAL supports it, unlike the STM32-based SKR v2/v3 where the PWM frequency is fixed |
| Test Pulse / Fire Pulse | Fire a measured pulse from the LCD to check focus and alignment |

---

## Air assist

`M8` turns it on, `M9` off, and there is an **Air Assist** toggle under `Laser Control` in the menu. Marlin ships all of that; the work here was choosing the pin and putting the state on screen.

The pin choice turns on one fact: **the FAN and HEATER outputs are low-side MOSFETs.** The load sits between the 12/24V rail and the drain, and the MOSFET pulls the drain to ground to conduct. So:

| | MOSFET (`P2_03`, `P2_04`, `P2_05`) | Plain GPIO |
|---|---|---|
| 12/24V DC pump, wired direct | Correct, no relay needed | Not enough current |
| Relay module `IN` | **Wrong.** Not a ground-referenced logic level | Correct |

For relay control the pin must be plain GPIO, which is why this build uses **`P1_00`** (the PWR-DET header), free because `PSU_CONTROL` and `POWER_LOSS_RECOVERY` are both off. If your pump is 12/24V DC, the better answer is no relay at all: wire it to `P2_03` (FAN0) with `AIR_ASSIST_ACTIVE HIGH`.

```
P1_00 (PWR-DET) -> relay IN        relay contacts -> pump / solenoid supply
GND             -> relay GND
+5V             -> relay VCC
```

Full pin survey, including every free pin on the board in this configuration, in [`analysis/laser-machine/08-air-assist.md`](analysis/laser-machine/08-air-assist.md).

> Marlin's own comment says `//#define AIR_ASSIST_PIN 44 // Override the default Air Assist pin`, but **there is no default in this tree.** Enabling `AIR_ASSIST` without setting the pin fails with an undeclared identifier from inside `spindle_laser.cpp` rather than a readable `#error`.

---

## Machine layout

Three axes, but the third one is not a tool axis. **Z carries the bed**, raising and lowering the work surface to set focus, so it is labelled `Bed` throughout the UI (`Z_AXIS_IS_BED`) and it never homes (`NO_HOMING_Z_AXIS`). `G28` homes X and Y only, then marks the bed axis trusted where it stands so `all_axes_homed()` is satisfied and the LCD stops asking for a Z home.

| Parameter | Value | Note |
|---|---|---|
| `DEFAULT_AXIS_STEPS_PER_UNIT` | `{ 80, 80, 400 }` | X, Y, Bed. No E axis |
| `DEFAULT_MAX_FEEDRATE` | `{ 400, 400, 8 }` mm/s | The head travels fast; the bed screw does not |
| Work area | 400 x 400 x 100 mm | `X_BED_SIZE`, `Y_BED_SIZE`, `Z_MAX_POS` |

**Tune these for your machine before cutting anything.**

---

## What changed from stock Marlin

Verified by inspecting symbols in the linked binary, not by trusting that a `#define` was commented out:

| Subsystem | Evidence |
|---|---|
| Extrusion | `GcodeSuite::M104`, `M140` symbols: 0 |
| Thermistors, heaters, PID | `HAS_TEMPERATURE` 0, `menu_temperature`: 0 |
| All fan machinery | `Temperature::set_fan_speed`: 0, and the fan icon is gone from the status screen |
| Bed leveling | `GcodeSuite::G29`: 0 |
| Filament change, probe offset, TMC menus | Objects compile to empty |

`M106` and `M107` do still exist, but they are the laser implementations from `M106_M107_laser.cpp`, not the fan ones. `M105` also stays deliberately: with no sensor to read it is no longer temperature logic but a host-protocol handshake, and OctoPrint, Pronterface and LightBurn all poll it. The `Temperature` class remains as an empty shell because removing it means forking deep into `MarlinCore.cpp` and the timer ISR. Details in [`analysis/laser-machine/02-removals.md`](analysis/laser-machine/02-removals.md).

The fan removal has a trap worth knowing: setting `FAN0_PIN -1` is **not enough**, because the board pins file defines `FAN1_PIN` through `FAN7_PIN` unguarded, leaving `FAN_COUNT` at 8 and all fan code compiled in. It takes `#ifndef` guards in the pins file plus all eight pins set to `-1`.

---

## Build

```bash
pio run -e LPC1769                     # the real board (SKR v1.4 Turbo)
pio run -e LPC1769 -t upload           # or copy firmware.bin to the SD card
```

Current size on the target:

```
RAM:    23.3%  (7632 of 32736 bytes)
Flash:  26.6%  (126600 of 475136 bytes)
```

### Run it on the simulator first

The whole machine, panel included, runs on the desktop. This is how the screenshots above were taken and how every claim in the docs was checked.

```bash
PATH=~/.local/gccshim:$PATH pio run -e simulator_macos_release   # macOS arm64 needs a GCC shim
pkill -f MarlinSimulator
./.pio/build/simulator_macos_release/MarlinSimulator
```

Send G-code over the simulated serial port:

```bash
(sleep 1; printf 'G28\n'; sleep 8; printf 'M106 S200\n'; printf 'M8\n'; sleep 2) | nc localhost 8099
```

The LCD is not a separate window. Find it under **View > Panel > Components > `ST7920Device Display`**, then enable **Popout** for a resizable window and **Integer Scaling** for sharp pixels. More on running and driving the simulator in [`analysis/laser-machine/03-simulator-verification.md`](analysis/laser-machine/03-simulator-verification.md).

### Verifying what is actually in the firmware

Config being commented out proves nothing. Only the linked binary does:

```bash
nm -C .pio/build/simulator_macos_release/MarlinSimulator | grep -c "GcodeSuite::G29"
```

### Regenerating the boot screen

Edit the generator, never the generated header:

```bash
python3 analysis/laser-machine/tools/make_bootscreen.py     # writes Marlin/_Bootscreen.h
```

It carries its own 5x7 pixel font, draws the laser head and warning triangle as pixel art, and writes a PNG preview so you can check the result before flashing. TrueType rendered down to 7 px and thresholded just produces mush on a 128x64 panel.

---

## Documentation

| File | Contents |
|---|---|
| [`00-overview.md`](analysis/laser-machine/00-overview.md) | What Marlin already had, what had to be written, and the design decisions |
| [`01-laser-power-control.md`](analysis/laser-machine/01-laser-power-control.md) | Power control analysis, pin choice, wiring, LightBurn integration |
| [`02-removals.md`](analysis/laser-machine/02-removals.md) | What was removed, with binary-symbol evidence |
| [`03-simulator-verification.md`](analysis/laser-machine/03-simulator-verification.md) | How to run it, how to send G-code, actual results |
| [`04-migration-lessons.md`](analysis/laser-machine/04-migration-lessons.md) | Method and a checklist for converting the next machine |
| [`05-issue-log.md`](analysis/laser-machine/05-issue-log.md) | All 23 problems hit, with symptom, root cause and fix |
| [`06-bootscreen.md`](analysis/laser-machine/06-bootscreen.md) | Boot screen design and the bitmap generator |
| [`07-status-screen.md`](analysis/laser-machine/07-status-screen.md) | Status screen, element by element against the draft |
| [`08-air-assist.md`](analysis/laser-machine/08-air-assist.md) | Air assist pin survey and relay wiring |
| [`progress.md`](analysis/laser-machine/progress.md) | Current state, open decisions, remaining work |
| [`CLAUDE.md`](CLAUDE.md) | Repository map, build/test notes, known gaps in this tree |

Three lessons worth reading before changing anything:

1. **Disabling a config option is not the same as removing code from the firmware.** Only `nm` on the linked binary tells the truth.
2. **A passing build is not a working machine.** Six of the 23 logged issues only appeared at runtime, and two of those only in release builds.
3. **Do not assume your CAM software's G-code dialect.** LightBurn's `M106` almost invalidated the design after the `M106` path had already been deleted.

Upstream docs that stay relevant: [`docs/Cutter.md`](docs/Cutter.md), [`docs/Queue.md`](docs/Queue.md), [`docs/Serial.md`](docs/Serial.md).

---

## Roadmap

Waiting on a hardware decision:

| Item | Blocked on |
|---|---|
| Exact SKR variant | Configured for v1.4 Turbo. v2/v3 are STM32, where `SPINDLE_LASER_FREQUENCY` has no effect and the pin names change |
| Motor drivers | Still set to `A4988`. SKR boards usually ship TMC2209 in UART mode, which needs the driver type changed and the TMC section enabled |
| Module TTL voltage | Whether the diode accepts 3.3V or needs a level shifter |
| `AIR_EVACUATION` (`M10`/`M11`) | Whether a fume extractor gets fitted. `P2_04` is reserved for it |
| PWR-DET connector | Whether it carries +5V or only signal and ground |

Also open: whether `M105` and the hollow `Temperature` class should be stripped out entirely rather than left in place.

---

## Credits

Marlin is the work of a large community led by [Scott Lahteine](https://github.com/thinkyhead) and the Marlin team, built on [Erik van der Zalm](https://github.com/ErikZalm)'s original firmware, with the logo by [Ahmet Cem TURAN](https://github.com/ahmetcemturan). None of this repository would exist without them. If you want to support the firmware itself, do it [upstream](https://github.com/sponsors/thinkyhead).

Laser conversion, boot screen, status screen and documentation by **Jason** ([tuanquynh.com](https://tuanquynh.com)).

## License

Marlin is published under the [GPL-3.0 license](/LICENSE), and so is this work. The GPL comes with both rights and obligations: if you use this firmware in a product, open or closed source, you must keep it open and provide the corresponding source to end users on request.
