#include "menu.h"

#include <stdio.h>
#include <gui/canvas.h>

#include "../obdsim.h"
#include "../simulation/scenarios.h"

// Scenario list selector. Up/Down moves the cursor, OK applies, Left/Right
// adjusts the time multiplier, Back/long-OK returns to the dashboard.
static void menu_draw(Canvas* c, void* ctx) {
    ObdsimApp* app = ctx;
    canvas_clear(c);
    canvas_set_font(c, FontPrimary);
    canvas_draw_str(c, 2, 9, "Scenario");
    canvas_set_font(c, FontSecondary);

    // Window of 5 scenarios centred on the cursor.
    int start = app->menu_cursor - 2;
    if(start < 0) start = 0;
    if(start > SCEN_COUNT - 5) start = SCEN_COUNT - 5;
    if(start < 0) start = 0;
    int y = 20;
    for(int i = start; i < SCEN_COUNT && i < start + 5 && y <= 56; i++) {
        bool sel = (i == app->menu_cursor);
        if(sel) canvas_draw_str(c, 0, y, ">");
        canvas_draw_str(c, 8, y, scenario_name(i));
        y += 9;
    }

    char buf[32];
    snprintf(buf, sizeof(buf), "time x%u", obdsim_mult(app->time_mult_idx));
    canvas_draw_str(c, 2, 62, buf);
}

View* menu_alloc(void) {
    View* v = view_alloc();
    view_set_draw_callback(v, menu_draw);
    return v;
}