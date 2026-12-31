#include "storage/configuration.h"
#include "storage/profiles.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define TP "/tmp/obdsim_cfg_test.txt"

int test_config(void) {
    ObdsimConfig c;

    // Missing file -> defaults.
    remove(TP);
    obd_config_load(&c, TP);
    assert(!strcmp(c.name, "IOS-Vlink") && c.svc == 0xFFF0 && c.fault_enabled == 0);

    // Malformed file -> defaults.
    FILE* f = fopen(TP, "w");
    fputs("garbage\n=noeq\nsvc=\n", f);
    fclose(f);
    obd_config_load(&c, TP);
    assert(!strcmp(c.name, "IOS-Vlink") && c.svc == 0xFFF0);

    // Validation clamps out-of-range fields.
    obd_config_defaults(&c);
    c.scenario = 200;
    c.time_mult_idx = 99;
    obd_config_validate(&c);
    assert(c.scenario == SCEN_MANUAL && c.time_mult_idx == 0);

    // Round-trip.
    obd_config_defaults(&c);
    strcpy(c.name, "MyAdapt");
    c.scenario = SCEN_HIGHWAY;
    c.time_mult_idx = 3;
    c.seed = 99;
    assert(obd_config_save(&c, TP));
    ObdsimConfig d;
    obd_config_load(&d, TP);
    assert(!strcmp(d.name, "MyAdapt") && d.scenario == SCEN_HIGHWAY &&
           d.time_mult_idx == 3 && d.seed == 99);

    // Faults disabled after restart even if saved enabled.
    c.fault_enabled = 1;
    obd_config_save(&c, TP);
    obd_config_load(&d, TP);
    assert(d.fault_enabled == 0);

    // Profiles round-trip.
    obd_profiles_set_dir("/tmp");
    assert(obd_profile_save("prof1", &c));
    ObdsimConfig e;
    assert(obd_profile_load("prof1", &e));
    assert(!strcmp(e.name, "MyAdapt"));
    remove("/tmp/prof1.txt");

    remove(TP);
    return 0;
}