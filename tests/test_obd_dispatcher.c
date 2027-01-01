#include "obd/obd_dispatcher.h"
#include "obd/obd_extended.h"
#include "obd/obd_isotp.h"
#include "simulation/vehicle.h"
#include <assert.h>
#include <string.h>

static bool has(const char* hay, const char* needle) {
    return strstr(hay, needle) != NULL;
}

int test_obd_dispatcher(void) {
    VehicleState st;
    memset(&st, 0, sizeof(st));
    st.rpm = 800;
    st.ignition_on = true;
    Elm327Config cfg;
    elm327_set_defaults(&cfg);
    cfg.echo = false;
    cfg.headers = false;
    cfg.spaces = true;
    cfg.linefeed_crlf = true;

    char out[128];

    // Mode 01 physical: rpm pid 0C -> "41 0C" + rpm bytes
    ObdRequest r = {.mode = 0x01, .pid = 0x0C, .rx_id = 0x7E8, .functional = false, .cfg = &cfg};
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "41 0C"));

    // Functional addressing of Mode 01 is answered
    r.functional = true;
    r.rx_id = 0x7DF;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));

    // Functional addressing of an unsupported mode is not answered
    r.mode = 0x09;
    assert(!obd_dispatch(&r, &st, out, sizeof(out)));

    // Unsupported PID -> NO DATA
    r.functional = false;
    r.mode = 0x01;
    r.pid = 0x7E;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "NO DATA"));

    // ATCRA receive filter rejects a non-matching rx id
    cfg.rx_filter = 0x7F0;
    r.pid = 0x0C;
    r.rx_id = 0x7E8; // 0x7E8 & ~0x7F0 = 0x008 != 0 -> filtered
    assert(!obd_dispatch(&r, &st, out, sizeof(out)));
    r.rx_id = 0x7E0; // 0x7E0 & ~0x7F0 = 0 -> passes
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    cfg.rx_filter = 0x1FFFFFFFu;

    // ATH header formatting prepends the rx id
    cfg.headers = true;
    r.rx_id = 0x7E8;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "7E8"));
    cfg.headers = false;

    // ISO-TP single frame
    uint8_t pay[4] = {0x41, 0x0C, 0x03, 0xE8};
    uint8_t frame[8];
    size_t n = obd_isotp_sf(pay, 4, frame);
    assert(n == 5 && frame[0] == 0x04);
    assert(memcmp(frame + 1, pay, 4) == 0);

    // ISO-TP first frame
    n = obd_isotp_ff(pay, 4, 12, frame);
    assert(n == 6 && frame[0] == 0x10 && frame[1] == 12);
    assert(memcmp(frame + 2, pay, 4) == 0);

    // Mode 22 extended PID from the config table (61858 = oil temp, field 6)
    assert(obd_ext_load("storage/pids/subaru_extended.conf"));
    st.oil_temp_raw = 130; // 90 C
    r.mode = 0x22;
    r.rid = 61858;
    r.pid = 0;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "62 F1 A2 00 5A")); // 90 = 0x005A
    // Unknown RID -> NO DATA
    r.rid = 0x1234;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(has(out, "NO DATA"));

    // Tamagochi switches from standard polling to the simulated TCM.
    r.rx_id = 0x7A3;
    r.rid = 0x10D2;
    cfg.rx_filter = 0x7AB;
    cfg.headers = true;
    cfg.spaces = false;
    cfg.linefeed_crlf = false;
    st.cvt_temp_raw = 70 + 40;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(strcmp(out, "7AB046210D278\n") == 0);
    cfg.spaces = true;
    st.cvt_temp_raw = 125 + 40;
    assert(obd_dispatch(&r, &st, out, sizeof(out)));
    assert(strcmp(out, "7AB 04 62 10 D2 AF\n") == 0);
    cfg.rx_filter = 0x7E9;
    assert(!obd_dispatch(&r, &st, out, sizeof(out)));
    cfg.rx_filter = 0x7AB;
    r.rid = 0x1234;
    assert(!obd_dispatch(&r, &st, out, sizeof(out)));
    return 0;
}