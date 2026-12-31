# OBDsim architecture

OBDsim is a Flipper Zero application (appid `obdsim`) that emulates a Vgate
iCar Pro 2S BLE OBD-II adapter backed by a virtual 2023 Subaru Outback 2.5
(FB25 engine, TR580 CVT). It is built only against the official uFBT SDK — no
custom firmware, no runtime internet, no physical CAN.

## Layering

The code is split into a **portable core** (no Flipper headers, native-testable
under ASan/UBSan) and a **Flipper shell** (BLE GATT, GUI, threads, timers).

```
+-------------------------------------------------------+
| Flipper shell (device only)                          |
|  obdsim.c        app lifecycle, worker thread, timers|
|  ble/ble_profile.c  custom GATT profile + advertising|
|  ble/ble_service.c  FFF0 service, notify/write chars |
|  ui/dashboard.c ui/menu.c ui/communication_log.c     |
+-------------------------------------------------------+
| Portable core (native tests)                         |
|  elm327/   parser, formatter, AT command set, config |
|  obd/      PID registry, dispatcher, ISO-TP, DTC,    |
|            extended (Mode 22) PIDs                   |
|  simulation/ vehicle state, engine/thermal/CVT,      |
|            scenarios, fault injection, CSV replay    |
|  ble/ble_transport.c  rx FIFO, reassembly, tx queue  |
|  commlog.c  bounded RX/TX ring + statistics          |
|  storage/configuration.c, profiles.c  text config    |
+-------------------------------------------------------+
```

Portability rule: `elm327/`, `obd/`, `simulation/`, `ble/ble_transport.c`,
`commlog.c` and `storage/*.c` never include Flipper headers. Only
`ble/ble_profile.c`, `ble/ble_service.c`, `obdsim.c` and `ui/*.c` may.

## Data flow

1. BLE write characteristic (0xFFF2) delivers bytes to `ble_rx`, which queues
   them on a `FuriMessageQueue`.
2. The worker thread drains the queue into `obdsim_transport_rx`, which
   reassembles ELM327 commands (CR/LF delimited) and invokes the command
   callback.
3. The callback routes `AT*` to `elm327_handle_at` and 4-hex-digit requests to
   `obd_dispatch`, which encodes a response from `VehicleState`.
4. Responses are pushed through `obdsim_transport_notify` into a tx queue,
   fragmented at `min(20, mtu)` and drained by `obdsim_svc_notify` (0xFFF1).
5. A 10 Hz timer advances the vehicle: `scenario_apply` + `vehicle_step`.

## Concurrency and bounds

- rx FIFO 256 bytes, tx queue 8 chunks; no malloc in hot paths (the worker
  allocates one small RxBuf per received datagram and frees it).
- `obdsim_transport_disconnect` bumps an epoch and clears rx/tx so stale
  responses are discarded across reconnects.
- Notifications are gated on a subscriber; advertising is re-armed on
  disconnect.

## Build

- FAP: `ufbt build` (warnings are errors). Artifact copied to `dist/obdsim.fap`.
- Native: `make test` builds `build/test_obdsim` (ASan+UBSan) and
  `build/obdsim-cli`.