#include "obd_isotp.h"

size_t obd_isotp_sf(const uint8_t* payload, uint8_t len, uint8_t* out) {
    out[0] = len;
    for(uint8_t i = 0; i < len; i++) out[1 + i] = payload[i];
    return (size_t)1 + len;
}

size_t obd_isotp_ff(const uint8_t* payload, uint8_t len, uint16_t total, uint8_t* out) {
    if(len > 6) len = 6; // single-frame payload cap
    out[0] = (uint8_t)(0x10 | (total >> 8));
    out[1] = (uint8_t)(total & 0xFF);
    for(uint8_t i = 0; i < len; i++) out[2 + i] = payload[i];
    return (size_t)2 + len;
}