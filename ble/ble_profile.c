#include "ble_profile.h"

#include <furi.h>
#include <furi_hal_version.h>
#include <furi_ble/profile_interface.h>
#include <gap.h>
#include <ble/core/ble_defs.h>
#include <ble/core/ble_std.h>
#include "ble_service.h"
#include "storage/configuration.h"

#define TAG "ObdsimProfile"

typedef struct {
    FuriHalBleProfileBase base;
    ObdsimSvc* svc;
} ObdsimProfile;

static FuriHalBleProfileBase* obdsim_profile_start(FuriHalBleProfileParams params) {
    const ObdsimConfig* cfg = params;
    FURI_LOG_I(TAG, "start enter");
    ObdsimProfile* profile = malloc(sizeof(ObdsimProfile));
    profile->base.config = obdsim_profile;
    profile->svc =
        cfg ? obdsim_svc_start(cfg->svc, cfg->notify, cfg->write) : obdsim_svc_start(0xFFF0, 0xFFF1, 0xFFF2);
    FURI_LOG_I(TAG, "profile started");
    return &profile->base;
}

static void obdsim_profile_stop(FuriHalBleProfileBase* base) {
    furi_check(base);
    furi_check(base->config == obdsim_profile);
    ObdsimProfile* profile = (ObdsimProfile*)base;
    if(profile->svc) obdsim_svc_stop(profile->svc);
    free(profile);
}

// Open link: no bonding, no pairing, so a headless ESP32 central can connect.
// adv_service is a 16-bit UUID hint; the 31-byte adv packet cannot hold a
// 128-bit UUID without overflowing (aci_gap_set_discoverable then fails).
static const GapConfig obdsim_gap_config = {
    .adv_service = {.UUID_Type = UUID_TYPE_16, .Service_UUID_16 = 0xFFF0},
    .appearance_char = 0x0000,
    .bonding_mode = false,
    .pairing_method = GapPairingNone,
    .conn_param = {.conn_int_min = 0x06, .conn_int_max = 0x18, .slave_latency = 0, .supervisor_timeout = 0},
};

static void obdsim_profile_get_gap_config(GapConfig* config, FuriHalBleProfileParams profile_params) {
    const ObdsimConfig* cfg = profile_params;
    furi_check(config);
    memcpy(config, &obdsim_gap_config, sizeof(GapConfig));
    memcpy(config->mac_address, furi_hal_version_get_ble_mac(), sizeof(config->mac_address));
    if(cfg && cfg->name[0]) {
        snprintf(config->adv_name, FURI_HAL_VERSION_DEVICE_NAME_LENGTH, "%c%s",
                 AD_TYPE_COMPLETE_LOCAL_NAME, cfg->name);
        config->adv_service.Service_UUID_16 = cfg->svc;
    } else {
        snprintf(config->adv_name, FURI_HAL_VERSION_DEVICE_NAME_LENGTH, "%cIOS-Vlink",
                 AD_TYPE_COMPLETE_LOCAL_NAME);
    }
}

static const FuriHalBleProfileTemplate obdsim_profile_template = {
    .start = obdsim_profile_start,
    .stop = obdsim_profile_stop,
    .get_gap_config = obdsim_profile_get_gap_config,
};

const FuriHalBleProfileTemplate* obdsim_profile = &obdsim_profile_template;

ObdsimSvc* obdsim_profile_get_svc(FuriHalBleProfileBase* base) {
    furi_check(base);
    furi_check(base->config == obdsim_profile);
    return ((ObdsimProfile*)base)->svc;
}
