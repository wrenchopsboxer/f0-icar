#pragma once

#include <stdint.h>
#include <stdbool.h>

// Virtual vehicle state shared by the OBD encoders (obd/) and the simulation
// core (simulation/). Portable: no Flipper headers.
typedef struct {
    uint16_t rpm;              // engine rpm
    uint8_t speed_kmh;         // vehicle speed
    uint8_t coolant_raw;       // coolant degC + 40
    uint16_t maf_raw;          // MAF g/s * 100
    uint8_t throttle_raw;      // throttle 0..255
    uint16_t voltage_mv;       // control module voltage, mV
    uint8_t load_raw;          // engine load 0..255
    uint8_t fuel_trim_b1;      // short term fuel trim B1
    uint8_t fuel_trim_b2;      // short term fuel trim B2
    uint8_t map_raw;           // intake manifold pressure, kPa
    uint8_t baro_raw;          // barometric pressure, kPa
    uint8_t intake_temp_raw;   // intake temp degC + 40
    uint16_t run_time_s;       // engine run time, s
    uint16_t distance_km;      // distance since codes cleared
    uint16_t clean_distance_km; // distance since DTC cleared
    uint8_t fuel_level_raw;    // fuel level 0..255
    uint8_t obd_std;           // OBD standard supported
    uint16_t fuel_air_raw;     // commanded fuel air (wideband)
    uint8_t air_temp_raw;      // underhood temp degC + 40
    uint8_t oil_temp_raw;      // oil temp degC + 40
    uint16_t fuel_rate_raw;    // fuel rate L/h * 20
    uint8_t gear;              // selected gear
    uint16_t monitor_status;   // MIL / readiness bits
    uint8_t fuel_system;       // fuel system status
    uint8_t fuel_type;         // fuel type code
} VehicleState;