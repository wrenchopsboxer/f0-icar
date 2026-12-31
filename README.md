# OBDsim

Flipper Zero application that emulates a Vgate iCar Pro 2S Bluetooth Low
Energy OBD-II adapter, backed by a virtual 2023 Subaru Outback 2.5 (FB25,
TR580 CVT). Built to develop and debug an external ESP32 OBD monitor
without a physical vehicle or adapter.

- Application ID: `obdsim`
- Target firmware: Unleashed (built via uFBT against its SDK directory)
- License: MIT

See `docs/` for architecture, BLE profile, feasibility and testing notes,
and `PLAN.md` for the implementation checklist.

## Build

```sh
ufbt build
```

Produces `dist/obdsim.fap`.
