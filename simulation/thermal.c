#include "thermal.h"

#include <math.h>

#include "engine.h"

static uint8_t to_raw(float c) {
    if(c < -40.0f) c = -40.0f;
    if(c > 215.0f) c = 215.0f;
    return (uint8_t)(lroundf(c) + 40);
}

void thermal_step(VehicleState* st, uint32_t dt_ms) {
    float dt_s = dt_ms / 1000.0f;
    float amb = st->ambient_raw - 40;

    if(st->engine_running) {
        // Cold warm-up is faster than top-up; oil lags coolant, CVT lags both.
        float ck = st->coolant_c < 50.0f ? 0.06f : 0.03f;
        st->coolant_c = sim_approach_f(st->coolant_c, st->cool_target_c, ck, dt_s);
        st->oil_c = sim_approach_f(st->oil_c, st->oil_target_c + st->load_raw / 40.0f, 0.02f, dt_s);
        st->cvt_c = sim_approach_f(st->cvt_c, st->cvt_target_c + st->load_raw / 10.0f, 0.03f, dt_s);
    } else {
        st->coolant_c = sim_approach_f(st->coolant_c, amb, 0.01f, dt_s);
        st->oil_c = sim_approach_f(st->oil_c, amb, 0.008f, dt_s);
        st->cvt_c = sim_approach_f(st->cvt_c, amb, 0.01f, dt_s);
    }
    st->intake_temp_raw =
        (uint8_t)(sim_approach(st->intake_temp_raw - 40, amb + 10, 0.3f, dt_s) + 40);

    // Round once, at the output boundary.
    st->coolant_raw = to_raw(st->coolant_c);
    st->oil_temp_raw = to_raw(st->oil_c);
    st->cvt_temp_raw = to_raw(st->cvt_c);
}