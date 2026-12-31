#include "scenarios.h"

static ScenarioConfig scfg = {.highway_kmh = 120, .city_max_kmh = 70, .overheat_c = 105, .cvt_overheat_c = 120};

void scenario_set_config(const ScenarioConfig* cfg) {
    if(cfg) scfg = *cfg;
}

const char* scenario_name(ScenarioId id) {
    switch(id) {
        case SCEN_IGNITION_OFF: return "ignition off";
        case SCEN_IGNITION_ON: return "ignition on";
        case SCEN_COLD_START: return "cold start";
        case SCEN_WARM_IDLE: return "warm idle";
        case SCEN_CITY: return "city";
        case SCEN_HIGHWAY: return "highway";
        case SCEN_FULL_ACC: return "full acc";
        case SCEN_MOUNTAIN: return "mountain";
        case SCEN_ENGINE_OVERHEAT: return "eng overheat";
        case SCEN_CVT_OVERHEAT: return "cvt overheat";
        case SCEN_CHARGING_FAIL: return "chg fail";
        case SCEN_MANUAL: return "manual";
        default: return "?";
    }
}

// Accelerator value that yields a target speed of kmh (vehicle_step maps
// accelerator 0..255 to 0..120 km/h).
static uint8_t accel_for(uint8_t kmh) {
    return (uint8_t)((unsigned)kmh * 255 / 120);
}

void scenario_apply(VehicleState* st, ScenarioId id, uint32_t t_ms) {
    switch(id) {
        case SCEN_IGNITION_OFF:
            st->ignition_on = false;
            st->engine_running = false;
            st->rpm = 0;
            st->speed_kmh = 0;
            st->throttle_raw = 0;
            st->accelerator_raw = 0;
            st->voltage_mv = 12600;
            st->charge_mv = 12600;
            break;
        case SCEN_IGNITION_ON:
            st->ignition_on = true;
            st->engine_running = false;
            st->rpm = 0;
            st->speed_kmh = 0;
            st->throttle_raw = 0;
            st->accelerator_raw = 0;
            st->voltage_mv = 12300;
            st->charge_mv = 12300;
            break;
        case SCEN_COLD_START:
            st->ignition_on = true;
            st->engine_running = true;
            st->coolant_raw = st->ambient_raw;
            st->oil_temp_raw = st->ambient_raw;
            st->cvt_temp_raw = st->ambient_raw;
            st->accelerator_raw = 30;
            st->throttle_raw = 30;
            st->charge_mv = 14000;
            break;
        case SCEN_WARM_IDLE:
            st->ignition_on = true;
            st->engine_running = true;
            st->coolant_raw = 129;
            st->oil_temp_raw = 130;
            st->cvt_temp_raw = 110;
            st->accelerator_raw = 0;
            st->throttle_raw = 0;
            st->speed_kmh = 0;
            st->load_raw = 0;
            break;
        case SCEN_CITY: {
            st->ignition_on = true;
            st->engine_running = true;
            uint32_t ph = (t_ms / 100) % 200; // 20 s triangle
            uint8_t tri = ph < 100 ? (uint8_t)(ph * 255 / 100) : (uint8_t)((200 - ph) * 255 / 100);
            st->accelerator_raw = (uint8_t)((unsigned)tri * scfg.city_max_kmh / 120);
            st->throttle_raw = st->accelerator_raw;
            break;
        }
        case SCEN_HIGHWAY:
            st->ignition_on = true;
            st->engine_running = true;
            st->accelerator_raw = accel_for(scfg.highway_kmh);
            st->throttle_raw = 120;
            break;
        case SCEN_FULL_ACC:
            st->ignition_on = true;
            st->engine_running = true;
            st->accelerator_raw = 255;
            st->throttle_raw = 255;
            break;
        case SCEN_MOUNTAIN: {
            st->ignition_on = true;
            st->engine_running = true;
            uint32_t ph = (t_ms / 200) % 100;
            st->accelerator_raw = (uint8_t)((unsigned)ph * accel_for(60) / 100);
            st->throttle_raw = st->accelerator_raw;
            break;
        }
        case SCEN_ENGINE_OVERHEAT:
            st->ignition_on = true;
            st->engine_running = true;
            st->coolant_raw = (uint8_t)(scfg.overheat_c + 40 + 5);
            break;
        case SCEN_CVT_OVERHEAT:
            st->ignition_on = true;
            st->engine_running = true;
            st->cvt_temp_raw = (uint8_t)(scfg.cvt_overheat_c + 40 + 5);
            break;
        case SCEN_CHARGING_FAIL:
            st->ignition_on = true;
            st->engine_running = true;
            st->charge_mv = 11000;
            st->voltage_mv = 11000;
            break;
        case SCEN_MANUAL:
        default:
            break; // manual accelerator; leave state to the controls
    }
}