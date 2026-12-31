# OBDsim Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a stock Flipper Zero `.fap` ("obdsim") that emulates a Vgate iCar Pro 2S BLE OBD-II adapter backed by a virtual 2023 Subaru Outback, with a portable natively-tested core.

**Architecture:** Repo root is the FAP app dir. `elm327/`, `obd/`, `simulation/` are Flipper-free portable C compiled by both the FAP build and a native CMake harness. Flipper glue lives in `ble/`, `ui/`, `storage/`, `obdsim.c`. Event-driven: BLE callbacks enqueue to bounded FIFOs; one worker thread runs the ELM327/OBD pipeline; a 10 Hz timer advances the vehicle sim on an injected clock; UI redraws from a snapshot.

**Tech Stack:** C (Flipper SDK via uFBT, Unleashed SDK), CMake + CTest (native), Python 3 + Bleak (tools), FlipperFormat (config), CSV (replay).

**Spec:** `docs/superpowers/specs/2026-12-31-obdsim-design.md` (decisions) and `docs/superpowers/specs/2026-12-31-obdsim-requirements.md` (full contract, §-refs below).

## Global Constraints

- App id `obdsim`, name "OBDsim", MIT license, C only for FAP+core.
- Target firmware: Unleashed; build with uFBT against `up.unleashedflip.com/directory.json`. Record API version in README.
- No custom firmware. No runtime internet. No physical CAN.
- Bounded buffers/queues everywhere; no malloc in hot paths; check all allocations.
- BLE callbacks and timer callbacks never block on filesystem or heavy work.
- Portable modules (`elm327/`, `obd/`, `simulation/`) include no Flipper headers.
- Native tests run with `-Wall -Wextra` and ASan+UBSan where supported; clock is injected, never real time.
- Provisional BLE values (name `IOS-Vlink`, service `0xFFF0`, notify `0xFFF1`, write `0xFFF2`) are config defaults, not hardware truth.
- Commit per task. Repo-local identity already set (WrenchOpsBoxer).

## Review Focus

- Fragmented / multi-command / CRLF input must reassemble into complete commands without loss or double-execution. (T4, T10)
- Notifications must respect subscription state and MTU; never send a NUL terminator; never drop on backpressure silently. (T10)
- Disconnect/reconnect must restart advertising and discard stale responses from the prior session. (T10, T3)
- Malformed or missing config files must fall back to compiled-in defaults, never crash. (T21)
- Large CSV recordings must stream without loading into RAM; malformed rows skipped, not fatal. (T22)
- Supported-PID bitmaps must be generated from the live registry, never hardcoded. (T7)
- Fault engine must be deterministic under a fixed seed and fully disableable at runtime. (T18)

---

### Task 1: Toolchain and repo scaffold

**Files:**
- Create: `application.fam`, `obdsim.c`, `obdsim.h`, `LICENSE`, `README.md`, `.gitignore`
- Create: `docs/ble-feasibility.md` (stub, filled in T3)

**Interfaces:**
- Produces: buildable empty FAP; `obdsim_app(void* p)` entry point.

- [ ] **Step 1: Install uFBT**

Run: `python3 -m pip install --user flipperzero-ufbt` (or pipx). Verify `ufbt version`.

- [ ] **Step 2: Write `application.fam`**

```python
App(
    appid="obdsim",
    name="OBDsim",
    apptype=FlipperAppType.EXTERNAL,
    entry_point="obdsim_app",
    requires=["gui", "bt"],
    stack_size=4 * 1024,
    fap_category="Bluetooth",
    fap_author="WrenchOpsBoxer",
    fap_version="0.1",
    fap_description="Emulate a Vgate iCar Pro 2S BLE OBD-II adapter with a virtual Subaru Outback.",
    fap_icon="obdsim_10px.png",
)
```

- [ ] **Step 3: Write `obdsim.c`** with `int32_t obdsim_app(void* p){ UNUSED(p); return 0; }` and `obdsim.h`.

- [ ] **Step 4: Write `LICENSE` (MIT), `README.md` stub, `.gitignore` (`.ufbt/`, `dist/`, `build/`).**

- [ ] **Step 5: Build**

Run: `ufbt build`
Expected: produces `dist/obdsim.fap`, no errors.

- [ ] **Step 6: Commit**

```bash
git add application.fam obdsim.c obdsim.h LICENSE README.md .gitignore docs/ble-feasibility.md
git commit -m "feat: scaffold obdsim FAP skeleton with uFBT build"
```

---

### Task 2: Native test harness and CLI

**Files:**
- Create: `tests/CMakeLists.txt`, `tests/test_main.c`, `tools/obdsim_cli.c`, `CMakeLists.txt` (root, adds tests/)

**Interfaces:**
- Consumes: nothing yet.
- Produces: `ctest` target; `obdsim-cli` executable reading ELM327 from stdin, writing responses to stdout.

- [ ] **Step 1: Root `CMakeLists.txt`** with `enable_testing()`, `add_subdirectory(tests)`, and a `obdsim_cli` target compiling `tools/obdsim_cli.c` plus all portable sources (`elm327/*.c obd/*.c simulation/*.c`).

- [ ] **Step 2: `tests/CMakeLists.txt`** building a test binary from `test_main.c` + portable sources, with `-Wall -Wextra -g` and, if supported, `-fsanitize=address,undefined`. Register via `add_test`.

- [ ] **Step 3: Write failing test `test_main.c`**

```c
#include <assert.h>
int main(void){ assert(1); return 0; }
```

- [ ] **Step 4: Run** `cmake -S . -B build && cmake --build build && ctest --test-dir build`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add CMakeLists.txt tests tools
git commit -m "build: native CMake/CTest harness and obdsim-cli skeleton"
```

---

### Task 3: BLE proof of concept (hardware gate)

**Files:**
- Create: `ble/ble_profile.c`, `ble/ble_profile.h`, `ble/ble_service.c`, `ble/ble_service.h`
- Modify: `obdsim.c` (start/restore profile), `application.fam` (sources)
- Modify: `docs/ble-feasibility.md`

**Interfaces:**
- Produces: `obdsim_profile` (`FuriHalBleProfileTemplate*`), `obdsim_svc_start/stop`, `obdsim_svc_is_subscribed()`, `obdsim_svc_notify(const uint8_t*, uint16_t)`, `obdsim_svc_set_rx_cb(cb, ctx)`.

- [ ] **Step 1: Implement `ble_profile.c`** mirroring protobot: `GapConfig` with `adv_name="\x09IOS-Vlink"`, 16-bit adv hint UUID, `bonding_mode=false`, `pairing_method=GapPairingNone`; profile start/stop/get_gap_config.

- [ ] **Step 2: Implement `ble_service.c`** adding service `0xFFF0` with a write char `0xFFF2` (WRITE|WRITE_WITHOUT_RESP) and a notify char `0xFFF1` (NOTIFY), CCCD tracked via `GATT_NOTIFY_ATTRIBUTE_WRITE`; rx callback fired on write.

- [ ] **Step 3: In `obdsim.c`** open RECORD_BT, `bt_disconnect`, `bt_profile_start(obdsim_profile)`, `furi_hal_bt_start_advertising()`; on exit `bt_profile_restore_default` + close. Show connect status on a minimal view.

- [ ] **Step 4: Hardcode ATI/ATZ** responses via notify for the PoC (replace in T10/T11).

- [ ] **Step 5: Build + deploy** `ufbt launch`. On device: advertise as IOS-Vlink, connect from a phone/nRF, send "ATZ\r", observe "ELM327 v2.3\r\n>" notification, disconnect, confirm stock BT restored.

- [ ] **Step 6: Record PoC answers** in `docs/ble-feasibility.md`: advertising auto-restart after disconnect? negotiated MTU? does `ble_gatt_characteristic_update` fragment or truncate? Unleashed API version?

- [ ] **Step 7: Commit**

```bash
git add ble obdsim.c application.fam docs/ble-feasibility.md
git commit -m "feat: BLE proof of concept with custom GATT profile"
```

---

### Task 4: ELM327 parser and session state (portable)

**Files:**
- Create: `elm327/elm327.h`, `elm327/elm327.c`, `elm327/elm327_parser.c`, `elm327/elm327_parser.h`
- Test: `tests/test_elm327_parser.c`

**Interfaces:**
- Produces:
  - `typedef struct Elm327Session Elm327Session;`
  - `void elm327_init(Elm327Session*, const Elm327Config*);`
  - `bool elm327_feed(Elm327Session*, uint8_t b);` // true when a full command is ready
  - `const char* elm327_command(const Elm327Session*);` // current assembled command
  - `void elm327_clear_input(Elm327Session*);`
  - Config: echo, headers, spaces, linefeed, prompt, id string, timeouts.

- [ ] **Step 1: Failing tests** in `test_elm327_parser.c`: case-insensitive; with/without spaces; CR and CRLF termination; empty command repeats previous; fragmented bytes across feeds; multiple commands in one buffer; oversized input truncated gracefully.

- [ ] **Step 2: Run** `ctest` — expect FAIL.

- [ ] **Step 3: Implement** parser with bounded input buffer (e.g. 512 B), CR-terminated line assembly, previous-command memory, overflow handling.

- [ ] **Step 4: Run** `ctest` — expect PASS.

- [ ] **Step 5: Commit** `git commit -m "feat: ELM327 command parser with session state"`.

---

### Task 5: ELM327 formatter (portable)

**Files:**
- Create: `elm327/elm327_formatter.c`, `elm327/elm327_formatter.h`
- Test: `tests/test_elm327_formatter.c`

**Interfaces:**
- Produces: `void elm327_format(const Elm327Session*, const char* body, char* out, size_t cap);` applying echo, header (ATH), spaces (ATS), line ending (ATL), and appending the `>` prompt; never emits a NUL.

- [ ] **Step 1: Failing tests:** echo on/off; header on/off; spaces on/off; LF vs CRLF; prompt appended; no trailing NUL.

- [ ] **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: ELM327 response formatter`.

---

### Task 6: AT command set (portable)

**Files:**
- Create: `elm327/elm327_commands.c`, `elm327/elm327_commands.h`
- Test: `tests/test_elm327_commands.c`

**Interfaces:**
- Consumes: T4 parser, T5 formatter.
- Produces: `bool elm327_handle_at(Elm327Session*, const char* cmd, char* out, size_t cap);` covering ATZ/ATWS/ATD/ATI/AT@1/AT@2/ATRV, ATE/ATL/ATS/ATH/ATD0/ATCAF0, ATSP/ATTP/ATDP/ATDPN/ATAT/ATST, ATSH/ATCRA/ATCFC/ATAL/ATNL. Unknown AT returns `?`, not OK.

- [ ] **Step 1: Failing tests** per command group incl. reset-to-defaults, protocol select, unknown-command `?`.

- [ ] **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: ELM327 AT command set`.

---

### Task 7: PID registry and Mode 01 encoders (portable)

**Files:**
- Create: `obd/obd_pids.c`, `obd/obd_pids.h`
- Test: `tests/test_obd_pids.c`

**Interfaces:**
- Produces:
  - `typedef struct ObdPidDef { uint8_t pid; uint8_t (*encode)(const void* state); } ObdPidDef;`
  - `void obd_pid_bitmap(uint8_t* bmp32, const ObdPidDef* regs, size_t n);` // dynamic, per ECU
  - encoders for PIDs 00,01,03,04,05,06,07,0B,0C,0D,0E,0F,10,11,1C,1F,20,21,2F,31,33,40,42,43,44,45,46,49,4A,51,5C,5E,60 using SAE J1979 formulas.

- [ ] **Step 1: Failing tests:** RPM=raw/4, coolant=A-40, speed=A, MAF=raw/100, throttle=A*100/255, voltage=raw/1000; rounding/saturation/boundary; bitmap matches registry (no hardcoded disagreement).

- [ ] **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: OBD PID registry and Mode 01 encoders`.

---

### Task 8: OBD dispatcher and CAN formatting (portable)

**Files:**
- Create: `obd/obd_dispatcher.c`, `obd/obd_dispatcher.h`, `obd/obd_isotp.c`, `obd/obd_isotp.h`
- Test: `tests/test_obd_dispatcher.c`

**Interfaces:**
- Consumes: T7 registry, vehicle state.
- Produces: `bool obd_dispatch(const ObdRequest*, const void* vstate, char* out, size_t cap);` handling functional vs physical addressing, ATCRA receive filter, ATH/ATS/ATL/ATD/ATCAF formatting, single/multi-frame ISO-TP, and Mode 01. ECU ids configurable (7DF/7E0/7E8/7E1/7E9).

- [ ] **Step 1: Failing tests:** addressing modes, filtering, ISO-TP SF/FF, header formatting, unsupported PID -> NO DATA.

- [ ] **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: OBD dispatcher, addressing and ISO-TP`.

---

### Task 9: Warm-idle vehicle state (portable)

**Files:**
- Create: `simulation/vehicle.h`, `simulation/vehicle.c`
- Test: `tests/test_vehicle.c`

**Interfaces:**
- Produces: `VehicleState` with all §8 fields; `void vehicle_init(VehicleState*, const VehicleConfig*);` static warm-idle snapshot (RPM 750, coolant 89, etc.).

- [ ] **Step 1: Failing tests:** init values; field presence. **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: warm-idle vehicle state`.

---

### Task 10: BLE transport (rx reassembly, tx queue, subscription)

**Files:**
- Create: `ble/ble_transport.c`, `ble/ble_transport.h`
- Test: `tests/test_ble_transport.c` (portable core of the transport)

**Interfaces:**
- Consumes: T3 service, T4 parser.
- Produces: bounded rx FIFO fed by BLE callback; line reassembly across writes; bounded tx queue with fragmentation at min(20, MTU); subscription gate; stale-session discard on disconnect; advertising re-arm on disconnect.

- [ ] **Step 1: Failing tests:** fragmented command reassembly; multiple commands per write; CRLF; unsubscribed notify suppressed; fragmentation boundary; stale response dropped after reconnect.

- [ ] **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: BLE transport with reassembly and tx queue`.

---

### Task 11: Wire pipeline + dashboard + first installable FAP

**Files:**
- Modify: `obdsim.c`, `ui/dashboard.c`, `ui/dashboard.h`, `ui/menu.c`, `ui/menu.h`
- Test: on-device + `obdsim-cli`

**Interfaces:**
- Consumes: T4-T10. Produces: worker thread draining rx -> ELM327 -> OBD -> tx; 10 Hz sim timer; dashboard page 1.

- [ ] **Step 1: Implement worker + timers in `obdsim.c`.**
- [ ] **Step 2: Dashboard** showing BLE status, scenario, RPM, speed, ECT, BAT, req/s, faults, multiplier.
- [ ] **Step 3: Build** `ufbt build`; deploy; run `tools/ble_test.py`-style manual ATZ/010C/010D/ATRV session; confirm live responses.
- [ ] **Step 4: Commit** `feat: end-to-end ELM327/OBD/vehicle pipeline and dashboard`.

---

### Task 12: Time-based vehicle model (portable)

**Files:**
- Create: `simulation/engine.c/.h`, `simulation/transmission.c/.h`, `simulation/thermal.c/.h`
- Modify: `simulation/vehicle.c`
- Test: `tests/test_vehicle_dynamic.c`

**Interfaces:**
- Produces: `void vehicle_step(VehicleState*, uint32_t dt_ms);` with correlated sensors per §8 (cold idle, warm-up rates, CVT ratio, fuel burn, battery on start, runtime only when running). Deterministic noise via seeded PRNG.

- [ ] **Step 1: Failing tests:** cold-start elevated idle decays with coolant; oil warms slower than coolant; acceleration raises RPM/load/MAF; engine-off resets RPM; fuel decreases; runtime only when running; speed ramps gradually.

- [ ] **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: dynamic vehicle simulation`.

---

### Task 13: Driving scenarios (portable)

**Files:**
- Create: `simulation/scenarios.c/.h`
- Test: `tests/test_scenarios.c`

**Interfaces:**
- Produces: `scenario_apply(VehicleState*, ScenarioId, uint32_t t_ms);` for ignition_off, ignition_on, cold_start, warm_idle, city, highway, full_acc, mountain, engine_overheat, cvt_overheat, charging_fail; config-tunable params.

- [ ] **Step 1: Failing tests** per scenario invariants (e.g. highway holds ~120 km/h; overheat crosses threshold; charging_fail voltage falls).

- [ ] **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: driving scenarios`.

---

### Task 14: Manual controls and sim speed

**Files:**
- Modify: `ui/menu.c`, `obdsim.c`
- Test: on-device

**Interfaces:**
- Produces: UP/DOWN accelerator/brake with press-and-hold ramps; OK engine start/stop; long-OK quick settings; LEFT/RIGHT dashboard pages; time multiplier 1/2/5/10/30/60 affecting sim time only.

- [ ] **Step 1: Implement input handling.** **Step 2: On-device verify ramps and multiplier.** **Step 3: Commit** `feat: manual controls and time multiplier`.

---

### Task 15: ECU addressing and filtering hardening (portable)

**Files:**
- Modify: `obd/obd_dispatcher.c`
- Test: `tests/test_obd_addressing.c`

**Interfaces:**
- Produces: configurable ECU ids; functional vs physical; ATCRA filter; ECU-unavailable and ignition-off responses.

- [ ] **Step 1: Failing tests** for each addressing/filter/unavailable case. **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: ECU addressing and filtering`.

---

### Task 16: DTCs and VIN (portable)

**Files:**
- Create: `obd/obd_dtc.c/.h`
- Modify: `obd/obd_dispatcher.c`
- Test: `tests/test_obd_dtc.c`

**Interfaces:**
- Produces: Mode 03 stored, Mode 04 clear (internal state only), Mode 07 pending, Mode 0A permanent, Mode 09 PID 02 VIN (configurable synthetic), Mode 09 supported-PID discovery. DTC encoding per SAE.

- [ ] **Step 1: Failing tests** for each mode + VIN + clear semantics. **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: DTC and VIN services`.

---

### Task 17: Extended Mode 22 config + Subaru seed

**Files:**
- Create: `obd/obd_extended.c/.h`, `storage/pids/subaru_extended.conf` (seed), `docs/custom-pids.md`
- Test: `tests/test_obd_extended.c`

**Interfaces:**
- Produces: config-driven Mode 22 / UDS ReadDataByIdentifier table (id, scale, offset, length, ECU); raw request/response mapping fallback; synthetic examples marked; seed file hand-curated from cp1 RE docs.

- [ ] **Step 1: Failing tests:** config parse, scaling, unknown id -> NO DATA, raw mapping. **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: configurable extended PIDs and Subaru seed`.

---

### Task 18: Fault injection engine (portable)

**Files:**
- Create: `simulation/fault_injection.c/.h`
- Test: `tests/test_faults.c`

**Interfaces:**
- Produces: `FaultEngine` with rules (one-shot/persistent/periodic/probability), seeded PRNG; `fault_before_tx(fe, ctx, now_ms)` returning drop/delay/truncate/mangle/echo/fragment/NO-DATA/CAN-ERROR/etc.; `fault_disable_all(fe)`; deterministic under fixed seed.

- [ ] **Step 1: Failing tests:** each fault type; determinism under seed; disable-all; dashboard indicator flag.

- [ ] **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: fault injection engine`.

---

### Task 19: Communication log and statistics

**Files:**
- Create: `ui/communication_log.c/.h`
- Modify: `obdsim.c`
- Test: `tests/test_commlog.c` (ring buffer) + on-device

**Interfaces:**
- Produces: bounded ring buffer of RX/TX with timestamps; pause/clear/save-to-microSD; statistics counters (§11) incl. req/s, avg/max latency, faults, tx failures, overflows.

- [ ] **Step 1: Failing tests:** ring overflow drops oldest; counters increment; save format. **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: comm log and statistics`.

---

### Task 20: Python BLE tools

**Files:**
- Create: `tools/ble_test.py`, `tools/inspect_adapter.py`

**Interfaces:**
- Produces: `ble_test.py --name --duration --pids` (discover/connect/subscribe/init/poll/decode/latency/req-s/fragmented-write/reconnect/log/pass-fail); `inspect_adapter.py` (name, adv UUIDs, GATT services/chars/props/descriptors, MTU -> JSON; optional read-only interrogation; never writes DTCs/config).

- [ ] **Step 1: Implement both.** **Step 2: Run against simulator** `python3 tools/ble_test.py --name IOS-Vlink --duration 30 --pids 010C,010D`. **Step 3: Commit** `feat: Bleak integration and adapter inspection tools`.

---

### Task 21: Configuration persistence and profiles

**Files:**
- Create: `storage/configuration.c/.h`, `storage/profiles.c/.h`
- Test: `tests/test_config.c`

**Interfaces:**
- Produces: FlipperFormat load/save under `/ext/apps_data/obdsim/`; default files on first launch; adapter/vehicle/scenario/pid profiles; validation with graceful fallback to compiled-in defaults; persists last selections; faults default disabled after restart.

- [ ] **Step 1: Failing tests:** malformed file -> defaults; missing file -> defaults; round-trip; fault-disable-on-boot. **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: configuration persistence and profiles`.

---

### Task 22: CSV replay (portable)

**Files:**
- Create: `simulation/replay.c/.h`, `storage/recordings/example_drive.csv`
- Test: `tests/test_replay.c`

**Interfaces:**
- Produces: streaming CSV reader (no full load), interpolation of continuous values, discrete states preserved, missing-column defaults, malformed-row skip, pause/resume, speed, loop, progress; ELM327 answers from replayed state.

- [ ] **Step 1: Failing tests:** interpolation, discrete hold, malformed row, missing column, loop, large-stream memory bound. **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS. **Step 5: Commit** `feat: CSV trip replay`.

---

### Task 23: Final validation and docs

**Files:**
- Modify: `README.md`, `docs/architecture.md`, `docs/elm327-compatibility.md`, `docs/vehicle-simulation.md`, `docs/replay-format.md`, `docs/testing.md`, `docs/hardware-validation.md`, `docs/ble-profile.md`
- Modify: `PLAN.md`

**Interfaces:**
- Produces: full test + sanitizer run; final `.fap`; memory/concurrency review; ELM327 compatibility matrix; hardware-validation checklist; artifact paths.

- [ ] **Step 1: Run** full `ctest` with sanitizers; fix regressions.
- [ ] **Step 2: Build** final `ufbt build`; record artifact path + API version.
- [ ] **Step 3: Review** heap/stack, shutdown ordering, advertising restore.
- [ ] **Step 4: Write** all docs incl. compatibility matrix and confirmed-vs-provisional table.
- [ ] **Step 5: Commit** `docs: final validation, compatibility matrix and hardware checklist`.

---

## Self-review notes

- Spec coverage: §2->T3, §3->T3/T10/T20, §4->T4-T6, §5->T8/T15, §6->T7/T8/T16, §7->T17, §8->T9/T12, §9->T13, §10->T18, §11->T11/T14/T19, §12->T21, §13->T22, §14->structure, §15->T10/T11, §16->T2/T4-T22, §17->T20, §18->T23, §19->phase order, §20->T23.
- Review Focus lines each map to a named task's tests.
- Interfaces are consistent across tasks (same struct/function names).
