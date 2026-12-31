#include "elm327_parser.h"

#include <string.h>

static char up(char c) {
    return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
}

bool elm327_feed(Elm327Session* s, uint8_t b) {
    char c = (char)b;

    // Swallow the LF of a CRLF pair that just completed a command.
    if(s->skip_lf) {
        s->skip_lf = false;
        if(c == '\n') return false;
    }

    if(c == '\r' || c == '\n') {
        s->input[s->input_len] = 0;
        bool ready;
        if(s->input_len > 0) {
            strcpy(s->command, s->input);
            strcpy(s->prev_command, s->input);
            ready = true;
        } else {
            // Empty command repeats the previous one.
            strcpy(s->command, s->prev_command);
            ready = s->prev_command[0] != 0;
        }
        s->input_len = 0;
        if(c == '\r') s->skip_lf = true;
        return ready;
    }

    // A character at the start of a new command resets the overflow flag.
    if(s->input_len == 0) s->overflow = false;

    if(s->input_len < ELM327_INPUT_MAX - 1) {
        s->input[s->input_len++] = up(c);
    } else {
        s->overflow = true;
    }
    return false;
}

const char* elm327_command(const Elm327Session* s) {
    return s->command;
}

void elm327_clear_input(Elm327Session* s) {
    s->input_len = 0;
    s->overflow = false;
    s->skip_lf = false;
}
