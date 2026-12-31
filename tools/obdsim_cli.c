#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "elm327/elm327.h"
#include "elm327/elm327_commands.h"
#include "obd/obd_dispatcher.h"
#include "simulation/vehicle.h"

// Minimal native ELM327/OBD session: read one command per line, answer AT
// commands and 4-hex-digit OBD requests, print the response. Mirrors the
// on-device pipeline so it can be exercised without a Flipper.
int main(void) {
    Elm327Session elm;
    elm327_init(&elm, NULL);
    elm.cfg.echo = false;

    VehicleState v;
    VehicleConfig vc = {.seed = 1};
    vehicle_init(&v, &vc);

    char line[256];
    char out[256];
    while(fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\r\n")] = 0;
        if(line[0] == 0) continue;

        // OBD request: 4 hex digits (mode + pid).
        size_t n = strlen(line);
        bool is_obd = n == 4;
        if(is_obd) {
            for(size_t i = 0; i < n; i++) {
                char c = line[i];
                if(!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')))
                    is_obd = false;
            }
        }

        if(is_obd) {
            unsigned m = strtoul(line, NULL, 16);
            ObdRequest r = {
                .mode = (uint8_t)((m >> 8) & 0xFF),
                .pid = (uint8_t)(m & 0xFF),
                .rx_id = 0x7E8,
                .functional = false,
                .cfg = &elm.cfg,
            };
            if(obd_dispatch(&r, &v, out, sizeof(out))) fputs(out, stdout);
        } else {
            elm327_handle_at(&elm, line, out, sizeof(out));
            fputs(out, stdout);
        }
    }
    return 0;
}