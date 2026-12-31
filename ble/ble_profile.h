#pragma once

#include <furi_hal_bt.h>

// Custom BLE peripheral profile: advertises as IOS-Vlink, open (no pairing).
extern const FuriHalBleProfileTemplate* obdsim_profile;

// Retrieve the GATT service instance owned by a started profile.
struct ObdsimSvc;
typedef struct ObdsimSvc ObdsimSvc;
ObdsimSvc* obdsim_profile_get_svc(FuriHalBleProfileBase* base);
