#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "elm327/elm327.h"

#define OBSDIM_RX_FIFO 256
#define OBSDIM_TX_QUEUE 8
#define OBSDIM_TX_CHUNK_MAX 20

// Portable BLE transport core: bounded rx FIFO, ELM327 line reassembly,
// bounded tx queue with fragmentation, subscription gate and stale-session
// discard. No Flipper headers; the BLE glue in ble_transport.c wires it to the
// GATT service and advertising.
typedef struct {
    uint8_t rx[OBSDIM_RX_FIFO];
    uint16_t rx_head;
    uint16_t rx_tail;

    Elm327Session elm;

    uint8_t tx[OBSDIM_TX_QUEUE][OBSDIM_TX_CHUNK_MAX];
    uint8_t tx_len[OBSDIM_TX_QUEUE];
    uint8_t tx_head;
    uint8_t tx_tail;

    bool subscribed;
    uint8_t mtu;
    uint32_t epoch;

    void (*cmd_cb)(const char* cmd, void* ctx);
    void* cmd_ctx;
} ObdsimTransport;

void obdsim_transport_init(ObdsimTransport* t, uint8_t mtu);
void obdsim_transport_set_cmd_cb(ObdsimTransport* t, void (*cb)(const char*, void*), void* ctx);

// Feed received bytes; complete commands are delivered to the cmd callback.
void obdsim_transport_rx(ObdsimTransport* t, const uint8_t* data, uint16_t len);

// Queue a notification, fragmented into min(20, mtu) chunks. Suppressed (and
// returns false) when not subscribed.
bool obdsim_transport_notify(ObdsimTransport* t, const uint8_t* data, uint16_t len);

void obdsim_transport_set_subscribed(ObdsimTransport* t, bool subscribed);

// Disconnect: drop rx/tx and bump the epoch so stale responses are discarded.
void obdsim_transport_disconnect(ObdsimTransport* t);

size_t obdsim_transport_tx_count(const ObdsimTransport* t);
bool obdsim_transport_tx_peek(const ObdsimTransport* t, size_t i, const uint8_t** out, uint8_t* len);
// Remove and return the head tx chunk. Returns false when empty.
bool obdsim_transport_tx_pop(ObdsimTransport* t, const uint8_t** out, uint8_t* len);