#pragma once

#include "elm327.h"

// Handle one completed AT command. Writes the formatted wire response
// (echo/header/spaces/line-ending/prompt applied by the formatter) into out.
// Returns true when a response was written. Unrecognized commands produce "?".
bool elm327_handle_at(Elm327Session* s, const char* cmd, char* out, size_t cap);