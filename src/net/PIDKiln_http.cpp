#include <WiFi.h>
#include <LittleFS.h>
#include <soc/efuse_reg.h>
#include <Esp.h>
#include <Update.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "PIDKiln.h"
#include "net/PIDKiln_http_internal.h"

boolean delete_file(File &newFile);
boolean check_valid_chars(byte a);
boolean valid_filename(char *file);


// Other variables
//
char *Errors;         // pointer to string if there are some errors during POST

/* Async template callbacks must return String — build once from a stack buffer. */
static String http_buf(const char *s) {
  return s ? String(s) : String();
}

static String http_fmt(const char *fmt, ...) {
  char buf[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  return String(buf);
}

/*
** Core/main HTTP functions
**
*/

// Template preprocessor for preferences - preferences.html
//
String Preferences_parser(const String& var){

      if(var=="WiFi_SSID") return String(Prefs[PRF_WIFI_SSID].value.str);
 else if(var=="WiFi_Password") return String(Prefs[PRF_WIFI_PASS].value.str);
 else if(var=="WiFi_Mode0" && Prefs[PRF_WIFI_MODE].value.uint8==0) return "checked";
 else if(var=="WiFi_Mode1" && Prefs[PRF_WIFI_MODE].value.uint8==1) return "checked";
 else if(var=="WiFi_Mode2" && Prefs[PRF_WIFI_MODE].value.uint8==2) return "checked";
 else if(var=="WiFi_Mode3" && Prefs[PRF_WIFI_MODE].value.uint8==3) return "checked";
 else if(var=="WiFi_Retry_cnt") return String(Prefs[PRF_WIFI_RETRY_CNT].value.uint8);
 else if(var=="WiFi_AP_Name") return String(Prefs[PRF_WIFI_AP_NAME].value.str);
 else if(var=="WiFi_AP_Pass") return String(Prefs[PRF_WIFI_AP_PASS].value.str);

 else if(var=="HTTP_Local_JS0" && Prefs[PRF_HTTP_JS_LOCAL].value.uint8==0) return "checked";
 else if(var=="HTTP_Local_JS1" && Prefs[PRF_HTTP_JS_LOCAL].value.uint8==1) return "checked";
 
 else if(var=="Auth_Username") return String(Prefs[PRF_AUTH_USER].value.str);
 else if(var=="Auth_Password") return String(Prefs[PRF_AUTH_PASS].value.str);
 
 else if(var=="NTP_Server1") return String(Prefs[PRF_NTPSERVER1].value.str);
 else if(var=="NTP_Server2") return String(Prefs[PRF_NTPSERVER2].value.str);
 else if(var=="NTP_Server3") return String(Prefs[PRF_NTPSERVER3].value.str);
 else if(var=="GMT_Offset_sec") return String(Prefs[PRF_GMT_OFFSET].value.int16);
 else if(var=="Daylight_Offset_sec") return String(Prefs[PRF_DAYLIGHT_OFFSET].value.int16);
 else if(var=="Initial_Date") return String(Prefs[PRF_INIT_DATE].value.str);
 else if(var=="Initial_Time") return String(Prefs[PRF_INIT_TIME].value.str);
 
 else if(var=="MIN_Temperature") return String(Prefs[PRF_MIN_TEMP].value.uint8);
 else if(var=="MAX_Temperature") return String(Prefs[PRF_MAX_TEMP].value.uint16);
 else if(var=="MAX_Housing_Temperature") return String(Prefs[PRF_MAX_HOUSING_TEMP].value.uint16);
 else if(var=="Alarm_Timeout") return String(Prefs[PRF_ALARM_TIMEOUT].value.uint16);
 else if(var=="Alarm_On_End0" && Prefs[PRF_ALARM_ON_END].value.uint8==0) return "checked";
 else if(var=="Alarm_On_End1" && Prefs[PRF_ALARM_ON_END].value.uint8==1) return "checked";
 else if(var=="Thermal_Runaway") return String(Prefs[PRF_THERMAL_RUN].value.uint16);
 else if(var=="MAX31855_Error_Grace_Count") return String(Prefs[PRF_ERROR_GRACE_COUNT].value.uint8);
 else if(var=="MAX31855_NC_Grace_Count") return String(Prefs[PRF_NC_GRACE_COUNT].value.uint8);
 else if(var=="Fault_Hold_Enable0" && Prefs[PRF_FAULT_HOLD_ENABLE].value.uint8==0) return "checked";
 else if(var=="Fault_Hold_Enable1" && Prefs[PRF_FAULT_HOLD_ENABLE].value.uint8==1) return "checked";
 else if(var=="Fault_Hold_Timeout") return String(Prefs[PRF_FAULT_HOLD_TIMEOUT].value.uint16);
 else if(var=="Stuck_Heat_Watch") return String(Prefs[PRF_STUCK_HEAT_WATCH].value.uint16);
 else if(var=="WiFi_Reconnect0" && Prefs[PRF_WIFI_RECONNECT].value.uint8==0) return "checked";
 else if(var=="WiFi_Reconnect1" && Prefs[PRF_WIFI_RECONNECT].value.uint8==1) return "checked";
 else if(var=="Syslog_Fail_Disable") return String(Prefs[PRF_SYSLOG_FAIL_DISABLE].value.uint8);

 else if(var=="PID_Window") return String(Prefs[PRF_PID_WINDOW].value.uint16);
 else if(var=="PID_Kp") return String(Prefs[PRF_PID_KP].value.vfloat);
 else if(var=="PID_Ki") return String(Prefs[PRF_PID_KI].value.vfloat);
 else if(var=="PID_Kd") return String(Prefs[PRF_PID_KD].value.vfloat);
 else if(var=="PID_POE0" && Prefs[PRF_PID_POE].value.uint8==0) return "checked";
 else if(var=="PID_POE1" && Prefs[PRF_PID_POE].value.uint8==1) return "checked";
 else if(var=="PID_Temp_Threshold") return String(Prefs[PRF_PID_TEMP_THRESHOLD].value.int16);
 
 else if(var=="RUN_Window") return String(Prefs[PRF_RUN_WINDOW].value.uint16);
 else if(var=="RUN_Limit") return String(Prefs[PRF_RUN_LIMIT].value.uint16);

 else if(var=="DBG_Serial0" && Prefs[PRF_DBG_SERIAL].value.uint8==0) return "selected";
 else if(var=="DBG_Serial1" && Prefs[PRF_DBG_SERIAL].value.uint8==1) return "selected";
 else if(var=="DBG_Level0" && Prefs[PRF_DBG_LEVEL].value.uint8==0) return "selected";
 else if(var=="DBG_Level1" && Prefs[PRF_DBG_LEVEL].value.uint8==1) return "selected";
 else if(var=="DBG_Level2" && Prefs[PRF_DBG_LEVEL].value.uint8==2) return "selected";
 else if(var=="DBG_Syslog0" && Prefs[PRF_DBG_SYSLOG].value.uint8==0) return "selected";
 else if(var=="DBG_Syslog1" && Prefs[PRF_DBG_SYSLOG].value.uint8==1) return "selected";
 else if(var=="DBG_Syslog_Port") return String(Prefs[PRF_SYSLOG_PORT].value.uint16);
 else if(var=="DBG_Syslog_Srv") return String(Prefs[PRF_SYSLOG_SRV].value.str);

 else if(var=="Pin_SSR1") return String(Prefs[PRF_PIN_SSR1].value.uint8);
 else if(var=="Pin_MAXCS1") return String(Prefs[PRF_PIN_MAXCS1].value.uint8);
 else if(var=="Pin_EMR") return String(Prefs[PRF_PIN_EMR].value.uint8);
 else if(var=="Pin_SSR2") return String(Prefs[PRF_PIN_SSR2].value.uint8);
 else if(var=="Pin_MAXCS2") return String(Prefs[PRF_PIN_MAXCS2].value.uint8);
 else if(var=="Pin_Energy") return String(Prefs[PRF_PIN_ENERGY].value.uint8);
 else if(var=="Pin_Alarm") return String(Prefs[PRF_PIN_ALARM].value.uint8);
 else if(var=="Pin_EncA") return String(Prefs[PRF_PIN_ENC_A].value.uint8);
 else if(var=="Pin_EncB") return String(Prefs[PRF_PIN_ENC_B].value.uint8);
 else if(var=="Pin_EncBtn") return String(Prefs[PRF_PIN_ENC_BTN].value.uint8);

 else if(var=="ERRORS" && Errors){
  String out=http_fmt("<div class=error>There were errors: %s</div>", Errors);
  DBG dbgLog(LOG_DEBUG,"[HTTP] Prefs form errors: %s\n", Errors);
  free(Errors);Errors=NULL;
  return out;
 }
 return String();
}


// Template preprocessor for debug screen - debug_board.html
//
String Debug_ESP32(const String& var){

 //return String();

 // Main chip parameters
 //
 if(var=="CHIP_ID"){
   uint64_t chipid;
   char tmp[14];
   chipid=ESP.getEfuseMac();//The chip ID is essentially its MAC address(length: 6 bytes).
   sprintf(tmp,"%04X%08X",(uint16_t)(chipid>>32),(uint32_t)chipid);
   DBG dbgLog(LOG_INFO,"[HTTP] Chip id: %s\n",tmp);
   return String(tmp);
 }else if (var=="SDK_VERSION") return String(ESP.getSdkVersion());
 else if (var=="CPU_FREQ") return String(ESP.getCpuFreqMHz());
 else if (var=="CHIP_REV") return String(ESP.getChipRevision());
 else if (var=="CHIP_MODEL") return String(ESP.getChipModel());
 else if (var=="CHIP_CORES") return String(ESP.getChipCores());
 else if (var=="CHIP_REVF") return String(REG_READ(EFUSE_BLK0_RDATA3_REG) >> 15, BIN);
 else if (var=="MAC_ADDRESS") return String(WiFi.macAddress());
 // SPI Flash RAM parameters
 //
 else if (var=="SFLASH_RAM"){
   float flashChipSize = (float)ESP.getFlashChipSize() / 1024.0 / 1024.0;
   DBG dbgLog(LOG_INFO,"[HTTP] flashChipSize: %f\n",flashChipSize);
   return String(flashChipSize);
 }else if (var=="FLASH_FREQ"){
   float flashFreq = (float)ESP.getFlashChipSpeed() / 1000.0 / 1000.0;
   DBG dbgLog(LOG_INFO,"[HTTP] flashFreq: %f\n",flashFreq);
   return String(flashFreq);
 }else if (var=="SKETCH_SIZE"){
   float sketchSize = (float)ESP.getSketchSize() / 1024;
   DBG dbgLog(LOG_INFO,"[HTTP] sketchSize: %f\n",sketchSize);
   return String(sketchSize);
 }else if (var=="SKETCH_TOTAL"){ // There is an error in ESP framework that shows Total space as freespace - wrong name for the function
   float freeSketchSpace = (float)ESP.getFreeSketchSpace() / 1024;
   DBG dbgLog(LOG_INFO,"[HTTP] freeSketchSpace: %f\n",freeSketchSpace);
   return String(freeSketchSpace);
 }else if (var=="FLASH_MODE"){
   String mode;
   FlashMode_t fMode = (FlashMode_t)ESP.getFlashChipMode();
   if(fMode==FM_QIO) mode="QIO (0) Quad I/O - Fastest";
   else if(fMode==FM_QOUT) mode="QOUT (1) Quad Output - 15% slower than QIO";
   else if(fMode==FM_DIO) mode="DIO (2) Dual I/O - 45% slower than QIO";
   else if(fMode==FM_DOUT) mode="DOUT (3) Dual Output - 50% slower than QIO";
   else if(fMode==FM_FAST_READ) mode="FAST_READ (4)";
   else if(fMode==FM_SLOW_READ) mode="SLOW_READ (5)";
   else mode="Unknown";
   DBG dbgLog(LOG_DEBUG,"[HTTP] flashChipMode: %s\n",mode.c_str());
   DBG dbgLog(LOG_DEBUG,"[HTTP] flashChipMode: %d\n",(byte)fMode);
   return String(mode);
 }
 // PSRAM parameters
 //
 else if (var=="TOTAL_PSRAM"){
   float psramSize = (float)ESP.getPsramSize() / 1024;
   DBG dbgLog(LOG_INFO,"[HTTP] psramSize: %f\n",psramSize);
   return String(psramSize);
 }else if (var=="FREE_PSRAM"){
   float freePsram = (float)ESP.getFreePsram() / 1024;
   DBG dbgLog(LOG_DEBUG,"[HTTP] freePsram: %f\n",freePsram);
   return String(freePsram);
 }else if (var=="SMALEST_PSRAM"){
   float minFreePsram = (float)ESP.getMinFreePsram() / 1024;
   DBG dbgLog(LOG_DEBUG,"[HTTP] minFreePsram: %f\n",minFreePsram);
   return String(minFreePsram);
 }else if (var=="LARGEST_PSRAM"){
   float maxAllocPsram = (float)ESP.getMaxAllocPsram() / 1024;
   DBG dbgLog(LOG_DEBUG,"[HTTP] maxAllocPsram: %f\n",maxAllocPsram);
   return String(maxAllocPsram);
 }
 // RAM parameters
 //
 else if (var=="TOTAL_HEAP"){
   float heapSize = (float)ESP.getHeapSize() / 1024;
   DBG dbgLog(LOG_DEBUG,"[HTTP] heapSize: %f\n",heapSize);
   return String(heapSize);
 }else if (var=="FREE_HEAP"){
   float freeHeap = (float)ESP.getFreeHeap() / 1024;
   DBG dbgLog(LOG_DEBUG,"[HTTP] freeHeap: %f\n",freeHeap);
   return String(freeHeap);
 }else if (var=="SMALEST_HEAP"){
   float minFreeHeap = (float)ESP.getMinFreeHeap() / 1024;
   DBG dbgLog(LOG_DEBUG,"[HTTP] minFreeHeap: %f\n",minFreeHeap);
   return String(minFreeHeap);
 }else if (var=="LARGEST_HEAP"){
   float maxAllocHeap = (float)ESP.getMaxAllocHeap() / 1024;
   DBG dbgLog(LOG_DEBUG,"[HTTP] maxAllocHeap: %f\n",maxAllocHeap);
   return String(maxAllocHeap);
 }
 // LittleFS parameters
 //
 else if (var=="TOTAL_KB"){
   float fileTotalKB = (float)LittleFS.totalBytes() / 1024.0;
   return String(fileTotalKB);
 }
 else if (var=="USED_KB"){
   float fileUsedKB = (float)LittleFS.usedBytes() / 1024.0;
   return String(fileUsedKB);
 }
 else return String();
 
 DBG return String();
}


/* Single LittleFS HTML templates with <!--PIDKILN_ROWS--> injection point. */
static const char *ROWS_MARKER = "<!--PIDKILN_ROWS-->";

static void html_escape_write(AsyncResponseStream *response, const char *s) {
  if (!s)
    return;
  for (; *s; ++s) {
    switch (*s) {
    case '&':
      response->print("&amp;");
      break;
    case '<':
      response->print("&lt;");
      break;
    case '>':
      response->print("&gt;");
      break;
    case '"':
      response->print("&quot;");
      break;
    case '\'':
      response->print("&#39;");
      break;
    default:
      response->print(*s);
      break;
    }
  }
}

String html_escape_string(const char *s) {
  String out;
  if (!s)
    return out;
  for (; *s; ++s) {
    switch (*s) {
    case '&':
      out += F("&amp;");
      break;
    case '<':
      out += F("&lt;");
      break;
    case '>':
      out += F("&gt;");
      break;
    case '"':
      out += F("&quot;");
      break;
    case '\'':
      out += F("&#39;");
      break;
    default:
      out += *s;
      break;
    }
  }
  return out;
}

/* Marker has no self-overlap; restart on mismatch is safe. */
static bool find_marker_offset(const char *path, const char *marker, size_t *at) {
  File f = LittleFS.open(path, "r");
  if (!f)
    return false;
  size_t mlen = strlen(marker);
  size_t match = 0;
  size_t idx = 0;
  while (f.available()) {
    char c = (char)f.read();
    if (c == marker[match]) {
      match++;
      if (match == mlen) {
        *at = idx + 1 - mlen;
        f.close();
        return true;
      }
    } else if (c == marker[0]) {
      match = 1;
    } else {
      match = 0;
    }
    idx++;
  }
  f.close();
  return false;
}

static bool stream_fs_range(AsyncResponseStream *response, const char *path,
                            size_t start, size_t length) {
  File f = LittleFS.open(path, "r");
  if (!f)
    return false;
  if (start && !f.seek(start)) {
    f.close();
    return false;
  }
  uint8_t buf[256];
  while (length) {
    size_t chunk = length > sizeof(buf) ? sizeof(buf) : length;
    size_t n = f.read(buf, chunk);
    if (!n)
      break;
    response->write(buf, n);
    length -= n;
  }
  f.close();
  return true;
}

static bool stream_fs_after(AsyncResponseStream *response, const char *path,
                            size_t start) {
  File f = LittleFS.open(path, "r");
  if (!f)
    return false;
  size_t sz = f.size();
  f.close();
  if (start > sz)
    return false;
  return stream_fs_range(response, path, start, sz - start);
}

typedef void (*listing_rows_fn)(AsyncResponseStream *response);

static bool stream_listing_template(AsyncResponseStream *response, const char *path,
                                    listing_rows_fn emit_rows) {
  size_t at = 0;
  size_t mlen = strlen(ROWS_MARKER);
  if (!find_marker_offset(path, ROWS_MARKER, &at))
    return false;
  if (!stream_fs_range(response, path, 0, at))
    return false;
  if (emit_rows)
    emit_rows(response);
  return stream_fs_after(response, path, at + mlen);
}

static void write_size_with_unit(AsyncResponseStream *response, uint32_t bytes) {
  if (bytes < 999)
    response->printf("%u B", (unsigned)bytes);
  else
    response->printf("%u KiB", (unsigned)(bytes / 1024));
}

static void write_program_rows(AsyncResponseStream *response) {
  for (uint16_t a = 0; a < Programs_DIR_size; a++) {
    char path[64];
    const char *display_name =
        Programs_DIR[a].name[0] ? Programs_DIR[a].name : Programs_DIR[a].filename;
    snprintf(path, sizeof(path), "%s/%s", PRG_Directory, Programs_DIR[a].filename);
    response->print(F("<tr><td><img src=\"/icons/heat.png\" alt=\"\"></td><td>"));
    html_escape_write(response, display_name);
    response->print(F("</td><td>"));
    write_size_with_unit(response, Programs_DIR[a].filesize);
    response->print(F("</td><td>"));
    if (Programs_DIR[a].description[0])
      html_escape_write(response, Programs_DIR[a].description);
    response->print(F("</td><td><a href=\"/program_edit.html?prog="));
    html_escape_write(response, Programs_DIR[a].filename);
    response->print(F("\">edit</a></td><td><a href=\"/load.html?prog_name="));
    html_escape_write(response, Programs_DIR[a].filename);
    response->print(F("\">load</a></td><td><a href=\"/delete.html?prog_name="));
    html_escape_write(response, Programs_DIR[a].filename);
    response->print(F("\">delete</a></td><td><a href=\""));
    html_escape_write(response, path);
    response->print(F("\" download=\""));
    html_escape_write(response, Programs_DIR[a].filename);
    response->print(F("\">download</a></td></tr>\n"));
  }
}

static void write_run_rows(AsyncResponseStream *response) {
  for (uint16_t a = 0; a < Runs_DIR_size; a++) {
    const char *stem = Runs_DIR[a].filename;
    response->print(F("<tr><td><a href=\"/run_view.html?run="));
    html_escape_write(response, stem);
    response->print(F("\">"));
    html_escape_write(response, stem);
    response->print(F("</a></td><td>"));
    write_size_with_unit(response, Runs_DIR[a].filesize);
    response->print(F("</td><td>"));
    if (Runs_DIR[a].name[0])
      html_escape_write(response, Runs_DIR[a].name);
    response->print(F("</td><td><a href=\"/delete.html?run_name="));
    html_escape_write(response, stem);
    response->print(F("\">delete</a></td><td><a href=\"#\" class=\"run-download\" data-stem=\""));
    html_escape_write(response, stem);
    response->print(F("\">download</a></td></tr>\n"));
  }
}

// Dynamic /programs/index.html — stream template + inject rows (no FS rewrite).
//
void handleProgramsIndex(AsyncWebServerRequest *request) {
  if (!_webAuth(request))
    return;
  if (Load_programs_dir()) {
    request->send(500, "text/plain", "Cannot load programs directory");
    return;
  }
  size_t marker_at = 0;
  if (!find_marker_offset("/programs/index.html", ROWS_MARKER, &marker_at)) {
    request->send(500, "text/plain",
                  "Missing or invalid /programs/index.html (need <!--PIDKILN_ROWS-->)");
    return;
  }
  AsyncResponseStream *response = request->beginResponseStream("text/html");
  stream_listing_template(response, "/programs/index.html", write_program_rows);
  request->send(response);
}

// Dynamic /runs/index.html
//
void handleRunsIndex(AsyncWebServerRequest *request) {
  if (!_webAuth(request))
    return;
  if (Load_RUNS_Dir()) {
    request->send(500, "text/plain", "Cannot load runs directory");
    return;
  }
  size_t marker_at = 0;
  if (!find_marker_offset("/runs/index.html", ROWS_MARKER, &marker_at)) {
    request->send(500, "text/plain",
                  "Missing or invalid /runs/index.html (need <!--PIDKILN_ROWS-->)");
    return;
  }
  AsyncResponseStream *response = request->beginResponseStream("text/html");
  stream_listing_template(response, "/runs/index.html", write_run_rows);
  request->send(response);
}


/* HTTP UI live chart feed — RAM ring + program profile (not /api/v1). */
static void print_program_profile_json(AsyncResponseStream *response) {
  KilnTelemetry telem;
  Kiln_ReadTelemetry(&telem);
  response->print('[');
  if (!telem.program_run_size || !Program_run) {
    response->print(']');
    return;
  }
  time_t current_time = telem.program_run_start ? telem.program_run_start : time(NULL);
  double y0 = telem.program_start_temp ? (double)telem.program_start_temp : telem.kiln_temp;
  response->printf("{\"t\":%ld,\"y\":%.1f}", (long)current_time, y0);
  for (uint16_t a = 0; a < telem.program_run_size && a < Program_run_size; a++) {
    current_time += Program_run[a].togo * 60;
    response->printf(",{\"t\":%ld,\"y\":%u}", (long)current_time, Program_run[a].temp);
    current_time += Program_run[a].dwell * 60;
    response->printf(",{\"t\":%ld,\"y\":%u}", (long)current_time, Program_run[a].temp);
  }
  response->print(']');
}

static void handleChartJson(AsyncWebServerRequest *request) {
  if (!_webAuth(request))
    return;

  uint32_t since = 0;
  if (request->hasParam("since")) {
    since = (uint32_t)strtoul(request->getParam("since")->value().c_str(), NULL, 10);
  }
  /* Incremental polls keep program polyline client-side — omit to cut payload */
  const bool include_program = (since == 0);

  AsyncResponseStream *response = request->beginResponseStream("application/json");
  response->print('{');
  response->printf("\"gen\":%lu,", (unsigned long)ChartRing_Gen());
  response->print("\"log_path\":");
  if (CSVFile) {
    const char *path = CSVFile.path();
    response->print('"');
    if (path) {
      for (const char *p = path; *p; ++p) {
        if (*p == '"' || *p == '\\')
          response->print('\\');
        response->print(*p);
      }
    }
    response->print('"');
  } else {
    response->print("null");
  }
  response->print(",\"program\":");
  if (include_program)
    print_program_profile_json(response);
  else
    response->print("null");
  response->print(",\"points\":");
  ChartRing_PrintPointsJson(*response, since);
  response->print('}');
  request->send(response);
}


// Template preprocessor for main view - index.html, about and perhaps others
//
String About_parser(const String& var) {
  DBG dbgLog(LOG_DEBUG, "[HTTP] About template var: %s\n", var.c_str());
  if (var == "VERSION")
    return http_fmt("%s %s", PVer, PDate);
  return String();
}


/* Upload outcome is reported from the POST completion handler — not from the
 * chunk callback. Calling request->send() there races the completion handler's
 * empty 200 and leaves the browser on a blank /upload page. */
enum {
  UPLOAD_OK = 0,
  UPLOAD_TOO_LARGE,
  UPLOAD_NAME_LONG,
  UPLOAD_NAME_BAD,
  UPLOAD_BAD_CHARS,
  UPLOAD_INVALID_PROG
};

static uint8_t g_upload_outcome = UPLOAD_OK;
static uint8_t g_upload_prog_err = 0;

static void handleUploadDone(AsyncWebServerRequest *request) {
  if (!_webAuth(request))
    return;

  switch (g_upload_outcome) {
  case UPLOAD_OK:
    request->redirect("/programs/");
    return;
  case UPLOAD_TOO_LARGE:
    request->send(406, "text/html", http_fmt(
      "<html><body><h1>File is too large!</h1> Current limit is %d<br><br>"
      "<a href=/programs/>Return to programs</a></body></html>",
      MAX_Prog_File_Size));
    return;
  case UPLOAD_NAME_LONG:
    request->send(406, "text/html", http_fmt(
      "<html><body><h1>Filename is too long!</h1> Limit is %d for path "
      "(%d for program name).<br><br><a href=/programs/>Return to programs</a></body></html>",
      MAX_FILENAME, MAX_PROGNAME));
    return;
  case UPLOAD_NAME_BAD:
    request->send(406, "text/html",
      "<html><body><h1>Filename is bad!</h1> Use letters, numbers and . _ "
      "signs.<br><br><a href=/programs/>Return to programs</a></body></html>");
    return;
  case UPLOAD_BAD_CHARS:
    request->send(406, "text/html",
      "<html><body><h1>File contains not allowed character(s)!</h1> "
      "Use letters, numbers and basic ASCII symbols.<br><br>"
      "<a href=/programs/>Return to programs</a></body></html>");
    return;
  case UPLOAD_INVALID_PROG:
    request->send(406, "text/html", http_fmt(
      "<html><body><h1>Program structure is incorrect!</h1> Error code %u."
      "<br><br><a href=/programs/>Return to programs</a></body></html>",
      g_upload_prog_err));
    return;
  default:
    request->redirect("/programs/");
    return;
  }
}

// Manages new program upload
// Abort if file too big or contains not allowed characters
void handleUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final){
static File newFile;
static boolean abort=false;
static char upload_path[MAX_FILENAME + 1];

  // Skip remaining chunks after a failed validation
  if(abort){
    if(final){
      abort=false;
      if(newFile) delete_file(newFile);
    }
    return;
  }

  // Checking how much has been uploaded - if more then MAX_Prog_File_Size - abort
  if(len+index>MAX_Prog_File_Size){
     DBG dbgLog(LOG_DEBUG,"[HTTP] Uploaded file too large! Aborting\n");
     g_upload_outcome = UPLOAD_TOO_LARGE;
     abort=true;
     if(newFile) delete_file(newFile);
     return;
  }
    
  if(!index){
    g_upload_outcome = UPLOAD_OK;
    g_upload_prog_err = 0;
    abort = false;
    snprintf(upload_path, sizeof(upload_path), "%s/%s", PRG_Directory, filename.c_str());
    DBG dbgLog(LOG_INFO,"[HTTP] UploadStart: %s\n", upload_path);
    
    // Check if declared file size in header is not too large
    if(request->hasHeader("Content-Length")){
      const AsyncWebHeader* h = request->getHeader("Content-Length");
      if(h->value().toInt()>MAX_Prog_File_Size){
        DBG dbgLog(LOG_DEBUG,"[HTTP] Uploaded file too large! Aborting\n");
        g_upload_outcome = UPLOAD_TOO_LARGE;
        abort=true;
        return;
      }
    }

    // Abort if filename is too long (otherwise esp will not write file to LittleFS silently!)
    if(strlen(upload_path)>MAX_FILENAME){
      DBG dbgLog(LOG_DEBUG,"[HTTP] Uploaded filename is too large! Aborting\n");
      g_upload_outcome = UPLOAD_NAME_LONG;
      abort=true;
      return;
    }

    char tmp_filename[MAX_PROGNAME];
    strncpy(tmp_filename, filename.c_str(), sizeof(tmp_filename) - 1);
    tmp_filename[sizeof(tmp_filename) - 1] = '\0';
    // Abort if filename contains not allowed characters or trys to overwrite index.html
    if(!valid_filename(tmp_filename) || filename.compareTo("index.html")==0){
      DBG dbgLog(LOG_DEBUG,"[HTTP] Uploaded filename containg bad characters! Aborting\n");
      g_upload_outcome = UPLOAD_NAME_BAD;
      abort=true;
      return;
    }
    
    if (newFile) newFile.close();
    newFile = LittleFS.open(upload_path, "w");
  }
  DBG dbgLog(LOG_DEBUG,"[HTTP] Next iteration of file upload...\n");
  for(size_t i=0; i<len; i++){
    if(!check_valid_chars(data[i])){ // Basic sanitization - check for allowed characters
      delete_file(newFile);
      DBG dbgLog(LOG_ERR,"[HTTP] Basic program check failed!\n");
      g_upload_outcome = UPLOAD_BAD_CHARS;
      abort=true;
      return;
    }else newFile.write(data[i]);
  }
  if(final){
    newFile.flush();
    DBG dbgLog(LOG_DEBUG,"[HTTP] UploadEnd: %s, %d B\n", newFile.name(), newFile.size());
    newFile.close();

    char fname[22];
    strncpy(fname, filename.c_str(), sizeof(fname) - 1);
    fname[sizeof(fname) - 1] = '\0';
    DBG dbgLog(LOG_INFO,"[HTTP] Checking uploaded program structure: '%s'\n",fname); 
    uint8_t err=Load_program(fname);
    
    if(err){  // program did not validate correctly
      g_upload_outcome = UPLOAD_INVALID_PROG;
      g_upload_prog_err = err;
      delete_file(newFile=LittleFS.open(upload_path, "r"));  // open again to close via existing helper
      DBG dbgLog(LOG_ERR,"[HTTP] Detailed program check failed!\n");
    }else{ // Everything went fine - commit file
      Generate_INDEX();
      g_upload_outcome = UPLOAD_OK;
    }
  }
}


void handlePrefs(AsyncWebServerRequest *request){
boolean save=false;

  if(!_webAuth(request)) return;

  int params = request->params();
  for(int i=0;i<params;i++){
    const AsyncWebParameter* p = request->getParam(i);
    if(p->isPost()){
      DBG dbgLog(LOG_DEBUG,"[HTTP] Prefs parser POST[%s]: %s\n", p->name().c_str(), p->value().c_str());
      if(p->name().equalsIgnoreCase("save")){
        save=true;
        continue;
      }else if(p->name().equalsIgnoreCase("update")){
        continue;
      }else if(!Change_prefs_value(p->name(),p->value())){
        DBG dbgLog(LOG_DEBUG,"[HTTP] Prefs POST error for %s with '%s'\n",p->name().c_str(),p->value().c_str());
        // we have some errors add new field to error list
        if(Errors!=NULL){
          DBG dbgLog(LOG_DEBUG,"[HTTP] Realloc call of size %d\n",(strlen(Errors)+p->name().length()+3)*sizeof(char));
          Errors=(char *)REALLOC(Errors,(strlen(Errors)+p->name().length()+3)*sizeof(char));
          strcat(Errors," ");
          strcat(Errors,p->name().c_str());
          DBG dbgLog(LOG_DEBUG,"[HTTP] Errors now:%s\n",Errors);
        }else{
          DBG dbgLog(LOG_DEBUG,"[HTTP] Malloc call of size %d\n",(p->name().length()+3)*sizeof(char));
          Errors=strdup(p->name().c_str());
          DBG dbgLog(LOG_DEBUG,"[HTTP] Errors now:%s\n",Errors);
        }
      }
    }
  }
  Prefs_updated_hook();
  if(save){
    Save_prefs();
  }
  request->send(LittleFS, "/preferences.html", String(), false, Preferences_parser);
}


// Handler for index.html with POST - program control
//
void handleIndexPost(AsyncWebServerRequest *request){
int params = request->params();

  if(!_webAuth(request)) return;

  for(int i=0;i<params;i++){
    const AsyncWebParameter* p = request->getParam(i);
    if(p->isPost()){
      DBG dbgLog(LOG_DEBUG,"[HTTP] Index post parser: POST[%s]: %s\n", p->name().c_str(), p->value().c_str());
      if(p->name().equalsIgnoreCase("prog_start")){ // start program
        if(Program_run_state==PR_PAUSED) RESUME_Program();
        else START_Program();
      }else if(p->name().equalsIgnoreCase("prog_pause") && Program_run_state==PR_RUNNING){
        PAUSE_Program();
      }else if(p->name().equalsIgnoreCase("prog_end") && (Program_run_state==PR_RUNNING || Program_run_state==PR_PAUSED || Program_run_state==PR_THRESHOLD || Program_run_state==PR_FAULT_HOLD)){
        END_Program();
      }else if(p->name().equalsIgnoreCase("prog_abort")){
        ABORT_Program(PR_ERR_USER_ABORT); /* also valid from FAULT_HOLD */
      }
    }
  }
  request->send(LittleFS, "/index.html");
}


#define DASHBOARD_FILE "/etc/dashboard.json"
#define DASHBOARD_TILE_MAX 17
#define DASHBOARD_ID_MAX 16

static uint32_t s_dashboard_rev = 0;

static const char *const k_dashboard_tiles[DASHBOARD_TILE_MAX] = {
    "elapsed", "remain", "progress", "set",   "env",  "case", "step", "state", "name",
    "start",   "eta",    "clock",    "heat",  "ramp", "fault", "power", "energy",
};

static const char k_dashboard_default[] =
    "{\"tiles\":[\"elapsed\",\"remain\",\"progress\",\"set\",\"env\",\"case\","
    "\"step\",\"state\",\"name\",\"start\",\"eta\",\"clock\",\"heat\",\"ramp\","
    "\"fault\",\"power\",\"energy\"]}";

static bool dashboard_id_ok(const char *id) {
  if (!id || !id[0])
    return false;
  for (int i = 0; i < DASHBOARD_TILE_MAX; i++) {
    if (strcmp(id, k_dashboard_tiles[i]) == 0)
      return true;
  }
  return false;
}

/* Pull quoted tile ids from a "tiles" array. Unknown ids and duplicates are dropped.
   Returns false when the array brackets are missing. An empty array is valid. */
static bool dashboard_parse_tiles(const char *json, char out[][DASHBOARD_ID_MAX], int max,
                                  int *count) {
  *count = 0;
  if (!json)
    return false;
  const char *p = strstr(json, "\"tiles\"");
  if (!p)
    return false;
  p = strchr(p, '[');
  if (!p)
    return false;
  const char *end = strchr(p, ']');
  if (!end)
    return false;
  p++;
  while (p < end && *count < max) {
    while (p < end && *p != '"')
      p++;
    if (p >= end)
      break;
    p++;
    const char *q = p;
    while (q < end && *q != '"')
      q++;
    if (q >= end)
      return false;
    size_t n = (size_t)(q - p);
    if (n > 0 && n < DASHBOARD_ID_MAX) {
      char id[DASHBOARD_ID_MAX];
      memcpy(id, p, n);
      id[n] = '\0';
      if (dashboard_id_ok(id)) {
        bool dup = false;
        for (int i = 0; i < *count; i++) {
          if (strcmp(out[i], id) == 0) {
            dup = true;
            break;
          }
        }
        if (!dup) {
          memcpy(out[*count], id, n + 1);
          (*count)++;
        }
      }
    }
    p = q + 1;
  }
  return true;
}

static int dashboard_format(char *dst, size_t dst_len, char ids[][DASHBOARD_ID_MAX], int count,
                            bool with_rev) {
  if (!dst || dst_len == 0)
    return -1;
  int w = snprintf(dst, dst_len, "{\"tiles\":[");
  for (int i = 0; i < count && w > 0 && (size_t)w < dst_len; i++) {
    w += snprintf(dst + w, dst_len - (size_t)w, "%s\"%s\"", i ? "," : "", ids[i]);
  }
  if (w > 0 && (size_t)w < dst_len) {
    if (with_rev)
      w += snprintf(dst + w, dst_len - (size_t)w, "],\"layout_rev\":%lu}",
                    (unsigned long)s_dashboard_rev);
    else
      w += snprintf(dst + w, dst_len - (size_t)w, "]}");
  }
  if (w < 0 || (size_t)w >= dst_len)
    return -1;
  return w;
}

/* Comma-separated form field. Spaces are skipped. Empty input yields an empty list. */
static bool dashboard_parse_csv(const char *csv, char out[][DASHBOARD_ID_MAX], int max,
                                int *count) {
  *count = 0;
  if (!csv)
    csv = "";
  const char *p = csv;
  while (*p && *count < max) {
    while (*p == ' ' || *p == '\t' || *p == ',')
      p++;
    if (!*p)
      break;
    const char *q = p;
    while (*q && *q != ',' && *q != ' ' && *q != '\t')
      q++;
    size_t n = (size_t)(q - p);
    if (n > 0 && n < DASHBOARD_ID_MAX) {
      char id[DASHBOARD_ID_MAX];
      memcpy(id, p, n);
      id[n] = '\0';
      if (dashboard_id_ok(id)) {
        bool dup = false;
        for (int i = 0; i < *count; i++) {
          if (strcmp(out[i], id) == 0) {
            dup = true;
            break;
          }
        }
        if (!dup) {
          memcpy(out[*count], id, n + 1);
          (*count)++;
        }
      }
    }
    p = q;
  }
  return true;
}

static bool dashboard_load(char ids[][DASHBOARD_ID_MAX], int max, int *count) {
  *count = 0;
  if (!LittleFS.exists(DASHBOARD_FILE))
    return false;
  File f = LittleFS.open(DASHBOARD_FILE, "r");
  if (!f)
    return false;
  char raw[512];
  size_t n = f.readBytes(raw, sizeof(raw) - 1);
  f.close();
  raw[n] = '\0';
  return dashboard_parse_tiles(raw, ids, max, count);
}

static bool dashboard_store(char ids[][DASHBOARD_ID_MAX], int count) {
  char body[512];
  if (dashboard_format(body, sizeof(body), ids, count, false) < 0)
    return false;
  File f = LittleFS.open(DASHBOARD_FILE, "w");
  if (!f)
    return false;
  size_t wr = f.print(body);
  f.close();
  if (wr != strlen(body))
    return false;
  s_dashboard_rev++;
  return true;
}

static void handleDashboardGet(AsyncWebServerRequest *request) {
  if (!_webAuth(request))
    return;
  char ids[DASHBOARD_TILE_MAX][DASHBOARD_ID_MAX];
  int count = 0;
  char body[512];
  if (!dashboard_load(ids, DASHBOARD_TILE_MAX, &count) ||
      dashboard_format(body, sizeof(body), ids, count, false) < 0) {
    request->send(200, "application/json; charset=utf-8", k_dashboard_default);
    return;
  }
  AsyncWebServerResponse *r =
      request->beginResponse(200, "application/json; charset=utf-8", body);
  request->send(r);
}

static void handleDashboardPost(AsyncWebServerRequest *request) {
  if (!_webAuth(request))
    return;
  if (!request->hasParam("tiles", true)) {
    request->send(400, "application/json; charset=utf-8", "{\"err\":\"tiles\"}");
    return;
  }
  String raw = request->getParam("tiles", true)->value();
  char ids[DASHBOARD_TILE_MAX][DASHBOARD_ID_MAX];
  int count = 0;
  dashboard_parse_csv(raw.c_str(), ids, DASHBOARD_TILE_MAX, &count);
  if (!dashboard_store(ids, count)) {
    request->send(500, "application/json; charset=utf-8", "{\"err\":\"store\"}");
    return;
  }
  char body[512];
  if (dashboard_format(body, sizeof(body), ids, count, true) < 0) {
    request->send(500, "application/json; charset=utf-8", "{\"err\":\"format\"}");
    return;
  }
  AsyncWebServerResponse *r =
      request->beginResponse(200, "application/json; charset=utf-8", body);
  request->send(r);
}

static void json_copy_escaped(char *dst, size_t dst_len, const char *src) {
  size_t j = 0;
  if (!dst || dst_len == 0)
    return;
  if (!src) {
    dst[0] = '\0';
    return;
  }
  for (size_t i = 0; src[i] && j + 2 < dst_len; i++) {
    char c = src[i];
    if (c == '"' || c == '\\')
      dst[j++] = '\\';
    dst[j++] = c;
  }
  dst[j] = '\0';
}

/* One-shot JSON for the dashboard poll — no LittleFS template / per-~VAR~ Strings */
static void handleVarsJson(AsyncWebServerRequest *request) {
  if (!_webAuth(request))
    return;

  KilnTelemetry telem;
  Kiln_ReadTelemetry(&telem);

  char curr_time[32] = "";
  char prog_start[32] = "";
  char prog_end[32] = "";
  char step_raw[48];
  char step_buf[64];
  char log_raw[64] = "/runs/test.csv";
  char log_path[72];
  struct tm timeinfo, *tmm;

  if (getLocalTime(&timeinfo))
    strftime(curr_time, sizeof(curr_time), "%F %T", &timeinfo);
  if (telem.program_run_start && (tmm = localtime(&telem.program_run_start)))
    strftime(prog_start, sizeof(prog_start), "%F %T", tmm);
  if (telem.program_run_end && (tmm = localtime(&telem.program_run_end)))
    strftime(prog_end, sizeof(prog_end), "%F %T", tmm);

  const char *label;
  if (telem.program_run_state == PR_RUNNING)
    label = (telem.temp_incr == 0) ? "Dwell" : "Running";
  else if (telem.program_run_state < PR_end)
    label = Prog_Run_Names[telem.program_run_state];
  else
    label = "unknown";
  snprintf(step_raw, sizeof(step_raw), "%d of %u - %s", telem.program_run_step + 1,
           telem.program_run_size, label);
  json_copy_escaped(step_buf, sizeof(step_buf), step_raw);

  uint8_t show_err = telem.program_error ? telem.program_error : pk_fault_soft_code();
  char err_name[48];
  json_copy_escaped(err_name, sizeof(err_name),
                    show_err ? Program_error_name(show_err) : "");

  if (CSVFile && CSVFile.path()) {
    strncpy(log_raw, CSVFile.path(), sizeof(log_raw) - 1);
    log_raw[sizeof(log_raw) - 1] = '\0';
  }
  json_copy_escaped(log_path, sizeof(log_path), log_raw);

  char run_name[PIDKILN_PROGRAM_NAME_MAX * 2];
  run_name[0] = '\0';
  if (Program_run_name && Program_run_name[0])
    json_copy_escaped(run_name, sizeof(run_name), Program_run_name);

  time_t now_ts = time(NULL);
  double heat_pct = PIDKiln_heat_percent(telem.pid_out, telem.pid_window, PID_WINDOW_DIVIDER);

  char body[1536];
  int wrote = snprintf(
      body, sizeof(body),
      "{\"program_status\":%u,\"program_error\":%u,\"error_name\":\"%s\","
      "\"fault_stage\":%u,\"fault_lane\":%u,\"log_file\":\"%s\","
      "\"now_ts\":%ld,\"start_ts\":%ld,\"eta_ts\":%ld,\"run_name\":\"%s\","
      "\"watts\":%u,\"wh\":%.2f,\"layout_rev\":%lu,\"pidkiln\":["
      "{\"html_id\":\"#kiln_temp\",\"value\":\"%.2f\"},"
      "{\"html_id\":\"#set_temp\",\"value\":\"%.2f\"},"
      "{\"html_id\":\"#env_temp\",\"value\":\"%.2f\"},"
      "{\"html_id\":\"#case_temp\",\"value\":\"%.2f\"},"
      "{\"html_id\":\"#prog_start\",\"value\":\"%s\"},"
      "{\"html_id\":\"#prog_end\",\"value\":\"%s\"},"
      "{\"html_id\":\"#curr_time\",\"value\":\"%s\"},"
      "{\"html_id\":\"#heat_time\",\"value\":\"%.2f\"},"
      "{\"html_id\":\"#temp_change\",\"value\":\"%.3f\"},"
      "{\"html_id\":\"#step\",\"value\":\"%s\"},"
      "{\"html_id\":\"#prog_error\",\"value\":\"%s\"}"
      "]}",
      (unsigned)telem.program_run_state, (unsigned)show_err, err_name,
      (unsigned)telem.fault_stage, (unsigned)telem.fault_lane, log_path,
      (long)now_ts, (long)telem.program_run_start, (long)telem.program_run_end, run_name,
      (unsigned)Energy_Wattage, Energy_Usage, (unsigned long)s_dashboard_rev,
      telem.kiln_temp, telem.set_temp, telem.int_temp, telem.case_temp, prog_start,
      prog_end, curr_time, heat_pct, (double)telem.temp_incr, step_buf,
      err_name);
  if (wrote < 0 || (size_t)wrote >= sizeof(body)) {
    request->send(500, "application/json; charset=utf-8", "{\"err\":\"status\"}");
    return;
  }

  AsyncWebServerResponse *r =
      request->beginResponse(200, "application/json; charset=utf-8", body);
  request->send(r);
}


static void optionally_auth_static(AsyncStaticWebHandler &handler) {
  const char *user = Prefs[PRF_AUTH_USER].value.str;
  const char *pass = Prefs[PRF_AUTH_PASS].value.str;
  if (pass && pass[0])
    handler.setAuthentication(user ? user : "", pass);
}

void SETUP_WebServer(void) {
  // Route for root / web page
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->redirect("/index.html");
  });

  optionally_auth_static(server.serveStatic("/index.html", LittleFS, "/index.html"));

  server.on("/index.html", HTTP_POST, handleIndexPost);
  
  // Local JS mode: large libs ship as precompressed *.gz only under data/js/.
  // send(LittleFS, logicalPath) falls back to path.gz and sets Content-Encoding: gzip.
  // Author sources live in web/vendor/; regenerate with scripts/compress_webassets.ps1.
  if (Prefs[PRF_HTTP_JS_LOCAL].value.uint8) {
    server.on("/js/uPlot.iife.min.js", HTTP_GET, [](AsyncWebServerRequest *request) {
      if (!_webAuth(request))
        return;
      request->send(LittleFS, "/js/uPlot.iife.min.js", "text/javascript");
    });
    server.on("/css/uPlot.min.css", HTTP_GET, [](AsyncWebServerRequest *request) {
      if (!_webAuth(request))
        return;
      request->send(LittleFS, "/css/uPlot.min.css", "text/css");
    });
  } else {
    server.on("/js/uPlot.iife.min.js", HTTP_GET, [](AsyncWebServerRequest *request) {
      request->redirect(JS_UPLOT);
    });
    server.on("/css/uPlot.min.css", HTTP_GET, [](AsyncWebServerRequest *request) {
      request->redirect(CSS_UPLOT);
    });
  }

  server.on("/PIDKiln_vars.json", HTTP_GET, handleVarsJson);
  server.on("/PIDKiln_dashboard.json", HTTP_GET, handleDashboardGet);
  server.on("/PIDKiln_dashboard.json", HTTP_POST, handleDashboardPost);

  server.on("/PIDKiln_chart.json", HTTP_GET, handleChartJson);

  server.on("/PIDKiln_activity.json", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!_webAuth(request))
      return;
    uint32_t since = 0;
    if (request->hasParam("since"))
      since = (uint32_t)strtoul(request->getParam("since")->value().c_str(), NULL, 10);
    AsyncResponseStream *response = request->beginResponseStream("application/json");
    Activity_PrintJson(*response, since);
    request->send(response);
  });

  server.on("/activity.log", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!_webAuth(request))
      return;
    if (!LittleFS.exists("/activity.log")) {
      request->send(404, "text/plain", "No activity log");
      return;
    }
    request->send(LittleFS, "/activity.log", "text/plain");
  });

  // Dynamic directory indexes (no rewritten index.html on LittleFS).
  // Use exact match for /programs — plain server.on("/programs") is prefix-style
  // (matches /programs/…) and a redirect there caused an infinite loop.
  server.on(AsyncURIMatcher::exact("/programs"), HTTP_GET, handleProgramsIndex);
  server.on("/programs/", HTTP_GET, handleProgramsIndex);
  server.on("/programs/index.html", HTTP_GET, handleProgramsIndex);
  server.on(AsyncURIMatcher::exact("/runs"), HTTP_GET, handleRunsIndex);
  server.on("/runs/", HTTP_GET, handleRunsIndex);
  server.on("/runs/index.html", HTTP_GET, handleRunsIndex);
  optionally_auth_static(server.serveStatic("/programs/", LittleFS, "/programs/"));
  optionally_auth_static(server.serveStatic("/runs/", LittleFS, "/runs/"));

  // Upload new programs (response must come from completion handler, not chunk cb)
  server.on("/upload", HTTP_POST, handleUploadDone, handleUpload);

  server.on("/debug_board.html", HTTP_GET, [](AsyncWebServerRequest *request){
    if(!_webAuth(request)) return;
    request->send(LittleFS, "/debug_board.html", String(), false, Debug_ESP32);
  });

  server.on("/preferences.html", HTTP_GET, [](AsyncWebServerRequest *request){
    if(!_webAuth(request)) return;
    request->send(LittleFS, "/preferences.html", String(), false, Preferences_parser);
  });

  server.on("/preferences.html", HTTP_POST, handlePrefs);
  
  server.on("/delete.html", HTTP_GET, GET_Handle_Delete);
  
  server.on("/delete.html", HTTP_POST, POST_Handle_Delete);

  server.on("/load.html", HTTP_GET, GET_Handle_Load);

#if PK_FEATURE_LOCAL_UI
  server.on("/screenshot.html", HTTP_GET, do_screenshot);
#endif

  server.on("/program_edit.html", HTTP_GET, [](AsyncWebServerRequest *request){
    if(!_webAuth(request)) return;
    request->send(LittleFS, "/program_edit.html");
  });

  server.on("/run_view.html", HTTP_GET, [](AsyncWebServerRequest *request){
    if(!_webAuth(request)) return;
    request->send(LittleFS, "/run_view.html");
  });

  server.on("/about.html", HTTP_GET, [](AsyncWebServerRequest *request){
    if(!_webAuth(request)) return;
    request->send(LittleFS, "/about.html", String(), false, About_parser);
  });

  server.on("/flash_firmware.html", HTTP_GET, [](AsyncWebServerRequest *request){
    if(!_webAuth(request)) return;
    request->send(LittleFS, "/flash_firmware.html", String(), false, Preferences_parser);
  });
  
  server.on("/flash_firmware.html", HTTP_POST,
    [](AsyncWebServerRequest *request) { if(!_webAuth(request)) return; },
    [](AsyncWebServerRequest *request, const String& filename, size_t index, uint8_t *data,
                  size_t len, bool final) {handleDoUpdate(request, filename, index, data, len, final);}
  );
  
  // Serve some static data (serveStatic prefers *.gz when present)
  server.serveStatic("/icons/", LittleFS, "/icons/").setCacheControl("max-age=86400");
  server.serveStatic("/js/", LittleFS, "/js/").setCacheControl("max-age=86400");
  server.serveStatic("/css/", LittleFS, "/css/").setCacheControl("max-age=86400");
  // Do not serve PREFS_FILE over HTTP — it contains WiFi/auth secrets.
  server.serveStatic("/favicon.ico", LittleFS, "/icons/heat.png");
}


void STOP_WebServer() { WebHost_End(); }
