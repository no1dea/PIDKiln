#include <LittleFS.h>
#include "PIDKiln.h"
/*
** Preferences read/write routines
**
*/


// Find and change item in preferences
//
static boolean Is_pin_pref(uint16_t idx){
  return idx >= PRF_PIN_SSR1 && idx <= PRF_PIN_ENC_BTN;
}

boolean Change_prefs_value(String item, String value){
  for(uint16_t a=0; a<PRF_end; a++){
    if(item.equalsIgnoreCase(String(PrefsName[a]))){  // we have found an matching prefs value
      if(Prefs[a].type==STRING){
        if(Prefs[a].value.str){
          free(Prefs[a].value.str);
          Prefs[a].value.str=NULL;
        }
        Prefs[a].value.str=strdup(value.c_str());
        DBG dbgLog(LOG_DEBUG,"[PREFS]  -> For %s saved STRING item value:%s type:%d\n",PrefsName[a],Prefs[a].value.str,(int)Prefs[a].type);
        return true;
      }else if(Prefs[a].type==UINT8){
        long v = value.toInt();
        if(Is_pin_pref(a) && (v < 0 || v > 39)){
          DBG dbgLog(LOG_ERR,"[PREFS]  -> Rejected pin %s value:%ld (valid 0-39)\n",PrefsName[a],v);
          return false;
        }
        if(a == PRF_DBG_LEVEL && (v < 0 || v > 2)){
          DBG dbgLog(LOG_ERR,"[PREFS]  -> Rejected DBG_Level value:%ld (valid 0-2)\n",v);
          return false;
        }
        Prefs[a].value.uint8=(uint8_t)v;
        DBG dbgLog(LOG_DEBUG,"[PREFS]  -> For %s saved UINT8 item value:%d type:%d\n",PrefsName[a],Prefs[a].value.uint8,(int)Prefs[a].type);
        return true;
      }else if(Prefs[a].type==UINT16){
        Prefs[a].value.uint16=(uint16_t)value.toInt();
        DBG dbgLog(LOG_DEBUG,"[PREFS]  -> For %s saved UINT16 item value:%d type:%d\n",PrefsName[a],Prefs[a].value.uint16,(int)Prefs[a].type);
        return true;
      }else if(Prefs[a].type==INT16){
        Prefs[a].value.int16=(int16_t)value.toInt();
        DBG dbgLog(LOG_DEBUG,"[PREFS]  -> For %s saved INT16 item value:%d type:%d\n",PrefsName[a],Prefs[a].value.int16,(int)Prefs[a].type);
        return true;
      }else if(Prefs[a].type==INT32){
        Prefs[a].value.int32=(int32_t)value.toInt();
        DBG dbgLog(LOG_DEBUG,"[PREFS]  -> For %s saved INT32 item value:%d type:%d\n",PrefsName[a],Prefs[a].value.int32,(int)Prefs[a].type);
        return true;
      }else if(Prefs[a].type==VFLOAT){
        Prefs[a].value.vfloat=(double)value.toDouble();
        DBG dbgLog(LOG_DEBUG,"[PREFS]  -> For %s saved VFLOAT item value:%f type:%d\n",PrefsName[a],Prefs[a].value.vfloat,(int)Prefs[a].type);
        return true;
      }
    }
  }
  return false;
}


// Save prefs to file
//
boolean Save_prefs(){
File prf;

  DBG dbgLog(LOG_INFO,"[PREFS] Writing prefs to file\n");
  if(!(prf=LittleFS.open(PREFS_FILE,"w"))){
    pk_fault(PR_ERR_NONE, PK_LANE_RUN, PK_SEV_ERROR, "prefs save open failed");
    return false;
  }
  for(uint16_t a=1; a<PRF_end; a++){
    if(Prefs[a].type==STRING){
      prf.printf("%s = %s\n",PrefsName[a],Prefs[a].value.str);
    }else if(Prefs[a].type==UINT8){
      prf.printf("%s = %d\n",PrefsName[a],Prefs[a].value.uint8);
    }else if(Prefs[a].type==UINT16){
      prf.printf("%s = %d\n",PrefsName[a],Prefs[a].value.uint16);
    }else if(Prefs[a].type==INT16){
      prf.printf("%s = %d\n",PrefsName[a],Prefs[a].value.int16);
    }else if(Prefs[a].type==INT32){
      prf.printf("%s = %d\n",PrefsName[a],Prefs[a].value.int32);
    }else if(Prefs[a].type==VFLOAT){
      prf.printf("%s = %.2f\n",PrefsName[a],Prefs[a].value.vfloat);
    }
  }
  prf.flush();
  prf.close();
  Activity_Note("Prefs saved");
  return true;
}


// Read prefs from file
//
void Load_prefs(){
File prf;
String line;
char item[64], value[192];

  DBG dbgLog(LOG_INFO,"[PREFS] Loading prefs from file\n");
  if(!(prf=LittleFS.open(PREFS_FILE,"r"))){
    pk_fault(PR_ERR_NONE, PK_LANE_BOOT, PK_SEV_WARN, "prefs file missing — using defaults");
    return;
  }
  while(prf.available()){
    line=prf.readStringUntil('\n');
    line.trim();
    if(!line.length()) continue;
    if(line.startsWith("#")) continue;
    {
      int cpos=PIDKiln_inline_comment_pos(line.c_str());
      if(cpos>=0){
        line=line.substring(0,(unsigned)cpos);
        line.trim();
      }
    }
    if(!PIDKiln_prefs_split_kv(line.c_str(), item, sizeof(item), value, sizeof(value)))
      continue;
    if(item[0])
      Change_prefs_value(String(item), String(value));
  }
  prf.close();

  DBG dbgLog(LOG_DEBUG,"[PREFS] -=-=-= PREFS DISPLAY =-=-=-\n");
  for(uint16_t a=0; a<PRF_end; a++){
    if(Prefs[a].type==STRING){
      const bool secret = (a == PRF_WIFI_PASS || a == PRF_WIFI_AP_PASS || a == PRF_AUTH_PASS);
      DBG dbgLog(LOG_DEBUG,"[PREFS] %d) '%s' = '%s'\t%d\n",a,PrefsName[a],
                 secret ? (Prefs[a].value.str && Prefs[a].value.str[0] ? "(set)" : "(empty)")
                        : Prefs[a].value.str,(int)Prefs[a].type);
    }
    if(Prefs[a].type==UINT8) DBG dbgLog(LOG_DEBUG,"[PREFS] %d) '%s' = '%d'\t%d\n",a,PrefsName[a],Prefs[a].value.uint8,(int)Prefs[a].type);
    if(Prefs[a].type==UINT16) DBG dbgLog(LOG_DEBUG,"[PREFS] %d) '%s' = '%d'\t%d\n",a,PrefsName[a],Prefs[a].value.uint16,(int)Prefs[a].type);
    if(Prefs[a].type==INT16) DBG dbgLog(LOG_DEBUG,"[PREFS] %d) '%s' = '%d'\t%d\n",a,PrefsName[a],Prefs[a].value.int16,(int)Prefs[a].type);
    if(Prefs[a].type==INT32) DBG dbgLog(LOG_DEBUG,"[PREFS] %d) '%s' = '%d'\t%d\n",a,PrefsName[a],Prefs[a].value.int32,(int)Prefs[a].type);
  }
}


// This function is called whenever user changes preferences - perhaps we want to do something after that?
//
void Prefs_updated_hook(){

  // Live PID updates while a program is active (including threshold wait)
  if(Program_run_state==PR_RUNNING || Program_run_state==PR_PAUSED || Program_run_state==PR_THRESHOLD){
    KilnPID.SetTunings(Prefs[PRF_PID_KP].value.vfloat,Prefs[PRF_PID_KI].value.vfloat,Prefs[PRF_PID_KD].value.vfloat,Prefs[PRF_PID_POE].value.uint8);
    KilnPID.SetOutputLimits(0, Prefs[PRF_PID_WINDOW].value.uint16/PID_WINDOW_DIVIDER);
    Activity_Note("PID updated Kp %.2f Ki %.2f Kd %.2f",
                  Prefs[PRF_PID_KP].value.vfloat, Prefs[PRF_PID_KI].value.vfloat,
                  Prefs[PRF_PID_KD].value.vfloat);
  }
}

/* 
** Setup preferences for PIDKiln
**
*/
void Setup_prefs(void){
char tmp[30];

  // Fill the preferences with default values - if there is such a need
  // DBG dbgLog(LOG_INFO,"[PREFS] Preference initialization");
  for(uint16_t a=1; a<PRF_end; a++)
    switch(a){
      case PRF_WIFI_SSID:
        Prefs[PRF_WIFI_SSID].type=STRING;
        Prefs[PRF_WIFI_SSID].value.str=strdup("");
        break;
      case PRF_WIFI_PASS:
        Prefs[PRF_WIFI_PASS].type=STRING;
        Prefs[PRF_WIFI_PASS].value.str=strdup("");
        break;
      case PRF_WIFI_MODE:
        Prefs[PRF_WIFI_MODE].type=UINT8;
        Prefs[PRF_WIFI_MODE].value.uint8=1;
        break;
      case PRF_WIFI_RETRY_CNT:
        Prefs[PRF_WIFI_RETRY_CNT].type=UINT8;
        Prefs[PRF_WIFI_RETRY_CNT].value.uint8=6;
        break;
      case PRF_WIFI_AP_NAME:
        Prefs[PRF_WIFI_AP_NAME].type=STRING;
        Prefs[PRF_WIFI_AP_NAME].value.str=strdup("PIDKiln_AP");
        break;
      case PRF_WIFI_AP_PASS:
        Prefs[PRF_WIFI_AP_PASS].type=STRING;
        Prefs[PRF_WIFI_AP_PASS].value.str=strdup("");
        break;

      case PRF_HTTP_JS_LOCAL:
        Prefs[PRF_HTTP_JS_LOCAL].type=UINT8;
        Prefs[PRF_HTTP_JS_LOCAL].value.uint8=0;
        break;

      case PRF_AUTH_USER:
        Prefs[PRF_AUTH_USER].type=STRING;
        Prefs[PRF_AUTH_USER].value.str=strdup("admin");
        break;
      case PRF_AUTH_PASS:
        Prefs[PRF_AUTH_PASS].type=STRING;
        Prefs[PRF_AUTH_PASS].value.str=strdup("");
        break;

      case PRF_NTPSERVER1:
        Prefs[PRF_NTPSERVER1].type=STRING;
        Prefs[PRF_NTPSERVER1].value.str=strdup("pool.ntp.org");
        break;
      case PRF_NTPSERVER2:
        Prefs[PRF_NTPSERVER2].type=STRING;
        Prefs[PRF_NTPSERVER2].value.str=strdup("");
        break;
      case PRF_NTPSERVER3:
        Prefs[PRF_NTPSERVER3].type=STRING;
        Prefs[PRF_NTPSERVER3].value.str=strdup("");
        break;
      case PRF_GMT_OFFSET:
        Prefs[PRF_GMT_OFFSET].type=INT32;
        Prefs[PRF_GMT_OFFSET].value.int32=0;
        break;
      case PRF_DAYLIGHT_OFFSET:
        Prefs[PRF_DAYLIGHT_OFFSET].type=INT16;
        Prefs[PRF_DAYLIGHT_OFFSET].value.int16=0;
        break;
      case PRF_INIT_DATE:
        Prefs[PRF_INIT_DATE].type=STRING;
        Prefs[PRF_INIT_DATE].value.str=strdup("2021-11-18");
        break;
      case PRF_INIT_TIME:
        Prefs[PRF_INIT_TIME].type=STRING;
        Prefs[PRF_INIT_TIME].value.str=strdup("00:00:00");
        break;

      case PRF_PID_WINDOW:  // how often recalculate SSR on/off - 5 second window default
        Prefs[PRF_PID_WINDOW].type=UINT16;
        Prefs[PRF_PID_WINDOW].value.uint16=5000;
        break;
      case PRF_PID_KP:
        Prefs[PRF_PID_KP].type=VFLOAT;
        Prefs[PRF_PID_KP].value.vfloat=20;
        break;
      case PRF_PID_KI:
        Prefs[PRF_PID_KI].type=VFLOAT;
        Prefs[PRF_PID_KI].value.vfloat=0.2;
        break;
      case PRF_PID_KD:
        Prefs[PRF_PID_KD].type=VFLOAT;
        Prefs[PRF_PID_KD].value.vfloat=0.1;
        break;
      case PRF_PID_POE:   // it's actually boolean - but I did not want to create additional type - if we use  Proportional on Error (true) or Proportional on Measurement (false)
        Prefs[PRF_PID_POE].type=UINT8;
        Prefs[PRF_PID_POE].value.uint8=0;
        break;
      case PRF_PID_TEMP_THRESHOLD:  // allowed difference in temperature between set and current when controller will go in dwell mode
        Prefs[PRF_PID_TEMP_THRESHOLD].type=INT16;
        Prefs[PRF_PID_TEMP_THRESHOLD].value.int16=-1;
        break;

      case PRF_RUN_WINDOW:
        Prefs[PRF_RUN_WINDOW].type=UINT16;
        Prefs[PRF_RUN_WINDOW].value.uint16=30;
        break;
      case PRF_RUN_LIMIT:
        Prefs[PRF_RUN_LIMIT].type=UINT16;
        Prefs[PRF_RUN_LIMIT].value.uint16=40;
        break;

      case PRF_MIN_TEMP:
        Prefs[PRF_MIN_TEMP].type=UINT8;
        Prefs[PRF_MIN_TEMP].value.uint8=10;
        break;
      case PRF_MAX_TEMP:
        Prefs[PRF_MAX_TEMP].type=UINT16;
        Prefs[PRF_MAX_TEMP].value.uint16=1350;
        break;
      case PRF_MAX_HOUSING_TEMP:
        Prefs[PRF_MAX_HOUSING_TEMP].type=UINT16;
        Prefs[PRF_MAX_HOUSING_TEMP].value.uint16=130;
        break;
      case PRF_THERMAL_RUN:
        Prefs[PRF_THERMAL_RUN].type=UINT16;
        Prefs[PRF_THERMAL_RUN].value.uint16=0; // 0 = disabled (minutes); see pidkiln.conf
        break;
      case PRF_ALARM_TIMEOUT:
        Prefs[PRF_ALARM_TIMEOUT].type=UINT16;
        Prefs[PRF_ALARM_TIMEOUT].value.uint16=5;
        break;
      case PRF_ALARM_ON_END:
        Prefs[PRF_ALARM_ON_END].type=UINT8;
        Prefs[PRF_ALARM_ON_END].value.uint8=0;
        break;
      case PRF_ERROR_GRACE_COUNT:
        Prefs[PRF_ERROR_GRACE_COUNT].type=UINT8;
        Prefs[PRF_ERROR_GRACE_COUNT].value.uint8=5;
        break;
      case PRF_NC_GRACE_COUNT:
        Prefs[PRF_NC_GRACE_COUNT].type=UINT8;
        Prefs[PRF_NC_GRACE_COUNT].value.uint8=0;
        break;
      case PRF_FAULT_HOLD_ENABLE:
        Prefs[PRF_FAULT_HOLD_ENABLE].type=UINT8;
        Prefs[PRF_FAULT_HOLD_ENABLE].value.uint8=1;
        break;
      case PRF_FAULT_HOLD_TIMEOUT:
        Prefs[PRF_FAULT_HOLD_TIMEOUT].type=UINT16;
        Prefs[PRF_FAULT_HOLD_TIMEOUT].value.uint16=60;
        break;
      case PRF_STUCK_HEAT_WATCH:
        Prefs[PRF_STUCK_HEAT_WATCH].type=UINT16;
        Prefs[PRF_STUCK_HEAT_WATCH].value.uint16=0;
        break;
      case PRF_WIFI_RECONNECT:
        Prefs[PRF_WIFI_RECONNECT].type=UINT8;
        Prefs[PRF_WIFI_RECONNECT].value.uint8=1;
        break;
      case PRF_SYSLOG_FAIL_DISABLE:
        Prefs[PRF_SYSLOG_FAIL_DISABLE].type=UINT8;
        Prefs[PRF_SYSLOG_FAIL_DISABLE].value.uint8=5;
        break;

      case PRF_DBG_SERIAL:
        Prefs[PRF_DBG_SERIAL].type=UINT8;
        Prefs[PRF_DBG_SERIAL].value.uint8=1;
        break;
      case PRF_DBG_LEVEL:
        Prefs[PRF_DBG_LEVEL].type=UINT8;
        Prefs[PRF_DBG_LEVEL].value.uint8=1; /* 0=errors, 1=detailed, 2=debug */
        break;
      case PRF_DBG_SYSLOG:
        Prefs[PRF_DBG_SYSLOG].type=UINT8;
        Prefs[PRF_DBG_SYSLOG].value.uint8=0;
        break;
      case PRF_SYSLOG_SRV:
        Prefs[PRF_SYSLOG_SRV].type=STRING;
        Prefs[PRF_SYSLOG_SRV].value.str=strdup("");
        break;
      case PRF_SYSLOG_PORT:
        Prefs[PRF_SYSLOG_PORT].type=UINT16;
        Prefs[PRF_SYSLOG_PORT].value.uint16=0;
        break;

      case PRF_PIN_SSR1:
        Prefs[PRF_PIN_SSR1].type=UINT8;
        Prefs[PRF_PIN_SSR1].value.uint8=DEFAULT_PIN_SSR1;
        break;
      case PRF_PIN_MAXCS1:
        Prefs[PRF_PIN_MAXCS1].type=UINT8;
        Prefs[PRF_PIN_MAXCS1].value.uint8=DEFAULT_PIN_MAXCS1;
        break;
      case PRF_PIN_EMR:
        Prefs[PRF_PIN_EMR].type=UINT8;
        Prefs[PRF_PIN_EMR].value.uint8=DEFAULT_PIN_EMR;
        break;
      case PRF_PIN_SSR2:
        Prefs[PRF_PIN_SSR2].type=UINT8;
        Prefs[PRF_PIN_SSR2].value.uint8=DEFAULT_PIN_SSR2;
        break;
      case PRF_PIN_MAXCS2:
        Prefs[PRF_PIN_MAXCS2].type=UINT8;
        Prefs[PRF_PIN_MAXCS2].value.uint8=DEFAULT_PIN_MAXCS2;
        break;
      case PRF_PIN_ENERGY:
        Prefs[PRF_PIN_ENERGY].type=UINT8;
        Prefs[PRF_PIN_ENERGY].value.uint8=DEFAULT_PIN_ENERGY;
        break;
      case PRF_PIN_ALARM:
        Prefs[PRF_PIN_ALARM].type=UINT8;
        Prefs[PRF_PIN_ALARM].value.uint8=DEFAULT_PIN_ALARM;
        break;
      case PRF_PIN_ENC_A:
        Prefs[PRF_PIN_ENC_A].type=UINT8;
        Prefs[PRF_PIN_ENC_A].value.uint8=DEFAULT_PIN_ENC_A;
        break;
      case PRF_PIN_ENC_B:
        Prefs[PRF_PIN_ENC_B].type=UINT8;
        Prefs[PRF_PIN_ENC_B].value.uint8=DEFAULT_PIN_ENC_B;
        break;
      case PRF_PIN_ENC_BTN:
        Prefs[PRF_PIN_ENC_BTN].type=UINT8;
        Prefs[PRF_PIN_ENC_BTN].value.uint8=DEFAULT_PIN_ENC_BTN;
        break;

      default:
        break;
    }
}
