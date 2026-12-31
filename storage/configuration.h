#pragma once

#include <stdint.h>
#include <stdbool.h>

#include "simulation/scenarios.h"

// Configuration persistence. Portable text (key=value) so the load/save/validate
// logic is native-testable; the Flipper app uses it against /ext/apps_data/obdsim/.

#define OBSDIM_CFG_DIR "/ext/apps_data/obdsim"
#define OBSDIM_CFG_PATH OBSDIM_CFG_DIR "/config.txt"

typedef struct {
    char name[16];      // adapter BLE name
    uint16_t svc;       // service UUID low 16 bits
    uint16_t notify;    // notify char UUID low 16
    uint16_t write;     // write char UUID low 16
    uint8_t scenario;   // ScenarioId
    uint8_t time_mult_idx;
    uint32_t seed;      // vehicle/fault PRNG seed
    uint8_t fault_enabled; // faults on/off (forced off on boot)
} ObdsimConfig;

void obd_config_defaults(ObdsimConfig* c);
// Clamp/repair invalid fields; returns false only if unusable.
bool obd_config_validate(ObdsimConfig* c);
// Load from path; missing or malformed file falls back to defaults. Faults are
// always disabled after a restart.
bool obd_config_load(ObdsimConfig* c, const char* path);
bool obd_config_save(const ObdsimConfig* c, const char* path);