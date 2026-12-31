#pragma once

#include <stdint.h>

#include "vehicle.h"

// Coolant / oil / CVT / intake temperatures. Oil warms more slowly than
// coolant; everything drifts to ambient when the engine is off.
void thermal_step(VehicleState* st, uint32_t dt_ms);