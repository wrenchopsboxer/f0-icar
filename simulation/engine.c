#include "engine.h"

uint32_t sim_prng(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

int sim_approach(int cur, int target, float k, float dt_s) {
    float d = (target - cur) * k * dt_s;
    return cur + (int)(d + (d >= 0 ? 0.5f : -0.5f));
}

uint16_t sim_approach_u16(uint16_t cur, uint16_t target, float k, float dt_s) {
    return (uint16_t)sim_approach((int)cur, (int)target, k, dt_s);
}

float sim_approach_f(float cur, float target, float k, float dt_s) {
    return cur + (target - cur) * k * dt_s;
}

void engine_step(VehicleState* st, uint32_t dt_ms) {
    float dt_s = dt_ms / 1000.0f;
    int cool_c = st->coolant_raw - 40;

    if(st->engine_running) {
        // Elevated idle when cold, decaying as coolant warms.
        float cold = cool_c < 80 ? (80.0f - cool_c) / 80.0f : 0.0f;
        int idle = 750 + (int)(300.0f * cold);
        int rpm_target = st->cranking ? 300 : idle + st->throttle_raw * 3 + st->speed_kmh * 20;

        st->rpm = sim_approach_u16(st->rpm, (uint16_t)rpm_target, 2.0f, dt_s);
        st->load_raw = (uint8_t)st->throttle_raw;
        uint32_t maf = (uint32_t)st->rpm * (st->load_raw + 20) / 10;
        st->maf_raw = (uint16_t)(maf > 65535 ? 65535 : maf);

        // Fuel burn scales with airflow; level drops as it is consumed.
        st->fuel_consumed_ml += (uint32_t)(st->maf_raw * dt_s / 100);
        if(st->fuel_level_raw > 0 && (sim_prng(&st->rng) & 0xFF) < 8) st->fuel_level_raw--;

        st->run_time_ms += dt_ms;
        st->run_time_s = (uint16_t)(st->run_time_ms / 1000);
        // Cranking sags the battery; running follows the scene charge target.
        uint16_t vtarget = st->cranking ? 10000 : st->charge_target_mv;
        st->voltage_mv = sim_approach_u16(st->voltage_mv, vtarget, st->cranking ? 4.0f : 1.5f, dt_s);

        // Small deterministic sensor noise on RPM.
        int noise = (int)(sim_prng(&st->rng) % 5) - 2;
        int rpm = (int)st->rpm + noise;
        st->rpm = (uint16_t)(rpm < 0 ? 0 : rpm);
    } else {
        st->rpm = sim_approach_u16(st->rpm, 0, 5.0f, dt_s);
        st->load_raw = 0;
        st->maf_raw = 0;
        st->voltage_mv = sim_approach_u16(st->voltage_mv, 12300, 0.5f, dt_s); // battery only
    }
}