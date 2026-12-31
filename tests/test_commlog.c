#include "commlog.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int test_commlog(void) {
    CommLog l;
    commlog_init(&l);

    // Counters increment.
    commlog_req(&l, 0);
    commlog_req(&l, 10);
    assert(l.req_count == 2);
    commlog_latency(&l, 5);
    commlog_latency(&l, 9);
    assert(l.latency_max_ms == 9 && l.latency_n == 2);
    commlog_fault(&l);
    commlog_tx_fail(&l);
    assert(l.faults == 1 && l.tx_failures == 1);

    // Ring overflow drops the oldest.
    uint8_t d[1];
    for(int i = 0; i < COMMLOG_MAX + 5; i++) {
        d[0] = (uint8_t)i;
        commlog_add(&l, (uint32_t)i, false, d, 1);
    }
    assert(commlog_count(&l) == COMMLOG_MAX);
    assert(l.overflows == 5);
    CommLogEntry e;
    assert(commlog_get(&l, 0, &e) && e.data[0] == 5); // oldest is now entry 5
    assert(commlog_get(&l, COMMLOG_MAX - 1, &e) && e.data[0] == COMMLOG_MAX + 4);

    // Pause stops adds.
    commlog_set_paused(&l, true);
    uint8_t p[1] = {99};
    commlog_add(&l, 1000, true, p, 1);
    assert(commlog_count(&l) == COMMLOG_MAX);

    // req/s.
    commlog_init(&l);
    commlog_req(&l, 0);
    commlog_req(&l, 500);
    commlog_req(&l, 1000);
    assert(commlog_req_per_s(&l, 1000) == 3);

    // Save format.
    commlog_init(&l);
    uint8_t a[2] = {1, 2};
    commlog_add(&l, 7, true, a, 2);
    char buf[128];
    size_t n = commlog_format(&l, buf, sizeof(buf));
    assert(n > 0 && strstr(buf, "7,>"));

    return 0;
}