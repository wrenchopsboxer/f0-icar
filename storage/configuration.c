#include "configuration.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Flipper's storage header exists only in the FAP SDK include path, so
// __has_include cleanly separates the on-device and native builds.
#if defined(__has_include)
#  if __has_include(<storage/storage.h>)
#    define OBSDIM_FLIPPER_STORAGE 1
#  endif
#endif

#ifdef OBSDIM_FLIPPER_STORAGE
#include <furi.h>
#include <storage/storage.h>
#endif

#define OBSDIM_MULT_MAX 6

void obd_config_defaults(ObdsimConfig* c) {
    memset(c, 0, sizeof(*c));
    strcpy(c->name, "IOS-Vlink");
    c->svc = 0xFFF0;
    c->notify = 0xFFF1;
    c->write = 0xFFF2;
    c->scenario = SCEN_MANUAL;
    c->time_mult_idx = 0;
    c->seed = 1;
    c->fault_enabled = 0;
}

bool obd_config_validate(ObdsimConfig* c) {
    if(!c->name[0]) strcpy(c->name, "IOS-Vlink");
    if(!c->svc) c->svc = 0xFFF0;
    if(!c->notify) c->notify = 0xFFF1;
    if(!c->write) c->write = 0xFFF2;
    if(c->scenario >= SCEN_COUNT) c->scenario = SCEN_MANUAL;
    if(c->time_mult_idx >= OBSDIM_MULT_MAX) c->time_mult_idx = 0;
    return true;
}

// Parse "key=value" lines from text into c (c already holds defaults).
static void obd_config_parse(ObdsimConfig* c, const char* text) {
    const char* p = text;
    while(*p) {
        const char* eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char line[64];
        if(len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = 0;
        char* eq = strchr(line, '=');
        if(eq) {
            *eq = 0;
            char* k = line;
            char* v = eq + 1;
            size_t n = strlen(v);
            while(n && (v[n - 1] == '\r' || v[n - 1] == ' ')) v[--n] = 0;
            if(!strcmp(k, "name")) {
                strncpy(c->name, v, sizeof(c->name) - 1);
            } else if(!strcmp(k, "svc")) {
                c->svc = (uint16_t)strtoul(v, NULL, 0);
            } else if(!strcmp(k, "notify")) {
                c->notify = (uint16_t)strtoul(v, NULL, 0);
            } else if(!strcmp(k, "write")) {
                c->write = (uint16_t)strtoul(v, NULL, 0);
            } else if(!strcmp(k, "scenario")) {
                c->scenario = (uint8_t)strtoul(v, NULL, 0);
            } else if(!strcmp(k, "time_mult")) {
                c->time_mult_idx = (uint8_t)strtoul(v, NULL, 0);
            } else if(!strcmp(k, "seed")) {
                c->seed = strtoul(v, NULL, 0);
            } else if(!strcmp(k, "fault")) {
                c->fault_enabled = (uint8_t)strtoul(v, NULL, 0);
            }
        }
        if(!eol) break;
        p = eol + 1;
    }
}

// Format c into buf as "key=value" lines. Returns bytes written.
static size_t obd_config_format(const ObdsimConfig* c, char* buf, size_t cap) {
    return snprintf(
        buf, cap, "name=%s\nsvc=%u\nnotify=%u\nwrite=%u\nscenario=%u\ntime_mult=%u\nseed=%lu\nfault=%u\n",
        c->name, c->svc, c->notify, c->write, c->scenario, c->time_mult_idx,
        (unsigned long)c->seed, c->fault_enabled);
}

#ifdef OBSDIM_FLIPPER_STORAGE
static bool io_read(const char* path, char* buf, size_t cap) {
    Storage* st = furi_record_open(RECORD_STORAGE);
    File* f = storage_file_alloc(st);
    bool ok = storage_file_open(f, path, FSAM_READ, FSOM_OPEN_EXISTING);
    if(ok) {
        size_t n = storage_file_read(f, buf, cap - 1);
        buf[n] = 0;
        ok = true;
    }
    storage_file_close(f);
    storage_file_free(f);
    furi_record_close(RECORD_STORAGE);
    return ok;
}
static bool io_write(const char* path, const char* buf) {
    // Ensure the parent directory exists (mkdir is one level).
    char dir[64];
    strncpy(dir, path, sizeof(dir) - 1);
    dir[sizeof(dir) - 1] = 0;
    Storage* st = furi_record_open(RECORD_STORAGE);
    char* slash = strrchr(dir, '/');
    if(slash) {
        *slash = 0;
        storage_simply_mkdir(st, dir);
    }
    File* f = storage_file_alloc(st);
    bool ok = storage_file_open(f, path, FSAM_WRITE, FSOM_CREATE_ALWAYS);
    if(ok) {
        storage_file_write(f, buf, strlen(buf));
        ok = true;
    }
    storage_file_close(f);
    storage_file_free(f);
    furi_record_close(RECORD_STORAGE);
    return ok;
}
#else
static bool io_read(const char* path, char* buf, size_t cap) {
    FILE* f = fopen(path, "r");
    if(!f) return false;
    size_t n = fread(buf, 1, cap - 1, f);
    buf[n] = 0;
    fclose(f);
    return true;
}
static bool io_write(const char* path, const char* buf) {
    FILE* f = fopen(path, "w");
    if(!f) return false;
    fwrite(buf, 1, strlen(buf), f);
    fclose(f);
    return true;
}
#endif

bool obd_config_load(ObdsimConfig* c, const char* path) {
    obd_config_defaults(c);
    char buf[256];
    if(io_read(path, buf, sizeof(buf))) obd_config_parse(c, buf);
    c->fault_enabled = 0; // faults always disabled after a restart
    obd_config_validate(c);
    return true;
}

bool obd_config_save(const ObdsimConfig* c, const char* path) {
    char buf[256];
    obd_config_format(c, buf, sizeof(buf));
    return io_write(path, buf);
}