# Project: Flipper OBDsim — Vgate iCar Pro 2S BLE Simulator

> Source of truth: the project prompt pasted by Greg on 2026-12-31, stored verbatim.
> The design doc `2026-12-31-obdsim-design.md` layers build decisions on top of this.

## Objective

Develop a standalone Flipper Zero application (.fap) that emulates a
Vgate iCar Pro 2S Bluetooth Low Energy OBD-II adapter connected to a
simulated vehicle.

The primary purpose is to develop, test and debug an external ESP32-based
automotive monitoring application without requiring a physical vehicle
or an actual OBD-II adapter.

The ESP32 application should be able to discover, connect to and
communicate with the Flipper Zero using the same BLE discovery,
connection and ELM327 communication logic that it uses with the real
Vgate iCar Pro 2S adapter.

No modifications to the ESP32 client should be necessary once the
simulator's BLE profile has been validated against the real adapter.

Application name: OBDsim
Application ID: obdsim
Target platform: Flipper Zero
Implementation language: C
License: MIT

## 1. Development requirements

- Prefer official Flipper Zero firmware and SDK.
- Build a standalone external application (.fap).
- Use the official uFBT build system where possible.
- Avoid requiring custom firmware unless technically necessary.
- Do not require additional hardware.
- Do not require a physical CAN bus.
- Do not require an internet connection during application runtime.
- Follow existing Flipper Zero application development conventions.
- Respect the limited RAM, CPU and display resources.
- Avoid unnecessary dependencies.
- Avoid dynamic memory allocations in frequently executed paths.
- Keep the simulation engine independent of Flipper-specific APIs.
- Provide native Linux/macOS unit tests for portable components.
- Keep the implementation modular and maintainable.

Research the current official Flipper Zero firmware source code,
SDK exports and BLE implementation before choosing the final
architecture.

Relevant references:

https://github.com/flipperdevices/flipperzero-firmware
https://github.com/flipperdevices/flipperzero-ufbt
https://github.com/TermiT/protobot-flipper-remote

Use these as technical references. Verify API availability against
the actual SDK version used by this project.

Do not assume that internal firmware functions are exported to
external FAP applications.

## 2. Initial feasibility investigation

Before implementing the complete simulator, establish whether a
standalone FAP can perform all required BLE operations.

Investigate:

- Custom BLE peripheral profiles.
- Custom GATT services.
- Custom characteristic UUIDs.
- BLE advertising name configuration.
- Write and Write Without Response characteristics.
- Notify characteristics.
- Client notification subscriptions.
- Connection and disconnection callbacks.
- Disabling mandatory pairing where supported.
- Temporarily replacing the default Flipper BLE profile.
- Restoring the original Flipper BLE configuration on exit.
- Availability of relevant functions in the external application SDK.

Create a minimal, buildable BLE proof of concept first.

The proof of concept should:

1. Advertise as IOS-Vlink.
2. Expose a configurable GATT service.
3. Accept incoming ASCII commands.
4. Respond to ATI and ATZ commands using BLE notifications.
5. Display connection status on the Flipper screen.
6. Restore normal Bluetooth functionality on exit.

If the official SDK has limitations, investigate supported alternatives.

If a custom firmware build is strictly necessary, document precisely
which APIs are missing and implement the smallest maintainable solution.

Do not silently substitute the standard Flipper RPC serial profile
for the required Vgate-compatible GATT profile.

Continue implementing the portable simulator components independently
if BLE hardware validation is unavailable.

Document the findings in docs/ble-feasibility.md.

## 3. BLE adapter emulation

The Flipper Zero acts as:

- BLE Peripheral
- GATT Server

The external ESP32 acts as:

- BLE Central
- GATT Client

Target adapter:

Vgate iCar Pro 2S Bluetooth 5.2

Initial candidate BLE configuration:

| Parameter              | Initial value |
|------------------------|---------------|
| Advertising name       | IOS-Vlink     |
| Service UUID           | 0xFFF0        |
| Notify characteristic  | 0xFFF1        |
| Write characteristic   | 0xFFF2        |
| Pairing                | Disabled      |
| Protocol               | ASCII ELM327  |

IMPORTANT:

These UUIDs are provisional values commonly associated with BLE
OBD-II adapters. They have not yet been verified against the
physical Vgate iCar Pro 2S.

Do not treat them as confirmed hardware specifications.

All adapter-specific parameters must be configurable independently
of the simulation engine.

Support where possible:

- Configurable advertised device name.
- Configurable 16-bit and 128-bit service UUIDs.
- Configurable RX and TX characteristic UUIDs.
- Configurable characteristic properties.
- Configurable advertising service UUID inclusion.
- Configurable adapter identification string.
- Configurable response latency.
- Configurable notification fragmentation.
- Configurable pairing requirements where supported by the SDK.

BLE communication requirements:

- Accept Write and Write Without Response where supported.
- Send responses using notifications.
- Respect notification subscription state.
- Respect negotiated ATT MTU.
- Support default 20-byte notification payloads.
- Handle commands fragmented across multiple BLE writes.
- Handle multiple commands received within a single BLE write.
- Handle carriage return command termination.
- Tolerate CRLF input.
- Handle disconnects and reconnects.
- Restart advertising after disconnection.
- Prevent stale responses from previous connections.
- Avoid blocking BLE callbacks.
- Handle BLE transmission backpressure.
- Do not transmit terminating C string null bytes.

The external ESP32 currently discovers adapters using a
case-insensitive name match containing "vlink".

Provide a separate adapter profile configuration file so that
the actual GATT characteristics can be supplied later after inspecting
the physical adapter using nRF Connect.

## 4. ELM327 interpreter

Implement a stateful ELM327-compatible ASCII command interpreter.

This must be a real command parser with persistent session state,
not a collection of hardcoded full-string responses.

Support:

- Case-insensitive commands.
- Commands with and without spaces.
- Optional whitespace.
- Carriage return termination.
- Empty command repeating the previous command.
- Command echo.
- Configurable line endings.
- Configurable spaces.
- Configurable headers.
- Configurable response timeout.
- Configurable selected protocol.
- Configurable CAN transmit header.
- Configurable receive address filter.
- Proper ELM327 prompt handling.
- Bounded input and output buffers.
- Graceful handling of invalid commands.

Every completed command should produce an appropriate ELM327
response followed by the '>' prompt, except when an explicitly
configured fault scenario suppresses the response.

### Required AT commands

Implement the following commands with appropriate ELM327 semantics.

#### Adapter management

- ATZ       Reset
- ATWS      Warm start
- ATD       Restore defaults
- ATI       Adapter identification
- AT@1      Device description
- AT@2      Device identifier
- ATRV      Read supply voltage

#### Formatting

- ATE0 / ATE1
- ATL0 / ATL1
- ATS0 / ATS1
- ATH0 / ATH1
- ATD0 / ATD1
- ATCAF0 / ATCAF1

#### Protocol management

- ATSP0
- ATSP6
- ATTP6
- ATDP
- ATDPN
- ATAT0 / ATAT1 / ATAT2
- ATSTxx

#### CAN configuration

- ATSHxxx
- ATCRAxxx
- ATCRA
- ATCFC0 / ATCFC1
- ATAL
- ATNL

Implement additional commands encountered during integration testing.

Default simulated protocol:

ISO 15765-4 CAN, 11-bit identifiers, 500 kbit/s.

Default adapter identification string:

ELM327 v2.3

Make this configurable because the actual Vgate firmware identification
string is not yet confirmed.

Support appropriate responses including:

- OK
- ?
- NO DATA
- UNABLE TO CONNECT
- CAN ERROR
- STOPPED
- SEARCHING...
- BUS INIT: ERROR

Do not return OK for every unknown or unsupported AT command.

Use the official ELM327 documentation as a reference for command
behaviour, formatting, reset defaults and timing.

## 5. Virtual vehicle architecture

Implement a virtual vehicle model with internally consistent sensor
values and multiple independently addressable virtual ECUs.

Initial target vehicle:

- Subaru Outback
- Model year 2023
- European market
- 2.5-litre naturally aspirated petrol engine
- AWD
- Lineartronic CVT

This is a representative simulation model. Do not claim exact
manufacturer-specific calibration without verified data.

Initial virtual ECU addressing:

| ECU                | Request ID | Response ID |
|--------------------|------------|-------------|
| Functional OBD-II  | 7DF        | Multiple    |
| Engine ECU         | 7E0        | 7E8         |
| Transmission ECU   | 7E1        | 7E9         |

Make ECU identifiers configurable.

The simulator must distinguish between:

- Functional addressing.
- Physical ECU addressing.
- Receive address filtering.
- Supported and unsupported services.
- Supported and unsupported PIDs.
- ECU unavailable.
- Adapter connected but vehicle ignition off.

Implement correct response formatting based on ATH, ATS, ATL,
ATD and ATCAF settings.

Support simulated ISO-TP single-frame and multi-frame responses
where required.

No physical CAN transmission is involved.

## 6. Standard OBD-II PID support

Implement at least the following SAE J1979 Mode 01 PIDs.

| PID | Description |
|-----|-------------|
| 00  | Supported PIDs 01-20 |
| 01  | Monitor status and MIL |
| 03  | Fuel system status |
| 04  | Calculated engine load |
| 05  | Engine coolant temperature |
| 06  | Short-term fuel trim bank 1 |
| 07  | Long-term fuel trim bank 1 |
| 0B  | Intake manifold pressure |
| 0C  | Engine RPM |
| 0D  | Vehicle speed |
| 0E  | Timing advance |
| 0F  | Intake air temperature |
| 10  | Mass airflow |
| 11  | Throttle position |
| 1C  | OBD standards |
| 1F  | Engine runtime |
| 20  | Supported PIDs 21-40 |
| 21  | Distance travelled with MIL on |
| 2F  | Fuel tank level |
| 31  | Distance since DTC clear |
| 33  | Barometric pressure |
| 40  | Supported PIDs 41-60 |
| 42  | Control module voltage |
| 43  | Absolute load |
| 44  | Commanded equivalence ratio |
| 45  | Relative throttle position |
| 46  | Ambient air temperature |
| 49  | Accelerator pedal position D |
| 4A  | Accelerator pedal position E |
| 51  | Fuel type |
| 5C  | Engine oil temperature |
| 5E  | Engine fuel rate |
| 60  | Supported PIDs 61-80 |

Use correct SAE J1979 encoding formulas.

Examples:

- RPM = raw / 4
- Coolant temperature = A - 40
- Intake air temperature = A - 40
- Vehicle speed = A
- MAF = raw / 100
- Throttle position = A * 100 / 255
- ECU voltage = raw / 1000

Generate supported PID bitmaps dynamically from the enabled PID
registry for each ECU.

Do not hardcode capability bitmaps that disagree with implemented
PIDs.

Implement native tests for encoding, decoding, rounding, saturation
and boundary conditions.

### Additional OBD-II services

Implement:

- Mode 03: Stored diagnostic trouble codes.
- Mode 04: Clear simulated diagnostic trouble codes.
- Mode 07: Pending diagnostic trouble codes.
- Mode 09 PID 02: Vehicle identification number.
- Mode 09 supported PID discovery.
- Mode 0A: Permanent diagnostic trouble codes.

Use a configurable synthetic VIN by default.

Mode 04 must only modify the simulator's internal state.

## 7. Manufacturer-specific diagnostics

Design an extensible architecture for manufacturer-specific
diagnostic requests.

Support configurable Mode 22 / UDS ReadDataByIdentifier requests.

Allow future implementation of:

- CVT fluid temperature.
- CVT primary pulley speed.
- CVT secondary pulley speed.
- CVT ratio.
- Torque converter lock-up.
- Engine oil temperature.
- AWD-related parameters.
- Battery-related parameters.
- Other Subaru-specific diagnostic data.

Do not invent Subaru-specific identifiers, scaling formulas,
request headers or response layouts.

Provide a configuration mechanism that allows verified identifiers
and encoding formulas to be added later without restructuring
the entire application.

Provide clearly marked synthetic example definitions for development
and testing.

Store manufacturer-specific definitions separately from standard
SAE J1979 PIDs.

Support configurable raw request-response mappings for commands
that have not yet been fully decoded.

## 8. Vehicle simulation engine

Implement a time-based simulation engine running independently
of the ELM327 request frequency.

Recommended simulation update frequency: 10 Hz.

Use monotonic elapsed time for simulation calculations.

The simulated vehicle should maintain at least:

- Ignition state.
- Engine running state.
- Engine RPM.
- Vehicle speed.
- Accelerator position.
- Throttle position.
- Engine load.
- Coolant temperature.
- Engine oil temperature.
- CVT fluid temperature.
- Intake air temperature.
- Ambient temperature.
- Battery voltage.
- Charging voltage.
- Fuel tank level.
- Fuel consumption.
- Mass airflow.
- Manifold pressure.
- Short-term and long-term fuel trims.
- Engine runtime.
- Travelled distance.
- Selected transmission position.
- CVT ratio.
- MIL state.
- Stored and pending DTCs.

Sensor values must be logically correlated.

Examples:

- Cold engine starts with elevated idle RPM.
- Idle RPM decreases as coolant temperature rises.
- Engine oil warms more slowly than coolant.
- CVT fluid warms according to drivetrain load.
- Acceleration increases RPM, load and airflow.
- Engine braking reduces fuel consumption.
- Battery voltage changes when the engine starts.
- Switching off the engine resets engine RPM to zero.
- Fuel level decreases over simulated driving time.
- Vehicle speed changes gradually according to acceleration.
- Engine runtime increases only while the engine is running.

Model CVT behaviour using a continuously variable ratio.

Avoid simulating a conventional stepped automatic gearbox unless
a specific simulation scenario requires it.

Use plausible representative values for a naturally aspirated
2.5-litre petrol vehicle.

These values are simulation parameters, not authoritative Subaru
specifications.

Provide optional small sensor noise with a deterministic random
seed for reproducible tests.

Support pausing, resuming and resetting the simulation.

Support simulation time multipliers:

- 1x
- 2x
- 5x
- 10x
- 30x
- 60x

Time acceleration must affect vehicle simulation time only.
BLE communication and ELM327 timeouts must remain based on real time.

## 9. Driving scenarios

Provide built-in selectable scenarios.

### Ignition OFF

- Adapter remains powered and connected.
- AT commands remain functional.
- Engine stopped.
- Battery approximately 12.6 V.
- Diagnostic ECU requests return appropriate unavailable responses.

### Ignition ON

- ECU communication available.
- Engine RPM zero.
- Vehicle speed zero.
- Battery approximately 12.3 V.

### Cold start

- Configurable initial ambient temperature.
- Coolant, oil and CVT temperatures close to ambient.
- Elevated initial idle.
- Gradual warm-up.
- Charging voltage enabled.

### Warm idle

- Engine RPM approximately 650-850.
- Normal operating temperature.
- Vehicle stationary.
- Low engine load.

### City driving

- Repeated acceleration and deceleration.
- Traffic light stops.
- Variable speed between 0 and 70 km/h.
- Variable engine load.

### Highway driving

- Stable configurable cruising speed.
- Default 120 km/h.
- Small variations in load and RPM.
- Occasional acceleration.

### Full acceleration

- High accelerator demand.
- High engine load.
- Increased engine RPM.
- CVT ratio adjustment.
- Rapid increase in vehicle speed.

### Mountain driving

- Increased sustained engine load.
- Increased coolant, oil and CVT temperatures.
- Alternating climbing and engine braking.

### Engine overheating

- Gradually increasing coolant temperature.
- Configurable warning threshold.
- Optional simulated MIL and DTC activation.

### CVT overheating

- Gradually increasing CVT fluid temperature.
- Configurable warning threshold.
- Available through configured manufacturer-specific PIDs.

### Charging system failure

- Charging voltage gradually decreases.
- Battery voltage falls over time.
- Optional DTC activation.

### Manual driving

Allow the user to control the simulated vehicle using the
physical Flipper Zero buttons.

## 10. Fault injection

Fault injection is an important feature because the ESP32 client
must be tested against communication failures.

Provide independent configurable faults:

- BLE disconnection.
- Delayed adapter response.
- Random response latency.
- Dropped response.
- Missing ELM327 prompt.
- Truncated response.
- Malformed hexadecimal response.
- Unexpected command echo.
- Fragmented notifications.
- NO DATA response.
- CAN ERROR response.
- UNABLE TO CONNECT response.
- ECU communication timeout.
- Individual unavailable PID.
- Frozen sensor value.
- Sensor value outside the normal operating range.
- Simulated diagnostic trouble codes.

Support:

- One-shot fault.
- Persistent fault.
- Periodic fault.
- Probability-based fault.

Allow all faults to be disabled immediately.

Use deterministic fault injection when a fixed seed is configured.

Clearly indicate active faults on the simulator dashboard.

## 11. Flipper Zero user interface

Design a clean, compact and readable monochrome user interface for the
native 128x64 pixel LCD.

Use native Flipper Zero GUI primitives, fonts and navigation patterns.

Prioritize readability, responsiveness and operation with one hand.

The application should feel like a small automotive diagnostic
instrument.

### Main menu

- Dashboard
- Driving scenarios
- Manual controls
- Vehicle profile
- Adapter settings
- Fault injection
- Diagnostic codes
- Communication log
- Trip replay
- Settings
- About

### Dashboard

Display:

- BLE advertising or connected status.
- Current driving scenario.
- Engine RPM.
- Vehicle speed.
- Coolant temperature.
- Engine oil temperature.
- CVT temperature.
- Battery voltage.
- Requests per second.
- Active fault indicator.
- Simulation time multiplier.

Use multiple dashboard pages if required.

Do not overcrowd the 128x64 display.

Suggested pages:

1. Driving overview.
2. Temperatures and voltage.
3. Engine parameters.
4. BLE and communication statistics.

Example conceptual dashboard:

+------------------------------+
| BLE:ON     CITY         1x   |
|                              |
|  2450 RPM       64 km/h      |
|                              |
|  ECT  89C       OIL  94C     |
|  CVT  76C       BAT 14.2V    |
|  24 req/s          OK        |
+------------------------------+

Adapt the actual rendering to the real pixel dimensions and
available fonts.

### Manual driving controls

- UP: Increase accelerator demand.
- DOWN: Apply braking.
- LEFT: Previous dashboard page.
- RIGHT: Next dashboard page.
- OK: Start or stop the engine.
- Long OK: Open quick settings.
- BACK: Return to main menu.

Support press-and-hold acceleration and braking.

Use smooth value changes rather than large instantaneous jumps.

### Communication log

Provide a scrolling log of recent transactions.

Example:

RX: ATZ
TX: ELM327 v2.3
RX: ATE0
TX: OK
RX: 010C
TX: 41 0C 0C 80

Show timestamps where practical.

Use a bounded ring buffer.

Support pausing, clearing and optionally saving the log to microSD.

### Statistics

Track:

- Total connections.
- Total disconnections.
- Received commands.
- Successful responses.
- Unknown commands.
- Unsupported PIDs.
- Requests per second.
- Average response latency.
- Maximum response latency.
- Injected faults.
- BLE transmission failures.
- Buffer overflow events.

## 12. Persistent storage

Use the standard Flipper application data directory.

Suggested structure:

/ext/apps_data/obdsim/
    settings.conf
    adapters/
        vgate_icar_pro_2s.conf
        generic_elm327.conf
    vehicles/
        generic_obd2.conf
        subaru_outback_bt_2023.conf
    scenarios/
        cold_start.conf
        city.conf
        highway.conf
        overheating.conf
    pids/
        standard.conf
        subaru_extended.conf
    recordings/
        example_drive.csv
    logs/

Prefer FlipperFormat configuration files for simple configuration
and memory efficiency.

Use CSV for recorded driving data.

Provide sensible compiled-in defaults so the application remains
usable when configuration files are missing.

Create default configuration files on first launch where possible.

Validate configuration data and handle invalid values gracefully.

Do not crash or corrupt state when configuration files are malformed.

Persist:

- Last selected vehicle profile.
- Last selected adapter profile.
- Preferred scenario.
- Simulation time multiplier.
- Display preferences.
- Response latency settings.
- Ambient temperature.
- Logging preferences.

Fault injection should default to disabled after application restart.

## 13. Driving session replay

Implement replay of previously recorded vehicle telemetry stored
in CSV files on microSD.

Suggested CSV format:

time_ms,rpm,speed_kmh,coolant_c,oil_c,cvt_c,voltage_v,load_pct,throttle_pct,maf_gps

Example:

0,750,0,85,89,65,14.2,18,12,3.8
1000,1200,5,85,89,65,14.2,28,18,7.2
2000,1800,14,85,89,65,14.1,45,25,14.5
3000,2200,25,86,89,66,14.1,58,32,21.3

Requirements:

- Stream data from microSD.
- Do not load entire recordings into RAM.
- Support large recordings.
- Support pause and resume.
- Support replay speed selection.
- Support looping.
- Interpolate continuous sensor values between samples.
- Preserve discrete states without interpolation.
- Handle missing columns using configurable defaults.
- Handle malformed rows gracefully.
- Display replay progress.

During replay, the ELM327 interpreter must respond using the
current replayed vehicle state.

Provide a sample recording for testing.

## 14. Suggested software architecture

Organize the project approximately as follows.

obdsim/
    application.fam
    obdsim.c
    obdsim.h

    ble/
        ble_adapter.c
        ble_adapter.h
        ble_profile.c
        ble_profile.h
        ble_service.c
        ble_service.h
        ble_transport.c
        ble_transport.h

    elm327/
        elm327.c
        elm327.h
        elm327_parser.c
        elm327_parser.h
        elm327_commands.c
        elm327_commands.h
        elm327_formatter.c
        elm327_formatter.h

    obd/
        obd_dispatcher.c
        obd_dispatcher.h
        obd_pids.c
        obd_pids.h
        obd_dtc.c
        obd_dtc.h
        obd_isotp.c
        obd_isotp.h
        obd_extended.c
        obd_extended.h

    simulation/
        vehicle.c
        vehicle.h
        engine.c
        engine.h
        transmission.c
        transmission.h
        thermal.c
        thermal.h
        scenarios.c
        scenarios.h
        fault_injection.c
        fault_injection.h
        replay.c
        replay.h

    ui/
        dashboard.c
        dashboard.h
        menu.c
        menu.h
        settings.c
        settings.h
        communication_log.c
        communication_log.h

    storage/
        configuration.c
        configuration.h
        profiles.c
        profiles.h

    assets/
    tests/
    tools/
    docs/
    README.md
    LICENSE

Adjust the structure if a simpler implementation is more appropriate
for the Flipper Zero SDK.

Avoid unnecessary abstractions and excessive source file fragmentation.

Keep the following components portable and free of Flipper-specific
headers wherever possible:

- ELM327 parser.
- ELM327 state machine.
- OBD dispatcher.
- PID encoders.
- Virtual vehicle model.
- Driving scenarios.
- Fault injection engine.

## 15. Concurrency and resource management

Use an event-driven architecture.

Suggested execution model:

- BLE callbacks receive data and enqueue events.
- Application worker processes complete commands.
- ELM327 interpreter generates response data.
- BLE transmission queue handles notification fragmentation.
- Simulation timer advances virtual vehicle state.
- UI renders a consistent snapshot of simulator state.

Requirements:

- Never block BLE callbacks with filesystem operations.
- Never perform heavy processing in timer callbacks.
- Avoid busy-waiting.
- Avoid unnecessary background threads.
- Use bounded queues.
- Use bounded buffers.
- Prevent data races.
- Avoid deadlocks during application shutdown.
- Handle queue saturation gracefully.
- Check all allocation failures.
- Measure stack and heap consumption where possible.
- Release all resources on application exit.
- Stop advertising before destroying the custom BLE profile.
- Restore the previous Bluetooth configuration.
- Avoid dangling callbacks after shutdown.
- Keep the normal Flipper Zero Bluetooth pairing database intact.

Target application responsiveness under continuous polling.

Aim to support at least 20 OBD requests per second under normal
conditions and benchmark higher rates where possible.

Document actual measured performance instead of claiming untested
throughput.

## 16. Native development and testing

Provide a native host-side executable that allows the simulator
to be tested without Flipper Zero hardware.

Example usage:

./obdsim-cli --vehicle subaru --scenario warm_idle

The executable should accept ELM327 commands through stdin and
print protocol responses through stdout.

Example interactive session:

>ATZ
ELM327 v2.3
>ATE0
OK
>ATSP6
OK
>010C
41 0C 0C 80
>010D
41 0D 00
>0105
41 05 82
>ATRV
14.2V
>

The example represents a particular simulated vehicle state.
Actual responses must reflect the current simulation state.

Provide a simple native build system using CMake or Make.

Provide automated tests for:

- ELM327 command parsing.
- Echo state.
- Header state.
- Space formatting.
- Line ending formatting.
- Adapter reset.
- Protocol selection.
- Repeating previous commands.
- Invalid commands.
- Oversized input.
- Fragmented command input.
- Multiple commands per input buffer.
- PID encoding.
- Supported PID bitmap generation.
- CAN addressing.
- ECU filtering.
- ISO-TP response generation.
- VIN responses.
- DTC encoding.
- Engine startup.
- Engine shutdown.
- Vehicle acceleration.
- Temperature progression.
- Scenario transitions.
- Fault injection.
- CSV replay.
- Configuration validation.

Run native tests with compiler warnings enabled.

Use AddressSanitizer and UndefinedBehaviorSanitizer where supported.

Keep tests independent of real time by allowing injection of a
controlled simulation clock.

## 17. BLE integration testing utility

Provide a Python utility using the Bleak library.

Suggested location:

tools/ble_test.py

The utility should:

- Discover nearby BLE devices matching a configurable name.
- Connect to the selected simulator.
- Enumerate GATT services and characteristics.
- Subscribe to the notification characteristic.
- Send ELM327 initialization commands.
- Request supported PIDs.
- Continuously poll selected PIDs.
- Decode and display returned values.
- Measure response latency.
- Calculate requests per second.
- Test fragmented writes.
- Test reconnect behaviour.
- Save transaction logs.
- Produce a concise pass/fail report.

Example:

python tools/ble_test.py \
    --name IOS-Vlink \
    --duration 60 \
    --pids 010C,010D,0105,010F,0142

Also provide a read-only adapter inspection utility:

tools/inspect_adapter.py

This utility will later be used against my physical Vgate iCar
Pro 2S adapter.

It should collect:

- Advertised device name.
- Advertised service UUIDs.
- GATT service UUIDs.
- Characteristic UUIDs.
- Characteristic properties.
- Available descriptors.
- Negotiated MTU where available.

Save the collected metadata to a structured JSON report.

Provide an optional explicit mode to interrogate the real adapter
using harmless identification and read-only diagnostic commands.

Do not send diagnostic write commands, clear DTCs, change ECU
configuration or invoke service routines on a real vehicle.

The inspection tool should make it easy to compare the actual
adapter profile against our simulator configuration.

## 18. Documentation

Deliver:

- README.md
- docs/architecture.md
- docs/ble-feasibility.md
- docs/ble-profile.md
- docs/elm327-compatibility.md
- docs/vehicle-simulation.md
- docs/custom-pids.md
- docs/replay-format.md
- docs/testing.md
- docs/hardware-validation.md

Include:

- Build instructions.
- Installation instructions.
- Required SDK and firmware versions.
- How to build the .fap file.
- How to install it on Flipper Zero.
- How to configure adapter profiles.
- How to configure vehicle profiles.
- How to add manufacturer-specific PIDs.
- How to create driving scenarios.
- How to inspect the physical Vgate adapter.
- How to perform end-to-end testing with ESP32.
- Known limitations.
- Confirmed versus provisional adapter behaviour.

Maintain an ELM327 compatibility matrix showing:

- Implemented and tested.
- Implemented but hardware validation pending.
- Partially implemented.
- Unsupported.
- Planned.

## 19. Implementation phases

Work incrementally in the following order.

### Phase 1 — Foundation and feasibility

- Inspect the repository and development environment.
- Set up the official Flipper Zero build toolchain.
- Create the FAP application skeleton.
- Research BLE API availability.
- Implement the custom BLE proof of concept.
- Establish native testing infrastructure.

### Phase 2 — Minimum viable simulator

- Implement BLE transport.
- Implement ELM327 command parsing.
- Implement essential AT commands.
- Implement basic Mode 01 PID support.
- Implement a warm-idle virtual vehicle.
- Implement the basic dashboard.
- Build the initial installable FAP.

### Phase 3 — Dynamic vehicle simulation

- Implement the time-based vehicle model.
- Implement driving scenarios.
- Implement thermal behaviour.
- Implement manual controls.
- Implement simulation speed control.

### Phase 4 — Advanced diagnostics

- Implement ECU addressing.
- Implement CAN response formatting.
- Implement ISO-TP response handling.
- Implement DTCs and VIN.
- Implement configurable extended diagnostic requests.

### Phase 5 — Testing features

- Implement fault injection.
- Implement communication logs.
- Implement statistics.
- Implement Python BLE integration tests.
- Implement the physical adapter inspection utility.

### Phase 6 — Persistence and replay

- Implement configuration persistence.
- Implement adapter and vehicle profiles.
- Implement CSV recording replay.
- Provide sample configuration and recording files.

### Phase 7 — Final validation

- Run all native tests.
- Run sanitizers.
- Build the final FAP.
- Review memory consumption.
- Review concurrency and shutdown behaviour.
- Complete documentation.
- Produce installation artifacts.
- List remaining hardware-dependent validation tasks.

## 20. Acceptance criteria

The project should be considered functionally complete when:

1. The application builds successfully for Flipper Zero.
2. The application produces an installable .fap artifact.
3. The application advertises a configurable BLE adapter profile.
4. A BLE client can connect and subscribe to notifications.
5. The client can initialize the simulated ELM327 adapter.
6. Standard OBD-II requests return correctly encoded responses.
7. Sensor values evolve independently of client polling frequency.
8. The user can change driving scenarios using Flipper buttons.
9. Manual acceleration and braking work.
10. Communication failures can be simulated.
11. BLE clients can disconnect and reconnect.
12. The previous Flipper Bluetooth configuration is restored on exit.
13. Configuration survives application restarts.
14. Native automated tests pass.
15. CSV replay is functional.
16. Documentation describes the remaining differences from the
    physical Vgate iCar Pro 2S.
17. No external hardware is required for simulation.
18. The simulator operates without a physical vehicle.

Hardware-dependent acceptance criteria must remain explicitly
marked as pending until tested on actual hardware.

## 21. Working instructions for the coding agent

You are responsible for implementing this project end to end.

Start by inspecting the available repository, toolchain and environment.

Create and maintain a concise implementation checklist in PLAN.md.

Then proceed directly with implementation.

Do not stop after producing the architecture, design documentation
or implementation plan.

Do not request confirmation between implementation phases.

Make reasonable engineering decisions independently and document
important assumptions.

Prioritize a working, buildable BLE simulator over cosmetic features.

If a specific hardware capability cannot be tested in the current
environment, continue with all independently implementable components.

Do not fabricate API availability, successful builds, test results,
hardware compatibility or manufacturer-specific diagnostic data.

Do not leave placeholder implementations pretending to provide
working functionality.

Whenever practical, build and test each completed increment before
moving to the next phase.

At completion provide:

- Summary of implemented functionality.
- Exact build commands.
- Location of the generated .fap artifact.
- Native test results.
- BLE integration test results, if hardware was available.
- Known limitations.
- Outstanding hardware validation requirements.
- Instructions for comparing the simulator against my physical
  Vgate iCar Pro 2S.

Begin implementation now.
