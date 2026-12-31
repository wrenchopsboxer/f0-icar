#include "profiles.h"

#include <stdio.h>
#include <string.h>

static char dir[64] = OBSDIM_CFG_DIR;

bool obd_profiles_set_dir(const char* d) {
    if(!d || !*d) return false;
    strncpy(dir, d, sizeof(dir) - 1);
    dir[sizeof(dir) - 1] = 0;
    return true;
}

static void profile_path(char* out, size_t cap, const char* name) {
    snprintf(out, cap, "%s/%s.txt", dir, name);
}

bool obd_profile_save(const char* name, const ObdsimConfig* c) {
    char path[96];
    profile_path(path, sizeof(path), name);
    return obd_config_save(c, path);
}

bool obd_profile_load(const char* name, ObdsimConfig* c) {
    char path[96];
    profile_path(path, sizeof(path), name);
    return obd_config_load(c, path);
}