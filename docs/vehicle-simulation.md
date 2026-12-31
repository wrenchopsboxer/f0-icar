# Vehicle simulation

The virtual vehicle is a 2023 Subaru Outback 2.5 (FB25, TR580 CVT). State lives
in `VehicleState` (`simulation/vehicle.h`) and advances at 10 Hz via
`vehicle_step(st, dt_ms)`.

## Model

- **engine.c** — RPM/load/MAF/fuel/runtime/voltage. Cold idle is elevated and
  decays as coolant warms; fuel burn scales with airflow; runtime only advances
  while running; alternator charges when running.
- **thermal.c** — coolant/oil/CVT/intake temps. Oil lags coolant; everything
  drifts to ambient when off.
- **transmission.c** — CVT ratio (x1000), short at launch/idle, tall at cruise.
- **scenarios.c** — ignition off/on, cold start, warm idle, city, highway, full
  accel, mountain, engine/CVT overheat, charging fail, manual. Dynamic scenarios
  set accelerator/throttle; `vehicle_step` evolves the rest.
- **vehicle.c** — `vehicle_init` (warm-idle baseline, seeded PRNG) and
  `vehicle_step` (speed ramps at 20 km/h per second).

Deterministic sensor noise comes from a seeded xorshift PRNG (`sim_prng`), so a
fixed seed reproduces a run.

## PIDs

Mode 01 PIDs are encoded by `obd_pids.c` from `VehicleState`. Extended Mode 22
/ UDS RIDs are config-driven (`obd_extended.c`, seed
`storage/pids/subaru_extended.conf`), with a raw request/response fallback.

## Faults

`fault_injection.c` perturbs outgoing responses (drop/delay/truncate/mangle/
echo/fragment/NO-DATA/CAN-ERROR) under once/persist/periodic/probability rules,
deterministic under a seed. Faults are disabled after a restart.