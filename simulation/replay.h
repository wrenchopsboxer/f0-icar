#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define REPLAY_LINE 128

// One CSV sample. Continuous fields interpolate; gear/engine hold.
typedef struct {
    uint32_t t_ms;
    float rpm, speed, coolant_c, throttle, maf, voltage_mv;
    uint8_t gear;
    bool engine_running;
} ReplayRow;

// Line source: fills buf with the next CSV line (newline optional). False at EOF.
typedef bool (*ReplayReadLine)(void* ctx, char* buf, size_t cap);
// Optional: reset the source to the start (for loop).
typedef void (*ReplayRestart)(void* ctx);

typedef struct {
    ReplayReadLine read;
    ReplayRestart restart;
    void* ctx;
    ReplayRow cur, next, pending;
    bool has_cur, has_next;
    bool loop, paused, eof;
    float speed;     // playback multiplier
    uint32_t pos_ms; // current playback time
    uint32_t last_t; // last row timestamp (for progress)
    uint32_t rows_read, rows_skipped;
} Replay;

void replay_init(Replay* r, ReplayReadLine read, ReplayRestart restart, void* ctx);
void replay_set_loop(Replay* r, bool loop);
void replay_set_speed(Replay* r, float speed);
void replay_pause(Replay* r, bool paused);

// Advance playback by dt_ms of wall time (scaled by speed). Interpolates into
// out. Returns false when stopped (EOF without loop).
bool replay_step(Replay* r, uint32_t dt_ms, ReplayRow* out);

// Progress 0..100 based on playback position vs last row time.
uint32_t replay_progress(const Replay* r);