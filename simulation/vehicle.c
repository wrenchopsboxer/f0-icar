#include "vehicle.h"

#include <string.h>

#include "engine.h"
#include "thermal.h"
#include "transmission.h"

void vehicle_init(VehicleState* st, const VehicleConfig* cfg) {
    memset(st, 0, sizeof(*st));
    st->rng = cfg && cfg->seed ? cfg->seed : 0x1234567u;

    // Warm idle: engine at operating temperature, stationary, low load.
    st->ignition_on = true;
    st->engine_running = true;
    st->rpm = 750;
    st->speed_kmh = 0;
    st->accelerator_raw = 0;
    st->throttle_raw = 30;
    st->load_raw = 20;
    st->coolant_raw = 89 + 40;
    st->oil_temp_raw = 60 + 40;
    st->cvt_temp_raw = 70 + 40;
    st->intake_temp_raw = 20 + 40;
    st->ambient_raw = 20 + 40;
    st->voltage_mv = 12600;
    st->charge_mv = 14000;
    st->coolant_c = st->coolant_raw - 40;
    st->oil_c = st->oil_temp_raw - 40;
    st->cvt_c = st->cvt_temp_raw - 40;
    st->cool_target_c = 89.0f;
    st->oil_target_c = 95.0f;
    st->cvt_target_c = 72.0f;
    st->charge_target_mv = 14400;
    st->scene_ms = 0;
    st->cranking = false;
    st->fuel_level_raw = 180;
    st->fuel_consumed_ml = 0;
    st->maf_raw = 300;
    st->map_raw = 30;
    st->baro_raw = 101;
    st->fuel_trim_b1 = 128;
    st->fuel_trim_b2 = 128;
    st->fuel_trim_b1_lt = 128;
    st->fuel_trim_b2_lt = 128;
    st->run_time_s = 600;
    st->run_time_ms = 600000;
    st->distance_km = 12000;
    st->clean_distance_km = 12000;
    st->trans_position = 0; // Park
    st->cvt_ratio_x1000 = 2500;
    st->mil = false;
    st->dtc_count = 0;
    st->obd_std = 3;
    st->fuel_air_raw = 800;
    st->air_temp_raw = 20 + 40;
    st->fuel_rate_raw = 140;
    st->gear = 0;
    st->monitor_status = 0;
    st->fuel_system = 1; // closed loop
    st->fuel_type = 0;
}

void vehicle_step(VehicleState* st, uint32_t dt_ms) {
    thermal_step(st, dt_ms);
    engine_step(st, dt_ms);
    transmission_step(st, dt_ms);

    // Speed ramps gradually toward an accelerator-derived target. A stopped
    // engine cannot drive away.
    int target = st->engine_running ? st->accelerator_raw * 120 / 255 : 0;
    int max_step = 20 * (int)dt_ms / 1000; // 20 km/h per second
    if(max_step < 1 && dt_ms > 0) max_step = 1;
    int ds = target - st->speed_kmh;
    if(ds > 0) {
        st->speed_kmh += (uint8_t)(ds < max_step ? ds : max_step);
    } else if(ds < 0) {
        st->speed_kmh -= (uint8_t)(-ds < max_step ? -ds : max_step);
    }
}