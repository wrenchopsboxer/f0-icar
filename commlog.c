#include "commlog.h"

#include <stdio.h>
#include <string.h>

void commlog_init(CommLog* l) {
    memset(l, 0, sizeof(*l));
}

void commlog_add(CommLog* l, uint32_t t_ms, bool is_tx, const uint8_t* data, uint16_t len) {
    if(l->paused) return;
    if(len > COMMLOG_DATA) len = COMMLOG_DATA;
    CommLogEntry* e = &l->entries[l->head];
    e->t_ms = t_ms;
    e->is_tx = is_tx;
    e->len = len;
    memcpy(e->data, data, len);
    l->head = (uint8_t)((l->head + 1) % COMMLOG_MAX);
    if(l->count < COMMLOG_MAX) {
        l->count++;
    } else {
        l->overflows++; // oldest dropped
    }
}

void commlog_clear(CommLog* l) {
    l->head = 0;
    l->count = 0;
    l->overflows = 0;
}

void commlog_set_paused(CommLog* l, bool paused) {
    l->paused = paused;
}

void commlog_req(CommLog* l, uint32_t t_ms) {
    l->req_count++;
    if(l->req_count == 1) l->first_req_ms = t_ms;
    l->last_req_ms = t_ms;
}

void commlog_latency(CommLog* l, uint32_t ms) {
    l->latency_sum_ms += ms;
    l->latency_n++;
    if(ms > l->latency_max_ms) l->latency_max_ms = ms;
}

void commlog_fault(CommLog* l) {
    l->faults++;
}

void commlog_tx_fail(CommLog* l) {
    l->tx_failures++;
}

uint32_t commlog_req_per_s(const CommLog* l, uint32_t now_ms) {
    if(l->req_count == 0) return 0;
    uint32_t span = now_ms - l->first_req_ms;
    if(span == 0) return l->req_count;
    return l->req_count * 1000 / span;
}

uint8_t commlog_count(const CommLog* l) {
    return l->count;
}

bool commlog_get(const CommLog* l, uint8_t i, CommLogEntry* out) {
    if(i >= l->count) return false;
    uint8_t start = (l->count == COMMLOG_MAX) ? l->head : 0;
    *out = l->entries[(start + i) % COMMLOG_MAX];
    return true;
}

size_t commlog_format(const CommLog* l, char* buf, size_t cap) {
    size_t used = 0;
    uint8_t n = commlog_count(l);
    for(uint8_t i = 0; i < n; i++) {
        CommLogEntry e;
        if(!commlog_get(l, i, &e)) break;
        char line[COMMLOG_DATA * 2 + 24];
        int k = snprintf(
            line, sizeof(line), "%u,%c,%u,", (unsigned)e.t_ms, e.is_tx ? '>' : '<',
            (unsigned)e.len);
        for(uint16_t j = 0; j < e.len && k < (int)sizeof(line) - 2; j++) {
            k += snprintf(line + k, sizeof(line) - k, "%02X", e.data[j]);
        }
        line[k++] = '\n';
        line[k] = 0;
        int w = snprintf(buf + used, cap - used, "%s", line);
        if(w < 0 || (size_t)w >= cap - used) break;
        used += w;
    }
    return used;
}