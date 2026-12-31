#include "obd/obd_dispatcher.h"
#include "obd/obd_dtc.h"
#include "simulation/vehicle.h"
#include <assert.h>
#include <string.h>

static bool has(const char* hay, const char* needle) {
    return strstr(hay, needle) != NULL;
}

int test_obd_dtc(void) {
    VehicleState st;
    vehicle_init(&st, &(VehicleConfig){.seed = 1});
    Elm327Config cfg;
    elm327_set_defaults(&cfg);
    cfg.echo = false;
    cfg.headers = false;
    cfg.spaces = true;

    char out[128];

    // Mode 03 stored DTCs
    obd_dtc_add(&st, 0x0101);
    ObdRequest r = {.mode = 0x03, .pid = 0x00, .rx_id = 0x7E8, .functional = false, .cfg = &cfg};
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "43 01 01 01"));

    // Mode 07 pending
    obd_dtc_add_pending(&st, 0x0202);
    r.mode = 0x07;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "47 01 02 02"));

    // Mode 0A permanent
    obd_dtc_add_perm(&st, 0x0303);
    r.mode = 0x0A;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "4A 01 03 03"));

    // Mode 04 clears everything
    r.mode = 0x04;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "44"));
    assert(st.dtc_count == 0 && st.pending_count == 0 && st.perm_count == 0);
    r.mode = 0x03;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "43 00"));

    // Mode 09 VIN
    r.mode = 0x09;
    r.pid = 0x02;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, obd_vin_get()));

    // VIN is configurable
    obd_vin_set("5ABCDEF0123456789");
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "5ABCDEF0123456789"));
    obd_vin_set("4S3BMCBLEA3A000001"); // restore

    // Mode 09 supported-PID discovery
    r.pid = 0x00;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "49 00"));

    return 0;
}