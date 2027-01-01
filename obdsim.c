#include "obdsim.h"

#include <furi.h>
#include <furi_hal_bt.h>
#include <gui/gui.h>
#include <gui/view.h>
#include <gui/view_dispatcher.h>
#include <input/input.h>
#include <storage/storage.h>
#include <string.h>
#include <stdlib.h>

#include "ble/ble_profile.h"
#include "ble/ble_service.h"
#include "elm327/elm327.h"
#include "elm327/elm327_commands.h"
#include "obd/obd_dispatcher.h"
#include "obd/obd_extended.h"
#include "ui/communication_log.h"
#include "ui/dashboard.h"
#include "ui/menu.h"

#define TAG "Obdsim"

#define OBSDIM_EXT_PATH APP_ASSETS_PATH("storage/pids/subaru_extended.conf")
#define OBSDIM_REPLAY_PATH APP_ASSETS_PATH("storage/recordings/example_drive.csv")

typedef struct {
    uint16_t len;
    uint8_t data[64];
} RxBuf;

// microSD-backed CSV line source for replay (streaming chunks, no full load).
#define RF_CHUNK 256
typedef struct {
    File* f;
    uint8_t buf[RF_CHUNK];
    uint16_t buflen;
    uint16_t bufpos;
} ReplayFile;

static bool replay_file_read(void* ctx, char* out, size_t cap) {
    ReplayFile* rf = ctx;
    size_t n = 0;
    for(;;) {
        if(rf->bufpos >= rf->buflen) {
            rf->buflen = storage_file_read(rf->f, rf->buf, RF_CHUNK);
            rf->bufpos = 0;
            if(rf->buflen == 0) break;
        }
        char c = rf->buf[rf->bufpos++];
        if(c == '\n') {
            if(n == 0) continue; // skip blank lines
            out[n] = 0;
            return true;
        }
        if(c != '\r' && n < cap - 1) out[n++] = c;
    }
    out[n] = 0;
    return n > 0; // trailing line without newline
}

static void replay_file_restart(void* ctx) {
    ReplayFile* rf = ctx;
    storage_file_seek(rf->f, 0, true);
}

static void flush_tx(ObdsimApp* app) {
    const uint8_t* p;
    uint8_t l;
    while(obdsim_transport_tx_pop(&app->transport, &p, &l)) {
        if(app->svc) obdsim_svc_notify(app->svc, p, l);
    }
}

static void on_cmd(const char* cmd, void* ctx) {
    ObdsimApp* app = ctx;
    app->req_count++;
    commlog_req(&app->comm, app->real_ms);
    commlog_add(&app->comm, app->real_ms, false, (const uint8_t*)cmd, strlen(cmd));
    app->comm.rx_count++;
    char out[256];
    bool is_obd = false;

    furi_mutex_acquire(app->vlock, FuriWaitForever);
    app->transport.elm.voltage_mv = app->vstate.voltage_mv;
    if(strncmp(cmd, "AT", 2) == 0) {
        furi_mutex_release(app->vlock);
        elm327_handle_at(&app->transport.elm, cmd, out, sizeof(out));
    } else {
        size_t n = strlen(cmd);
        is_obd = n == 4 || n == 6;
        if(is_obd) {
            for(size_t i = 0; i < n; i++) {
                char c = cmd[i];
                if(!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) is_obd = false;
            }
        }
        if(is_obd) {
            unsigned m = strtoul(cmd, NULL, 16);
            ObdRequest r = {
                .mode = (uint8_t)((m >> (n == 6 ? 16 : 8)) & 0xFF),
                .pid = (uint8_t)((m >> (n == 6 ? 8 : 0)) & 0xFF),
                .rid = (uint16_t)(m & 0xFFFF),
                .rx_id = 0x7E8,
                .functional = false,
                .cfg = &app->transport.elm.cfg,
            };
            // ATSH sets the transmit header; use it as the target ECU id.
            if(app->transport.elm.cfg.can_header[0]) {
                r.rx_id = (uint16_t)strtoul(app->transport.elm.cfg.can_header, NULL, 16);
            }
            if(!obd_dispatch(&r, &app->vstate, out, sizeof(out))) out[0] = 0;
        } else {
            furi_mutex_release(app->vlock);
            snprintf(out, sizeof(out), "?");
        }
        if(is_obd) furi_mutex_release(app->vlock);
    }

    // Fault injection (§10).
    FaultCtx fc = fault_before_tx(&app->faults, (uint32_t)app->sim_ms);
    if(fc.drop) {
        out[0] = 0;
    } else if(fc.nodata) {
        snprintf(out, sizeof(out), "NO DATA");
    } else if(fc.truncate_bytes && strlen(out) > fc.truncate_bytes) {
        out[fc.truncate_bytes] = 0;
    } else if(fc.mangle && strlen(out) > 2) {
        out[2] ^= 0xFF;
    }
    if(fc.drop || fc.nodata || fc.mangle || fc.truncate_bytes) commlog_fault(&app->comm);

    if(out[0]) {
        if(is_obd) { // ELM327 prompt
            size_t l = strlen(out);
            if(l + 1 < sizeof(out)) {
                out[l] = '>';
                out[l + 1] = 0;
            }
        }
        uint32_t t0 = furi_get_tick();
        if(!obdsim_transport_notify(&app->transport, (const uint8_t*)out, strlen(out))) {
            commlog_tx_fail(&app->comm);
        } else {
            commlog_latency(&app->comm, furi_get_tick() - t0);
            commlog_add(&app->comm, app->real_ms, true, (const uint8_t*)out, strlen(out));
            app->comm.tx_count++;
        }
    }
}

static int32_t worker(void* ctx) {
    ObdsimApp* app = ctx;
    for(;;) {
        RxBuf b;
        if(furi_message_queue_get(app->rxq, &b, FuriWaitForever) != FuriStatusOk) continue;
        if(!b.len) break;
        if(!app->running) continue;
        obdsim_transport_rx(&app->transport, b.data, b.len);
        flush_tx(app);
    }
    return 0;
}

static void ble_rx(const uint8_t* d, uint16_t n, void* ctx) {
    ObdsimApp* app = ctx;
    RxBuf b = {.len = n};
    if(!n || n > sizeof(b.data)) return;
    memcpy(b.data, d, n);
    // Never block the BLE callback: drop on a full queue.
    if(furi_message_queue_put(app->rxq, &b, 0) != FuriStatusOk)
        FURI_LOG_W(TAG, "RX queue full");
}

static void refresh_dashboard(void* ctx) {
    ObdsimApp* app = ctx;
    if(app->cur_view == 0) {
        view_get_model(app->dashboard);
        view_commit_model(app->dashboard, true);
    }
}

static void sim_cb(void* ctx) {
    ObdsimApp* app = ctx;
    app->sim_ticks++;
    app->real_ms += 100;

    // Propagate BLE subscription to the transport gate; on unsubscribe,
    // discard stale state and re-arm advertising.
    bool sub = app->svc && obdsim_svc_is_subscribed(app->svc);
    if(sub != app->was_sub) {
        app->was_sub = sub;
        obdsim_transport_set_subscribed(&app->transport, sub);
        if(!sub) {
            obdsim_transport_disconnect(&app->transport);
            furi_hal_bt_start_advertising();
        }
    }

    uint32_t dt = 100 * obdsim_mult(app->time_mult_idx);
    app->sim_ms += dt;

    furi_mutex_acquire(app->vlock, FuriWaitForever);
    if(app->replay_on) {
        ReplayRow rr;
        if(replay_step(&app->replay, dt, &rr)) {
            app->vstate.rpm = (uint16_t)rr.rpm;
            app->vstate.speed_kmh = (uint8_t)rr.speed;
            app->vstate.coolant_raw = (uint8_t)(rr.coolant_c + 40);
            app->vstate.throttle_raw = (uint8_t)(rr.throttle * 255 / 100);
            app->vstate.maf_raw = (uint16_t)(rr.maf * 100);
            app->vstate.voltage_mv = (uint16_t)rr.voltage_mv;
            app->vstate.gear = rr.gear;
            app->vstate.engine_running = rr.engine_running;
            app->vstate.ignition_on = rr.engine_running;
        } else {
            app->replay_on = false; // EOF
        }
    } else {
        scenario_apply(&app->vstate, app->scenario, app->sim_ms);
        vehicle_step(&app->vstate, dt);
    }
    furi_mutex_release(app->vlock);
}

static void faults_toggle(ObdsimApp* app) {
    if(app->cfg.fault_enabled) {
        fault_disable_all(&app->faults);
        app->cfg.fault_enabled = 0;
    } else {
        fault_init(&app->faults, app->cfg.seed);
        fault_add(&app->faults, FAULT_MANGLE, FAULT_PERSIST, 0);
        fault_add(&app->faults, FAULT_NODATA, FAULT_PERIODIC, 10000);
        app->cfg.fault_enabled = 1;
    }
}

static void replay_toggle(ObdsimApp* app) {
    if(app->replay_on) {
        app->replay_on = false;
        if(app->replay.ctx) {
            ReplayFile* rf = app->replay.ctx;
            storage_file_close(rf->f);
            storage_file_free(rf->f);
            free(rf);
            app->replay.ctx = NULL;
        }
        return;
    }
    ReplayFile* rf = calloc(1, sizeof(ReplayFile));
    if(!rf) return;
    rf->f = storage_file_alloc(app->storage);
    if(!storage_file_open(rf->f, OBSDIM_REPLAY_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
        storage_file_close(rf->f);
        storage_file_free(rf->f);
        free(rf);
        return;
    }
    replay_init(&app->replay, replay_file_read, replay_file_restart, rf);
    replay_set_loop(&app->replay, true);
    app->replay_on = true;
}

// Round-robin over the four screens: live -> stats -> menu -> comm log.
static void obdsim_cycle_view(ObdsimApp* app, int dir) {
    int idx = app->cur_view == 0 ? app->dash_page : (app->cur_view == 1 ? 2 : 3);
    idx = (idx + dir + 4) % 4;
    app->cur_view = idx <= 1 ? 0 : (idx == 2 ? 1 : 2);
    app->dash_page = idx & 1;
    view_dispatcher_switch_to_view(app->vd, app->cur_view);
}

static bool obdsim_input(InputEvent* e, void* ctx) {
    ObdsimApp* app = ctx;
    bool hold = e->type == InputTypePress || e->type == InputTypeRepeat;
    bool short_ = e->type == InputTypeShort;

    if(e->key == InputKeyBack && short_) {
        view_dispatcher_stop(app->vd);
        return true;
    }

    if(app->cur_view == 2) { // comm log: cycle scenes; Back exits above
        if((e->key == InputKeyRight || e->key == InputKeyLeft) && short_) {
            obdsim_cycle_view(app, e->key == InputKeyRight ? 1 : -1);
            return true;
        }
        return false;
    }

    if(app->cur_view == 1) { // scenario list + faults + replay
        if(e->key == InputKeyUp && hold) {
            if(app->menu_cursor) app->menu_cursor--;
            return true;
        }
        if(e->key == InputKeyDown && hold) {
            if(app->menu_cursor + 1 < SCEN_COUNT + 2) app->menu_cursor++;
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
            if(app->menu_cursor < SCEN_COUNT) {
                app->scenario = (ScenarioId)app->menu_cursor;
            } else if(app->menu_cursor == SCEN_COUNT) {
                faults_toggle(app);
            } else {
                replay_toggle(app);
            }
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
            furi_mutex_acquire(app->vlock, FuriWaitForever);
            app->vstate.engine_running = !app->vstate.engine_running;
            furi_mutex_release(app->vlock);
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
            furi_mutex_acquire(app->vlock, FuriWaitForever);
            if(app->vstate.accelerator_raw < 255) app->vstate.accelerator_raw += 10;
            furi_mutex_release(app->vlock);
            return true;
        }
        if(e->key == InputKeyDown && hold) {
            furi_mutex_acquire(app->vlock, FuriWaitForever);
            if(app->vstate.accelerator_raw >= 10) app->vstate.accelerator_raw -= 10;
            furi_mutex_release(app->vlock);
            return true;
        }
    }
    if((e->key == InputKeyLeft || e->key == InputKeyRight) && short_) {
        obdsim_cycle_view(app, e->key == InputKeyRight ? 1 : -1);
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
    fault_init(&app->faults, app->cfg.seed);
    app->vlock = furi_mutex_alloc(FuriMutexTypeNormal);
    obd_ext_load(OBSDIM_EXT_PATH); // raw-map fallback if missing

    app->storage = furi_record_open(RECORD_STORAGE);

    app->rxq = furi_message_queue_alloc(16, sizeof(RxBuf));
    app->worker = furi_thread_alloc();
    furi_thread_set_name(app->worker, "ObdsimWorker");
    furi_thread_set_stack_size(app->worker, 4096); // on_cmd + elm327_handle_at frames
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
    app->profile = bt_profile_start(app->bt, obdsim_profile, &app->cfg);
    app->svc = app->profile ? obdsim_profile_get_svc(app->profile) : NULL;
    if(!app->svc) FURI_LOG_E(TAG, "BLE service unavailable, running sim-only");
    if(app->svc) obdsim_svc_set_rx_cb(app->svc, ble_rx, app);
    furi_hal_bt_start_advertising();

    // GUI
    app->gui = furi_record_open(RECORD_GUI);
    app->vd = view_dispatcher_alloc();
    app->dashboard = dashboard_alloc();
    app->menu = menu_alloc();
    app->commlog = communication_log_alloc();
    // Draw callbacks receive the view model, not the context: hand them the app.
    *(ObdsimApp**)view_get_model(app->dashboard) = app;
    *(ObdsimApp**)view_get_model(app->menu) = app;
    *(ObdsimApp**)view_get_model(app->commlog) = app;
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
    view_dispatcher_set_event_callback_context(app->vd, app);
    view_dispatcher_set_tick_event_callback(app->vd, refresh_dashboard, furi_ms_to_ticks(200));
    view_dispatcher_run(app->vd);

    // teardown: stop BLE first so no callback can touch the queue we free.
    app->running = false;
    if(app->svc) obdsim_svc_set_rx_cb(app->svc, NULL, NULL);
    furi_hal_bt_stop_advertising();
    RxBuf wake = {0};
    furi_message_queue_put(app->rxq, &wake, FuriWaitForever);
    furi_thread_join(app->worker);
    furi_thread_free(app->worker);
    furi_timer_stop(app->sim_timer);
    furi_timer_free(app->sim_timer);
    furi_message_queue_free(app->rxq);

    if(app->replay_on) app->replay_on = false;
    if(app->replay.ctx) {
        ReplayFile* rf = app->replay.ctx;
        storage_file_close(rf->f);
        storage_file_free(rf->f);
        free(rf);
    }
    furi_record_close(RECORD_STORAGE);
    furi_mutex_free(app->vlock);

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