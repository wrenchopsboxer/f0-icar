#include "menu.h"

#include <stdio.h>
#include <gui/canvas.h>

#include "../obdsim.h"
#include "../simulation/scenarios.h"

static void menu_draw(Canvas* c, void* ctx) {
    ObdsimApp* app = ctx;
    canvas_clear(c);
    canvas_set_font(c, FontPrimary);
    canvas_draw_str(c, 2, 9, "Quick settings");
    canvas_set_font(c, FontSecondary);

    char buf[32];
    snprintf(buf, sizeof(buf), "Scen: %s", scenario_name(app->scenario));
    canvas_draw_str(c, 2, 22, buf);
    snprintf(buf, sizeof(buf), "Time: x%u", obdsim_mult(app->time_mult_idx));
    canvas_draw_str(c, 2, 34, buf);
    canvas_draw_str(c, 2, 46, "OK: scen  Up/Dn: time");
    canvas_draw_str(c, 2, 56, "OK long: back");
}

View* menu_alloc(void) {
    View* v = view_alloc();
    view_set_draw_callback(v, menu_draw);
    return v;
}