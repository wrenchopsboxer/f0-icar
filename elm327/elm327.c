#include "elm327.h"

#include <string.h>

void elm327_set_defaults(Elm327Config* cfg) {
    cfg->echo = true;
    cfg->headers = false; // sim keeps AT responses clean; ATH1 opts in
    cfg->spaces = true;
    cfg->linefeed_crlf = true;
    cfg->prompt = '>';
    cfg->timeout_ms = 500;
    strcpy(cfg->id_string, "ELM327 v2.3");
    cfg->protocol = 6;
    cfg->auto_protocol = 6;
    strcpy(cfg->can_header, "7E0"); // real-adapter default transmit header
    cfg->rx_filter = 0x1FFFFFFFu;
    cfg->can_filter = 0;
    cfg->adaptive = 1;
    cfg->caf = 0;
}

void elm327_init(Elm327Session* s, const Elm327Config* cfg) {
    memset(s, 0, sizeof(*s));
    s->voltage_mv = 12600;
    if(cfg) {
        s->cfg = *cfg;
    } else {
        elm327_set_defaults(&s->cfg);
    }
}
