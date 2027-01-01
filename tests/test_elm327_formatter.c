#include "elm327/elm327.h"
#include "elm327/elm327_formatter.h"
#include <assert.h>
#include <string.h>

static Elm327Session mk(const Elm327Config* over) {
    Elm327Session s;
    elm327_init(&s, NULL);
    if(over) s.cfg = *over;
    strcpy(s.command, "ATZ");
    return s;
}

static bool has(const char* hay, const char* needle) {
    return strstr(hay, needle) != NULL;
}

int test_elm327_formatter(void) {
    char out[128];

    // echo on -> starts with the command
    Elm327Session a = mk(NULL);
    a.cfg.echo = true;
    elm327_format(&a, "OK", out, sizeof(out));
    assert(strcmp(out, "ATZ\rOK\r\n>") == 0);

    // echo off -> no command prefix
    Elm327Session b = mk(NULL);
    b.cfg.echo = false;
    b.cfg.headers = false;
    elm327_format(&b, "OK", out, sizeof(out));
    assert(!has(out, "ATZ"));
    assert(has(out, "OK"));

    // ATH1 leaves adapter acknowledgements intact
    Elm327Session c = mk(NULL);
    c.cfg.echo = false;
    c.cfg.headers = true;
    elm327_format(&c, "OK", out, sizeof(out));
    assert(strcmp(out, "OK\r\n>") == 0);

    // headers off -> no marker
    Elm327Session d = mk(NULL);
    d.cfg.echo = false;
    d.cfg.headers = false;
    elm327_format(&d, "OK", out, sizeof(out));
    assert(!has(out, "HEADER:"));

    // spaces on -> body spaces preserved
    Elm327Session e = mk(NULL);
    e.cfg.echo = false;
    e.cfg.headers = false;
    e.cfg.spaces = true;
    elm327_format(&e, "AB CD", out, sizeof(out));
    assert(has(out, "AB CD"));

    // ATS0 preserves spaces in adapter text
    Elm327Session f = mk(NULL);
    f.cfg.echo = false;
    f.cfg.headers = false;
    f.cfg.spaces = false;
    elm327_format(&f, "AB CD", out, sizeof(out));
    assert(has(out, "AB CD"));

    // ATL1 -> CRLF then prompt
    Elm327Session g = mk(NULL);
    g.cfg.echo = false;
    g.cfg.headers = false;
    g.cfg.linefeed_crlf = true;
    g.cfg.prompt = '>';
    elm327_format(&g, "OK", out, sizeof(out));
    assert(strcmp(out + strlen(out) - 3, "\r\n>") == 0);

    // ATL0 -> LF then prompt
    Elm327Session h = mk(NULL);
    h.cfg.echo = false;
    h.cfg.headers = false;
    h.cfg.linefeed_crlf = false;
    h.cfg.prompt = '>';
    elm327_format(&h, "OK", out, sizeof(out));
    assert(strcmp(out + strlen(out) - 2, "\n>") == 0);

    // custom prompt char
    Elm327Session i = mk(NULL);
    i.cfg.echo = false;
    i.cfg.headers = false;
    i.cfg.prompt = '%';
    elm327_format(&i, "OK", out, sizeof(out));
    assert(out[strlen(out) - 1] == '%');

    // no embedded NUL in payload
    Elm327Session j = mk(NULL);
    elm327_format(&j, "OK", out, sizeof(out));
    assert(memchr(out, 0, strlen(out)) == NULL);

    return 0;
}