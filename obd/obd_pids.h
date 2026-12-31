#pragma once

#include <stdint.h>
#include <stddef.h>

#include "simulation/vehicle.h"

// An encoder writes the Mode 01 response bytes for one PID into out and sets
// *len. Multi-byte PIDs (01, 1F, 21, 31, 42, 44, 5E) write more than one byte.
typedef void (*ObdPidEncoder)(const VehicleState* st, uint8_t* out, uint8_t* len);

typedef struct {
    uint8_t pid;
    ObdPidEncoder encode;
} ObdPidDef;

// Set one bit per supported PID (bit pid-1) in the 32-bit Mode 01 PID-00
// bitmap. Pids above 0x20 belong to the PID-20 bitmap and are ignored here.
void obd_pid_bitmap(uint8_t* bmp32, const ObdPidDef* regs, size_t n);

// Encode one PID using the built-in registry. Returns false if pid is unknown.
bool obd_pid_encode(uint8_t pid, const VehicleState* st, uint8_t* out, uint8_t* len);

// The built-in Mode 01 registry.
const ObdPidDef* obd_pid_registry(size_t* n);