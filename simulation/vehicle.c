#include "vehicle.h"

#include <string.h>

void vehicle_init(VehicleState* st, const VehicleConfig* cfg) {
    (void)cfg; // seed reserved for future deterministic sensor noise
    memset(st, 0, sizeof(*st));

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