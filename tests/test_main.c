#include <stdio.h>

extern int test_elm327_parser(void);
extern int test_elm327_formatter(void);
extern int test_elm327_commands(void);
extern int test_obd_pids(void);
extern int test_obd_dispatcher(void);
extern int test_vehicle(void);
extern int test_ble_transport(void);
extern int test_vehicle_dynamic(void);

int main(void) {
    int r = 0;
    r |= test_elm327_parser();
    r |= test_elm327_formatter();
    r |= test_elm327_commands();
    r |= test_obd_pids();
    r |= test_obd_dispatcher();
    r |= test_vehicle();
    r |= test_ble_transport();
    r |= test_vehicle_dynamic();
    if(r == 0) printf("all tests passed\n");
    return r ? 1 : 0;
}