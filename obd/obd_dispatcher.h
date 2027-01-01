#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "elm327/elm327.h"

typedef struct {
    uint8_t mode;
    uint8_t pid;
    uint16_t rid;          // Mode 22 data identifier (2 bytes)
    uint16_t rx_id;        // targeted ECU id (for ATCRA filtering)
    bool functional;       // functional (7DF) vs physical addressing
    const Elm327Config* cfg;
} ObdRequest;

// Dispatch one OBD request against the vehicle state. Writes the formatted
// ASCII response into out. Returns false when the request is filtered out or
// not answered (e.g. functional addressing of an unsupported mode).
bool obd_dispatch(const ObdRequest* req, const void* vstate, char* out, size_t cap);

// Configurable ECU ids. Defaults: functional 0x7DF, physical 7E0/7E8/7E1/7E9/7A3.
typedef struct {
    uint16_t functional;
    uint16_t physical[5];
} ObdEcuConfig;
void obd_set_ecu_config(const ObdEcuConfig* cfg);