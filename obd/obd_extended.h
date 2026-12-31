#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "simulation/vehicle.h"

#define OBD_EXT_MAX 64

// Vehicle-state field selectors for extended (Mode 22 / UDS RID) PIDs.
enum ObdExtField {
    EXT_F_RPM,
    EXT_F_SPEED,
    EXT_F_COOLANT,
    EXT_F_MAF,
    EXT_F_THROTTLE,
    EXT_F_VOLTAGE,
    EXT_F_OIL,
    EXT_F_FUEL,
};

typedef struct {
    uint16_t id;      // Mode 22 / UDS ReadDataByIdentifier
    uint8_t ecu;      // target ECU
    uint8_t length;   // response data length in bytes
    float scale;      // value = raw * scale + offset
    int offset;
    uint8_t field;    // ObdExtField
    bool synthetic;   // true = not confirmed against a real car
} ObdExtPid;

// Load a config file. Lines: "id scale offset length ecu field synthetic".
// Returns true on success.
bool obd_ext_load(const char* path);

// Read an extended PID. Unknown id returns false (caller emits NO DATA).
bool obd_ext_read(uint16_t id, const VehicleState* st, uint8_t* out, uint8_t* len);

// Raw request/response mapping fallback for ids absent from the config table.
bool obd_ext_raw(uint16_t id, uint8_t* resp, uint8_t* resp_len);

// Number of loaded config entries.
size_t obd_ext_count(void);