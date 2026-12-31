#include "obd_extended.h"

#include <stdio.h>
#include <string.h>

static ObdExtPid table[OBD_EXT_MAX];
static size_t table_n;

// Raw request/response fallback pairs (id -> fixed response bytes).
typedef struct {
    uint16_t id;
    uint8_t len;
    uint8_t resp[8];
} ObdRawMap;

static const ObdRawMap raw_map[] = {
    {0xF190, 1, {0x01}}, // e.g. ECU software version placeholder
};

static uint32_t ext_value(const VehicleState* st, uint8_t f) {
    switch(f) {
        case EXT_F_RPM: return st->rpm;
        case EXT_F_SPEED: return st->speed_kmh;
        case EXT_F_COOLANT: return (uint32_t)(st->coolant_raw - 40);
        case EXT_F_MAF: return st->maf_raw / 100;
        case EXT_F_THROTTLE: return (uint32_t)st->throttle_raw * 100 / 255;
        case EXT_F_VOLTAGE: return st->voltage_mv;
        case EXT_F_OIL: return (uint32_t)(st->oil_temp_raw - 40);
        case EXT_F_FUEL: return (uint32_t)st->fuel_level_raw * 100 / 255;
        default: return 0;
    }
}

bool obd_ext_load(const char* path) {
    FILE* f = fopen(path, "r");
    if(!f) return false;
    table_n = 0;
    char line[128];
    while(fgets(line, sizeof(line), f)) {
        if(line[0] == '#' || line[0] == '\n') continue;
        unsigned id, length, ecu, field, synth;
        float scale;
        int offset;
        if(sscanf(line, "%u %f %d %u %u %u %u", &id, &scale, &offset, &length, &ecu, &field, &synth) != 7)
            continue;
        if(table_n >= OBD_EXT_MAX) break;
        table[table_n].id = (uint16_t)id;
        table[table_n].scale = scale;
        table[table_n].offset = offset;
        table[table_n].length = (uint8_t)length;
        table[table_n].ecu = (uint8_t)ecu;
        table[table_n].field = (uint8_t)field;
        table[table_n].synthetic = synth != 0;
        table_n++;
    }
    fclose(f);
    return true;
}

size_t obd_ext_count(void) {
    return table_n;
}

bool obd_ext_read(uint16_t id, const VehicleState* st, uint8_t* out, uint8_t* len) {
    for(size_t i = 0; i < table_n; i++) {
        if(table[i].id != id) continue;
        double v = ext_value(st, table[i].field) * table[i].scale + table[i].offset;
        if(v < 0) v = 0;
        uint32_t iv = (uint32_t)v;
        for(uint8_t b = 0; b < table[i].length; b++) {
            out[b] = (uint8_t)(iv >> (8 * (table[i].length - 1 - b)));
        }
        *len = table[i].length;
        return true;
    }
    return false;
}

bool obd_ext_raw(uint16_t id, uint8_t* resp, uint8_t* resp_len) {
    for(size_t i = 0; i < sizeof(raw_map) / sizeof(raw_map[0]); i++) {
        if(raw_map[i].id != id) continue;
        memcpy(resp, raw_map[i].resp, raw_map[i].len);
        *resp_len = raw_map[i].len;
        return true;
    }
    return false;
}