#pragma once

#include <stdint.h>
#include <stdbool.h>

typedef struct ObdsimSvc ObdsimSvc;
typedef void (*ObdsimRxCallback)(const uint8_t* data, uint16_t len, void* ctx);

ObdsimSvc* obdsim_svc_start(void);
void obdsim_svc_stop(ObdsimSvc* svc);
void obdsim_svc_set_rx_cb(ObdsimSvc* svc, ObdsimRxCallback cb, void* ctx);
bool obdsim_svc_is_subscribed(const ObdsimSvc* svc);
bool obdsim_svc_notify(ObdsimSvc* svc, const uint8_t* data, uint16_t len);
