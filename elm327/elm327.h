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
    uint8_t protocol;      // selected protocol id (default 6 = ISO 15765-4 CAN)
    uint8_t auto_protocol; // ATTP auto protocol
    char can_header[9];    // ATSH transmit header (8 hex digits + NUL)
    uint32_t rx_filter;    // ATCRA receive mask
    uint8_t can_filter;    // ATCFC CAN filter control
    uint8_t adaptive;      // ATAT adaptive timing
    uint8_t caf;           // ATCAF CAN-AF filter
} Elm327Config;

typedef struct Elm327Session {
    Elm327Config cfg;
    uint16_t voltage_mv; // ATRV source; the app keeps it in sync with the sim
    char input[ELM327_INPUT_MAX];
    uint16_t input_len;
    char command[ELM327_INPUT_MAX];
    char prev_command[ELM327_INPUT_MAX];
    bool overflow;
    bool skip_lf;
} Elm327Session;

void elm327_init(Elm327Session* s, const Elm327Config* cfg);
void elm327_set_defaults(Elm327Config* cfg);
