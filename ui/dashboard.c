#include "dashboard.h"

#include <stdio.h>
#include <gui/canvas.h>

#include "../obdsim.h"

static void dashboard_draw(Canvas* c, void* model) {
    ObdsimApp* app = *(ObdsimApp**)model;
    canvas_clear(c);
    canvas_set_font(c, FontPrimary);
    canvas_draw_str(c, 2, 9, app->dash_page ? "OBDsim stats" : "OBDsim");
    canvas_set_font(c, FontSecondary);

    char buf[32];
    if(app->dash_page) {
        snprintf(buf, sizeof(buf), "req %u rx %u tx %u", (unsigned)app->req_count,
                 (unsigned)app->comm.rx_count, (unsigned)app->comm.tx_count);
        canvas_draw_str(c, 2, 20, buf);
        snprintf(buf, sizeof(buf), "faults %u ov %u", (unsigned)app->comm.faults,
                 (unsigned)app->comm.overflows);
        canvas_draw_str(c, 2, 30, buf);
        if(app->replay_on) {
            snprintf(buf, sizeof(buf), "replay %u%%", (unsigned)replay_progress(&app->replay));
            canvas_draw_str(c, 2, 48, buf);
        }
        canvas_draw_str(c, 2, 56, "OK: comm log");
        return;
    }

    canvas_draw_str(c, 2, 20,
                    app->svc && obdsim_svc_is_subscribed(app->svc) ? "BLE: subscribed"
                                                                   : "BLE: waiting");
    snprintf(buf, sizeof(buf), "SCEN %s %us", scenario_name(app->scenario),
             (unsigned)(app->vstate.scene_ms / 1000));
    canvas_draw_str(c, 2, 28, buf);
    snprintf(buf, sizeof(buf), "ENG %s  FLT %s", app->vstate.engine_running ? "run" : "off",
             fault_active(&app->faults) ? "on" : "off");
    canvas_draw_str(c, 2, 36, buf);
    snprintf(buf, sizeof(buf), "RPM %u  SPD %u", app->vstate.rpm, app->vstate.speed_kmh);
    canvas_draw_str(c, 2, 44, buf);
    snprintf(buf, sizeof(buf), "ECT %d OIL %d CVT %d", app->vstate.coolant_raw - 40,
             app->vstate.oil_temp_raw - 40, app->vstate.cvt_temp_raw - 40);
    canvas_draw_str(c, 2, 52, buf);
    snprintf(
        buf, sizeof(buf), "BAT %u.%03uV", app->vstate.voltage_mv / 1000,
        app->vstate.voltage_mv % 1000);
    canvas_draw_str(c, 2, 60, buf);
}

View* dashboard_alloc(void) {
    View* v = view_alloc();
    view_allocate_model(v, ViewModelTypeLockFree, sizeof(ObdsimApp*));
    view_set_draw_callback(v, dashboard_draw);
    return v;
}