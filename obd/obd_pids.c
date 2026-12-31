#include "obd_pids.h"

#include <string.h>

static void w1(uint8_t* out, uint8_t* len, uint8_t v) {
    out[0] = v;
    *len = 1;
}

static void w2(uint8_t* out, uint8_t* len, uint16_t v) {
    out[0] = (uint8_t)(v >> 8);
    out[1] = (uint8_t)(v & 0xFF);
    *len = 2;
}

static void w4(uint8_t* out, uint8_t* len, uint32_t v) {
    out[0] = (uint8_t)(v >> 24);
    out[1] = (uint8_t)(v >> 16);
    out[2] = (uint8_t)(v >> 8);
    out[3] = (uint8_t)(v & 0xFF);
    *len = 4;
}

// --- Mode 01 encoders (SAE J1979 formulas) ---

static void enc_00(const VehicleState* st, uint8_t* out, uint8_t* len) {
    (void)st;
    uint32_t b = 0;
    size_t n;
    const ObdPidDef* regs = obd_pid_registry(&n);
    for(size_t i = 0; i < n; i++) {
        if(regs[i].pid >= 0x01 && regs[i].pid <= 0x20) b |= (1u << (regs[i].pid - 1));
    }
    w4(out, len, b);
}

static void enc_01(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w4(out, len, ((uint32_t)st->monitor_status << 16) | (st->mil ? (0x80u << 24) : 0));
}

static void enc_03(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, st->fuel_system);
}

static void enc_04(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)((unsigned)st->load_raw * 100 / 255));
}

static void enc_05(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)(st->coolant_raw - 40));
}

static void enc_06(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)((unsigned)st->fuel_trim_b1 * 100 / 128 - 100 + 256) % 256);
}

static void enc_07(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)((unsigned)st->fuel_trim_b1_lt * 100 / 128 - 100 + 256) % 256);
}

static void enc_0B(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, st->map_raw);
}

static void enc_0C(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w2(out, len, (uint16_t)(st->rpm * 4)); // RPM = raw/4
}

static void enc_0D(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, st->speed_kmh);
}

static void enc_0E(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)(st->load_raw * 60 / 255)); // timing advance deg BTDC
}

static void enc_0F(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)(st->intake_temp_raw - 40));
}

static void enc_10(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w2(out, len, st->maf_raw); // g/s * 100
}

static void enc_11(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)((unsigned)st->throttle_raw * 100 / 255));
}

static void enc_1C(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, st->obd_std);
}

static void enc_1F(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w2(out, len, st->run_time_s);
}

static void enc_20(const VehicleState* st, uint8_t* out, uint8_t* len) {
    (void)st;
    uint32_t b = 0;
    size_t n;
    const ObdPidDef* regs = obd_pid_registry(&n);
    for(size_t i = 0; i < n; i++) {
        if(regs[i].pid >= 0x21 && regs[i].pid <= 0x40) b |= (1u << (regs[i].pid - 0x21));
    }
    w4(out, len, b);
}

static void enc_21(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w2(out, len, st->distance_km);
}

static void enc_2F(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)((unsigned)st->fuel_level_raw * 100 / 255));
}

static void enc_31(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w2(out, len, st->clean_distance_km);
}

static void enc_33(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, st->baro_raw);
}

// Supported-PID bitmap for a 32-PID window [lo,hi].
static void enc_bitmap(uint8_t lo, uint8_t hi, uint8_t* out, uint8_t* len) {
    uint32_t b = 0;
    size_t n;
    const ObdPidDef* regs = obd_pid_registry(&n);
    for(size_t i = 0; i < n; i++) {
        if(regs[i].pid >= lo && regs[i].pid <= hi) b |= (1u << (regs[i].pid - lo));
    }
    w4(out, len, b);
}

static void enc_40(const VehicleState* st, uint8_t* out, uint8_t* len) {
    (void)st;
    enc_bitmap(0x41, 0x60, out, len);
}

static void enc_42(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w2(out, len, st->voltage_mv);
}

static void enc_43(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)((unsigned)st->load_raw * 100 / 255));
}

static void enc_44(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w2(out, len, st->fuel_air_raw);
}

static void enc_45(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)((unsigned)st->throttle_raw * 100 / 255));
}

static void enc_46(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)(st->air_temp_raw - 40));
}

static void enc_49(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)((unsigned)st->accelerator_raw * 100 / 255));
}

static void enc_4A(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)((unsigned)st->throttle_raw * 100 / 255));
}

static void enc_51(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, st->fuel_type);
}

static void enc_5C(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w1(out, len, (uint8_t)(st->oil_temp_raw - 40));
}

static void enc_5E(const VehicleState* st, uint8_t* out, uint8_t* len) {
    w2(out, len, st->fuel_rate_raw);
}

static void enc_60(const VehicleState* st, uint8_t* out, uint8_t* len) {
    (void)st;
    enc_bitmap(0x61, 0x80, out, len);
}

#define REG(p, fn) \
    { p, fn }

static const ObdPidDef obd_registry[] = {
    REG(0x00, enc_00), REG(0x01, enc_01), REG(0x03, enc_03), REG(0x04, enc_04),
    REG(0x05, enc_05), REG(0x06, enc_06), REG(0x07, enc_07), REG(0x0B, enc_0B),
    REG(0x0C, enc_0C), REG(0x0D, enc_0D), REG(0x0E, enc_0E), REG(0x0F, enc_0F),
    REG(0x10, enc_10), REG(0x11, enc_11), REG(0x1C, enc_1C), REG(0x1F, enc_1F),
    REG(0x20, enc_20), REG(0x21, enc_21), REG(0x2F, enc_2F), REG(0x31, enc_31),
    REG(0x33, enc_33), REG(0x40, enc_40), REG(0x42, enc_42), REG(0x43, enc_43),
    REG(0x44, enc_44), REG(0x45, enc_45), REG(0x46, enc_46), REG(0x49, enc_49),
    REG(0x4A, enc_4A), REG(0x51, enc_51), REG(0x5C, enc_5C), REG(0x5E, enc_5E),
    REG(0x60, enc_60),
};

const ObdPidDef* obd_pid_registry(size_t* n) {
    if(n) *n = sizeof(obd_registry) / sizeof(obd_registry[0]);
    return obd_registry;
}

void obd_pid_bitmap(uint8_t* bmp32, const ObdPidDef* regs, size_t n) {
    memset(bmp32, 0, 4);
    uint32_t b = 0;
    for(size_t i = 0; i < n; i++) {
        if(regs[i].pid >= 0x01 && regs[i].pid <= 0x20) b |= (1u << (regs[i].pid - 1));
    }
    bmp32[0] = (uint8_t)(b & 0xFF);
    bmp32[1] = (uint8_t)(b >> 8);
    bmp32[2] = (uint8_t)(b >> 16);
    bmp32[3] = (uint8_t)(b >> 24);
}

bool obd_pid_encode(uint8_t pid, const VehicleState* st, uint8_t* out, uint8_t* len) {
    size_t n;
    const ObdPidDef* regs = obd_pid_registry(&n);
    for(size_t i = 0; i < n; i++) {
        if(regs[i].pid == pid) {
            regs[i].encode(st, out, len);
            return true;
        }
    }
    return false;
}