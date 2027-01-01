#include "menu.h"

#include <stdio.h>
#include <gui/canvas.h>

#include "../obdsim.h"
#include "../simulation/scenarios.h"

// Scenario list selector plus fault/replay toggles. Up/Down moves the cursor,
// OK applies, Left/Right adjusts the time multiplier, Back returns to the
// dashboard.
#define MENU_ROWS (SCEN_COUNT + 2) // scenarios + faults + replay

static void menu_draw(Canvas* c, void* model) {
    ObdsimApp* app = *(ObdsimApp**)model;
    canvas_clear(c);
    canvas_set_font(c, FontPrimary);
    canvas_draw_str(c, 2, 9, "Menu");
    canvas_set_font(c, FontSecondary);

    // Window of 5 rows centred on the cursor.
    int start = app->menu_cursor - 2;
    if(start < 0) start = 0;
    if(start > MENU_ROWS - 5) start = MENU_ROWS - 5;
    if(start < 0) start = 0;
    int y = 20;
    char mbuf[32];
    for(int i = start; i < MENU_ROWS && i < start + 5 && y <= 56; i++) {
        bool sel = (i == app->menu_cursor);
        if(sel) canvas_draw_str(c, 0, y, ">");
        if(i < SCEN_COUNT) {
            canvas_draw_str(c, 8, y, scenario_name(i));
        } else if(i == SCEN_COUNT) {
            snprintf(mbuf, sizeof(mbuf), "Faults: %s", app->cfg.fault_enabled ? "on" : "off");
            canvas_draw_str(c, 8, y, mbuf);
        } else {
            snprintf(mbuf, sizeof(mbuf), "Replay: %s", app->replay_on ? "stop" : "start");
            canvas_draw_str(c, 8, y, mbuf);
        }
        y += 9;
    }

    char buf[32];
    snprintf(buf, sizeof(buf), "time x%u", obdsim_mult(app->time_mult_idx));
    canvas_draw_str(c, 2, 62, buf);
}

View* menu_alloc(void) {
    View* v = view_alloc();
    view_allocate_model(v, ViewModelTypeLockFree, sizeof(ObdsimApp*));
    view_set_draw_callback(v, menu_draw);
    return v;
}