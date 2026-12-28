#pragma once

#include "NetworkSecurity.h"
#include <ESPAsyncWebServer.h>

inline bool authorizeNetworkRequest(AsyncWebServerRequest *request, const char *password, bool allowPost)
{
    return handleAuthorizedRequest(request, password, allowPost,
                                   AsyncAuthType::AUTH_BASIC, HTTP_POST);
}
