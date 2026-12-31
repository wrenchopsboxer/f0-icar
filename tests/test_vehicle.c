#include "simulation/vehicle.h"
#include <assert.h>
#include <string.h>

int test_vehicle(void) {
    VehicleState st;
    VehicleConfig cfg = {.seed = 1234};
    memset(&st, 0xAA, sizeof(st)); // ensure init overwrites
    vehicle_init(&st, &cfg);

    // Warm-idle snapshot values
    assert(st.rpm == 750);
    assert(st.coolant_raw == 89 + 40);
    assert(st.speed_kmh == 0);
    assert(st.engine_running);
    assert(st.ignition_on);
    assert(!st.mil);
    assert(st.dtc_count == 0);

    // Correlated: running engine -> charging voltage above battery
    assert(st.charge_mv > st.voltage_mv);

    // Field presence: all §8 fields are reachable (compile-time via above)
    assert(sizeof(st) > 0);

    return 0;
}