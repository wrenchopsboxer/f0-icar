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

- [x] Dashboard shows RPM/SPD/ECT/BAT and updates at 10 Hz. (Verified on
      device 2027-01-01: live idle RPM 803, ECT 89C, BAT 14.0 V.)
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

- [x] Unleashed API version recorded (device runs `unlshd-099e`; built against
      API 88.39, target 7 — loads fine).
- [ ] `bt_profile_restore_default` restores the stock profile on exit.

## Bring-up log (2027-01-01, unlshd-099e)

Launch path verified end-to-end on device after six fixes:

1. Worker stack 2K -> 4K (`on_cmd` + `elm327_handle_at` frames).
2. `ble_rx` queued a stack address instead of the heap buffer.
3. GATT event handler must be registered before the ACI adds.
4. Draw callbacks receive the view *model*, not the context — models now hold
   the app pointer (was a NULL deref on first draw).
5. ST auto-adds the CCCD at `handle+2` for notify chars — no explicit
   descriptor (a second one is rejected 0x62; at 6 records it was 0x98).
6. The notify data callback gets a NULL `data` ptr at add time — test the
   pointer, not `*data`.

Remaining on-device: central-side checks (discoverability, subscribe,
notifications, MTU, reconnect) and the ELM327/OBD and menu items above.