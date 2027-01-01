#include "obdsim_cmd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "elm327/elm327_commands.h"
#include "obd/obd_dispatcher.h"

bool obdsim_handle_cmd(
    ObdsimTransport* t, const VehicleState* v, const char* cmd, char* out, size_t cap) {
    if(cap == 0) return false;
    out[0] = 0;
    t->elm.voltage_mv = v->voltage_mv; // ATRV source

    if(strncmp(cmd, "AT", 2) == 0) {
        return elm327_handle_at(&t->elm, cmd, out, cap);
    }

    size_t n = strlen(cmd);
    bool is_obd = n == 4 || n == 6;
    if(is_obd) {
        for(size_t i = 0; i < n; i++) {
            char c = cmd[i];
            if(!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) is_obd = false;
        }
    }
    if(!is_obd) {
        snprintf(out, cap, "?");
        return true;
    }

    unsigned m = strtoul(cmd, NULL, 16);
    ObdRequest r = {
        .mode = (uint8_t)((m >> (n == 6 ? 16 : 8)) & 0xFF),
        .pid = (uint8_t)((m >> (n == 6 ? 8 : 0)) & 0xFF),
        .rid = (uint16_t)(m & 0xFFFF),
        .rx_id = 0x7E8,
        .functional = false,
        .cfg = &t->elm.cfg,
    };
    // ATSH sets the transmit header; use it as the target ECU id.
    if(t->elm.cfg.can_header[0]) {
        r.rx_id = (uint16_t)strtoul(t->elm.cfg.can_header, NULL, 16);
    }
    // No ECU reply still completes the adapter command with a prompt.
    if(!obd_dispatch(&r, v, out, cap))
        snprintf(out, cap, "NO DATA%s", r.cfg->linefeed_crlf ? "\r\n" : "\n");
    size_t l = strlen(out); // ELM327 prompt
    if(l + 1 < cap) {
        out[l] = '>';
        out[l + 1] = 0;
    }
    return true;
}