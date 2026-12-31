#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "elm327/elm327.h"

typedef struct {
    uint8_t mode;
    uint8_t pid;
    uint16_t rx_id;        // targeted ECU id (for ATCRA filtering)
    bool functional;       // functional (7DF) vs physical addressing
    const Elm327Config* cfg;
} ObdRequest;

// Dispatch one OBD request against the vehicle state. Writes the formatted
// ASCII response into out. Returns false when the request is filtered out or
// not answered (e.g. functional addressing of an unsupported mode).
bool obd_dispatch(const ObdRequest* req, const void* vstate, char* out, size_t cap);