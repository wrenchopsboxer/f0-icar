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

int test_scenarios(void) {
    VehicleConfig cfg = {.seed = 3};
    VehicleState st;

    // ignition off: engine stopped, electronics awake, battery ~12.3
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_IGNITION_OFF);
    tick(&st, SCEN_IGNITION_OFF, 200);
    assert(!st.engine_running && st.rpm == 0);
    assert(st.voltage_mv < 12500 && st.voltage_mv > 12100);

    // ignition on (key on / engine off): ~12.3, ECU queries available
    scene_enter(&st, SCEN_IGNITION_ON);
    tick(&st, SCEN_IGNITION_ON, 200);
    assert(!st.engine_running && st.voltage_mv < 12500 && st.voltage_mv > 12100);

    // warm idle (running / idle): rpm 650-850, stationary, warm temps
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_WARM_IDLE);
    tick(&st, SCEN_WARM_IDLE, 1200);
    assert(st.rpm >= 650 && st.rpm <= 850);
    assert(st.speed_kmh == 0);
    assert(st.coolant_raw - 40 >= 85 && st.coolant_raw - 40 <= 97);
    assert(st.oil_temp_raw - 40 >= 88 && st.oil_temp_raw - 40 <= 100);
    assert(st.cvt_temp_raw - 40 >= 60 && st.cvt_temp_raw - 40 <= 85);

    // highway reaches configured cruise
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_HIGHWAY);
    tick(&st, SCEN_HIGHWAY, 400);
    assert(st.speed_kmh >= 110 && st.speed_kmh <= 125);

    // city stays under ~70 and moves
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_CITY);
    int saw_move = 0;
    for(int i = 0; i < 400; i++) {
        scene_step(&st, SCEN_CITY, 100);
        vehicle_step(&st, 100);
        assert(st.speed_kmh <= 75);
        if(st.speed_kmh > 5) saw_move = 1;
    }
    assert(saw_move);

    // full acceleration raises rpm hard
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_FULL_ACC);
    tick(&st, SCEN_FULL_ACC, 50);
    assert(st.rpm > 2000);

    // engine overheat: no first-tick jump, crosses 105 within ~3 min, CVT calm
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_WARM_IDLE);
    tick(&st, SCEN_WARM_IDLE, 600);
    scene_enter(&st, SCEN_ENGINE_OVERHEAT);
    assert(st.coolant_raw - 40 <= 97); // no first-tick overheating
    tick(&st, SCEN_ENGINE_OVERHEAT, 1800);
    assert(st.coolant_raw - 40 > 105 && st.coolant_raw - 40 <= 118);
    assert(st.cvt_temp_raw - 40 < 100); // CVT must not jump to its own target

    // cvt overheat crosses 120, coolant stays plausible
    scene_enter(&st, SCEN_CVT_OVERHEAT);
    tick(&st, SCEN_CVT_OVERHEAT, 1800);
    assert(st.cvt_temp_raw - 40 > 120);
    assert(st.coolant_raw - 40 < 100);

    // charging fail: voltage falls, engine keeps running; exit restores charging
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_WARM_IDLE);
    tick(&st, SCEN_WARM_IDLE, 300);
    scene_enter(&st, SCEN_CHARGING_FAIL);
    tick(&st, SCEN_CHARGING_FAIL, 600);
    assert(st.engine_running);
    assert(st.voltage_mv < 12000);
    scene_enter(&st, SCEN_WARM_IDLE);
    tick(&st, SCEN_WARM_IDLE, 300);
    assert(st.voltage_mv > 13500);

    // cold start: cold soak, cranking sag, first degree within ~10 s, recovery
    vehicle_init(&st, &cfg);
    scene_enter(&st, SCEN_COLD_START);
    assert(st.engine_running);
    assert(st.coolant_raw - 40 < 40);
    int saw_sag = 0, first_degree = -1;
    int base = st.coolant_raw;
    for(int i = 0; i < 100; i++) {
        scene_step(&st, SCEN_COLD_START, 100);
        vehicle_step(&st, 100);
        if(st.voltage_mv < 11000) saw_sag = 1;
        if(first_degree < 0 && st.coolant_raw > base) first_degree = i;
    }
    assert(saw_sag);
    assert(first_degree >= 0 && first_degree <= 10);
    assert(st.voltage_mv > 13500); // charging recovered

    return 0;
}