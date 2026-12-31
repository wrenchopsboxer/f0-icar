# BLE feasibility

Filled in by Task 3 (BLE proof of concept). Open questions to answer on
hardware:

1. Does advertising auto-restart after central disconnect, or must the app
   re-arm it from a disconnect event?
2. What ATT MTU does the STM32WB Light stack negotiate, and does
   `ble_gatt_characteristic_update` fragment or truncate notifications
   larger than the MTU?
3. Unleashed API version and confirmation that `bt_profile_start`,
   `bt_profile_restore_default`, `ble_gatt_*` and
   `furi_hal_bt_start_advertising` are exported to FAPs.
