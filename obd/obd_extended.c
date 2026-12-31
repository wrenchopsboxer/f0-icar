#include "obd_extended.h"

#include <stdio.h>
#include <string.h>

// Flipper's storage header exists only in the FAP SDK include path, so
// __has_include cleanly separates the on-device and native builds (same
// pattern as storage/configuration.c).
#if defined(__has_include)
#  if __has_include(<storage/storage.h>)
#    define OBSDIM_FLIPPER_STORAGE 1
#  endif
#endif

#ifdef OBSDIM_FLIPPER_STORAGE
#include <furi.h>
#include <storage/storage.h>
#endif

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
        case EXT_F_COOLANT: {
            int c = st->coolant_raw - 40;
            return c < 0 ? 0 : (uint32_t)c;
        }
        case EXT_F_MAF: return st->maf_raw / 100;
        case EXT_F_THROTTLE: return (uint32_t)st->throttle_raw * 100 / 255;
        case EXT_F_VOLTAGE: return st->voltage_mv;
        case EXT_F_OIL: {
            int c = st->oil_temp_raw - 40;
            return c < 0 ? 0 : (uint32_t)c;
        }
        case EXT_F_FUEL: return (uint32_t)st->fuel_level_raw * 100 / 255;
        default: return 0;
    }
}

// Parse one config line: "id scale offset length ecu field synthetic".
static void ext_parse_line(const char* line) {
    if(line[0] == '#' || line[0] == '\n' || line[0] == 0) return;
    unsigned id, length, ecu, field, synth;
    float scale;
    int offset;
    if(sscanf(line, "%u %f %d %u %u %u %u", &id, &scale, &offset, &length, &ecu, &field, &synth) != 7)
        return;
    if(length == 0 || length > 4) return; // shift UB guard
    if(table_n >= OBD_EXT_MAX) return;
    table[table_n].id = (uint16_t)id;
    table[table_n].scale = scale;
    table[table_n].offset = offset;
    table[table_n].length = (uint8_t)length;
    table[table_n].ecu = (uint8_t)ecu;
    table[table_n].field = (uint8_t)field;
    table[table_n].synthetic = synth != 0;
    table_n++;
}

#ifdef OBSDIM_FLIPPER_STORAGE
static bool obd_ext_load_fap(const char* path) {
    Storage* st = furi_record_open(RECORD_STORAGE);
    File* f = storage_file_alloc(st);
    bool ok = storage_file_open(f, path, FSAM_READ, FSOM_OPEN_EXISTING);
    table_n = 0;
    if(ok) {
        char line[128];
        size_t n = 0;
        uint8_t buf[256];
        for(size_t r; (r = storage_file_read(f, buf, sizeof(buf))) > 0;) {
            for(size_t i = 0; i < r; i++) {
                char c = (char)buf[i];
                if(c == '\n' || n == sizeof(line) - 1) {
                    line[n] = 0;
                    ext_parse_line(line);
                    n = 0;
                } else {
                    line[n++] = c;
                }
            }
        }
        if(n) {
            line[n] = 0;
            ext_parse_line(line);
        }
    }
    storage_file_close(f);
    storage_file_free(f);
    furi_record_close(RECORD_STORAGE);
    return ok;
}
#endif

bool obd_ext_load(const char* path) {
#ifdef OBSDIM_FLIPPER_STORAGE
    return obd_ext_load_fap(path);
#else
    FILE* f = fopen(path, "r");
    if(!f) return false;
    table_n = 0;
    char line[128];
    while(fgets(line, sizeof(line), f)) ext_parse_line(line);
    fclose(f);
    return true;
#endif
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