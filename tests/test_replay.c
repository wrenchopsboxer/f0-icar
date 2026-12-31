#include "simulation/replay.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char** lines;
    int n;
    int i;
} Src;

static bool src_read(void* ctx, char* buf, size_t cap) {
    Src* s = ctx;
    if(s->i >= s->n) return false;
    strncpy(buf, s->lines[s->i++], cap - 1);
    buf[cap - 1] = 0;
    return true;
}

static int restarts;
static void src_restart(void* ctx) {
    (void)ctx;
    restarts++;
}

int test_replay(void) {
    // Interpolation of continuous values.
    const char* rows[] = {"0,1000,0,60,0,3,12600,1,1", "1000,2000,10,70,50,9,13800,2,1"};
    Src s = {rows, 2, 0};
    Replay r;
    replay_init(&r, src_read, NULL, &s);
    ReplayRow o;
    replay_step(&r, 0, &o);
    assert(o.rpm == 1000);
    replay_step(&r, 500, &o);
    assert(o.rpm > 1400 && o.rpm < 1600);
    assert(o.gear == 1); // discrete holds

    // Malformed row skipped.
    const char* rows2[] = {"garbage", "0,1000,0,60,0,3,12600,1,1"};
    Src s2 = {rows2, 2, 0};
    Replay r2;
    replay_init(&r2, src_read, NULL, &s2);
    replay_step(&r2, 0, &o);
    assert(r2.rows_skipped == 1 && r2.rows_read == 1);

    // Missing columns take defaults.
    const char* rows3[] = {"0,1000"};
    Src s3 = {rows3, 1, 0};
    Replay r3;
    replay_init(&r3, src_read, NULL, &s3);
    replay_step(&r3, 0, &o);
    assert(o.rpm == 1000 && o.speed == 0 && o.engine_running == false);

    // Loop with restart.
    const char* rows4[] = {"0,1000,0,60,0,3,12600,1,1", "1000,2000,10,70,50,9,13800,2,1"};
    Src s4 = {rows4, 2, 0};
    Replay r4;
    replay_init(&r4, src_read, src_restart, &s4);
    replay_set_loop(&r4, true);
    replay_step(&r4, 0, &o);
    replay_step(&r4, 2000, &o);
    assert(restarts >= 1);

    // Memory bound: fixed-size struct regardless of stream length.
    assert(sizeof(Replay) < 512);

    // Speed multiplier scales playback time.
    const char* rows5[] = {"0,1000,0,60,0,3,12600,1,1", "1000,2000,10,70,50,9,13800,2,1"};
    Src s5 = {rows5, 2, 0};
    Replay r5;
    replay_init(&r5, src_read, NULL, &s5);
    replay_set_speed(&r5, 2.0f);
    replay_step(&r5, 0, &o);
    replay_step(&r5, 250, &o);
    assert(r5.pos_ms == 500);

    // Pause freezes position.
    replay_pause(&r5, true);
    uint32_t pos_before = r5.pos_ms;
    replay_step(&r5, 1000, &o);
    assert(r5.pos_ms == pos_before);

    return 0;
}