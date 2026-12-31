# OBDsim — implementation checklist

Plan: `docs/superpowers/plans/2026-12-31-obdsim-plan.md`
Spec: `docs/superpowers/specs/2026-12-31-obdsim-design.md` + `-requirements.md`

Status: all 23 tasks implemented and committed on `feat/obdsim`; native suite
green under ASan/UBSan; final FAP built (API 88.39, target 7). Hardware items
below remain pending until run on a physical Flipper.

## Phase 1 — Foundation and feasibility
1. Install uFBT; scaffold FAP (application.fam, obdsim.c, LICENSE, README). [T1]
2. Native CMake/CTest harness + obdsim-cli. [T2]
3. BLE PoC: custom profile, IOS-Vlink adv, FFF0 GATT, ATI/ATZ, restore on exit; record PoC answers. [T3]

## Phase 2 — Minimum viable simulator
4. ELM327 parser + session state. [T4]
5. ELM327 formatter. [T5]
6. AT command set. [T6]
7. PID registry + Mode 01 encoders. [T7]
8. OBD dispatcher + ISO-TP. [T8]
9. Warm-idle vehicle state. [T9]
10. BLE transport (reassembly, tx queue, subscription). [T10]
11. Wire pipeline + dashboard + first installable FAP. [T11]

## Phase 3 — Dynamic vehicle simulation
12. Time-based vehicle model. [T12]
13. Driving scenarios. [T13]
14. Manual controls + time multiplier. [T14]

## Phase 4 — Advanced diagnostics
15. ECU addressing + filtering. [T15]
16. DTCs + VIN. [T16]
17. Extended Mode 22 config + Subaru seed. [T17]

## Phase 5 — Testing features
18. Fault injection engine. [T18]
19. Comm log + statistics. [T19]
20. Python ble_test.py + inspect_adapter.py. [T20]

## Phase 6 — Persistence and replay
21. Configuration persistence + profiles. [T21]
22. CSV replay + sample recording. [T22]

## Phase 7 — Final validation
23. Full tests + sanitizers, final FAP, memory/concurrency review, docs, artifacts. [T23]

## Hardware-dependent (pending until tested)
- Advertising auto-restart after disconnect.
- Negotiated ATT MTU / notification fragmentation behaviour.
- Unleashed API version + symbol export.
- Real Vgate UUID comparison via inspect_adapter.py.
- ESP32 end-to-end run.
