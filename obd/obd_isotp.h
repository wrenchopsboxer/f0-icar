#pragma once

#include <stdint.h>
#include <stddef.h>

// ISO-TP single frame: PCI byte = length, then payload. Returns bytes written.
size_t obd_isotp_sf(const uint8_t* payload, uint8_t len, uint8_t* out);

// ISO-TP first frame: PCI = 0x10 | (total>>8), total&0xFF, then up to len
// payload bytes (len <= 6). Returns bytes written.
size_t obd_isotp_ff(const uint8_t* payload, uint8_t len, uint16_t total, uint8_t* out);