# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this repo is

Marlin firmware 2.1.2.8 (upstream distribution date 2026-06-24), imported as a local baseline for CNC firmware work. Local-only git repo, no remotes. `main` holds the pristine upstream tree plus one local change (a normalized `.gitignore`), so `git diff main` is the reliable way to see what has been changed relative to upstream.

Build target defaults to `BOARD_RAMPS_14_EFB` on `env:mega2560` (`platformio.ini` `default_envs`, `Marlin/Configuration.h:91`).

## Build and test

Builds go through PlatformIO. There are ~220 environments across `platformio.ini` and `ini/*.ini`; `platformio.ini` pulls them in via `extra_configs`.

```bash
make marlin                                  # build for the board in Configuration.h (wraps mftest -a)
pio run -e mega2560                          # build one env directly
pio run -e mega2560 -t upload                # build and flash
./buildroot/bin/mftest -t mega2560 -y        # build a named env, skip the prompt
./buildroot/bin/mftest                       # interactive env picker
./buildroot/bin/mftest -a                    # auto-detect env from MOTHERBOARD
```

`mftest` env shortcuts: `due esp lin lp8 lp9 m128 m256|mega stm|f1 f4 f7 s6 teensy t35 t40`. It caches state in `.pio/.mftestrc`, so `mftest -r` rebuilds the previous selection.

### Build tests

"Tests" in Marlin mean *compile* tests: each file in `buildroot/tests/` (70 of them, named after an env) applies a series of config mutations and asserts the firmware still builds.

```bash
make tests-all-local                             # every CI test target
make tests-single-local TEST_TARGET=mega2560     # one target
make tests-single-local TEST_TARGET=mega2560 ONLY_TEST=3          # by index
make tests-single-local TEST_TARGET=mega2560 ONLY_TEST="UBL"      # by substring
make tests-single-local TEST_TARGET=mega2560 VERBOSE_PLATFORMIO=1 # full PIO output
make setup-local-docker && make tests-all-local-docker            # same, containerized
```

Test scripts mutate `Configuration.h` / `Configuration_adv.h` in place and call `restore_configs` between cases. **`GIT_RESET_HARD=true` (used by `tests-single-ci`) discards all local changes** — never set it with uncommitted work in the tree.

### Known gaps in this tree

- The source tree arrived **without executable bits** on any of the 132 shebang scripts under `buildroot/`, which broke `make marlin` and every `make tests-*` target with "permission denied". Fixed in commit 2. If you ever re-import upstream, re-apply:
  `find buildroot -type f -exec sh -c 'head -c2 "$1" | grep -q "^#!" && chmod +x "$1"' _ {} \;`

- `README.md` documents `make unit-test-all-local`, `make tests-config-all-local`, and `platformio run -t test-marlin`. **None of these targets exist here** — the Makefile only defines the targets listed above. Those docs describe a later bugfix branch.
- `ini/native.ini` `[env:linux_native_test]` references `buildroot/share/PlatformIO/scripts/collect-code-tests.py`, which is **not present** in this tree. That env will fail; use `env:linux_native` instead.
- `buildroot/share/scripts/get_test_targets.py` (used by `make tests-all-local`) needs PyYAML: `pip install PyYaml`.
- The separate `MARLIN_TEST_BUILD` option (`Configuration_adv.h:4243`) is an *on-device* harness — it compiles `Marlin/src/tests/` in and runs `runStartupTests()` / `runPeriodicTests()` from `MarlinCore.cpp`. Unrelated to the build tests above.

## Editing configuration

Never hand-edit config files in a script. Use the `buildroot/bin/opt_*` helpers, which is also what `buildroot/tests/*` do:

```bash
opt_enable SPINDLE_FEATURE          # uncomment a #define
opt_disable EXTRUDERS               # comment it out
opt_set MOTHERBOARD BOARD_RAMPS_14_EFB   # set a value
opt_add SOME_NEW_OPTION 42          # append a new #define
opt_find LASER                      # grep the config files
restore_configs                     # git-restore both config files to HEAD
use_example_configs Creality/CR-10  # fetch from MarlinFirmware/Configurations
```

`config/` is intentionally empty of configs; example configurations live in the separate [MarlinFirmware/Configurations](https://github.com/MarlinFirmware/Configurations) repo (see `config/README.md`).

`Marlin/config.ini` is a build-time preprocessing layer: with `ini_use_config` set to something other than `none`, it applies option sets (or downloads configs from a URL / the Configurations repo) before compiling. It defaults to `none`.

## Architecture

### Everything is compile-time

Marlin has essentially no runtime configuration. Features are `#define`s resolved during preprocessing, and unused code is filtered out of the build entirely. Two consequences that dominate day-to-day work:

1. **Changing `Configuration.h` changes which files even compile.** `ini/features.ini` maps option names to `build_src_filter` additions and library dependencies — e.g. `HAS_TRINAMIC_CONFIG` pulls in `TMCStepper` plus specific `src/module/stepper/trinamic.cpp` and TMC G-code files. `buildroot/share/PlatformIO/scripts/common-dependencies.py` evaluates these against the preprocessed config. **Order matters in `features.ini`.**
2. **A build failure is often a config problem, not a code problem.** `Marlin/src/inc/SanityCheck.h` deliberately `#error`s on invalid option combinations. Read the error text before touching source.

### The config include chain

Every source file starts by including `MarlinConfig.h`. Understanding this order is necessary before adding any option:

```
MarlinConfigPre.h
  core/macros.h, core/boards.h
  Configuration.h              <- user config
  Version.h
  Conditionals_LCD.h           <- derive LCD/display options
  core/drivers.h
  Configuration_adv.h          <- user advanced config
  Conditionals_adv.h           <- derive advanced options
MarlinConfig.h
  HAL/HAL.h                    <- platform layer, selected by HAL/platforms.h
  pins/pins.h                  <- 352-way MB() dispatch to a board pins file
  Conditionals_post.h          <- final derivations, needs pins
  SanityCheck.h                <- validate; also a per-HAL SanityCheck.h
  core/language.h, utility.h, serial.h
```

New derived options go in a `Conditionals_*.h` matching the stage where their inputs exist — not in `Configuration.h`. Anything depending on pin assignments must be in `Conditionals_post.h` or later.

### Layers

- `Marlin/src/HAL/<PLATFORM>/` — per-platform implementations (AVR, DUE, ESP32, LPC1768, STM32, STM32F1, SAMD21/51, TEENSY*, LINUX, NATIVE_SIM). Selected by `HAL/platforms.h`; sources reach into it with the `HAL_PATH(.., file.h)` macro. `HAL/shared/` holds platform-independent helpers. Adding a platform-specific behavior means touching every HAL or adding a shared default.
- `Marlin/src/module/` — the machine core: `planner` (motion buffering, acceleration), `stepper` (ISR-driven step generation), `motion` (kinematics and current position), `temperature` (heater/thermistor PID loop), `endstops`, `probe`, `settings` (EEPROM persistence), plus kinematics variants `delta.cpp` / `scara.cpp` / `polargraph.cpp`.
- `Marlin/src/gcode/` — command dispatch. `parser.cpp` tokenizes, `queue.cpp` buffers, `gcode.cpp` dispatches to handlers grouped in subdirectories (`motion/`, `temp/`, `calibrate/`, `feature/`, ...). One file per command, named after it (`M510-M512.cpp`). Adding a command means a new file here plus registration in `gcode.cpp`.
- `Marlin/src/pins/<platform>/pins_BOARD.h` — pin maps. `pins.h` is a large `MB(...)` chain selecting one; `pins_postprocess.h` derives the rest.
- `Marlin/src/feature/` — optional subsystems, each guarded by its config option.
- `Marlin/src/lcd/` — display drivers and menu system (`menu/`, `dogm/`, `extui/`, `tft/`), plus `language/` translation tables.

`MarlinCore.cpp` holds `setup()` and the main `loop()` — the top of the call graph and the best entry point when tracing behavior.

### CNC / spindle-laser

Relevant for this repo's purpose: `SPINDLE_FEATURE` and `LASER_FEATURE` in `Configuration_adv.h:3333`, implemented in `Marlin/src/feature/spindle_laser.*`. See `docs/Cutter.md`. Other useful in-repo docs: `docs/Queue.md`, `docs/Serial.md`, `docs/Bresenham.md`, `docs/ConfigEmbedding.md`.

## Conventions

- Formatting is enforced by `buildroot/bin/format_code` and `uncrust`. Pin files have their own formatter: `make format-pins` (needs `node`).
- `.editorconfig`: C/C++ 2-space, Python 4-space, Makefile tabs, LF endings everywhere.
- Marlin's own macro vocabulary replaces raw preprocessor conditionals: `ENABLED(X)`, `DISABLED(X)`, `ANY(...)`, `ALL(...)`, `NONE(...)`, `TERN(cond, a, b)`, `TERN_(cond, code)`, `_BV(n)`. Write `#if ENABLED(FOO)`, not `#ifdef FOO`. Note `EITHER`/`BOTH` still exist but are thin aliases for `ANY`/`ALL` and are nearly extinct in this tree (3 uses total) — use `ANY`/`ALL` in new code.
- Do not add `#include` guards; every header uses `#pragma once`.
- Upstream convention is that new features come with a build test in `buildroot/tests/`.

## Working with upstream

Because `main` is a clean upstream import, keep local modifications reviewable:

- Prefer changes in `Configuration.h` / `Configuration_adv.h` over source edits.
- `git diff main -- Marlin/Configuration.h` shows exactly how this machine deviates from stock.
- `restore_configs` reverts config files to the last commit — the fast way out of a broken experiment.
- Upstream's patch branch is `bugfix-2.1.x`; this tree is the `2.1.2.8` release, so upstream fixes will not apply cleanly without adjustment.
