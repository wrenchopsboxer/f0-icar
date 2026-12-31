#include "simulation/fault_injection.h"
#include <assert.h>
#include <string.h>

int test_faults(void) {
    FaultEngine fe;
    fault_init(&fe, 42);

    // Each fault type fires.
    fault_add(&fe, FAULT_DROP, FAULT_PERSIST, 0);
    assert(fault_before_tx(&fe, 0).drop);

    fault_add(&fe, FAULT_NODATA, FAULT_PERSIST, 0);
    assert(fault_before_tx(&fe, 10).nodata);

    fault_add(&fe, FAULT_CANERROR, FAULT_PERSIST, 0);
    assert(fault_before_tx(&fe, 20).canerror);

    fault_add(&fe, FAULT_DELAY, FAULT_PERSIST, 50);
    assert(fault_before_tx(&fe, 30).delay_ms == 50);

    fault_add(&fe, FAULT_TRUNCATE, FAULT_PERSIST, 3);
    assert(fault_before_tx(&fe, 40).truncate_bytes == 3);

    fault_add(&fe, FAULT_ECHO, FAULT_PERSIST, 0);
    assert(fault_before_tx(&fe, 50).echo);

    fault_add(&fe, FAULT_MANGLE, FAULT_PERSIST, 0);
    assert(fault_before_tx(&fe, 60).mangle);

    fault_add(&fe, FAULT_FRAGMENT, FAULT_PERSIST, 0);
    assert(fault_before_tx(&fe, 70).fragment);

    // One-shot fires once then disables.
    fault_init(&fe, 42);
    fault_add(&fe, FAULT_DROP, FAULT_ONCE, 0);
    assert(fault_before_tx(&fe, 90).drop);
    assert(!fault_before_tx(&fe, 100).drop);

    // Periodic fires every param ms.
    fault_disable_all(&fe);
    fault_add(&fe, FAULT_DROP, FAULT_PERIODIC, 100);
    assert(fault_before_tx(&fe, 100).drop);
    assert(!fault_before_tx(&fe, 150).drop);
    assert(fault_before_tx(&fe, 200).drop);

    // Determinism under a fixed seed.
    FaultEngine a, b;
    fault_init(&a, 7);
    fault_init(&b, 7);
    fault_add(&a, FAULT_DROP, FAULT_PROB, 50);
    fault_add(&b, FAULT_DROP, FAULT_PROB, 50);
    for(uint32_t t = 0; t < 200; t += 10) {
        assert(fault_before_tx(&a, t).drop == fault_before_tx(&b, t).drop);
    }

    // Dashboard indicator + disable-all.
    fault_init(&fe, 1);
    assert(!fault_active(&fe));
    fault_add(&fe, FAULT_DROP, FAULT_PERSIST, 0);
    assert(fault_active(&fe));
    fault_disable_all(&fe);
    assert(!fault_active(&fe));
    FaultCtx c = fault_before_tx(&fe, 300);
    assert(!c.drop && !c.nodata && !c.canerror && !c.echo && !c.mangle && !c.fragment);

    return 0;
}