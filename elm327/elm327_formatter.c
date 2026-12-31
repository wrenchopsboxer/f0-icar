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

    if(s->cfg.echo) append(out, cap, &len, s->command, strlen(s->command));
    if(s->cfg.headers) append(out, cap, &len, "HEADER:", 7);

    if(s->cfg.spaces) {
        append(out, cap, &len, body, strlen(body));
    } else {
        // ATS0: strip spaces from the body payload only.
        for(const char* p = body; *p && len < cap - 1; p++) {
            if(*p != ' ') out[len++] = *p;
        }
        out[len] = 0;
    }

    if(s->cfg.linefeed_crlf) {
        append(out, cap, &len, "\r\n", 2);
    } else {
        append(out, cap, &len, "\n", 1);
    }

    char prompt[2] = {s->cfg.prompt, 0};
    append(out, cap, &len, prompt, 1);
}