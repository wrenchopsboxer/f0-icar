#pragma once

#include <stdint.h>
#include <stddef.h>

#include "simulation/vehicle.h"

// DTC services (Modes 03/04/07/0A) and Mode 09 VIN / discovery. DTCs are
// stored as 16-bit SAE codes (high byte = type+first digit, low byte = digits).

void obd_dtc_add(VehicleState* st, uint16_t dtc);
void obd_dtc_add_pending(VehicleState* st, uint16_t dtc);
void obd_dtc_add_perm(VehicleState* st, uint16_t dtc);
void obd_dtc_clear(VehicleState* st); // Mode 04: clear stored/pending/permanent

// Build a DTC-mode response (0x43/0x47/0x4A + count + 2 bytes per DTC).
// Returns bytes written. mode is 0x03, 0x07 or 0x0A.
size_t obd_dtc_build(const VehicleState* st, uint8_t mode, uint8_t* out);

// Mode 09 VIN: configurable synthetic 17-character VIN.
void obd_vin_set(const char* vin);
const char* obd_vin_get(void);