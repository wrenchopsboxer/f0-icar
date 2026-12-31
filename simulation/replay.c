#include "replay.h"

#include <stdlib.h>
#include <string.h>

// Read the next comma field into out; advances *p. False when none remain.
static bool next_field(char** p, char* out, size_t cap) {
    char* s = *p;
    if(!s) return false;
    char* c = strchr(s, ',');
    size_t n = c ? (size_t)(c - s) : strlen(s);
    if(n >= cap) n = cap - 1;
    memcpy(out, s, n);
    out[n] = 0;
    *p = c ? c + 1 : NULL;
    return true;
}

static float field_float(char** p, float def) {
    char f[32];
    if(!next_field(p, f, sizeof(f)) || f[0] == 0) return def;
    char* end;
    float v = strtof(f, &end);
    return (end == f) ? def : v;
}

static int field_int(char** p, int def) {
    char f[32];
    if(!next_field(p, f, sizeof(f)) || f[0] == 0) return def;
    char* end;
    long v = strtol(f, &end, 10);
    return (end == f) ? def : (int)v;
}

// Parse one CSV line: t_ms,rpm,speed,coolant,throttle,maf,voltage,gear,engine.
// Missing/non-numeric trailing columns take defaults; a bad t_ms skips the row.
static bool parse_row(char* line, ReplayRow* r) {
    char* p = line;
    char f[32];
    memset(r, 0, sizeof(*r));
    if(!next_field(&p, f, sizeof(f)) || f[0] == 0) return false;
    char* end;
    r->t_ms = (uint32_t)strtoul(f, &end, 10);
    if(end == f) return false; // malformed timestamp -> skip
    r->rpm = field_float(&p, 0);
    r->speed = field_float(&p, 0);
    r->coolant_c = field_float(&p, 0);
    r->throttle = field_float(&p, 0);
    r->maf = field_float(&p, 0);
    r->voltage_mv = field_float(&p, 0);
    r->gear = (uint8_t)field_int(&p, 0);
    r->engine_running = field_int(&p, 0) != 0;
    return true;
}

static ReplayRow lerp(const ReplayRow* a, const ReplayRow* b, float f) {
    ReplayRow o;
    o.t_ms = a->t_ms;
    o.rpm = a->rpm + (b->rpm - a->rpm) * f;
    o.speed = a->speed + (b->speed - a->speed) * f;
    o.coolant_c = a->coolant_c + (b->coolant_c - a->coolant_c) * f;
    o.throttle = a->throttle + (b->throttle - a->throttle) * f;
    o.maf = a->maf + (b->maf - a->maf) * f;
    o.voltage_mv = a->voltage_mv + (b->voltage_mv - a->voltage_mv) * f;
    o.gear = a->gear; // discrete holds
    o.engine_running = a->engine_running;
    return o;
}

void replay_init(Replay* r, ReplayReadLine read, ReplayRestart restart, void* ctx) {
    memset(r, 0, sizeof(*r));
    r->read = read;
    r->restart = restart;
    r->ctx = ctx;
    r->speed = 1.0f;
}

void replay_set_loop(Replay* r, bool loop) {
    r->loop = loop;
}
void replay_set_speed(Replay* r, float speed) {
    r->speed = speed;
}
void replay_pause(Replay* r, bool paused) {
    r->paused = paused;
}

// Load the next valid row into out; skips malformed rows. False at EOF.
static bool load_row(Replay* r, ReplayRow* out) {
    char buf[REPLAY_LINE];
    while(r->read(r->ctx, buf, sizeof(buf))) {
        if(parse_row(buf, out)) {
            r->rows_read++;
            if(out->t_ms > r->last_t) r->last_t = out->t_ms;
            return true;
        }
        r->rows_skipped++;
    }
    r->eof = true;
    return false;
}

bool replay_step(Replay* r, uint32_t dt_ms, ReplayRow* out) {
    if(r->paused) {
        if(r->has_cur) {
            *out = r->cur;
            return true;
        }
        return false;
    }
    if(!r->has_cur) {
        if(!load_row(r, &r->cur)) return false;
        r->has_cur = true;
        r->pos_ms = r->cur.t_ms;
    }
    if(!r->has_next) {
        if(!load_row(r, &r->next)) {
            if(r->loop && r->restart) {
                r->restart(r->ctx);
                r->pos_ms = 0;
                r->has_cur = false;
                r->has_next = false;
                r->eof = false;
                return replay_step(r, 0, out);
            }
            *out = r->cur;
            return false;
        }
        r->has_next = true;
    }
    r->pos_ms += (uint32_t)(dt_ms * r->speed);
    while(r->has_next && r->pos_ms >= r->next.t_ms) {
        r->cur = r->next;
        r->has_next = false;
        if(!load_row(r, &r->next)) {
            if(r->loop && r->restart) {
                r->restart(r->ctx);
                r->pos_ms = 0;
                r->has_cur = false;
                r->has_next = false;
                r->eof = false;
                return replay_step(r, 0, out);
            }
            *out = r->cur;
            return false;
        }
        r->has_next = true;
    }
    float frac = 0;
    if(r->has_next && r->next.t_ms > r->cur.t_ms) {
        frac = (float)(r->pos_ms - r->cur.t_ms) / (float)(r->next.t_ms - r->cur.t_ms);
        if(frac < 0) frac = 0;
        if(frac > 1) frac = 1;
    }
    *out = lerp(&r->cur, &r->next, frac);
    return true;
}

uint32_t replay_progress(const Replay* r) {
    if(r->last_t == 0) return 0;
    uint32_t p = r->pos_ms * 100 / r->last_t;
    return p > 100 ? 100 : p;
}