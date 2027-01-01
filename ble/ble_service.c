#include "ble_service.h"

#include <furi.h>
#include <furi_ble/gatt.h>
#include <furi_ble/event_dispatcher.h>
#include <ble/core/ble_defs.h>
#include <ble/core/ble_std.h>

#define TAG "ObdsimSvc"

// Not exported by the uFBT SDK; value per ST's aci_gatt_aci.h.
#ifndef ACI_GATT_ATTRIBUTE_MODIFIED_VSEVT_CODE
#define ACI_GATT_ATTRIBUTE_MODIFIED_VSEVT_CODE 0x0C01U
#endif

// Mirror the HCI transport structs (not in the app SDK).
typedef struct __attribute__((packed)) {
    uint8_t type;
    uint8_t data[1];
} BleHciUartPckt;
typedef struct __attribute__((packed)) {
    uint8_t evt;
    uint8_t plen;
    uint8_t data[1];
} BleHciEventPckt;
typedef struct __attribute__((packed)) {
    uint16_t ecode;
    uint8_t data[1];
} BleEvtBlecoreAci;

#define OBD_SIM_NOTIFY_BUF 64

struct ObdsimSvc {
    uint16_t svc_handle;
    BleGattCharacteristicInstance write_char;
    BleGattCharacteristicInstance notify_char;
    GapSvcEventHandler* event_handler;
    ObdsimRxCallback rx_cb;
    void* rx_ctx;
    uint8_t notify_buf[OBD_SIM_NOTIFY_BUF];
    bool subscribed;
    bool running;
};

static ObdsimSvc obdsim_svc_instance;
static const uint8_t obdsim_rx_seed[8] = {0};

// CCCD so a central can subscribe to the notify characteristic; without it
// ble_gatt_characteristic_init adds no descriptor and subscription never fires.
// data_callback.fn is mandatory: gatt.c calls it unconditionally when adding
// the descriptor (NULL fn = jump to address 0 = hang).
static uint8_t obdsim_cccd_val[2] = {0};
static bool obdsim_cccd_data_cb(const void* ctx, const uint8_t** data, uint16_t* len) {
    UNUSED(ctx);
    *data = obdsim_cccd_val;
    *len = sizeof(obdsim_cccd_val);
    return false; // ownership stays with us
}
static BleGattCharacteristicDescriptorParams obdsim_cccd = {
    .uuid.Char_UUID_16 = CHAR_CLIENT_CONFIG_DESC_UUID,
    .data_callback = {.fn = obdsim_cccd_data_cb, .context = NULL},
    .uuid_type = UUID_TYPE_16,
    .max_length = 2,
    .security_permissions = ATTR_PERMISSION_NONE,
    .access_permissions = ATTR_PERMISSION_NONE,
    .gatt_evt_mask = GATT_NOTIFY_ATTRIBUTE_WRITE,
    .is_variable = 0,
};

// Mutable so obdsim_svc_start can apply configured UUIDs.
static BleGattCharacteristicParams obdsim_chars[2] = {
    [0] = {.name = "Write",
           .descriptor_params = NULL,
           .data.fixed = {.ptr = obdsim_rx_seed, .length = sizeof(obdsim_rx_seed)},
           .uuid.Char_UUID_16 = 0xFFF2,
           .data_prop_type = FlipperGattCharacteristicDataFixed,
           .is_variable = CHAR_VALUE_LEN_VARIABLE,
           .uuid_type = UUID_TYPE_16,
           .char_properties = CHAR_PROP_WRITE | CHAR_PROP_WRITE_WITHOUT_RESP,
           .security_permissions = ATTR_PERMISSION_NONE,
           .gatt_evt_mask = GATT_NOTIFY_ATTRIBUTE_WRITE},
    [1] = {.name = "Notify",
           .descriptor_params = &obdsim_cccd,
           .data.fixed = {.ptr = obdsim_svc_instance.notify_buf, .length = OBD_SIM_NOTIFY_BUF},
           .uuid.Char_UUID_16 = 0xFFF1,
           .data_prop_type = FlipperGattCharacteristicDataFixed,
           .is_variable = CHAR_VALUE_LEN_VARIABLE,
           .uuid_type = UUID_TYPE_16,
           .char_properties = CHAR_PROP_NOTIFY,
           .security_permissions = ATTR_PERMISSION_NONE,
           .gatt_evt_mask = GATT_NOTIFY_ATTRIBUTE_WRITE},
};

static BleEventAckStatus obdsim_svc_event_handler(void* event, void* context) {
    ObdsimSvc* svc = context;
    BleEventAckStatus ret = BleEventNotAck;

    BleHciEventPckt* event_pckt = (BleHciEventPckt*)(((BleHciUartPckt*)event)->data);
    BleEvtBlecoreAci* blecore_evt = (BleEvtBlecoreAci*)event_pckt->data;

    if(event_pckt->evt != HCI_VENDOR_SPECIFIC_DEBUG_EVT_CODE) return ret;
    if(blecore_evt->ecode != ACI_GATT_ATTRIBUTE_MODIFIED_VSEVT_CODE) return ret;

    aci_gatt_attribute_modified_event_rp0* attr =
        (aci_gatt_attribute_modified_event_rp0*)blecore_evt->data;

    const uint16_t write_h = svc->write_char.handle;
    // CCCD sits two handles past the characteristic declaration (value at +1).
    const uint16_t notify_cccd =
        svc->notify_char.descriptor_handle ? svc->notify_char.descriptor_handle
                                           : svc->notify_char.handle + 2;

    if(attr->Attr_Handle == notify_cccd) {
        svc->subscribed = (attr->Attr_Data_Length >= 1) && (attr->Attr_Data[0] & 0x01);
        FURI_LOG_I(TAG, "subscribed=%d", svc->subscribed);
        ret = BleEventAckFlowEnable;
    } else if(attr->Attr_Handle == write_h + 1 || attr->Attr_Handle == write_h) {
        if(svc->rx_cb) svc->rx_cb(attr->Attr_Data, attr->Attr_Data_Length, svc->rx_ctx);
        ret = BleEventAckFlowEnable;
    }
    return ret;
}

ObdsimSvc* obdsim_svc_start(uint16_t svc_uuid, uint16_t notify_uuid, uint16_t write_uuid) {
    ObdsimSvc* svc = &obdsim_svc_instance;
    // Static instance: a relaunch within the same firmware session must not
    // trip on stale state, so reset instead of asserting.
    svc->running = false;
    svc->subscribed = false;
    svc->rx_cb = NULL;
    if(!svc_uuid) svc_uuid = 0xFFF0;
    if(!notify_uuid) notify_uuid = 0xFFF1;
    if(!write_uuid) write_uuid = 0xFFF2;
    obdsim_chars[0].uuid.Char_UUID_16 = write_uuid;
    obdsim_chars[1].uuid.Char_UUID_16 = notify_uuid;

    // Register the event handler first: the ACI GATT adds below are
    // synchronous round-trips whose completion events need a handler.
    FURI_LOG_I(TAG, "reg handler");
    svc->event_handler = ble_event_dispatcher_register_svc_handler(obdsim_svc_event_handler, svc);

    Service_UUID_t svc_uuid_t;
    svc_uuid_t.Service_UUID_16 = svc_uuid;
    FURI_LOG_I(TAG, "adding svc");
    // 8 records: 6 attributes + headroom; 6 returned OUT_OF_MEMORY (0x98) on the CCCD.
    if(!ble_gatt_service_add(UUID_TYPE_16, &svc_uuid_t, PRIMARY_SERVICE, 8, &svc->svc_handle)) {
        FURI_LOG_E(TAG, "failed to add service");
        return NULL;
    }
    FURI_LOG_I(TAG, "svc added h=%u", svc->svc_handle);
    FURI_LOG_I(TAG, "adding write char");
    ble_gatt_characteristic_init(svc->svc_handle, &obdsim_chars[0], &svc->write_char);
    FURI_LOG_I(TAG, "adding notify char");
    ble_gatt_characteristic_init(svc->svc_handle, &obdsim_chars[1], &svc->notify_char);
    FURI_LOG_I(TAG, "chars added");
    svc->subscribed = false;
    svc->rx_cb = NULL;
    svc->running = true;
    FURI_LOG_I(TAG, "started, svc_handle=%u", svc->svc_handle);
    return svc;
}

void obdsim_svc_stop(ObdsimSvc* svc) {
    furi_check(svc);
    if(!svc->running) return;
    ble_event_dispatcher_unregister_svc_handler(svc->event_handler);
    ble_gatt_characteristic_delete(svc->svc_handle, &svc->write_char);
    ble_gatt_characteristic_delete(svc->svc_handle, &svc->notify_char);
    ble_gatt_service_delete(svc->svc_handle);
    svc->running = false;
    svc->subscribed = false;
    svc->rx_cb = NULL;
}

void obdsim_svc_set_rx_cb(ObdsimSvc* svc, ObdsimRxCallback cb, void* ctx) {
    furi_check(svc);
    svc->rx_ctx = ctx;
    svc->rx_cb = cb;
}

bool obdsim_svc_is_subscribed(const ObdsimSvc* svc) {
    furi_check(svc);
    return svc->subscribed;
}

bool obdsim_svc_notify(ObdsimSvc* svc, const uint8_t* data, uint16_t len) {
    furi_check(svc && data);
    if(!svc->running || len > OBD_SIM_NOTIFY_BUF) return false;
    memcpy(svc->notify_buf, data, len);
    return ble_gatt_characteristic_update(svc->svc_handle, &svc->notify_char, svc->notify_buf);
}
