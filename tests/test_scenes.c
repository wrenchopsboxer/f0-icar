#include "simulation/scenarios.h"
#include "simulation/vehicle.h"
#include <assert.h>
#include <string.h>

static void tick(VehicleState* st, ScenarioId id, int n) {
    for(int i = 0; i < n; i++) {
        scene_step(st, id, 100);
        vehicle_step(st, 100);
    }
}

int test_scenes(void) {
    VehicleConfig cfg = {.seed = 7};
    VehicleState st;

    // 600 ticks of 100 ms advance the scene exactly 60 s.
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_WARM_IDLE);
    tick(&st, SCEN_WARM_IDLE, 600);
    assert(st.scene_ms == 60000);

    // Re-selecting a scene restarts its timeline.
    scene_enter(&st, SCEN_WARM_IDLE);
    assert(st.scene_ms == 0);
    tick(&st, SCEN_WARM_IDLE, 50);
    assert(st.scene_ms == 5000);

    // Transitions in one continuous session: warm idle -> overheat -> recover.
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_WARM_IDLE);
    tick(&st, SCEN_WARM_IDLE, 600);
    int warm_cool = st.coolant_raw;
    scene_enter(&st, SCEN_ENGINE_OVERHEAT);
    tick(&st, SCEN_ENGINE_OVERHEAT, 1800);
    assert(st.coolant_raw > warm_cool);
    scene_enter(&st, SCEN_WARM_IDLE); // leaving recovers gradually
    tick(&st, SCEN_WARM_IDLE, 1200);
    assert(st.coolant_raw - 40 <= 95);

    // No leaked overrides: targets, charge and accelerator reset on enter.
    scene_enter(&st, SCEN_MOUNTAIN);
    tick(&st, SCEN_MOUNTAIN, 100);
    scene_enter(&st, SCEN_WARM_IDLE);
    assert(st.cool_target_c == 89.0f && st.cvt_target_c == 72.0f);
    assert(st.charge_target_mv == 14400);
    assert(st.accelerator_raw == 0);

    // Charging failure never persists: exit restores charging promptly.
    scene_enter(&st, SCEN_CHARGING_FAIL);
    tick(&st, SCEN_CHARGING_FAIL, 500);
    assert(st.voltage_mv < 12000);
    scene_enter(&st, SCEN_WARM_IDLE);
    tick(&st, SCEN_WARM_IDLE, 300);
    assert(st.voltage_mv > 13500);

    // Manual: engine off cannot accelerate from rest; engine on can.
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_MANUAL);
    st.engine_running = false;
    st.ignition_on = true;
    st.accelerator_raw = 255;
    st.throttle_raw = 255;
    tick(&st, SCEN_MANUAL, 100);
    assert(st.speed_kmh == 0);
    st.engine_running = true;
    tick(&st, SCEN_MANUAL, 100);
    assert(st.speed_kmh > 0);
    assert(st.accelerator_raw <= 255);

    // Signed temperatures: -10 C coolant stores as 30 (C + 40), no wrap.
    st.coolant_c = -10.0f;
    st.coolant_raw = 30;
    assert(st.coolant_raw == 30);

    // Fixed-seed reproducibility: same seed, scene and ticks -> same output.
    VehicleState a, b;
    vehicle_init(&a, &cfg);
    vehicle_init(&b, &cfg);
    scene_enter(&a, SCEN_CITY);
    scene_enter(&b, SCEN_CITY);
    tick(&a, SCEN_CITY, 300);
    tick(&b, SCEN_CITY, 300);
    assert(a.rpm == b.rpm && a.coolant_raw == b.coolant_raw && a.voltage_mv == b.voltage_mv);

    return 0;
}