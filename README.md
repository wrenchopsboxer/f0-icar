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
  - **Dashboard** shows BLE state, scene name + elapsed scene seconds, engine,
    RPM/SPD, coolant/oil/CVT temperatures, battery voltage and faults.
  - **Up/Down** ramps the accelerator; **OK** toggles the engine.
  - **Left/Right** cycles the screens round-robin: live → stats → menu →
    comm log (and backwards).
  - **OK (long)** opens the **menu**: a scenario list (Up/Down cursor, OK
    applies and returns to the dashboard; the active scene is marked `*`),
    plus **Faults** and **Replay** toggles. Selecting a scene while replay is
    running stops replay and resumes live simulation.
  - From the stats page, **OK** opens the comm log.
  - **Back** exits the app from any screen.

## Scenes

Live scenes run at 1x: one real second advances the model by one second. The
legacy saved speed multiplier is ignored for live scenes. Targets are tunable
synthetic demonstration values, not OEM specs or measured data.

| Scene | Label in menu | Behaviour |
|---|---|---|
| ignition off | ignition off | engine stopped, electronics awake, ATRV ~12.30 V, ECU queries return NO DATA |
| ignition on | ignition on | key on / engine off, ~12.30 V, ECU queries available, temps cool gradually |
| cold start | cold start | cold soak at ambient, cranking sag (~10 V), charging recovery to 14.4 V, elevated idle settling to 750 RPM, coolant first whole degree within ~10 s, oil/CVT lag |
| warm idle | warm idle | running / idle, 700–850 RPM, coolant 89–93 C, oil 90–100 C, CVT 65–80 C |
| city | city | accel/cruise/brake triangle under the configured 70 km/h limit |
| highway | highway | smooth reach of the configured 120 km/h cruise, moderate load |
| full acc | full acc | bounded acceleration, tapers at the speed limit |
| mountain | mountain | 10 s climbs / 10 s descents, climbing oil/CVT uphill |
| eng overheat | eng overheat | coolant 89 → ~112 C over ~2.5 min from warm idle, oil follows slower, CVT stays calm |
| cvt overheat | cvt overheat | CVT fluid 72 → ~127 C over ~100 s ramp, coolant/oil plausible |
| chg fail | chg fail | engine runs, alternator lost: 14.4 → 11.0 V over 40 s then slow decay |
| manual | manual | honors engine state + throttle; no drive-away with the engine off |

Leaving a scene restores neutral targets, so overheating recovers gradually and
a charging failure never persists. Selecting the same scene again restarts its
timeline.

### Paired-device check (tamagochi)

1. Connect tamagochi to `IOS-Vlink`; it should identify as ELM327 v2.3.
2. Start in **warm idle** (Running / idle): watch the coolant gauge settle
   near 89–93 C and ATRV near 14.4 V.
3. Select **eng overheat** at 1x: coolant climbs past 105 C over ~2–3 min;
   oil follows more slowly; CVT stays near 70 C.
4. Return to **warm idle**: coolant recovers gradually.
5. Select **cvt overheat**: the CVT gauge climbs past 120 C over ~2 min.
6. Select **chg fail**: voltage falls below 12 V while the engine keeps running.
7. Select **ignition on** (electronics only): ~12.30 V, gauges cool.
8. Return to **warm idle**: charging restores promptly.
