# Hardware validation checklist

Items that can only be confirmed on a physical Flipper. Run through these after
installing `dist/obdsim.fap`.

## BLE

- [ ] Advertising appears as `IOS-Vlink` and is discoverable.
- [ ] Service 0xFFF0, notify 0xFFF1, write 0xFFF2 present with correct props.
- [ ] Subscribe to 0xFFF1 and receive notifications.
- [ ] Negotiated ATT MTU observed; notifications fragment at min(20, mtu).
- [ ] Disconnect -> advertising auto-restarts and a new client can connect.
- [ ] Stale responses after reconnect are discarded (epoch bump).

## ELM327 / OBD

- [ ] `ATZ` / `ATI` return `ELM327 v2.3`.
- [ ] `ATRV` returns ~12.6 V.
- [ ] `010C` returns RPM, `010D` speed, `0105` coolant, `0142` voltage.
- [ ] Unsupported PID returns `NO DATA`.
- [ ] `inspect_adapter.py` output matches a real Vgate iCar Pro 2S.

## App behaviour

- [ ] Dashboard shows RPM/SPD/ECT/BAT and updates at 10 Hz.
- [ ] Up/Down ramps accelerator; OK toggles engine; OK-long opens menu.
- [ ] Time multiplier changes sim speed only (BLE timeouts stay real-time).
- [ ] Comm log view (menu -> Right) shows RX/TX and counters.
- [ ] Config persists across restart; faults start disabled.

## Tooling

- [ ] `python3 tools/ble_test.py --name IOS-Vlink --duration 30 --pids 010C,010D`
      passes end-to-end.
- [ ] `python3 tools/inspect_adapter.py --name IOS-Vlink` dumps the profile
      incl. CCCD descriptors.

## New since review (verify on device)

- [ ] ATRV reflects the simulated battery (ignition on ~12.3 V, charging ~14 V).
- [ ] OBD responses end with the `>` prompt.
- [ ] Mode 22 (`22F1A2`) returns oil temp from the bundled config.
- [ ] Menu → Faults toggles mangle/NO-DATA faults (dashboard FLT flips).
- [ ] Menu → Replay starts the bundled CSV trip (stats page shows progress).
- [ ] ATSH7DF makes requests functional; ATSH back to 7E0 restores physical.

## Firmware

- [ ] Unleashed API version recorded (currently `unlshd-098`, API 88.39,
      target 7).
- [ ] `bt_profile_restore_default` restores the stock profile on exit.