#pragma once

#include <furi.h>
#include <gui/view_dispatcher.h>
#include <bt/bt_service/bt.h>

#include "ble/ble_profile.h"
#include "ble/ble_service.h"
#include "ble/ble_transport.h"
#include "simulation/vehicle.h"

typedef struct {
    Gui* gui;
    ViewDispatcher* vd;
    View* dashboard;
    View* menu;

    Bt* bt;
    FuriHalBleProfileBase* profile;
    ObdsimSvc* svc;

    ObdsimTransport transport;
    VehicleState vstate;

    FuriThread* worker;
    FuriMessageQueue* rxq;
    FuriTimer* sim_timer;
    volatile bool running;
    uint8_t cur_view; // 0 = dashboard, 1 = menu

    uint32_t req_count; // commands handled (for req/s)
    uint32_t sim_ticks; // 10 Hz sim ticks
} ObdsimApp;

int32_t obdsim_app(void* p);