#include "obdsim.h"

#include <furi.h>
#include <furi_hal_bt.h>
#include <gui/gui.h>
#include <gui/view.h>
#include <gui/view_dispatcher.h>
#include <input/input.h>
#include <bt/bt_service/bt.h>
#include <string.h>

#include "ble/ble_profile.h"
#include "ble/ble_service.h"

#define TAG "Obdsim"

typedef struct {
    Gui* gui;
    ViewDispatcher* vd;
    View* view;
    Bt* bt;
    FuriHalBleProfileBase* profile;
    ObdsimSvc* svc;
    char rxline[128];
    uint16_t rxlen;
} ObdsimApp;

static bool has_sub_ci(const char* hay, const char* needle) {
    size_t hn = strlen(hay), nn = strlen(needle);
    if(nn > hn) return false;
    for(size_t i = 0; i + nn <= hn; i++) {
        size_t j;
        for(j = 0; j < nn; j++) {
            char a = hay[i + j], b = needle[j];
            if(a >= 'A' && a <= 'Z') a += 32;
            if(b >= 'A' && b <= 'Z') b += 32;
            if(a != b) break;
        }
        if(j == nn) return true;
    }
    return false;
}

static void obdsim_draw(Canvas* c, void* ctx) {
    ObdsimApp* app = ctx;
    canvas_clear(c);
    canvas_set_font(c, FontPrimary);
    canvas_draw_str(c, 2, 9, "OBDsim");
    canvas_set_font(c, FontSecondary);
    canvas_draw_str(c, 2, 22, "IOS-Vlink  svc FFF0");
    canvas_draw_str(
        c, 2, 34, obdsim_svc_is_subscribed(app->svc) ? "client: subscribed" : "client: waiting");
    canvas_draw_str(c, 2, 46, "ATZ / ATI -> notify");
}

static bool obdsim_input(InputEvent* e, void* ctx) {
    ObdsimApp* app = ctx;
    if(e->key == InputKeyBack && e->type == InputTypeShort) {
        view_dispatcher_stop(app->vd);
        return true;
    }
    return false;
}

static void obdsim_rx(const uint8_t* d, uint16_t n, void* ctx) {
    ObdsimApp* app = ctx;
    for(uint16_t i = 0; i < n; i++) {
        if(d[i] == '\r' || d[i] == '\n') {
            app->rxline[app->rxlen] = 0;
            if(has_sub_ci(app->rxline, "ATI") || has_sub_ci(app->rxline, "ATZ")) {
                const char* r = "ELM327 v2.3\r\n>";
                obdsim_svc_notify(app->svc, (const uint8_t*)r, strlen(r));
            }
            app->rxlen = 0;
        } else if(app->rxlen < sizeof(app->rxline) - 1) {
            app->rxline[app->rxlen++] = (char)d[i];
        }
    }
}

int32_t obdsim_app(void* p) {
    UNUSED(p);
    ObdsimApp* app = calloc(1, sizeof(ObdsimApp));

    app->bt = furi_record_open(RECORD_BT);
    bt_disconnect(app->bt);
    furi_delay_ms(200);
    app->profile = bt_profile_start(app->bt, obdsim_profile, NULL);
    if(!app->profile) {
        FURI_LOG_E(TAG, "profile start failed");
        bt_profile_restore_default(app->bt);
        furi_record_close(RECORD_BT);
        free(app);
        return -1;
    }
    app->svc = obdsim_profile_get_svc(app->profile);
    obdsim_svc_set_rx_cb(app->svc, obdsim_rx, app);
    furi_hal_bt_start_advertising();

    app->gui = furi_record_open(RECORD_GUI);
    app->vd = view_dispatcher_alloc();
    app->view = view_alloc();
    view_set_draw_callback(app->view, obdsim_draw);
    view_set_input_callback(app->view, obdsim_input);
    view_set_context(app->view, app);
    view_dispatcher_add_view(app->vd, 0, app->view);
    view_dispatcher_attach_to_gui(app->vd, app->gui, ViewDispatcherTypeFullscreen);
    view_dispatcher_switch_to_view(app->vd, 0);
    view_dispatcher_run(app->vd);

    obdsim_svc_set_rx_cb(app->svc, NULL, NULL);
    view_dispatcher_remove_view(app->vd, 0);
    view_free(app->view);
    view_dispatcher_free(app->vd);
    furi_record_close(RECORD_GUI);
    bt_profile_restore_default(app->bt);
    furi_record_close(RECORD_BT);
    free(app);
    return 0;
}
