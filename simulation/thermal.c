#include "thermal.h"

#include "engine.h"

void thermal_step(VehicleState* st, uint32_t dt_ms) {
    float dt_s = dt_ms / 1000.0f;
    int amb = st->ambient_raw - 40;
    int cool = st->coolant_raw - 40;
    int oil = st->oil_temp_raw - 40;
    int cvt = st->cvt_temp_raw - 40;

    if(st->engine_running) {
        cool = sim_approach(cool, 89, 0.5f, dt_s);
        oil = sim_approach(oil, 90, 0.15f, dt_s); // oil lags coolant
        int cvt_target = 70 + st->load_raw / 10;  // CVT warms with load
        cvt = sim_approach(cvt, cvt_target, 0.25f, dt_s);
    } else {
        cool = sim_approach(cool, amb, 0.2f, dt_s);
        oil = sim_approach(oil, amb, 0.1f, dt_s);
        cvt = sim_approach(cvt, amb, 0.2f, dt_s);
    }

    st->coolant_raw = (uint8_t)(cool + 40);
    st->oil_temp_raw = (uint8_t)(oil + 40);
    st->cvt_temp_raw = (uint8_t)(cvt + 40);
    st->intake_temp_raw = (uint8_t)(sim_approach(st->intake_temp_raw - 40, amb + 10, 0.3f, dt_s) + 40);
}