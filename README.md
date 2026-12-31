# OBDsim

Flipper Zero application that emulates a Vgate iCar Pro 2S Bluetooth Low
Energy OBD-II adapter, backed by a virtual 2023 Subaru Outback 2.5 (FB25,
TR580 CVT). Built to develop and debug an external ESP32 OBD monitor
without a physical vehicle or adapter.

- Application ID: `obdsim`
- Target firmware: Unleashed (`unlshd-098`, API 88.39, target 7), built via uFBT
- License: MIT

Docs: [architecture](docs/architecture.md),
[BLE profile](docs/ble-profile.md),
[ELM327 compatibility](docs/elm327-compatibility.md),
[vehicle simulation](docs/vehicle-simulation.md),
[replay format](docs/replay-format.md),
[testing](docs/testing.md),
[hardware validation](docs/hardware-validation.md),
[custom PIDs](docs/custom-pids.md), and `PLAN.md` for the checklist.

## Build

```sh
ufbt build          # FAP -> dist/obdsim.fap
make test           # native ASan/UBSan suite
make build/obdsim-cli
```

## Use

Install `dist/obdsim.fap`, launch OBDsim, and connect a BLE client to
`IOS-Vlink` (service 0xFFF0, notify 0xFFF1, write 0xFFF2). Send ELM327 AT
commands or 4-hex OBD requests (e.g. `010C`) on the write characteristic.
