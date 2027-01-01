#include <stdio.h>

extern int test_elm327_parser(void);
extern int test_elm327_formatter(void);
extern int test_elm327_commands(void);
extern int test_obd_pids(void);
extern int test_obd_dispatcher(void);
extern int test_obd_addressing(void);
extern int test_obd_dtc(void);
extern int test_obd_extended(void);
extern int test_vehicle(void);
extern int test_ble_transport(void);
extern int test_vehicle_dynamic(void);
extern int test_scenarios(void);
extern int test_faults(void);
extern int test_commlog(void);
extern int test_config(void);
extern int test_replay(void);
extern int test_e2e_commands(void);
extern int test_e2e_scenes(void);
extern int test_scenes(void);

int main(void) {
    int r = 0;
    r |= test_elm327_parser();
    r |= test_elm327_formatter();
    r |= test_elm327_commands();
    r |= test_obd_pids();
    r |= test_obd_dispatcher();
    r |= test_obd_addressing();
    r |= test_obd_dtc();
    r |= test_obd_extended();
    r |= test_vehicle();
    r |= test_ble_transport();
    r |= test_vehicle_dynamic();
    r |= test_scenarios();
    r |= test_faults();
    r |= test_commlog();
    r |= test_config();
    r |= test_replay();
    r |= test_e2e_commands();
    r |= test_e2e_scenes();
    r |= test_scenes();
    if(r == 0) printf("all tests passed\n");
    return r ? 1 : 0;
}