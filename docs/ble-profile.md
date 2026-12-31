# BLE profile

OBDsim runs a custom GATT profile so it can advertise as a Vgate-style adapter
and serve ELM327 traffic over a single notify/write pair.

## Profile

| Item | Value |
|---|---|
| Advertising name | `IOS-Vlink` |
| Service UUID | 0xFFF0 |
| Notify characteristic | 0xFFF1 |
| Write characteristic | 0xFFF2 |
| Pairing / bonding | disabled |
| MTU | negotiated; notifications fragment at min(20, mtu) |

## Implementation

- `ble/ble_profile.c` starts a custom `FuriHalBleProfileTemplate` via
  `bt_profile_start` and restores the stock profile with
  `bt_profile_restore_default` on exit.
- `ble/ble_service.c` adds the 0xFFF0 service and the notify/write characters
  with `ble_gatt_characteristic_init`, and routes writes to the rx callback.
- `ACI_GATT_ATTRIBUTE_MODIFIED_VSEVT_CODE` (0x0C01) is not exported by the
  SDK, so it is defined locally.
- Advertising is started with `furi_hal_bt_start_advertising` and re-armed on
  disconnect.

## Transport

`ble/ble_transport.c` (portable) reassembles ELM327 commands, queues tx in
8 chunks fragmented at min(20, mtu), gates notifications on a subscriber, and
clears rx/tx + bumps an epoch on disconnect so stale responses are dropped.

The app polls the CCCD subscription at 10 Hz: on subscribe it opens the
transport gate; on unsubscribe it calls `obdsim_transport_disconnect` (epoch
bump, rx/tx cleared) and re-arms advertising, so a dropped central is
recoverable without restarting the app.

Name and the 16-bit UUIDs come from the config file (`name`, `svc`, `notify`,
`write`); defaults are IOS-Vlink / FFF0 / FFF1 / FFF2.

## Confirmed vs provisional

| Item | Status |
|---|---|
| Custom profile starts/restores | confirmed (builds; PoC ran) |
| FFF0/FFF1/FFF2 GATT | provisional until on-device |
| Advertising auto-restart | pending on-device |
| MTU / fragmentation | pending on-device |