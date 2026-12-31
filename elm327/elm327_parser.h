#pragma once

#include "elm327.h"

// Feed one byte. Returns true when a complete command is ready in
// elm327_command(). An empty line repeats the previous command.
bool elm327_feed(Elm327Session* s, uint8_t b);
const char* elm327_command(const Elm327Session* s);
void elm327_clear_input(Elm327Session* s);
