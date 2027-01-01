#pragma once

#include <stdint.h>

#include "vehicle.h"

// Deterministic xorshift PRNG.
uint32_t sim_prng(uint32_t* s);

// Exponential approach of cur toward target with rate k per second.
int sim_approach(int cur, int target, float k, float dt_s);
uint16_t sim_approach_u16(uint16_t cur, uint16_t target, float k, float dt_s);
float sim_approach_f(float cur, float target, float k, float dt_s);

// Engine RPM / load / MAF / fuel / runtime / voltage.
void engine_step(VehicleState* st, uint32_t dt_ms);