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

## Install on Flipper Zero

Two ways:

**A. Direct from uFBT (installs and launches):**

```sh
ufbt launch
```

**B. Manual copy to the SD card:**

1. Build: `ufbt build` produces `dist/obdsim.fap` (the config seed and the
   sample CSV are bundled inside the FAP as file assets).
2. Insert the Flipper's microSD (or mount it over USB) and copy the FAP to
   `apps/obdsim/obdsim.fap` (on the device this is `/ext/apps/obdsim/`).
3. Eject, then on the Flipper open **Apps → OBDsim** and press OK to launch.

The app needs the Bluetooth record (`requires = ["bt"]`), which the stock
Unleashed firmware provides; no custom firmware or patching is required.

On another Mac you can also install with qFlipper (`brew install --cask
qflipper`) over USB, or just copy the FAP to the Flipper's USB drive at
`apps/obdsim/`. Close qFlipper before `ufbt launch` — both use the same USB
interface.

## Use

- Connect a BLE client to `IOS-Vlink` (service 0xFFF0, notify 0xFFF1, write
  0xFFF2). Send ELM327 AT commands or 4-hex OBD requests (e.g. `010C`) on the
  write characteristic; responses arrive on the notify characteristic.
- On the Flipper screen:
  - **Dashboard** shows BLE state, scenario, engine, RPM/SPD/ECT/BAT and faults.
  - **Up/Down** ramps the accelerator; **OK** toggles the engine.
  - **Left/Right** cycles the screens round-robin: live → stats → menu →
    comm log (and backwards).
  - **OK (long)** opens the **menu**: a scenario list (Up/Down cursor, OK
    applies, e.g. engine overheat), plus **Faults** and **Replay** toggles;
    Left/Right changes the time multiplier.
  - From the stats page, **OK** opens the comm log.
  - **Back** exits the app from any screen.
