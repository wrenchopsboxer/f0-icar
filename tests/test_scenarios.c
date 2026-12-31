#include "simulation/scenarios.h"
#include "simulation/vehicle.h"
#include <assert.h>
#include <string.h>

static void step(VehicleState* st, int n, uint32_t dt) {
    for(int i = 0; i < n; i++) vehicle_step(st, dt);
}

int test_scenarios(void) {
    VehicleConfig cfg = {.seed = 3};
    VehicleState st;

    // ignition off: engine stopped, battery 12.6
    vehicle_init(&st, &cfg);
    scenario_apply(&st, SCEN_IGNITION_OFF, 0);
    assert(!st.engine_running && st.rpm == 0 && st.voltage_mv == 12600);

    // ignition on: engine stopped, battery 12.3
    scenario_apply(&st, SCEN_IGNITION_ON, 0);
    assert(!st.engine_running && st.voltage_mv == 12300);

    // warm idle: rpm 650-850, stationary
    vehicle_init(&st, &cfg);
    scenario_apply(&st, SCEN_WARM_IDLE, 0);
    step(&st, 30, 100);
    assert(st.rpm >= 650 && st.rpm <= 850);
    assert(st.speed_kmh == 0);

    // highway holds ~120 km/h
    vehicle_init(&st, &cfg);
    scenario_apply(&st, SCEN_HIGHWAY, 0);
    step(&st, 400, 100);
    assert(st.speed_kmh >= 110 && st.speed_kmh <= 125);

    // city stays under ~70 and moves
    vehicle_init(&st, &cfg);
    int saw_move = 0;
    for(int i = 0; i < 400; i++) {
        scenario_apply(&st, SCEN_CITY, i * 100);
        vehicle_step(&st, 100);
        assert(st.speed_kmh <= 75);
        if(st.speed_kmh > 5) saw_move = 1;
    }
    assert(saw_move);

    // full acceleration raises rpm hard
    vehicle_init(&st, &cfg);
    scenario_apply(&st, SCEN_FULL_ACC, 0);
    step(&st, 50, 100);
    assert(st.rpm > 2000);

    // engine overheat crosses threshold
    vehicle_init(&st, &cfg);
    scenario_apply(&st, SCEN_ENGINE_OVERHEAT, 0);
    assert(st.coolant_raw - 40 > 105);

    // cvt overheat crosses threshold
    scenario_apply(&st, SCEN_CVT_OVERHEAT, 0);
    assert(st.cvt_temp_raw - 40 > 120);

    // charging fail: voltage falls
    vehicle_init(&st, &cfg);
    scenario_apply(&st, SCEN_CHARGING_FAIL, 0);
    assert(st.voltage_mv < 12000);

    // cold start: temps near ambient, engine running
    vehicle_init(&st, &cfg);
    scenario_apply(&st, SCEN_COLD_START, 0);
    assert(st.engine_running);
    assert(st.coolant_raw - 40 < 40);

    return 0;
}