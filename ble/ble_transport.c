#include "ble_transport.h"

#include <string.h>

#include "elm327/elm327_parser.h"

void obdsim_transport_init(ObdsimTransport* t, uint8_t mtu) {
    memset(t, 0, sizeof(*t));
    t->mtu = mtu;
    elm327_init(&t->elm, NULL);
}

void obdsim_transport_set_cmd_cb(ObdsimTransport* t, void (*cb)(const char*, void*), void* ctx) {
    t->cmd_cb = cb;
    t->cmd_ctx = ctx;
}

void obdsim_transport_rx(ObdsimTransport* t, const uint8_t* data, uint16_t len) {
    for(uint16_t i = 0; i < len; i++) {
        uint16_t next = (uint16_t)((t->rx_head + 1) % OBSDIM_RX_FIFO);
        if(next != t->rx_tail) {
            t->rx[t->rx_head] = data[i];
            t->rx_head = next;
        }
        if(elm327_feed(&t->elm, data[i])) {
            if(t->cmd_cb) t->cmd_cb(elm327_command(&t->elm), t->cmd_ctx);
        }
    }
}

bool obdsim_transport_notify(ObdsimTransport* t, const uint8_t* data, uint16_t len) {
    if(!t->subscribed) return false;
    uint8_t chunk = t->mtu < OBSDIM_TX_CHUNK_MAX ? t->mtu : OBSDIM_TX_CHUNK_MAX;
    if(chunk == 0) chunk = 1;
    for(uint16_t off = 0; off < len; off += chunk) {
        uint16_t take = (uint16_t)((len - off) < chunk ? (len - off) : chunk);
        uint8_t next = (uint8_t)((t->tx_head + 1) % OBSDIM_TX_QUEUE);
        if(next == t->tx_tail) return false; // queue full
        memcpy(t->tx[t->tx_head], data + off, take);
        t->tx_len[t->tx_head] = (uint8_t)take;
        t->tx_head = next;
    }
    return true;
}

void obdsim_transport_set_subscribed(ObdsimTransport* t, bool subscribed) {
    t->subscribed = subscribed;
}

void obdsim_transport_disconnect(ObdsimTransport* t) {
    t->rx_head = t->rx_tail = 0;
    t->tx_head = t->tx_tail = 0;
    t->epoch++;
    elm327_clear_input(&t->elm);
}

size_t obdsim_transport_tx_count(const ObdsimTransport* t) {
    return (size_t)((t->tx_head + OBSDIM_TX_QUEUE - t->tx_tail) % OBSDIM_TX_QUEUE);
}

bool obdsim_transport_tx_peek(
    const ObdsimTransport* t, size_t i, const uint8_t** out, uint8_t* len) {
    if(i >= obdsim_transport_tx_count(t)) return false;
    uint8_t idx = (uint8_t)((t->tx_tail + i) % OBSDIM_TX_QUEUE);
    *out = t->tx[idx];
    *len = t->tx_len[idx];
    return true;
}

bool obdsim_transport_tx_pop(ObdsimTransport* t, const uint8_t** out, uint8_t* len) {
    if(obdsim_transport_tx_count(t) == 0) return false;
    *out = t->tx[t->tx_tail];
    *len = t->tx_len[t->tx_tail];
    t->tx_tail = (uint8_t)((t->tx_tail + 1) % OBSDIM_TX_QUEUE);
    return true;
}