#include "obd/obd_extended.h"
#include "simulation/vehicle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int test_obd_extended(void) {
    VehicleState st;
    vehicle_init(&st, &(VehicleConfig){.seed = 1});
    st.rpm = 2000;
    st.coolant_raw = 129; // 89 C
    st.voltage_mv = 14000;

    // Config parse from the seed file.
    assert(obd_ext_load("storage/pids/subaru_extended.conf"));
    assert(obd_ext_count() == 4);

    // Scaling: id 60002 is voltage with scale 0.001 -> 14000 * 0.001 = 14.
    uint8_t out[8];
    uint8_t len;
    assert(obd_ext_read(60002, &st, out, &len));
    assert(len == 2);
    uint16_t v = (out[0] << 8) | out[1];
    assert(v == 14);

    // Unknown id -> false (caller emits NO DATA).
    assert(!obd_ext_read(0x1234, &st, out, &len));

    // Raw mapping fallback.
    uint8_t resp[8];
    uint8_t rlen;
    assert(obd_ext_raw(0xF190, resp, &rlen));
    assert(rlen == 1 && resp[0] == 0x01);
    assert(!obd_ext_raw(0x9999, resp, &rlen));

    return 0;
}