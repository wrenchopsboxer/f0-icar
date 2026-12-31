# OBDsim Design — Vgate iCar Pro 2S BLE Simulator for Flipper Zero

Date: 2026-12-31
Status: approved in conversation (approach + target firmware + repo setup); builder check pending
Requirements: `docs/superpowers/specs/2026-12-31-obdsim-requirements.md` (verbatim project prompt)

## Intent and why

Greg develops an ESP32-based automotive monitoring app that talks to a
Vgate iCar Pro 2S BLE OBD-II adapter over ASCII ELM327. He has no car
bench and no spare adapter for iteration. OBDsim makes a Flipper Zero
look like that adapter: it advertises as a BLE OBD dongle, serves an
ELM327 session over GATT, and answers from a virtual 2023 Subaru
Outback 2.5 (FB25, TR580 CVT) whose sensors evolve on their own clock.
The ESP32 client must not change.

## Goals

- A stock `.fap` (no firmware patch) that an ESP32 central can discover
  by name (case-insensitive "vlink"), connect to, subscribe to, and
  drive with ELM327 commands exactly as it does the real adapter.
- A portable, natively-tested core (ELM327, OBD, vehicle sim, faults,
  replay) that runs on macOS/Linux without Flipper hardware.
- Fault injection so the ESP32 client can be tested against comms
  failure, plus CSV replay of recorded drives.
- All adapter-specific values (name, UUIDs, properties, latency,
  fragmentation, pairing) configurable in profile files, independent of
  the sim engine.

## Non-goals / anti-goals

- No ESP32-side code in this repo (the client lives elsewhere; it must
  not need changes).
- No physical CAN, no extra hardware, no runtime internet.
- No claimed Subaru-specific calibration: Mode 22/PIDs are config-driven,
  synthetic examples clearly marked; verified IDs come from cp1 data only
  as a clearly-labelled seed file.
- No custom firmware unless the SDK proves insufficient (it does not —
  see feasibility).
- No silent substitution of the Flipper RPC serial profile for the
  Vgate GATT profile.
- No fabricated build/test/hardware results.

## Constraints

- Flipper Zero: 128x64 monochrome LCD, ~16 KB usable app heap budget in
  practice, STM32WB55 BLE coprocessor running ST's BLE **Light** stack
  (peripheral + GATT server only; central role absent on stock/CFW).
- FAPs may only call exported API symbols; verify against the SDK used.
- RAM/CPU limited: bounded buffers/queues, no malloc in hot paths.
- BLE adv packet is 31 bytes: a 128-bit UUID in the adv data overflows
  it and advertising silently fails; use a 16-bit UUID as the adv hint
  (the real 128-bit service lives in the GATT table).
- Target firmware: **Unleashed** (darkflippers/unleashed-firmware), an
  OFW-compatible CFW with a uFBT SDK directory at
  `up.unleashedflip.com/directory.json`. Build against that SDK; record
  the API version in README. FAP should also load on OFW of same API gen.
- Repo: local-only git at `/Users/greg/PycharmProjects/f0-icar`, branch
  `main`, repo-local identity WrenchOpsBoxer <wrenchopsboxer@proton.me>.
- License MIT. Language C (FAP + core), Python 3 for tools.

## Feasibility (resolved — no custom firmware needed)

Verified against protobot-flipper-remote (built as a stock FAP for
official dev API 88.2 and Momentum 87.1) and firmware sources:

- `furi_record_open(RECORD_BT)` + `bt_disconnect()` +
  `bt_profile_start(bt, &custom_profile, NULL)` swaps in a custom
  `FuriHalBleProfileTemplate` (start/stop/get_gap_config). Exported.
- `GapConfig`: `adv_name` (raw AD struct: AD type byte + name),
  `adv_service` (16- or 128-bit), `bonding_mode`, `pairing_method`
  (`GapPairingNone`), `conn_param`. Exported via `bt/bt_service/bt.h`.
- GATT table: `ble_gatt_service_add`, `ble_gatt_characteristic_init /
  _update / _delete`, `ble_event_dispatcher_register_svc_handler`
  (`<ble/ble.h>`, `<furi_ble/...>`). Write, Write-Without-Response,
  Notify, CCCD subscription tracking via
  `GATT_NOTIFY_ATTRIBUTE_WRITE` events. Exported.
- `furi_hal_bt_start_advertising()` to (re)start adv;
  `bt_profile_restore_default(bt)` + `furi_record_close(RECORD_BT)` on
  exit restores the stock serial profile and pairing DB. Exported.
- Unleashed is API-compatible with OFW and ships a uFBT SDK directory,
  so the same sources build for it.

Open PoC items (must be answered by the Phase 1 PoC, not assumed):

1. Does advertising auto-restart after central disconnect, or must the
   app re-arm it from a GAP/disconnect event?
2. What ATT MTU does the Light stack negotiate, and does
   `ble_gatt_characteristic_update` fragment >MTU notifications or
   truncate? (Determines where fragmentation lives.)
3. Exact Unleashed API version and that all symbols above are exported
   in its `api_symbols`.

## Approach

**Chosen: stock FAP via uFBT against the Unleashed SDK, protobot-style
profile swap, portable core under the same tree.**

- Repo root IS the FAP app dir (`application.fam`, appid `obdsim`),
  matching requirements §14 layout: `ble/`, `elm327/`, `obd/`,
  `simulation/`, `ui/`, `storage/` plus `tests/`, `tools/`, `docs/`.
- `elm327/`, `obd/`, `simulation/` include no Flipper headers; they are
  compiled by both the FAP build and the native test harness (CMake).
- Flipper-specific glue lives in `ble/`, `ui/`, `storage/`, `obdsim.c`.
- Event-driven: BLE callbacks only enqueue into bounded FIFOs; one
  worker FuriThread drains RX, runs the ELM327/OBD pipeline, and hands
  TX bytes to a bounded notify queue; a 10 Hz FuriTimer advances the
  vehicle sim on an injected monotonic clock; UI redraws from a
  snapshot. No filesystem or heavy work in BLE callbacks or timers.
- Native harness: `obdsim-cli` (stdin/stdout ELM327) + CTest suite with
  ASan/UBSan and an injectable clock.

**Rejected alternatives:**

- *Custom firmware exporting `aci_*`/full stack* (flipper-bluepp style):
  unnecessary — we need peripheral+GATT server, which Light stack and
  exported APIs already provide; CFW would break "stock .fap" goal.
- *RPC serial profile reuse*: forbidden by spec and wrong shape (it is
  a fixed 128-bit service with RPC framing, not a configurable Vgate
  profile).
- *Central-role design* (Flipper connects to something): impossible on
  stock stack and not needed; ESP32 is the central.

## Decisions already made (Greg)

- Target firmware: Unleashed; build via uFBT with its SDK directory.
- Repo: local-only git in f0-icar, wrenchopsboxer identity.
- Subaru extended PIDs: synthetic examples plus an optional
  `subaru_extended.conf` seeded from cp1's SUBARU_CP1 database
  (verified PIDs), clearly marked as seed data. (Proposed by assistant,
  not objected to.)

## Builder's discretion

- Exact file split inside each module (spec §14 is "approximate").
- Queue sizes, timer periods within spec bounds, buffer sizes.
- CMake vs Make for native tests (spec allows either; CMake preferred).
- UI view structure within the menu list and 128x64 budget.
- Commit granularity (frequent, per task).

## Builder-check resolutions (2026-12-31)

- **Trip recording:** replay is **consume-only**. The app reads CSV from
  microSD; it does not write recordings. `example_drive.csv` ships
  in-repo and is copied to the device on first launch. (Spec §13 defines
  a reader and a sample, never a writer.) Recorded as a possible future
  add, not in scope.
- **subaru_extended.conf seed:** hand-curate a small set of verified
  Mode-22 PIDs from the cp1 RE docs (`SUBARU_CAN_REV_BIBLE.md`,
  `THINKSCAN_RE_2026-12-21.md`), clearly marked as seed data. No binary
  DB decoder is built. The file stays optional.
- **Hardware availability (assumed yes):** Greg owns a Flipper on
  Unleashed, so hardware PoC checks interleave after each BLE increment.
  Fallback if he cannot iterate: Phase 2 proceeds on the documented
  assumptions and hardware validation becomes a deferred checklist.
- **ESP32 E2E (assumed available):** `tools/ble_test.py` is the
  automated harness; a manual ESP32 run is a planned validation task.
  If unavailable, E2E is instructions-only and provisional UUIDs stay
  unverified until `inspect_adapter.py` runs on the physical adapter.

## Risks

- Advertising-restart and MTU/fragmentation behaviour unverified until
  PoC on hardware; PoC gates Phase 2.
- Unleashed API drift from OFW: mitigated by building against its SDK
  and recording the API version; fallback is official SDK (same
  sources, protobot proves dual-target builds).
- 20 req/s target is an aim, not a claim; measure and document.
