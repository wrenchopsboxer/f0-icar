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

    // RPM (0C): raw = rpm*4
    st.rpm = 800;
    enc(0x0C, &st, out, &len);
    assert(len == 2 && out[0] == 0x0C && out[1] == 0x80);
    st.rpm = 801; // raw = 3204 = 0x0C84
    enc(0x0C, &st, out, &len);
    assert(out[0] == 0x0C && out[1] == 0x84);

    // Coolant (05): A = raw (field stores degC + 40)
    st.coolant_raw = 130; // 90 C
    enc(0x05, &st, out, &len);
    assert(len == 1 && out[0] == 130);
    st.coolant_raw = 255; // saturation boundary
    enc(0x05, &st, out, &len);
    assert(out[0] == 255);

    // Speed (0D): A = raw
    st.speed_kmh = 60;
    enc(0x0D, &st, out, &len);
    assert(len == 1 && out[0] == 60);

    // MAF (10): 2-byte raw = g/s*100
    st.maf_raw = 3250; // 0x0CB2
    enc(0x10, &st, out, &len);
    assert(len == 2 && out[0] == 0x0C && out[1] == 0xB2);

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

    // Timing advance (0E): load*60/255
    st.load_raw = 255;
    enc(0x0E, &st, out, &len);
    assert(len == 1 && out[0] == 60);

    // Accelerator pedal D (49): accelerator*100/255
    st.accelerator_raw = 255;
    enc(0x49, &st, out, &len);
    assert(len == 1 && out[0] == 100);

    // Supported-PID windows 40/60 come from the registry (w4 = big-endian)
    st.mil = true;
    enc(0x40, &st, out, &len);
    assert(len == 4);
    uint32_t b40 = ((uint32_t)out[0] << 24) | ((uint32_t)out[1] << 16) | ((uint32_t)out[2] << 8) |
                   out[3];
    assert(b40 & (1u << (0x42 - 0x41))); // 42 implemented -> bit set
    enc(0x60, &st, out, &len);
    assert(len == 4);
    uint32_t b60 = ((uint32_t)out[0] << 24) | ((uint32_t)out[1] << 16) | ((uint32_t)out[2] << 8) |
                   out[3];
    assert(b60 == 0); // no PIDs 61..80 implemented

    // MIL bit in Mode 01 status byte A
    enc(0x01, &st, out, &len);
    assert(len == 4 && (out[0] & 0x80));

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