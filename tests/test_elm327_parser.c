#include "elm327/elm327.h"
#include "elm327/elm327_parser.h"
#include <assert.h>
#include <string.h>

static void feed_str(Elm327Session* s, const char* str) {
    for(const char* p = str; *p; p++) elm327_feed(s, (uint8_t)*p);
}

int test_elm327_parser(void) {
    Elm327Session s;

    // case-insensitive, CR-terminated
    elm327_init(&s, NULL);
    feed_str(&s, "atz\r");
    assert(elm327_command(&s)[0] == 'A');
    assert(strcmp(elm327_command(&s), "ATZ") == 0);

    // fragmented across feeds: no true until CR
    elm327_init(&s, NULL);
    assert(!elm327_feed(&s, 'A'));
    assert(!elm327_feed(&s, 'T'));
    assert(!elm327_feed(&s, 'Z'));
    assert(elm327_feed(&s, '\r'));
    assert(strcmp(elm327_command(&s), "ATZ") == 0);

    // CRLF: completes on CR, the LF is swallowed (no repeat)
    elm327_init(&s, NULL);
    feed_str(&s, "ATI\r\n");
    assert(strcmp(elm327_command(&s), "ATI") == 0);
    assert(!elm327_feed(&s, 'X')); // LF already consumed; X starts new command

    // empty command repeats previous
    elm327_init(&s, NULL);
    feed_str(&s, "ATZ\r");
    assert(elm327_feed(&s, '\r'));
    assert(strcmp(elm327_command(&s), "ATZ") == 0);

    // multiple commands in sequence
    elm327_init(&s, NULL);
    feed_str(&s, "ATZ\r");
    assert(strcmp(elm327_command(&s), "ATZ") == 0);
    feed_str(&s, "ATI\r");
    assert(strcmp(elm327_command(&s), "ATI") == 0);

    // spaces preserved
    elm327_init(&s, NULL);
    feed_str(&s, "AT Z\r");
    assert(strcmp(elm327_command(&s), "AT Z") == 0);

    // oversized input truncated, overflow flagged
    elm327_init(&s, NULL);
    char big[600];
    memset(big, 'A', sizeof(big) - 1);
    big[sizeof(big) - 1] = 0;
    feed_str(&s, big);
    assert(elm327_feed(&s, '\r'));
    assert(s.overflow);
    assert(strlen(elm327_command(&s)) == ELM327_INPUT_MAX - 1);

    return 0;
}
