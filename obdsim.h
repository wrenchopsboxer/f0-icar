#pragma once

#include <furi.h>
#include <gui/view_dispatcher.h>
#include <bt/bt_service/bt.h>

#include "ble/ble_profile.h"
#include "ble/ble_service.h"
#include "ble/ble_transport.h"
#include "commlog.h"
#include "simulation/fault_injection.h"
#include "simulation/replay.h"
#include "storage/configuration.h"
#include "simulation/scenarios.h"
#include "simulation/vehicle.h"

typedef struct {
    Gui* gui;
    ViewDispatcher* vd;
    View* dashboard;
    View* menu;
    View* commlog;

    Bt* bt;
    FuriHalBleProfileBase* profile;
    ObdsimSvc* svc;

    ObdsimTransport transport;
    VehicleState vstate;
    CommLog comm;
    ObdsimConfig cfg;
    FaultEngine faults;
    bool was_sub; // last known BLE subscription state

    FuriThread* worker;
    FuriMessageQueue* rxq;
    FuriTimer* sim_timer;
    FuriMutex* vlock; // guards vstate across worker/timer/GUI
    Storage* storage;
    volatile bool running;
    uint8_t cur_view; // 0 = dashboard, 1 = menu, 2 = comm log
    uint8_t dash_page; // dashboard page index
    uint8_t menu_cursor; // scenario list cursor
    uint8_t time_mult_idx; // index into obdsim time multipliers
    ScenarioId scenario; // active driving scenario
    ScenarioId scene_active; // scene already entered (avoids re-entering)
    uint64_t sim_ms; // accumulated simulation time
    uint32_t real_ms; // wall-clock ms (statistics window)
    Replay replay; // CSV trip replay
    bool replay_on;

    uint32_t req_count; // commands handled (for req/s)
    uint32_t sim_ticks; // 10 Hz sim ticks
} ObdsimApp;

int32_t obdsim_app(void* p);

// Simulation time multipliers (affect vehicle sim time only).
#define OBSDIM_MULT_COUNT 6
static const uint16_t OBSDIM_MULTS[OBSDIM_MULT_COUNT] = {1, 2, 5, 10, 30, 60};
static inline uint16_t obdsim_mult(uint8_t i) {
    return OBSDIM_MULTS[i % OBSDIM_MULT_COUNT];
}