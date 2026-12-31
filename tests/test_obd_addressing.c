#include "obd/obd_dispatcher.h"
#include "simulation/vehicle.h"
#include <assert.h>
#include <string.h>

static bool has(const char* hay, const char* needle) {
    return strstr(hay, needle) != NULL;
}

int test_obd_addressing(void) {
    VehicleState st;
    vehicle_init(&st, &(VehicleConfig){.seed = 1});
    Elm327Config cfg;
    elm327_set_defaults(&cfg);
    cfg.echo = false;
    cfg.headers = false;

    char out[128];

    // default ECU ids: physical 7E8 and functional 7DF both answer
    ObdRequest r = {.mode = 0x01, .pid = 0x0C, .rx_id = 0x7E8, .functional = false, .cfg = &cfg};
    assert(obd_dispatch(&r, &st, out, sizeof(out)) && has(out, "41 0C"));
    r.functional = true;
    r.rx_id = 0x7DF;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));

    // unknown ECU id is not answered
    r.functional = false;
    r.rx_id = 0x123;
    assert(!obd_dispatch(&r, &st, out, sizeof(out)));

    // configurable ECU ids
    ObdEcuConfig ecu = {.functional = 0x111, .physical = {0x456, 0, 0, 0, 0}};
    obd_set_ecu_config(&ecu);
    r.rx_id = 0x456;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    r.rx_id = 0x7E8; // no longer in the table
    assert(!obd_dispatch(&r, &st, out, sizeof(out)));
    // restore defaults
    obd_set_ecu_config(NULL);

    // ATCRA receive filter
    cfg.rx_filter = 0x7F0;
    r.rx_id = 0x7E8; // 0x7E8 & ~0x7F0 != 0 -> filtered
    assert(!obd_dispatch(&r, &st, out, sizeof(out)));
    cfg.rx_filter = 0x1FFFFFFFu;

    // ignition off -> ECU unavailable response
    st.ignition_on = false;
    r.rx_id = 0x7E8;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "NO DATA"));

    return 0;
}