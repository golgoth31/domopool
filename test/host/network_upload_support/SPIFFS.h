#pragma once

// Share the valid in-memory file and failure controls with the HTTP runtime
// suite so the authenticated success and null-open fixtures cannot drift.
#include "../network_http_support/SPIFFS.h"
