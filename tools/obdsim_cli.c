#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "elm327/elm327.h"
#include "elm327/elm327_commands.h"
#include "obd/obd_dispatcher.h"
#include "obd/obd_extended.h"
#include "simulation/vehicle.h"

// Minimal native ELM327/OBD session: read one command per line, answer AT
// commands and hex OBD requests, print the response. Mirrors the on-device
// pipeline so it can be exercised without a Flipper.
int main(void) {
    Elm327Session elm;
    elm327_init(&elm, NULL);
    elm.cfg.echo = false;

    VehicleState v;
    VehicleConfig vc = {.seed = 1};
    vehicle_init(&v, &vc);
    obd_ext_load("storage/pids/subaru_extended.conf");

    char line[256];
    char out[256];
    while(fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\r\n")] = 0;
        if(line[0] == 0) continue;
        for(char* p = line; *p; p++) *p = (char)toupper((unsigned char)*p);

        // OBD request: 4 hex digits (mode + pid) or 6 (mode + 16-bit RID).
        size_t n = strlen(line);
        bool is_obd = n == 4 || n == 6;
        if(is_obd) {
            for(size_t i = 0; i < n; i++) {
                char c = line[i];
                if(!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) is_obd = false;
            }
        }

        elm.voltage_mv = v.voltage_mv;
        if(is_obd) {
            unsigned m = strtoul(line, NULL, 16);
            ObdRequest r = {
                .mode = (uint8_t)((m >> (n == 6 ? 16 : 8)) & 0xFF),
                .pid = (uint8_t)((m >> (n == 6 ? 8 : 0)) & 0xFF),
                .rid = (uint16_t)(m & 0xFFFF),
                .rx_id = 0x7E8,
                .functional = false,
                .cfg = &elm.cfg,
            };
            if(obd_dispatch(&r, &v, out, sizeof(out))) {
                fputs(out, stdout);
                fputs(">\n", stdout);
            }
        } else {
            elm327_handle_at(&elm, line, out, sizeof(out));
            fputs(out, stdout);
        }
    }
    return 0;
}