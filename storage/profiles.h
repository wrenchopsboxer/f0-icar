#pragma once

#include "configuration.h"

// Named configuration profiles stored under a directory as <name>.txt.
bool obd_profiles_set_dir(const char* dir);
bool obd_profile_save(const char* name, const ObdsimConfig* c);
bool obd_profile_load(const char* name, ObdsimConfig* c);