#include <Update.h>
#include <LittleFS.h>
#include "net/PIDKiln_http_internal.h"
#if PK_FEATURE_LOCAL_UI
#include <U8g2lib.h>
extern U8G2_ST7920_128X64_F_HW_SPI u8g2;
#endif

char *screenshot;
#if PK_FEATURE_LOCAL_UI
void out(const char *s){strcat(screenshot,s);}
void do_screenshot(AsyncWebServerRequest *request){
  if (!_webAuth(request))
    return;

  screenshot=(char *)MALLOC(SCREEN_W*SCREEN_H*2*sizeof(char)+1);
  if(screenshot==NULL){
    pk_fault(PR_ERR_NONE, PK_LANE_OPS, PK_SEV_ERROR, "screenshot alloc failed");
    request->send(500);
    return;
  }
  *screenshot='\0';

  AsyncResponseStream *response = request->beginResponseStream("image/x-portable-bitmap");
  response->addHeader("Server","ESP Async Web Server");
  response->addHeader("Content-Disposition","attachment; filename=\"PIDKiln_screenshot.pbm\"");

  u8g2_WriteBufferPBM2(u8g2.getU8g2(),out);
  response->println(screenshot);
  free(screenshot); screenshot=NULL;
  
  request->send(response);
}
#endif


// Firmware-only upload/update.
// LittleFS images are not updated over HTTP — use PlatformIO uploadfs.
//
void handleDoUpdate(AsyncWebServerRequest *request, const String& filename, size_t index, uint8_t *data, size_t len, bool final) {
  (void)filename;
  if (!index){
    DBG dbgLog(LOG_INFO,"[HTTP] Beginning firmware update\n");
    Activity_Note("OTA started");
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
      Update.printError(Serial);
      pk_fault(PR_ERR_NONE, PK_LANE_OPS, PK_SEV_ERROR, "OTA begin failed");
      request->send(500, "text/plain", "OTA begin failed");
      return;
    }
  }

  if (Update.hasError())
    return;

  if (Update.write(data, len) != len) {
    Update.printError(Serial);
    pk_fault(PR_ERR_NONE, PK_LANE_OPS, PK_SEV_ERROR, "OTA write failed");
    return;
  }

  if (final) {
    if (!Update.end(true)) {
      Update.printError(Serial);
      char msg[96];
      snprintf(msg, sizeof(msg), "OTA end failed err=%u", (unsigned)Update.getError());
      pk_fault(PR_ERR_NONE, PK_LANE_OPS, PK_SEV_ERROR, msg);
      request->send(500, "text/plain", msg);
      return;
    }
    DBG dbgLog(LOG_INFO, "[HTTP] Update complete\n");
    Activity_Note("OTA complete — rebooting");
    AsyncWebServerResponse *response =
        request->beginResponse(200, "text/plain", "Please wait while the device reboots...");
    response->addHeader("Refresh", "20; url=/about.html");
    response->addHeader("Connection", "close");
    request->send(response);
    delay(1000);
    DBG Serial.flush();
    Restart_ESP("OTA");
  }
}
