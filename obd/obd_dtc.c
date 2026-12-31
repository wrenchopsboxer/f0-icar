#include "obd_dtc.h"

#include <string.h>

static char vin[24] = "4S3BMCBLEA3A000001";

void obd_vin_set(const char* v) {
    if(v) {
        strncpy(vin, v, sizeof(vin) - 1);
        vin[sizeof(vin) - 1] = 0;
    }
}

const char* obd_vin_get(void) {
    return vin;
}

void obd_dtc_add(VehicleState* st, uint16_t dtc) {
    if(st->dtc_count < 8) st->dtcs[st->dtc_count++] = dtc;
}

void obd_dtc_add_pending(VehicleState* st, uint16_t dtc) {
    if(st->pending_count < 8) st->pending[st->pending_count++] = dtc;
}

void obd_dtc_add_perm(VehicleState* st, uint16_t dtc) {
    if(st->perm_count < 8) st->perm[st->perm_count++] = dtc;
}

void obd_dtc_clear(VehicleState* st) {
    st->dtc_count = 0;
    st->pending_count = 0;
    st->perm_count = 0;
    st->mil = false;
}

size_t obd_dtc_build(const VehicleState* st, uint8_t mode, uint8_t* out) {
    const uint8_t* count;
    const uint16_t* list;
    uint8_t resp;
    switch(mode) {
        case 0x03: resp = 0x43; count = &st->dtc_count; list = st->dtcs; break;
        case 0x07: resp = 0x47; count = &st->pending_count; list = st->pending; break;
        case 0x0A: resp = 0x4A; count = &st->perm_count; list = st->perm; break;
        default: return 0;
    }
    size_t n = 0;
    out[n++] = resp;
    out[n++] = *count;
    for(uint8_t i = 0; i < *count; i++) {
        out[n++] = (uint8_t)(list[i] >> 8);
        out[n++] = (uint8_t)(list[i] & 0xFF);
    }
    return n;
}