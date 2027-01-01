#include "obdsim_cmd.h"
#include "ble/ble_transport.h"
#include "simulation/scenarios.h"
#include "simulation/vehicle.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// End-to-end host regression through the production command path:
// bytes -> transport line reassembly -> obdsim_handle_cmd (ELM327 + OBD
// dispatcher + NO DATA fallback) -> tx queue -> notify stream.

static ObdsimTransport t;
static VehicleState v;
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
    char line[32];
    snprintf(line, sizeof(line), "%s\r", cmd);
    obdsim_transport_rx(&t, (const uint8_t*)line, strlen(line));
    last_len = 0;
    int prompts = 0;
    const uint8_t* p;
    uint8_t l;
    while(obdsim_transport_tx_pop(&t, &p, &l)) {
        assert(last_len + l < sizeof(last));
        memcpy(last + last_len, p, l);
        last_len += l;
        for(uint8_t i = 0; i < l; i++) prompts += p[i] == '>';
    }
    assert(last_len > 0);   // no silence: every command completes
    assert(prompts == 1);   // exactly one '>' per completed command
    last[last_len] = 0;
}

// Decode the last hex byte of a mode-01/22 reply, cutting at the line ending.
static int last_hex_byte(void) {
    size_t n = strcspn(last, "\r\n");
    assert(n >= 2);
    return strtol(last + n - 2, NULL, 16);
}

static void setup(void) {
    memset(&v, 0, sizeof(v));
    v.ignition_on = true;
    v.rpm = 800;
    v.voltage_mv = 14000;
    v.cvt_temp_raw = 70 + 40;
    obdsim_transport_init(&t, 23);
    obdsim_transport_set_cmd_cb(&t, cmd_cb, NULL);
    obdsim_transport_set_subscribed(&t, true);
}

typedef struct {
    ScenarioId scene;
    int seconds;
} ScenePhase;

int test_e2e_commands(void) {
    setup();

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

// Ten simulated minutes of continuous polling with scene changes driven
// through the same portable scene path the menu uses. Replies are decoded
// independently (coolant/oil = A - 40, CVT = A - 50, ATRV = float before " V").
int test_e2e_scenes(void) {
    setup();
    vehicle_init(&v, &(VehicleConfig){.seed = 11}); // realistic starting state
    send("ATI");
    send("ATE0");
    send("ATL0");
    send("ATS0");
    send("ATH0"); // payload-only replies for easy decoding
    send("ATSP6");
    send("ATSH7E1");
    send("ATCRA7E9");

    ScenePhase phases[] = {
        {SCEN_WARM_IDLE, 120}, {SCEN_ENGINE_OVERHEAT, 200}, {SCEN_WARM_IDLE, 60},
        {SCEN_CVT_OVERHEAT, 180}, {SCEN_CHARGING_FAIL, 60}, {SCEN_IGNITION_OFF, 30},
        {SCEN_WARM_IDLE, 30},
    };
    int cool_min = 999, cool_max = -999, cvt_min = 999, cvt_max = -999;
    int v_min = 99999, v_max = -1;
    int nodata_seen = 0;

    for(size_t p = 0; p < sizeof(phases) / sizeof(*phases); p++) {
        scene_enter(&v, phases[p].scene);
        for(int s = 0; s < phases[p].seconds * 10; s++) {
            scene_step(&v, phases[p].scene, 100);
            vehicle_step(&v, 100);
            if(s % 10) continue; // poll once per simulated second

            send("ATRV");
            double mv = atof(last) * 1000.0; // "14.40 V" -> mV
            if((int)mv > v_max) v_max = (int)mv;
            if((int)mv < v_min) v_min = (int)mv;

            send("0105");
            int cool = last_hex_byte() - 40;
            if(phases[p].scene != SCEN_IGNITION_OFF) {
                if(cool < cool_min) cool_min = cool;
                if(cool > cool_max) cool_max = cool;
            } else {
                assert(strstr(last, "NO DATA") != NULL); // sleeping ECU
                nodata_seen = 1;
            }

            send("015C");
            if(phases[p].scene != SCEN_IGNITION_OFF) {
                int oil = last_hex_byte() - 40;
                assert(oil > 0 && oil < 200);
            } else {
                assert(strstr(last, "NO DATA") != NULL);
            }

            if(phases[p].scene == SCEN_CVT_OVERHEAT || phases[p].scene == SCEN_WARM_IDLE) {
                send("ATSH7A3");
                send("ATCRA7AB");
                send("2210D2");
                int cvt = last_hex_byte() - 50;
                if(cvt < cvt_min) cvt_min = cvt;
                if(cvt > cvt_max) cvt_max = cvt;
                send("ATSH7E1");
                send("ATCRA7E9");
            }
        }
    }

    // Voltage transitions: running ~14.4, electronics ~12.3, failure < 12.
    assert(v_max > 13800 && v_max < 15000);
    assert(v_min < 12000); // charging failure dipped below battery
    // Coolant climbed through the overheat scene and recovered.
    assert(cool_max > 105 && cool_min < 95);
    // CVT climbed through its overheat scene.
    assert(cvt_max > 120 && cvt_min < 80);
    assert(nodata_seen); // sleeping ECU returned NO DATA, not silence

    return 0;
}