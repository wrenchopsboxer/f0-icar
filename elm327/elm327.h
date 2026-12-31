#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define ELM327_INPUT_MAX 512

typedef struct {
    bool echo;
    bool headers;
    bool spaces;
    bool linefeed_crlf; // true = CRLF, false = LF
    char prompt;
    char id_string[32];
    uint16_t timeout_ms;
} Elm327Config;

typedef struct Elm327Session {
    Elm327Config cfg;
    char input[ELM327_INPUT_MAX];
    uint16_t input_len;
    char command[ELM327_INPUT_MAX];
    char prev_command[ELM327_INPUT_MAX];
    bool overflow;
    bool skip_lf;
} Elm327Session;

void elm327_init(Elm327Session* s, const Elm327Config* cfg);
