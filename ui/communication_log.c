#include "communication_log.h"

#include <stdio.h>
#include <gui/canvas.h>

#include "../commlog.h"
#include "../obdsim.h"

static void commlog_draw(Canvas* c, void* model) {
    ObdsimApp* app = *(ObdsimApp**)model;
    CommLog* l = &app->comm;
    canvas_clear(c);
    canvas_set_font(c, FontPrimary);
    canvas_draw_str(c, 2, 9, "Comm log");
    canvas_set_font(c, FontSecondary);

    char buf[32];
    // Statistics line.
    snprintf(
        buf, sizeof(buf), "rx%u tx%u f%u ov%u", (unsigned)l->rx_count,
        (unsigned)l->tx_count, (unsigned)l->faults, (unsigned)l->overflows);
    canvas_draw_str(c, 2, 20, buf);
    snprintf(
        buf, sizeof(buf), "req/s %u max %ums", (unsigned)commlog_req_per_s(l, l->last_req_ms),
        (unsigned)l->latency_max_ms);
    canvas_draw_str(c, 2, 30, buf);

    // Most recent entries (newest last).
    uint8_t n = commlog_count(l);
    int y = 42;
    for(uint8_t i = (n > 3 ? n - 3 : 0); i < n && y <= 62; i++) {
        CommLogEntry e;
        if(!commlog_get(l, i, &e)) break;
        snprintf(buf, sizeof(buf), "%c %.*s", e.is_tx ? '>' : '<', (int)e.len, e.data);
        canvas_draw_str(c, 2, y, buf);
        y += 10;
    }
}

View* communication_log_alloc(void) {
    View* v = view_alloc();
    view_allocate_model(v, ViewModelTypeLockFree, sizeof(ObdsimApp*));
    view_set_draw_callback(v, commlog_draw);
    return v;
}