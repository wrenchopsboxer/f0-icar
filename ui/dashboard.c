#include "dashboard.h"

#include <stdio.h>
#include <gui/canvas.h>

#include "../obdsim.h"

static void dashboard_draw(Canvas* c, void* ctx) {
    ObdsimApp* app = ctx;
    canvas_clear(c);
    canvas_set_font(c, FontPrimary);
    canvas_draw_str(c, 2, 9, "OBDsim");
    canvas_set_font(c, FontSecondary);

    canvas_draw_str(
        c, 2, 22, obdsim_svc_is_subscribed(app->svc) ? "BLE: subscribed" : "BLE: waiting");

    char buf[32];
    snprintf(buf, sizeof(buf), "RPM %u", app->vstate.rpm);
    canvas_draw_str(c, 2, 34, buf);
    snprintf(buf, sizeof(buf), "SPD %u km/h", app->vstate.speed_kmh);
    canvas_draw_str(c, 2, 44, buf);
    snprintf(buf, sizeof(buf), "ECT %d C", app->vstate.coolant_raw - 40);
    canvas_draw_str(c, 2, 54, buf);
    snprintf(
        buf, sizeof(buf), "BAT %u.%03u V", app->vstate.voltage_mv / 1000, app->vstate.voltage_mv % 1000);
    canvas_draw_str(c, 2, 64, buf);
}

View* dashboard_alloc(void) {
    View* v = view_alloc();
    view_set_draw_callback(v, dashboard_draw);
    return v;
}