#include "obdsim.h"

#include <furi.h>
#include <furi_hal_bt.h>
#include <gui/gui.h>
#include <gui/view.h>
#include <gui/view_dispatcher.h>
#include <input/input.h>
#include <string.h>
#include <stdlib.h>

#include "ble/ble_profile.h"
#include "ble/ble_service.h"
#include "elm327/elm327.h"
#include "elm327/elm327_commands.h"
#include "obd/obd_dispatcher.h"
#include "ui/communication_log.h"
#include "ui/dashboard.h"
#include "ui/menu.h"

#define TAG "Obdsim"

typedef struct {
    uint16_t len;
    uint8_t data[64];
} RxBuf;

static void flush_tx(ObdsimApp* app) {
    const uint8_t* p;
    uint8_t l;
    while(obdsim_transport_tx_pop(&app->transport, &p, &l)) {
        obdsim_svc_notify(app->svc, p, l);
    }
}

static void on_cmd(const char* cmd, void* ctx) {
    ObdsimApp* app = ctx;
    app->req_count++;
    commlog_req(&app->comm, (uint32_t)app->sim_ms);
    commlog_add(&app->comm, (uint32_t)app->sim_ms, false, (const uint8_t*)cmd, strlen(cmd));
    app->comm.rx_count++;
    char out[256];

    if(strncmp(cmd, "AT", 2) == 0) {
        elm327_handle_at(&app->transport.elm, cmd, out, sizeof(out));
    } else {
        size_t n = strlen(cmd);
        bool is_obd = n == 4;
        if(is_obd) {
            for(size_t i = 0; i < n; i++) {
                char c = cmd[i];
                if(!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) is_obd = false;
            }
        }
        if(is_obd) {
            unsigned m = strtoul(cmd, NULL, 16);
            ObdRequest r = {
                .mode = (uint8_t)((m >> 8) & 0xFF),
                .pid = (uint8_t)(m & 0xFF),
                .rx_id = 0x7E8,
                .functional = false,
                .cfg = &app->transport.elm.cfg,
            };
            if(!obd_dispatch(&r, &app->vstate, out, sizeof(out))) out[0] = 0;
        } else {
            snprintf(out, sizeof(out), "?");
        }
    }
    if(out[0]) {
        obdsim_transport_notify(&app->transport, (const uint8_t*)out, strlen(out));
        commlog_add(&app->comm, (uint32_t)app->sim_ms, true, (const uint8_t*)out, strlen(out));
        app->comm.tx_count++;
    }
}

static int32_t worker(void* ctx) {
    ObdsimApp* app = ctx;
    while(app->running) {
        RxBuf* b;
        furi_message_queue_get(app->rxq, (void**)&b, FuriWaitForever);
        obdsim_transport_rx(&app->transport, b->data, b->len);
        flush_tx(app);
        free(b);
    }
    return 0;
}

static void ble_rx(const uint8_t* d, uint16_t n, void* ctx) {
    ObdsimApp* app = ctx;
    RxBuf* b = malloc(sizeof(RxBuf));
    b->len = n > sizeof(b->data) ? sizeof(b->data) : n;
    memcpy(b->data, d, b->len);
    furi_message_queue_put(app->rxq, b, FuriWaitForever);
}

static void sim_cb(void* ctx) {
    ObdsimApp* app = ctx;
    app->sim_ticks++;
    uint32_t dt = 100 * obdsim_mult(app->time_mult_idx);
    app->sim_ms += dt;
    scenario_apply(&app->vstate, app->scenario, app->sim_ms);
    vehicle_step(&app->vstate, dt);
}

static bool obdsim_input(InputEvent* e, void* ctx) {
    ObdsimApp* app = ctx;
    bool hold = e->type == InputTypePress || e->type == InputTypeRepeat;
    bool short_ = e->type == InputTypeShort;

    if(e->key == InputKeyBack && short_) {
        if(app->cur_view != 0) { // any sub-view -> dashboard
            app->cur_view = 0;
            view_dispatcher_switch_to_view(app->vd, 0);
            return true;
        }
        view_dispatcher_stop(app->vd);
        return true;
    }

    if(app->cur_view == 2) return false; // comm log: Back handled above

    if(app->cur_view == 1) { // scenario list
        if(e->key == InputKeyUp && hold) {
            if(app->menu_cursor) app->menu_cursor--;
            return true;
        }
        if(e->key == InputKeyDown && hold) {
            if(app->menu_cursor + 1 < SCEN_COUNT) app->menu_cursor++;
            return true;
        }
        if(e->key == InputKeyLeft && short_) {
            if(app->time_mult_idx) app->time_mult_idx--;
            return true;
        }
        if(e->key == InputKeyRight && short_) {
            if(app->time_mult_idx + 1 < OBSDIM_MULT_COUNT) app->time_mult_idx++;
            return true;
        }
        if(e->key == InputKeyOk && (short_ || e->type == InputTypeLong)) {
            app->scenario = (ScenarioId)app->menu_cursor;
            app->cur_view = 0;
            view_dispatcher_switch_to_view(app->vd, 0);
            return true;
        }
        return false;
    }

    // dashboard
    if(e->key == InputKeyOk && short_) {
        if(app->dash_page) { // stats page -> comm log
            app->cur_view = 2;
            view_dispatcher_switch_to_view(app->vd, 2);
        } else {
            app->vstate.engine_running = !app->vstate.engine_running;
        }
        return true;
    }
    if(e->key == InputKeyOk && e->type == InputTypeLong) {
        app->menu_cursor = app->scenario;
        app->cur_view = 1;
        view_dispatcher_switch_to_view(app->vd, 1);
        return true;
    }
    if(app->dash_page == 0) {
        if(e->key == InputKeyUp && hold) {
            if(app->vstate.accelerator_raw < 255) app->vstate.accelerator_raw += 10;
            return true;
        }
        if(e->key == InputKeyDown && hold) {
            if(app->vstate.accelerator_raw >= 10) app->vstate.accelerator_raw -= 10;
            return true;
        }
    }
    if((e->key == InputKeyLeft || e->key == InputKeyRight) && short_) {
        app->dash_page = (app->dash_page + 1) % 2;
        return true;
    }
    return false;
}

int32_t obdsim_app(void* p) {
    UNUSED(p);
    ObdsimApp* app = calloc(1, sizeof(ObdsimApp));
    obd_config_load(&app->cfg, OBSDIM_CFG_PATH);
    app->scenario = app->cfg.scenario;
    app->time_mult_idx = app->cfg.time_mult_idx;

    obdsim_transport_init(&app->transport, 23);
    obdsim_transport_set_cmd_cb(&app->transport, on_cmd, app);
    vehicle_init(&app->vstate, &(VehicleConfig){.seed = app->cfg.seed});
    commlog_init(&app->comm);

    app->rxq = furi_message_queue_alloc(sizeof(RxBuf*), 16);
    app->worker = furi_thread_alloc();
    furi_thread_set_name(app->worker, "ObdsimWorker");
    furi_thread_set_callback(app->worker, worker);
    furi_thread_set_context(app->worker, app);
    app->running = true;
    furi_thread_start(app->worker);

    app->sim_timer = furi_timer_alloc(sim_cb, FuriTimerTypePeriodic, app);
    furi_timer_start(app->sim_timer, furi_ms_to_ticks(100));

    // BLE
    app->bt = furi_record_open(RECORD_BT);
    bt_disconnect(app->bt);
    furi_delay_ms(200);
    app->profile = bt_profile_start(app->bt, obdsim_profile, NULL);
    app->svc = obdsim_profile_get_svc(app->profile);
    obdsim_svc_set_rx_cb(app->svc, ble_rx, app);
    furi_hal_bt_start_advertising();

    // GUI
    app->gui = furi_record_open(RECORD_GUI);
    app->vd = view_dispatcher_alloc();
    app->dashboard = dashboard_alloc();
    app->menu = menu_alloc();
    app->commlog = communication_log_alloc();
    view_set_context(app->dashboard, app);
    view_set_context(app->menu, app);
    view_set_context(app->commlog, app);
    view_set_input_callback(app->dashboard, obdsim_input);
    view_set_input_callback(app->menu, obdsim_input);
    view_set_input_callback(app->commlog, obdsim_input);
    view_dispatcher_add_view(app->vd, 0, app->dashboard);
    view_dispatcher_add_view(app->vd, 1, app->menu);
    view_dispatcher_add_view(app->vd, 2, app->commlog);
    view_dispatcher_attach_to_gui(app->vd, app->gui, ViewDispatcherTypeFullscreen);
    view_dispatcher_switch_to_view(app->vd, 0);
    view_dispatcher_run(app->vd);

    // teardown
    app->running = false;
    RxBuf* wake = calloc(1, sizeof(RxBuf));
    furi_message_queue_put(app->rxq, wake, FuriWaitForever);
    furi_thread_join(app->worker);
    furi_thread_free(app->worker);
    furi_timer_stop(app->sim_timer);
    furi_timer_free(app->sim_timer);
    furi_message_queue_free(app->rxq);

    obdsim_svc_set_rx_cb(app->svc, NULL, NULL);
    view_dispatcher_remove_view(app->vd, 0);
    view_dispatcher_remove_view(app->vd, 1);
    view_dispatcher_remove_view(app->vd, 2);
    view_free(app->dashboard);
    view_free(app->menu);
    view_free(app->commlog);
    view_dispatcher_free(app->vd);
    furi_record_close(RECORD_GUI);
    bt_profile_restore_default(app->bt);
    furi_record_close(RECORD_BT);
    app->cfg.scenario = app->scenario;
    app->cfg.time_mult_idx = app->time_mult_idx;
    obd_config_save(&app->cfg, OBSDIM_CFG_PATH);
    free(app);
    return 0;
}