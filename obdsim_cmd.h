#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "ble/ble_transport.h"
#include "simulation/vehicle.h"

// Handle one completed command line against the transport's ELM327 session
// and the OBD dispatcher. AT lines go to elm327_handle_at; 4/6-hex lines go
// to obd_dispatch, falling back to "NO DATA" so every command ends with a
// reply plus the '>' prompt. Other lines produce "?". Writes the wire
// response into out; returns true when out was written. Portable: no
// Flipper headers, so the host regression can exercise the production path.
bool obdsim_handle_cmd(
    ObdsimTransport* t, const VehicleState* v, const char* cmd, char* out, size_t cap);