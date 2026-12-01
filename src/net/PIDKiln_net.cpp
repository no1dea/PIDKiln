#include <WiFi.h>
#include "esp_sntp.h"
#include "PIDKiln.h"
#include "net/PIDKiln_http_internal.h"
/*
** Network related functions
**
*/

#define DEFAULT_AP "PIDKiln_AP"
#define DEFAULT_PASS "hotashell"

static bool s_ntp_waiting = false;
static bool s_ntp_logged = false;

static void Activity_MaybeNoteNtpAcquired(void) {
  if (s_ntp_logged || !s_ntp_waiting)
    return;
  if (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED)
    return;
  s_ntp_logged = true;
  Activity_Note("NTP time acquired");
}

// Other variables
//

// Print local time to serial
void printLocalTime(){
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    DBG dbgLog(LOG_ERR, "[NET] Failed to obtain time\n");
    return;
  }
  char buf[64];
  strftime(buf, sizeof(buf), "%A, %B %d %Y %H:%M:%S", &timeinfo);
  DBG dbgLog(LOG_INFO, "[NET] Local time: %s\n", buf);
}


// Returns in lip current IP depending on WiFi mode
//
void Return_Current_IP(IPAddress &lip){
  if(WiFi.getMode()==WIFI_STA){
    lip=WiFi.localIP();
  }else if(WiFi.getMode()==WIFI_AP){
    lip=WiFi.softAPIP();
  }
}


// Turns off WiFi
//
void Disable_WiFi(){
  WiFi.disconnect(true);
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
}


// Starts WiFi in SoftAP mode
//
boolean Start_WiFi_AP(){
  if(!Prefs[PRF_WIFI_MODE].value.uint8) return 1;   // if WiFi disabled

  WiFi.mode(WIFI_AP);
  
  IPAddress local_IP(192,168,10,1);
  IPAddress gateway(192,168,10,1);
  IPAddress subnet(255,255,255,0);

  WiFi.softAPConfig(local_IP, gateway, subnet);

  const char *ap_name = DEFAULT_AP;
  const char *ap_pass = DEFAULT_PASS;
  if(Prefs[PRF_WIFI_AP_NAME].type==STRING && Prefs[PRF_WIFI_AP_NAME].value.str
     && strlen(Prefs[PRF_WIFI_AP_NAME].value.str)>=1){
    ap_name = Prefs[PRF_WIFI_AP_NAME].value.str;
  }
  if(Prefs[PRF_WIFI_AP_PASS].type==STRING && Prefs[PRF_WIFI_AP_PASS].value.str
     && strlen(Prefs[PRF_WIFI_AP_PASS].value.str)>=8){
    ap_pass = Prefs[PRF_WIFI_AP_PASS].value.str;
  }

  DBG dbgLog(LOG_INFO,"[NET] Creating WiFi Access Point (AP)%s\n", ap_name);
  if (!WiFi.softAP(ap_name, ap_pass, 8)) {
    pk_fault(PR_ERR_NONE, PK_LANE_OPS, PK_SEV_ERROR, "softAP failed");
    return 1;
  }
  Activity_Note("WiFi AP %s", WiFi.softAPIP().toString().c_str());
  return 0;
}

void WiFi_Maintain(void) {
  Activity_MaybeNoteNtpAcquired();

  uint8_t mode = Prefs[PRF_WIFI_MODE].value.uint8;
  if (mode != 1 && mode != 2)
    return;
  if (WiFi.getMode() != WIFI_STA)
    return;

  static bool seeded = false;
  static bool saw_disconnect = false;
  bool connected = (WiFi.status() == WL_CONNECTED);

  if (!seeded) {
    seeded = true;
    saw_disconnect = !connected;
  } else if (connected && saw_disconnect) {
    Activity_Note("WiFi connected %s", WiFi.localIP().toString().c_str());
    saw_disconnect = false;
  } else if (!connected) {
    saw_disconnect = true;
  }

  if (!Prefs[PRF_WIFI_RECONNECT].value.uint8)
    return;
  if (connected)
    return;
  static time_t last_try = 0;
  time_t now = time(NULL);
  if (last_try && now != (time_t)-1 && (now - last_try) < 30)
    return;
  last_try = now;
  pk_fault(PR_ERR_NONE, PK_LANE_OPS, PK_SEV_WARN, "STA reconnect attempt");
  WiFi.disconnect(false);
  WiFi.begin(Prefs[PRF_WIFI_SSID].value.str, Prefs[PRF_WIFI_PASS].value.str);
}


// Tries to connect to WiFi AP
//
boolean Start_WiFi_CLIENT(){

  if(!Prefs[PRF_WIFI_MODE].value.uint8) return 1;   // if WiFi disabled
  if(strlen(Prefs[PRF_WIFI_SSID].value.str)<1 || strlen(Prefs[PRF_WIFI_PASS].value.str)<1) return 1;  // missing SSI or password

  WiFi.mode(WIFI_STA);
   
  WiFi.begin(Prefs[PRF_WIFI_SSID].value.str, Prefs[PRF_WIFI_PASS].value.str);
  DBG dbgLog(LOG_INFO,"[NET] Connecting to WiFi as Client...\n");
    
  for(byte a=0; !Prefs[PRF_WIFI_RETRY_CNT].value.uint8 || a<Prefs[PRF_WIFI_RETRY_CNT].value.uint8; a++){  // if PRF_WIFI_RETRY_CNT - try indefinitely
    delay(1500);
    if (WiFi.status() == WL_CONNECTED) return 0;
    DBG dbgLog(LOG_INFO,"[NET] Connecting to AP WiFi... %d/%d\n",a+1,Prefs[PRF_WIFI_RETRY_CNT].value.uint8);
  }

  DBG dbgLog(LOG_INFO,"[NET] Connecting to AP WiFi failed!\n");
  Disable_WiFi();
  return 1;
}


// Starts WiFi and all networks services
//
boolean Setup_WiFi(){
struct tm timeinfo;

  Setup_start_date();

  if(Prefs[PRF_WIFI_MODE].value.uint8){ // we have WiFi enabled in config - start it
    int err=0;

    if(Prefs[PRF_WIFI_MODE].value.uint8==1 || Prefs[PRF_WIFI_MODE].value.uint8==2){ // 1 - tries as client if failed, be AP; 2 - just try as client
      err=Start_WiFi_CLIENT();
      if(!err){
        configTime(Prefs[PRF_GMT_OFFSET].value.int16, Prefs[PRF_DAYLIGHT_OFFSET].value.int16, Prefs[PRF_NTPSERVER1].value.str, Prefs[PRF_NTPSERVER2].value.str, Prefs[PRF_NTPSERVER3].value.str); // configure RTC clock with NTP server - or at least try
        s_ntp_waiting = true;
        s_ntp_logged = false;
        Activity_Note("NTP configured (%s)",
                      Prefs[PRF_NTPSERVER1].value.str
                          ? Prefs[PRF_NTPSERVER1].value.str
                          : "");
#if PK_FEATURE_HTTP
        SETUP_WebServer();
#endif
#if PK_FEATURE_API
        SETUP_Api();
#endif
#if PK_FEATURE_HTTP || PK_FEATURE_API
        WebHost_Begin();
#endif
        initSysLog();
        return 0;    // all is ok - connected
      }else if(Prefs[PRF_WIFI_MODE].value.uint8==2) return err;  // not connected and won't try be AP
    }
    // Now we try to be AP - if previous failed or not configured

    err=Start_WiFi_AP();
    
    if(!err){ // WiFi enabled in client mode (connected to AP - perhaps with Internet - try it)
#if PK_FEATURE_HTTP
      SETUP_WebServer();
#endif
#if PK_FEATURE_API
      SETUP_Api();
#endif
#if PK_FEATURE_HTTP || PK_FEATURE_API
      WebHost_Begin();
#endif
      return 0;
    }return err;
  }else{
    Disable_WiFi();
    return 1; // WiFi disabled
  }
}


// Perform WiFi restart - usually when something does not work right - reinitialize it (perhaps preferences has changed)
//
boolean Restart_WiFi(){
  WebHost_End();
  delay(100);
  Disable_WiFi();
  delay(500);
  return Setup_WiFi();
}
