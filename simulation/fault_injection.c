#include "fault_injection.h"

#include <string.h>

#include "engine.h" // sim_prng

void fault_init(FaultEngine* fe, uint32_t seed) {
    memset(fe, 0, sizeof(*fe));
    fe->rng = seed ? seed : 0x9E3779B9u;
}

void fault_add(FaultEngine* fe, FaultAction action, FaultMode mode, uint32_t param) {
    if(fe->rule_count >= 8) return;
    FaultRule* r = &fe->rules[fe->rule_count++];
    memset(r, 0, sizeof(*r));
    r->action = action;
    r->mode = mode;
    r->param = param;
    r->enabled = true;
}

void fault_disable_all(FaultEngine* fe) {
    for(uint8_t i = 0; i < fe->rule_count; i++) fe->rules[i].enabled = false;
}

bool fault_active(const FaultEngine* fe) {
    for(uint8_t i = 0; i < fe->rule_count; i++) {
        if(fe->rules[i].enabled) return true;
    }
    return false;
}

FaultCtx fault_before_tx(FaultEngine* fe, uint32_t now_ms) {
    FaultCtx ctx = {0};
    for(uint8_t i = 0; i < fe->rule_count; i++) {
        FaultRule* r = &fe->rules[i];
        if(!r->enabled) continue;

        bool fire;
        switch(r->mode) {
            case FAULT_ONCE:
            case FAULT_PERSIST:
                fire = true;
                break;
            case FAULT_PERIODIC:
                fire = (now_ms - r->last_fire) >= r->param;
                break;
            case FAULT_PROB:
                fire = (sim_prng(&fe->rng) % 100) < r->param;
                break;
            default:
                fire = false;
        }
        if(!fire) continue;

        r->last_fire = now_ms;
        r->fired++;
        if(r->mode == FAULT_ONCE) r->enabled = false;

        switch(r->action) {
            case FAULT_DROP: ctx.drop = true; break;
            case FAULT_NODATA: ctx.nodata = true; break;
            case FAULT_CANERROR: ctx.canerror = true; break;
            case FAULT_ECHO: ctx.echo = true; break;
            case FAULT_MANGLE: ctx.mangle = true; break;
            case FAULT_FRAGMENT: ctx.fragment = true; break;
            case FAULT_DELAY: ctx.delay_ms = r->param; break;
            case FAULT_TRUNCATE: ctx.truncate_bytes = (uint8_t)r->param; break;
        }
    }
    return ctx;
}