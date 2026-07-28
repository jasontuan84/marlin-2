#
# sim_no_printer_libpatch.py
# PlatformIO pre: script for simulator builds of the machines with no printer parts
#
# MarlinSimUI assumes the machine is a 3D printer. Two of its assumptions break a laser
# machine, both at build/startup time rather than at runtime, and both are fixed here.
#
# Patch 1: 'AxisIndex' only declares E0 when EXTRUDERS > 0, but 'kinematic_update()'
# references AxisIndex::E0 unconditionally, inside a 'for (i = 0; i < EXTRUDERS; ++i)' loop
# that never runs when EXTRUDERS is 0:
#
#   KinematicSystem.cpp:205:84: error: 'E0' is not a member of 'AxisIndex'
#
# A CNC or laser machine has no extruder, so this makes E0 unconditional in the enum. E0 is the last
# entry before COUNT, so nothing else shifts, and with EXTRUDERS 0 it is never used at runtime.
#
# Patch 2: 'virtual_printer.cpp' guards the Fan0 component with '#ifdef FAN0_PIN'. Marlin's
# 'pins_postprocess.h' always defines FAN0_PIN, using -1 when a machine has no fan, so the
# guard is always true and the simulator builds a PWMReader on pin -1. That indexes the Gpio
# array out of bounds and segfaults at startup (exit 139, no output). The correct guard is
# PIN_EXISTS(FAN0), which is what this patch applies.
#
# The patches are idempotent and the script stays silent when there is nothing to do, so it is
# safe to run on every build and after every fresh library download.
#

import pioutil

if pioutil.is_pio_build():
    from pathlib import Path

    env = pioutil.env

    PATCHES = (
        (
            "MarlinSimUI/src/MarlinSimulator/hardware/KinematicSystem.cpp",
            "  #if EXTRUDERS > 0\n    E0,\n  #endif\n",
            "  E0,  // Patched: unconditional so EXTRUDERS 0 (no extruder) still compiles\n",
            "AxisIndex for a machine with no extruder",
        ),
        (
            "MarlinSimUI/src/MarlinSimulator/virtual_printer.cpp",
            "  #ifdef FAN0_PIN\n",
            "  #if PIN_EXISTS(FAN0)  // Patched: FAN0_PIN is always defined, -1 when there is no fan\n",
            "Fan0 component guard for a machine with no fans",
        ),
        (
            "MarlinSimUI/src/MarlinSimulator/hardware/KinematicSystem.cpp",
            "  #if EXTRUDERS > 1\n"
            "    steppers.push_back(add_component<StepperDriver>(\"StepperE1\", E1_ENABLE_PIN, E1_DIR_PIN, E1_STEP_PIN, [this](){ this->kinematic_update(); }));\n",
            "  #if EXTRUDERS == 0\n"
            "    // Patched: a laser machine has no extruder, but kinematic_update() and the viewer\n"
            "    // both use effector_position[0]. Keep one entry so they have something valid.\n"
            "    state.effector_position.push_back({});\n"
            "  #endif\n"
            "  #if EXTRUDERS > 1\n"
            "    steppers.push_back(add_component<StepperDriver>(\"StepperE1\", E1_ENABLE_PIN, E1_DIR_PIN, E1_STEP_PIN, [this](){ this->kinematic_update(); }));\n",
            "effector_position for a machine with no extruder",
        ),
        (
            "MarlinSimUI/src/MarlinSimulator/hardware/KinematicSystem.cpp",
            "  state.position = state.effector_position[0].position;\n",
            "  #if HOTENDS == 0\n"
            "    // Patched: with no hotend the loop above writes nothing, so track the carriage here\n"
            "    // to keep the viewer following the laser head.\n"
            "    state.effector_position[0] = { carriage, glm::vec4(hardware_offset[0], 0.0f) + glm::vec4(carriage, 0.0f), glm::vec3{1.0f, 0.0f, 0.0f} };\n"
            "  #endif\n"
            "  state.position = state.effector_position[0].position;\n",
            "carriage tracking for a machine with no hotend",
        ),
        (
            "MarlinSimUI/src/MarlinSimulator/execution_control.cpp",
            "  static auto terminal_3 = UserInterface::getElement<SerialMonitor>(\"Serial Monitor(3)\");\n",
            "  // Patched: MarlinSimUI only feeds the TCP socket INTO serial stream 3 and never sends\n"
            "  // the replies back out, so 'nc localhost 8099' looks dead. Mirror the stream's transmit\n"
            "  // buffer to the socket to make port 8099 a normal bidirectional serial link.\n"
            "  {\n"
            "    uint8_t net_out[512];\n"
            "    const std::size_t net_count = serial_stream_3.transmit_buffer.read(net_out, sizeof(net_out));\n"
            "    if (net_count) net_serial.write(net_out, net_count);\n"
            "  }\n"
            "  static auto terminal_3 = UserInterface::getElement<SerialMonitor>(\"Serial Monitor(3)\");\n",
            "TCP socket to be a bidirectional serial port",
        ),
    )

    libdeps = Path(env.subst("$PROJECT_LIBDEPS_DIR")) / env.subst("$PIOENV")

    for relpath, needle, patched, label in PATCHES:
        target = libdeps / relpath
        if not target.is_file():
            # Library not downloaded yet, or a MarlinSimUI version with a different layout
            continue
        source = target.read_text()
        if needle in source:
            target.write_text(source.replace(needle, patched))
            print("\033[33mPatched MarlinSimUI " + label + "\033[0m")
