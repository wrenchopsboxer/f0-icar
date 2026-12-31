#include "elm327/elm327.h"
#include "elm327/elm327_commands.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static Elm327Session mk(void) {
    Elm327Session s;
    elm327_init(&s, NULL);
    s.cfg.echo = false;  // isolate the body in tests
    s.cfg.headers = false;
    return s;
}

static void run(Elm327Session* s, const char* cmd, char* out, size_t cap) {
    s->cfg.echo = false;
    s->cfg.headers = false;
    elm327_handle_at(s, cmd, out, cap);
}

static bool has(const char* hay, const char* needle) {
    return strstr(hay, needle) != NULL;
}

int test_elm327_commands(void) {
    char out[128];

    // --- adapter management ---
    Elm327Session a = mk();
    run(&a, "ATI", out, sizeof(out));
    assert(has(out, "ELM327 v2.3"));

    run(&a, "ATRV", out, sizeof(out));
    assert(has(out, "12.6")); // session voltage default 12600 mV

    run(&a, "AT@1", out, sizeof(out));
    assert(has(out, "ELM327 v2.3"));

    run(&a, "AT@2", out, sizeof(out));
    assert(has(out, "ELM327 v2.3"));

    // ATZ resets config to defaults and returns the id string
    a.cfg.protocol = 0;
    strcpy(a.cfg.id_string, "XX");
    run(&a, "ATZ", out, sizeof(out));
    assert(a.cfg.protocol == 6);
    assert(strcmp(a.cfg.id_string, "ELM327 v2.3") == 0);
    assert(has(out, "ELM327 v2.3"));

    // ATD restores defaults, responds OK
    Elm327Session d = mk();
    d.cfg.protocol = 1;
    run(&d, "ATD", out, sizeof(out));
    assert(d.cfg.protocol == 6);
    assert(has(out, "OK"));

    // ATWS warm start returns id string
    Elm327Session w = mk();
    run(&w, "ATWS", out, sizeof(out));
    assert(has(out, "ELM327 v2.3"));

    // --- formatting toggles ---
    struct {
        const char* cmd;
        size_t field;
        bool want;
    } fmt[] = {
        {"ATE0", offsetof(Elm327Config, echo), false},
        {"ATE1", offsetof(Elm327Config, echo), true},
        {"ATL0", offsetof(Elm327Config, linefeed_crlf), false},
        {"ATL1", offsetof(Elm327Config, linefeed_crlf), true},
        {"ATS0", offsetof(Elm327Config, spaces), false},
        {"ATS1", offsetof(Elm327Config, spaces), true},
        {"ATH0", offsetof(Elm327Config, headers), false},
        {"ATH1", offsetof(Elm327Config, headers), true},
    };
    for(size_t i = 0; i < sizeof(fmt) / sizeof(fmt[0]); i++) {
        Elm327Session f = mk();
        run(&f, fmt[i].cmd, out, sizeof(out));
        assert(has(out, "OK"));
        bool* p = (bool*)((char*)&f.cfg + fmt[i].field);
        if(*p != fmt[i].want) {
            fprintf(stderr, "FAIL %s want=%d got=%d\n", fmt[i].cmd, fmt[i].want, *p);
        }
        assert(*p == fmt[i].want);
    }

    // ATCAF0/1
    Elm327Session caf = mk();
    run(&caf, "ATCAF1", out, sizeof(out));
    assert(has(out, "OK") && caf.cfg.caf == 1);
    run(&caf, "ATCAF0", out, sizeof(out));
    assert(caf.cfg.caf == 0);

    // --- protocol management ---
    Elm327Session p = mk();
    run(&p, "ATSP6", out, sizeof(out));
    assert(has(out, "OK") && p.cfg.protocol == 6);
    run(&p, "ATSP0", out, sizeof(out));
    assert(p.cfg.protocol == 0);
    run(&p, "ATTP6", out, sizeof(out));
    assert(has(out, "OK") && p.cfg.auto_protocol == 6);

    run(&p, "ATSP6", out, sizeof(out));
    run(&p, "ATDP", out, sizeof(out));
    assert(has(out, "ISO 15765"));
    run(&p, "ATDPN", out, sizeof(out));
    assert(has(out, "6"));

    run(&p, "ATAT1", out, sizeof(out));
    assert(has(out, "OK") && p.cfg.adaptive == 1);
    run(&p, "ATST32", out, sizeof(out));
    assert(has(out, "OK") && p.cfg.timeout_ms == 0x32);

    // --- CAN configuration ---
    Elm327Session c = mk();
    run(&c, "ATSH123456", out, sizeof(out));
    assert(has(out, "OK") && strcmp(c.cfg.can_header, "123456") == 0);
    run(&c, "ATCRA123456", out, sizeof(out));
    assert(has(out, "OK") && c.cfg.rx_filter == 0x123456u);
    run(&c, "ATCRA", out, sizeof(out));
    assert(has(out, "123456"));
    run(&c, "ATCFC1", out, sizeof(out));
    assert(has(out, "OK") && c.cfg.can_filter == 1);
    run(&c, "ATAL", out, sizeof(out));
    assert(has(out, "OK"));
    run(&c, "ATNL", out, sizeof(out));
    assert(has(out, "OK"));

    // --- unknown commands ---
    Elm327Session u = mk();
    run(&u, "ATFOO", out, sizeof(out));
    assert(has(out, "?") && !has(out, "OK"));
    run(&u, "XYZ", out, sizeof(out));
    assert(has(out, "?"));

    return 0;
}