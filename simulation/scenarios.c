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

void scene_enter(VehicleState* st, ScenarioId id) {
    st->scene_ms = 0;
    st->cranking = false;
    // Neutral defaults; scenes override below. Leaving a scene restores these,
    // so overheating recovers gradually instead of snapping.
    st->cool_target_c = 89.0f;
    st->oil_target_c = 95.0f;
    st->cvt_target_c = 72.0f;
    st->charge_target_mv = 14400;

    switch(id) {
        case SCEN_IGNITION_OFF:
            st->ignition_on = false;
            st->engine_running = false;
            st->rpm = 0;
            st->speed_kmh = 0;
            st->throttle_raw = 0;
            st->accelerator_raw = 0;
            st->charge_target_mv = 12300; // electronics only
            break;
        case SCEN_IGNITION_ON: // key on, engine stopped
            st->ignition_on = true;
            st->engine_running = false;
            st->rpm = 0;
            st->speed_kmh = 0;
            st->throttle_raw = 0;
            st->accelerator_raw = 0;
            st->charge_target_mv = 12300;
            break;
        case SCEN_COLD_START:
            st->ignition_on = true;
            st->engine_running = true;
            st->coolant_c = st->ambient_raw - 40; // cold soak, once
            st->oil_c = st->ambient_raw - 40;
            st->cvt_c = st->ambient_raw - 40;
            st->coolant_raw = st->ambient_raw;
            st->oil_temp_raw = st->ambient_raw;
            st->cvt_temp_raw = st->ambient_raw;
            st->accelerator_raw = 30;
            st->throttle_raw = 30;
            st->cranking = true;
            st->charge_target_mv = 10000; // sag until the alternator picks up
            break;
        case SCEN_WARM_IDLE: // running / idle
            st->ignition_on = true;
            st->engine_running = true;
            st->accelerator_raw = 0;
            st->throttle_raw = 0;
            st->speed_kmh = 0;
            st->load_raw = 0;
            break;
        case SCEN_CITY:
        case SCEN_HIGHWAY:
        case SCEN_FULL_ACC:
        case SCEN_MOUNTAIN:
        case SCEN_ENGINE_OVERHEAT:
        case SCEN_CVT_OVERHEAT:
        case SCEN_CHARGING_FAIL:
            st->ignition_on = true;
            st->engine_running = true;
            break;
        case SCEN_MANUAL:
        default:
            break; // manual accelerator; leave state to the controls
    }
}

void scene_step(VehicleState* st, ScenarioId id, uint32_t dt_ms) {
    st->scene_ms += dt_ms;
    uint32_t t = st->scene_ms;

    switch(id) {
        case SCEN_COLD_START:
            // Brief cranking, then charging recovery toward 14.4 V.
            if(st->cranking && t >= 700) {
                st->cranking = false;
                st->charge_target_mv = 14400;
            }
            break;
        case SCEN_CITY: {
            uint32_t ph = (t / 100) % 200; // 20 s triangle
            uint8_t tri = ph < 100 ? (uint8_t)(ph * 255 / 100) : (uint8_t)((200 - ph) * 255 / 100);
            st->accelerator_raw = (uint8_t)((unsigned)tri * scfg.city_max_kmh / 120);
            st->throttle_raw = st->accelerator_raw;
            break;
        }
        case SCEN_HIGHWAY:
            st->accelerator_raw = accel_for(scfg.highway_kmh);
            st->throttle_raw = st->accelerator_raw;
            break;
        case SCEN_FULL_ACC:
            // Bounded acceleration; taper at the speed limit.
            st->accelerator_raw = st->speed_kmh >= 120 ? 200 : 255;
            st->throttle_raw = st->accelerator_raw;
            break;
        case SCEN_MOUNTAIN: {
            // 10 s climb, 10 s descent; uphill load raises oil/CVT targets.
            uint32_t ph = (t / 100) % 200;
            bool up = ph < 100;
            float frac = up ? ph / 100.0f : (200 - ph) / 100.0f;
            st->accelerator_raw = (uint8_t)(frac * accel_for(60));
            st->throttle_raw = st->accelerator_raw;
            st->cool_target_c = up ? 95.0f : 89.0f;
            st->oil_target_c = up ? 102.0f : 95.0f;
            st->cvt_target_c = up ? 85.0f : 72.0f;
            break;
        }
        case SCEN_ENGINE_OVERHEAT: {
            // 89 -> 112 C over ~2.5 min; oil follows more slowly.
            float f = t < 150000 ? t / 150000.0f : 1.0f;
            st->cool_target_c = 89.0f + f * 23.0f;
            st->oil_target_c = 95.0f + f * 9.0f;
            break;
        }
        case SCEN_CVT_OVERHEAT: {
            // 72 -> 127 C over ~100 s of ramp; coolant and oil stay plausible.
            float f = t < 100000 ? t / 100000.0f : 1.0f;
            st->cvt_target_c = 72.0f + f * 55.0f;
            break;
        }
        case SCEN_CHARGING_FAIL: {
            // Lose alternator output: 14.4 -> 11.0 V over 40 s, then slow decay.
            uint16_t v = t < 40000 ? (uint16_t)(14400 - t * 3400 / 40000) : 11000;
            if(t > 40000) v = (uint16_t)(11000 - (t - 40000) / 300);
            st->charge_target_mv = v;
            break;
        }
        case SCEN_MANUAL:
        default:
            break;
    }
}