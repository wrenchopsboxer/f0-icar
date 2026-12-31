#include "elm327_commands.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "elm327_formatter.h"

static const char* proto_name(uint8_t p) {
    switch(p) {
        case 0: return "SAE J1850 PWM";
        case 1: return "ISO 9141-2 (5 baud init)";
        case 2: return "ISO 9141-2 (fast init)";
        case 3: return "SAE J1850 VPW";
        case 4: return "ISO 9141-2";
        case 5: return "ISO 14230-4 KWP (fast init)";
        case 6: return "ISO 15765-4 CAN (11 bit, 500 kbit)";
        case 255: return "AUTO, AUTO";
        default: return "UNKNOWN";
    }
}

// Strip spaces so "AT Z" matches "ATZ", as ELM327 tolerates optional spaces.
static void strip_spaces(const char* in, char* out, size_t cap) {
    size_t j = 0;
    for(size_t i = 0; in[i] && j < cap - 1; i++) {
        if(in[i] != ' ') out[j++] = in[i];
    }
    out[j] = 0;
}

static unsigned tail_num(const char* s) {
    return (unsigned)strtoul(s, NULL, 10);
}

static unsigned tail_hex(const char* s) {
    return (unsigned)strtoul(s, NULL, 16);
}

// True when ns is exactly "ATx0" or "ATx1" (a formatting toggle).
static bool is_toggle(const char* ns, char letter, bool* val) {
    if(ns[0] != 'A' || ns[1] != 'T' || ns[2] != letter || ns[4] != 0) return false;
    if(ns[3] != '0' && ns[3] != '1') return false;
    *val = (ns[3] == '1');
    return true;
}

bool elm327_handle_at(Elm327Session* s, const char* cmd, char* out, size_t cap) {
    if(cap == 0) return false;

    char ns[ELM327_INPUT_MAX];
    strip_spaces(cmd, ns, sizeof(ns));

    char body[128];
    body[0] = 0;
    bool v;

    if(strncmp(ns, "ATZ", 3) == 0 || strncmp(ns, "ATWS", 4) == 0) {
        elm327_set_defaults(&s->cfg);
        snprintf(body, sizeof(body), "%s", s->cfg.id_string);
    } else if(strncmp(ns, "AT@1", 4) == 0 || strncmp(ns, "AT@2", 4) == 0 ||
              (strncmp(ns, "ATI", 3) == 0 && ns[3] == 0)) {
        snprintf(body, sizeof(body), "%s", s->cfg.id_string);
    } else if(strncmp(ns, "ATRV", 4) == 0) {
        snprintf(body, sizeof(body), "%u.%03uV", (unsigned)(s->voltage_mv / 1000),
                 (unsigned)(s->voltage_mv % 1000));
    } else if(strncmp(ns, "ATDPN", 5) == 0) {
        snprintf(body, sizeof(body), "%u", (unsigned)s->cfg.protocol);
    } else if(strncmp(ns, "ATDP", 4) == 0) {
        snprintf(body, sizeof(body), "%s", proto_name(s->cfg.protocol));
    } else if(strncmp(ns, "ATD", 3) == 0 && (ns[3] == 0 || ns[3] == '0' || ns[3] == '1')) {
        if(ns[3] == 0) elm327_set_defaults(&s->cfg);
        snprintf(body, sizeof(body), "OK");
    } else if(strncmp(ns, "ATCAF", 5) == 0) {
        s->cfg.caf = (ns[5] == '1');
        snprintf(body, sizeof(body), "OK");
    } else if(strncmp(ns, "ATSP", 4) == 0) {
        s->cfg.protocol = (uint8_t)tail_num(ns + 4);
        snprintf(body, sizeof(body), "OK");
    } else if(strncmp(ns, "ATTP", 4) == 0) {
        s->cfg.auto_protocol = (uint8_t)tail_num(ns + 4);
        snprintf(body, sizeof(body), "OK");
    } else if(strncmp(ns, "ATST", 4) == 0) {
        s->cfg.timeout_ms = (uint16_t)tail_hex(ns + 4);
        snprintf(body, sizeof(body), "OK");
    } else if(strncmp(ns, "ATSH", 4) == 0) {
        snprintf(s->cfg.can_header, sizeof(s->cfg.can_header), "%.*s", 8, ns + 4);
        snprintf(body, sizeof(body), "OK");
    } else if(strncmp(ns, "ATCRA", 5) == 0) {
        if(ns[5] != 0) {
            s->cfg.rx_filter = tail_hex(ns + 5);
            snprintf(body, sizeof(body), "OK");
        } else {
            snprintf(body, sizeof(body), "%X", (unsigned)s->cfg.rx_filter);
        }
    } else if(strncmp(ns, "ATCFC", 5) == 0) {
        s->cfg.can_filter = (ns[5] == '1');
        snprintf(body, sizeof(body), "OK");
    } else if(strncmp(ns, "ATAT", 4) == 0) {
        s->cfg.adaptive = (uint8_t)tail_num(ns + 4);
        snprintf(body, sizeof(body), "OK");
    } else if(strncmp(ns, "ATAL", 4) == 0) {
        // Recall stored protocol: single-protocol adapter, nothing to recall.
        snprintf(body, sizeof(body), "OK");
    } else if(strncmp(ns, "ATNL", 4) == 0) {
        // Normal mode: already normal.
        snprintf(body, sizeof(body), "OK");
    } else if(is_toggle(ns, 'E', &v)) {
        s->cfg.echo = v;
        snprintf(body, sizeof(body), "OK");
    } else if(is_toggle(ns, 'L', &v)) {
        s->cfg.linefeed_crlf = v;
        snprintf(body, sizeof(body), "OK");
    } else if(is_toggle(ns, 'S', &v)) {
        s->cfg.spaces = v;
        snprintf(body, sizeof(body), "OK");
    } else if(is_toggle(ns, 'H', &v)) {
        s->cfg.headers = v;
        snprintf(body, sizeof(body), "OK");
    } else {
        snprintf(body, sizeof(body), "?");
    }

    elm327_format(s, body, out, cap);
    return true;
}