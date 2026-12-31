#include "elm327.h"

#include <string.h>

void elm327_init(Elm327Session* s, const Elm327Config* cfg) {
    memset(s, 0, sizeof(*s));
    if(cfg) {
        s->cfg = *cfg;
    } else {
        s->cfg.echo = true;
        s->cfg.headers = true;
        s->cfg.spaces = true;
        s->cfg.linefeed_crlf = true;
        s->cfg.prompt = '>';
        s->cfg.timeout_ms = 500;
        strcpy(s->cfg.id_string, "ELM327 v2.3");
    }
}
