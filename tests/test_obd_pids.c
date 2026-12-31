#include "obd/obd_pids.h"
#include <assert.h>
#include <string.h>

static void enc(uint8_t pid, const VehicleState* st, uint8_t* out, uint8_t* len) {
    assert(obd_pid_encode(pid, st, out, len));
}

int test_obd_pids(void) {
    VehicleState st;
    memset(&st, 0, sizeof(st));
    uint8_t out[8], len;

    // RPM (0C): A = rpm/4, B = (rpm%4)*64
    st.rpm = 800;
    enc(0x0C, &st, out, &len);
    assert(len == 2 && out[0] == 200 && out[1] == 0);
    st.rpm = 801; // B = (801%4)*64 = 64
    enc(0x0C, &st, out, &len);
    assert(out[0] == 200 && out[1] == 64);

    // Coolant (05): A = raw - 40
    st.coolant_raw = 90;
    enc(0x05, &st, out, &len);
    assert(len == 1 && out[0] == 50);
    st.coolant_raw = 255; // saturation boundary -> 215
    enc(0x05, &st, out, &len);
    assert(out[0] == 215);

    // Speed (0D): A = raw
    st.speed_kmh = 60;
    enc(0x0D, &st, out, &len);
    assert(len == 1 && out[0] == 60);

    // MAF (10): A = raw/100 (floor)
    st.maf_raw = 3250;
    enc(0x10, &st, out, &len);
    assert(len == 1 && out[0] == 32);

    // Throttle (11): A = raw*100/255
    st.throttle_raw = 128;
    enc(0x11, &st, out, &len);
    assert(len == 1 && out[0] == 50);
    st.throttle_raw = 255; // -> 100
    enc(0x11, &st, out, &len);
    assert(out[0] == 100);

    // Voltage (42): 2-byte mV, V = raw/1000
    st.voltage_mv = 12600; // 0x3138
    enc(0x42, &st, out, &len);
    assert(len == 2 && out[0] == 0x31 && out[1] == 0x38);
    assert((unsigned)((out[0] << 8) | out[1]) / 1000 == 12);

    // Unknown pid returns false
    assert(!obd_pid_encode(0x7E, &st, out, &len));

    // Bitmap matches the registry: bit (pid-1) set for supported pids <= 0x20
    size_t n;
    const ObdPidDef* regs = obd_pid_registry(&n);
    uint8_t bmp[4] = {0};
    obd_pid_bitmap(bmp, regs, n);
    uint32_t b = (uint32_t)bmp[0] | ((uint32_t)bmp[1] << 8) | ((uint32_t)bmp[2] << 16) |
                 ((uint32_t)bmp[3] << 24);
    assert(b & (1u << (0x0C - 1))); // 0C supported
    assert(b & (1u << (0x05 - 1))); // 05 supported
    assert(!(b & (1u << (0x02 - 1)))); // 02 not supported
    assert(b & (1u << (0x20 - 1))); // 20 supported (top bit of this bitmap)

    return 0;
}