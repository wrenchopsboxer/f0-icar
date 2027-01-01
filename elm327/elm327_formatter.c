#include "elm327_formatter.h"

#include <string.h>

static void append(char* out, size_t cap, size_t* len, const char* s, size_t n) {
    for(size_t i = 0; i < n && *len < cap - 1; i++) out[(*len)++] = s[i];
    out[*len] = 0;
}

void elm327_format(const Elm327Session* s, const char* body, char* out, size_t cap) {
    if(cap == 0) return;
    size_t len = 0;
    out[0] = 0;

    if(s->cfg.echo) {
        append(out, cap, &len, s->command, strlen(s->command));
        append(out, cap, &len, "\r", 1);
    }
    // ATH and ATS apply to vehicle frames. Keep adapter text intact.
    append(out, cap, &len, body, strlen(body));

    if(s->cfg.linefeed_crlf) {
        append(out, cap, &len, "\r\n", 2);
    } else {
        append(out, cap, &len, "\n", 1);
    }

    char prompt[2] = {s->cfg.prompt, 0};
    append(out, cap, &len, prompt, 1);
}