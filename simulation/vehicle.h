#pragma once

#include <stdint.h>
#include <stdbool.h>

// Virtual vehicle state shared by the OBD encoders (obd/) and the simulation
// core (simulation/). Portable: no Flipper headers.
typedef struct {
    bool ignition_on;         // key on
    bool engine_running;      // engine cranking/running
    uint16_t rpm;              // engine rpm
    uint8_t speed_kmh;         // vehicle speed
    uint8_t accelerator_raw;   // accelerator pedal 0..255
    uint8_t throttle_raw;      // throttle 0..255
    uint8_t load_raw;          // engine load 0..255
    uint8_t coolant_raw;       // coolant degC + 40
    uint8_t oil_temp_raw;      // oil temp degC + 40
    uint8_t cvt_temp_raw;      // CVT fluid temp degC + 40
    uint8_t intake_temp_raw;   // intake temp degC + 40
    uint8_t ambient_raw;       // ambient temp degC + 40
    uint16_t voltage_mv;       // battery voltage, mV
    uint16_t charge_mv;        // charging voltage, mV
    float coolant_c;           // fractional coolant temp, degC (output boundary rounds)
    float oil_c;               // fractional oil temp, degC
    float cvt_c;               // fractional CVT fluid temp, degC
    float cool_target_c;       // scene-driven coolant target, degC
    float oil_target_c;        // scene-driven oil target, degC
    float cvt_target_c;        // scene-driven CVT target, degC
    uint16_t charge_target_mv; // scene-driven charging target, mV
    uint32_t scene_ms;         // elapsed time in the current scene, ms
    bool cranking;             // cold-start cranking phase
    uint16_t fuel_level_raw;   // fuel level 0..255
    uint32_t fuel_consumed_ml; // fuel consumed, ml
    uint16_t maf_raw;          // MAF g/s * 100
    uint8_t map_raw;           // intake manifold pressure, kPa
    uint8_t baro_raw;          // barometric pressure, kPa
    uint8_t fuel_trim_b1;      // short term fuel trim B1
    uint8_t fuel_trim_b2;      // short term fuel trim B2
    uint8_t fuel_trim_b1_lt;   // long term fuel trim B1
    uint8_t fuel_trim_b2_lt;   // long term fuel trim B2
    uint16_t run_time_s;       // engine run time, s
    uint32_t run_time_ms;      // engine run time accumulator, ms
    uint16_t distance_km;      // distance since codes cleared
    uint16_t clean_distance_km; // distance since DTC cleared
    uint8_t trans_position;    // transmission position (0=P,1=R,2=N,3=D)
    uint16_t cvt_ratio_x1000;  // CVT ratio * 1000
    bool mil;                  // malfunction indicator lamp
    uint8_t dtc_count;         // number of stored DTCs
    uint16_t dtcs[8];          // stored diagnostic trouble codes
    uint8_t pending_count;     // number of pending DTCs
    uint16_t pending[8];       // pending diagnostic trouble codes
    uint8_t perm_count;        // number of permanent DTCs
    uint16_t perm[8];          // permanent diagnostic trouble codes
    uint8_t obd_std;           // OBD standard supported
    uint16_t fuel_air_raw;     // commanded fuel air (wideband)
    uint8_t air_temp_raw;      // underhood temp degC + 40
    uint16_t fuel_rate_raw;    // fuel rate L/h * 20
    uint8_t gear;              // selected gear
    uint16_t monitor_status;   // MIL / readiness bits
    uint8_t fuel_system;       // fuel system status
    uint8_t fuel_type;         // fuel type code
    uint32_t rng;              // deterministic sensor-noise PRNG state
} VehicleState;

// Optional configuration for vehicle_init (seed drives future sensor noise).
typedef struct {
    uint32_t seed;
} VehicleConfig;

void vehicle_init(VehicleState* st, const VehicleConfig* cfg);
// Advance the simulation by dt_ms milliseconds (correlated sensors, §8).
void vehicle_step(VehicleState* st, uint32_t dt_ms);