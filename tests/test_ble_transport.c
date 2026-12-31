#include "ble/ble_transport.h"
#include <assert.h>
#include <string.h>

static char last_cmd[64];
static void cmd_cb(const char* cmd, void* ctx) {
    (void)ctx;
    strcpy(last_cmd, cmd);
}

static void feed(ObdsimTransport* t, const char* s) {
    obdsim_transport_rx(t, (const uint8_t*)s, strlen(s));
}

int test_ble_transport(void) {
    ObdsimTransport t;
    obdsim_transport_init(&t, 23);
    obdsim_transport_set_cmd_cb(&t, cmd_cb, NULL);

    // fragmented command reassembly across writes
    feed(&t, "AT");
    last_cmd[0] = 0;
    feed(&t, "Z\r");
    assert(strcmp(last_cmd, "ATZ") == 0);

    // multiple commands in one write
    last_cmd[0] = 0;
    feed(&t, "ATI\rATZ\r");
    assert(strcmp(last_cmd, "ATZ") == 0); // last delivered

    // CRLF tolerated
    last_cmd[0] = 0;
    feed(&t, "ATRV\r\n");
    assert(strcmp(last_cmd, "ATRV") == 0);

    // unsubscribed notify suppressed
    obdsim_transport_set_subscribed(&t, false);
    const uint8_t big[50] = {0};
    assert(!obdsim_transport_notify(&t, big, sizeof(big)));
    assert(obdsim_transport_tx_count(&t) == 0);

    // subscribed notify fragments at min(20, mtu)
    obdsim_transport_set_subscribed(&t, true);
    assert(obdsim_transport_notify(&t, big, sizeof(big)));
    // mtu 23 -> chunk = min(20,23)=20 -> 20,20,10
    assert(obdsim_transport_tx_count(&t) == 3);
    const uint8_t* p;
    uint8_t l;
    obdsim_transport_tx_peek(&t, 0, &p, &l);
    assert(l == 20);
    obdsim_transport_tx_peek(&t, 1, &p, &l);
    assert(l == 20);
    obdsim_transport_tx_peek(&t, 2, &p, &l);
    assert(l == 10);

    // stale response dropped after disconnect
    obdsim_transport_disconnect(&t);
    assert(obdsim_transport_tx_count(&t) == 0);

    return 0;
}