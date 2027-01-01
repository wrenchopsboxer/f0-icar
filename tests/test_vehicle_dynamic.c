#include "simulation/vehicle.h"
#include <assert.h>
#include <string.h>

static void step(VehicleState* st, int n, uint32_t dt) {
    for(int i = 0; i < n; i++) vehicle_step(st, dt);
}

int test_vehicle_dynamic(void) {
    VehicleConfig cfg = {.seed = 7};
    VehicleState st;

    // Cold idle is elevated and decays as coolant warms.
    vehicle_init(&st, &cfg);
    st.coolant_c = 20.0f;
    st.coolant_raw = 60; // 20 C
    st.rpm = 0;
    st.engine_running = true;
    step(&st, 10, 100);
    int rpm_cold = st.rpm;
    st.coolant_c = 89.0f;
    st.coolant_raw = 129; // 89 C
    st.rpm = 0;
    step(&st, 10, 100);
    int rpm_warm = st.rpm;
    assert(rpm_cold > rpm_warm);

    // Oil warms more slowly than coolant.
    vehicle_init(&st, &cfg);
    st.coolant_c = 20.0f;
    st.coolant_raw = 60;
    st.oil_c = 20.0f;
    st.oil_temp_raw = 60;
    st.engine_running = true;
    step(&st, 50, 100);
    assert(st.coolant_raw > st.oil_temp_raw);

    // Acceleration raises RPM, load and MAF.
    vehicle_init(&st, &cfg);
    st.throttle_raw = 0;
    step(&st, 20, 100);
    uint16_t rpm0 = st.rpm;
    uint16_t maf0 = st.maf_raw;
    st.throttle_raw = 200;
    step(&st, 20, 100);
    assert(st.rpm > rpm0);
    assert(st.load_raw == 200);
    assert(st.maf_raw > maf0);

    // Engine off resets RPM to zero.
    st.engine_running = false;
    step(&st, 60, 100);
    assert(st.rpm == 0);

    // Fuel is consumed while running; runtime only advances when running.
    vehicle_init(&st, &cfg);
    st.engine_running = true;
    uint32_t fuel0 = st.fuel_consumed_ml;
    uint16_t rt0 = st.run_time_s;
    step(&st, 50, 100);
    assert(st.fuel_consumed_ml > fuel0);
    assert(st.run_time_s > rt0);
    st.engine_running = false;
    uint16_t rt1 = st.run_time_s;
    step(&st, 50, 100);
    assert(st.run_time_s == rt1);

    // Speed ramps gradually, not instantly.
    vehicle_init(&st, &cfg);
    st.accelerator_raw = 255;
    st.speed_kmh = 0;
    step(&st, 1, 100);
    assert(st.speed_kmh < 10); // one 100 ms step is a small ramp
    step(&st, 200, 100);
    assert(st.speed_kmh > 50);

    return 0;
}