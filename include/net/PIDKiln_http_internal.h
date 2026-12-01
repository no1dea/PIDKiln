#pragma once
/*
 * HTTP / API bring-up and shared helpers for PIDKiln_http*.cpp.
 * SETUP_* prototypes stay visible when those features are compiled out so
 * src/core/PIDKiln_stubs.cpp can provide the no-op definitions.
 */
#include "PIDKiln.h"
#include "net/PIDKiln_webhost.h"

void SETUP_WebServer(void);
void STOP_WebServer();
void SETUP_Api(void);

#define JS_UPLOT "https://cdn.jsdelivr.net/npm/uplot@1.6.31/dist/uPlot.iife.min.js"
#define CSS_UPLOT "https://cdn.jsdelivr.net/npm/uplot@1.6.31/dist/uPlot.min.css"

#if PK_FEATURE_HTTP
#define server WebHost_Server()
#define _webAuth WebHost_Auth

String html_escape_string(const char *s);

void POST_Handle_Delete(AsyncWebServerRequest *request);
void GET_Handle_Delete(AsyncWebServerRequest *request);
void GET_Handle_Load(AsyncWebServerRequest *request);
void handleDoUpdate(AsyncWebServerRequest *request, const String &filename, size_t index,
                    uint8_t *data, size_t len, bool final);
#if PK_FEATURE_LOCAL_UI
void do_screenshot(AsyncWebServerRequest *request);
#endif
#endif
