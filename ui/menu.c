#include "menu.h"

#include <gui/canvas.h>

#include "../obdsim.h"

static void menu_draw(Canvas* c, void* ctx) {
    (void)ctx;
    canvas_clear(c);
    canvas_set_font(c, FontPrimary);
    canvas_draw_str(c, 2, 9, "OBDsim menu");
    canvas_set_font(c, FontSecondary);
    canvas_draw_str(c, 2, 22, "Scenario: (T12)");
    canvas_draw_str(c, 2, 34, "Back to dashboard");
}

View* menu_alloc(void) {
    View* v = view_alloc();
    view_set_draw_callback(v, menu_draw);
    return v;
}