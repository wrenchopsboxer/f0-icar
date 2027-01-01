#include "obdsim_cmd.h"
#include "ble/ble_transport.h"
#include "simulation/vehicle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// End-to-end host regression through the production command path:
// bytes -> transport line reassembly -> obdsim_handle_cmd (ELM327 + OBD
// dispatcher + NO DATA fallback) -> tx queue -> notify stream.

static ObdsimTransport t;
static VehicleState v;
static char stream[8192];
static size_t slen;
static char last[256];
static size_t last_len;

static void cmd_cb(const char* cmd, void* ctx) {
    (void)ctx;
    char out[256];
    assert(obdsim_handle_cmd(&t, &v, cmd, out, sizeof(out)));
    obdsim_transport_notify(&t, (const uint8_t*)out, strlen(out));
}

// Send one CR-terminated line and drain the reply into `last`. Asserts every
// completed command replies with exactly one '>' prompt.
static void send(const char* cmd) {
    size_t mark = slen;
    char line[32];
    snprintf(line, sizeof(line), "%s\r", cmd);
    obdsim_transport_rx(&t, (const uint8_t*)line, strlen(line));
    const uint8_t* p;
    uint8_t l;
    while(obdsim_transport_tx_pop(&t, &p, &l)) {
        assert(slen + l < sizeof(stream));
        memcpy(stream + slen, p, l);
        slen += l;
    }
    assert(slen > mark); // no silence: every command completes
    int prompts = 0;
    for(size_t i = mark; i < slen; i++) prompts += stream[i] == '>';
    assert(prompts == 1); // exactly one '>' per completed command
    last_len = slen - mark;
    assert(last_len < sizeof(last));
    memcpy(last, stream + mark, last_len);
    last[last_len] = 0;
}

int test_e2e_commands(void) {
    memset(&v, 0, sizeof(v));
    v.ignition_on = true;
    v.rpm = 800;
    v.voltage_mv = 14000;
    v.cvt_temp_raw = 70 + 40;
    obdsim_transport_init(&t, 23);
    obdsim_transport_set_cmd_cb(&t, cmd_cb, NULL);
    obdsim_transport_set_subscribed(&t, true);

    // Adapter bring-up sequence, each line CR-terminated.
    send("ATI");
    assert(strcmp(last, "ATI\rELM327 v2.3\r\n>") == 0);
    send("ATZ");
    assert(strcmp(last, "ATZ\rELM327 v2.3\r\n>") == 0);
    send("ATE0");
    assert(strcmp(last, "OK\r\n>") == 0);
    send("ATL0");
    assert(strcmp(last, "OK\n>") == 0);
    send("ATS0");
    send("ATH1");
    send("ATSP6");
    send("ATSH7E1");
    send("ATCRA7E9");
    send("ATI");
    assert(strcmp(last, "ELM327 v2.3\n>") == 0); // echo off, LF ending

    // Mode 01 support PIDs and DTC commands.
    send("0100");
    send("0120");
    send("0140");
    send("ATDP");
    send("ATDPN");

    // Alternate standard polling (7E1/7E9) and CVT reads (7A3/7AB).
    for(int i = 0; i < 3; i++) {
        send("ATSH7E1");
        send("ATCRA7E9");
        send("010C"); // engine rpm
        assert(strstr(last, "410C") != NULL);
        send("ATSH7A3");
        send("ATCRA7AB");
        send("2210D2"); // CVT fluid temp from the simulated TCM
        assert(strstr(last, "7AB046210D2") == last);
    }

    // 70 C with ATH1 + ATS0 is exactly 7AB046210D278.
    v.cvt_temp_raw = 70 + 40;
    send("ATSH7A3");
    send("ATCRA7AB");
    send("2210D2");
    assert(strcmp(last, "7AB046210D278\n>") == 0);

    // Unknown target, wrong filter and unsupported DID: NO DATA with a prompt.
    send("ATSH7E2"); // not a known ECU
    send("010C");
    assert(strstr(last, "NO DATA") == last);
    send("ATSH7A3");
    send("ATCRA7E9"); // 7A3 filtered out
    send("2210D2");
    assert(strstr(last, "NO DATA") == last);
    send("ATCRA7AB");
    send("229999"); // unsupported DID
    assert(strstr(last, "NO DATA") == last);

    // Back to standard polling, then a changed CVT temperature.
    send("ATSH7E1");
    send("ATCRA7E9");
    send("010C");
    assert(strstr(last, "410C") != NULL);
    send("ATSH7A3");
    send("ATCRA7AB");
    v.cvt_temp_raw = 125 + 40;
    send("2210D2");
    assert(strcmp(last, "7AB046210D2AF\n>") == 0);

    return 0;
}