#pragma once

#include "elm327.h"

// Assemble the wire response for `body` according to the session's formatting
// config: echo, header (ATH), spaces (ATS), line ending (ATL) and the '>'
// prompt. Writes a NUL-terminated string into out (cap bytes); never emits a
// NUL inside the payload.
void elm327_format(const Elm327Session* s, const char* body, char* out, size_t cap);