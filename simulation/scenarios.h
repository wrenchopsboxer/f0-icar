#pragma once

#include <stdint.h>

#include "vehicle.h"

typedef enum {
    SCEN_IGNITION_OFF,
    SCEN_IGNITION_ON,
    SCEN_COLD_START,
    SCEN_WARM_IDLE,
    SCEN_CITY,
    SCEN_HIGHWAY,
    SCEN_FULL_ACC,
    SCEN_MOUNTAIN,
    SCEN_ENGINE_OVERHEAT,
    SCEN_CVT_OVERHEAT,
    SCEN_CHARGING_FAIL,
    SCEN_MANUAL, // no auto driving; manual accelerator controls
    SCEN_COUNT,
} ScenarioId;

// Config-tunable scenario parameters.
typedef struct {
    uint8_t highway_kmh;   // default 120
    uint8_t city_max_kmh;  // default 70
    uint8_t overheat_c;    // default 105
    uint8_t cvt_overheat_c; // default 120
} ScenarioConfig;

void scenario_set_config(const ScenarioConfig* cfg);
const char* scenario_name(ScenarioId id);
// Apply a scenario to the state at simulation time t_ms. Dynamic scenarios set
// the driving inputs (accelerator/throttle); vehicle_step then evolves them.
void scenario_apply(VehicleState* st, ScenarioId id, uint32_t t_ms);