#include "transmission.h"

#include "engine.h"

void transmission_step(VehicleState* st, uint32_t dt_ms) {
    (void)dt_ms;
    // CVT ratio (x1000): ~2.5 at idle/launch down to ~0.5 at high cruise.
    uint16_t target;
    if(st->speed_kmh >= 100) {
        target = 500;
    } else if(st->speed_kmh >= 60) {
        target = 900;
    } else if(st->speed_kmh >= 30) {
        target = 1500;
    } else {
        target = 2500;
    }
    st->cvt_ratio_x1000 = sim_approach_u16(st->cvt_ratio_x1000, target, 1.0f, dt_ms / 1000.0f);
    st->gear = st->trans_position;
}