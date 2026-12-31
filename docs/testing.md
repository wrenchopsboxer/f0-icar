# Testing

## Native suite

`make test` builds `build/test_obdsim` from `tests/test_*.c` against the
portable core with `-Wall -Wextra -g -fsanitize=address,undefined`, then runs
it. Every suite must pass with no warnings.

| Suite | Covers |
|---|---|
| test_elm327_parser | command reassembly, CR/LF, fragments |
| test_elm327_formatter | headers/spaces/echo/linefeed gating |
| test_elm327_commands | AT command set, unknown -> `?` |
| test_obd_pids | Mode 01 encoders, bitmap |
| test_obd_dispatcher | mode routing, NO DATA |
| test_obd_addressing | ECU ids, ATCRA filter, ignition off |
| test_obd_dtc | Modes 03/04/07/0A, VIN, PID 00 |
| test_obd_extended | Mode 22 config, scaling, raw map |
| test_vehicle | warm-idle baseline |
| test_vehicle_dynamic | idle decay, oil lag, accel, fuel, runtime, speed ramp |
| test_scenarios | per-scenario invariants |
| test_faults | each fault type, determinism, disable-all |
| test_ble_transport | rx/tx, reassembly, subscription, disconnect |
| test_commlog | ring overflow, counters, save format |
| test_config | defaults, malformed, round-trip, fault-off |
| test_replay | interpolation, discrete hold, malformed, loop, bounds |

## CLI

`build/obdsim-cli` runs a full AT+OBD session natively (e.g. `010C` -> `41 0C
0C 80`).

## On-device

BLE advertising/MTU/fragmentation and the GUI are verified on hardware; see
`docs/hardware-validation.md`.