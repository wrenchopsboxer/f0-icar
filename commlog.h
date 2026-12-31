#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// Bounded communication log (RX/TX ring) plus statistics counters. Portable:
// no Flipper headers, so the ring and counters are native-testable.

#define COMMLOG_MAX 64
#define COMMLOG_DATA 64

typedef struct {
    uint32_t t_ms;
    bool is_tx;
    uint16_t len;
    uint8_t data[COMMLOG_DATA];
} CommLogEntry;

typedef struct {
    CommLogEntry entries[COMMLOG_MAX];
    uint8_t head;  // next write slot
    uint8_t count; // entries stored
    bool paused;

    // Statistics (§11).
    uint32_t rx_count, tx_count;
    uint32_t faults, tx_failures, overflows;
    uint32_t latency_sum_ms, latency_max_ms, latency_n;
    uint32_t req_count;
    uint32_t first_req_ms; // start of the req/s window
    uint32_t last_req_ms;
} CommLog;

void commlog_init(CommLog* l);
void commlog_add(CommLog* l, uint32_t t_ms, bool is_tx, const uint8_t* data, uint16_t len);
void commlog_clear(CommLog* l);
void commlog_set_paused(CommLog* l, bool paused);

// Statistics.
void commlog_req(CommLog* l, uint32_t t_ms);    // one command handled
void commlog_latency(CommLog* l, uint32_t ms);  // sample a response latency
void commlog_fault(CommLog* l);
void commlog_tx_fail(CommLog* l);
uint32_t commlog_req_per_s(const CommLog* l, uint32_t now_ms);

// Number of entries currently stored (oldest first when read back via
// commlog_get).
uint8_t commlog_count(const CommLog* l);
// Copy entry i (0 = oldest) into out. Returns false when out of range.
bool commlog_get(const CommLog* l, uint8_t i, CommLogEntry* out);

// Format the log for saving (microSD): one "t_ms,dir,len,HEXDATA" line per
// entry. Returns bytes written (bounded by cap).
size_t commlog_format(const CommLog* l, char* buf, size_t cap);