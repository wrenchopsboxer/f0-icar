#pragma once

#include <stdint.h>

#include "vehicle.h"

// Continuously variable ratio: low (short) ratio at launch/idle, tall at
// cruise. Tracks speed rather than a stepped gear.
void transmission_step(VehicleState* st, uint32_t dt_ms);