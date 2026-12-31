#pragma once

#include <stdint.h>
#include <stdbool.h>

// Fault injection: rules that perturb outgoing responses. Deterministic under
// a fixed seed so tests and replays are reproducible.

typedef enum {
    FAULT_DROP,      // drop the response entirely
    FAULT_DELAY,     // delay it by param ms
    FAULT_TRUNCATE,  // cut it to param bytes
    FAULT_MANGLE,    // flip a byte
    FAULT_ECHO,      // echo the request back instead
    FAULT_FRAGMENT,  // send it in extra-small fragments
    FAULT_NODATA,    // answer NO DATA
    FAULT_CANERROR,  // emit a CAN error frame
} FaultAction;

typedef enum {
    FAULT_ONCE,     // fire a single time, then disable
    FAULT_PERSIST,  // fire every time
    FAULT_PERIODIC, // fire every param ms
    FAULT_PROB,     // fire with param % probability
} FaultMode;

typedef struct {
    FaultAction action;
    FaultMode mode;
    uint32_t param;    // period ms / prob % / delay ms / truncate bytes
    uint32_t last_fire;
    uint32_t fired;
    bool enabled;
} FaultRule;

typedef struct {
    FaultRule rules[8];
    uint8_t rule_count;
    uint32_t rng;
} FaultEngine;

// Effect of the rules that fired for one transmission.
typedef struct {
    bool drop, nodata, canerror, echo, mangle, fragment;
    uint32_t delay_ms;
    uint8_t truncate_bytes;
} FaultCtx;

void fault_init(FaultEngine* fe, uint32_t seed);
void fault_add(FaultEngine* fe, FaultAction action, FaultMode mode, uint32_t param);
void fault_disable_all(FaultEngine* fe);
bool fault_active(const FaultEngine* fe); // dashboard indicator
FaultCtx fault_before_tx(FaultEngine* fe, uint32_t now_ms);