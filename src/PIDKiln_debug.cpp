#include "PIDKiln.h"
#include <stdarg.h>
#include <time.h>

static uint16_t dbg_max_pri(void) {
  uint8_t level = Prefs[PRF_DBG_LEVEL].value.uint8;
  if (level == 0)
    return LOG_WARNING;
  if (level >= 2)
    return LOG_DEBUG;
  return LOG_INFO;
}

static const char *dbg_level_token(uint16_t pri) {
  switch (pri) {
  case LOG_EMERG:
    return "EMERG";
  case LOG_ALERT:
    return "ALERT";
  case LOG_CRIT:
    return "CRIT";
  case LOG_ERR:
    return "ERR";
  case LOG_WARNING:
    return "WARN";
  case LOG_NOTICE:
    return "NOTE";
  case LOG_INFO:
    return "INFO";
  case LOG_DEBUG:
  default:
    return "DBG";
  }
}

static void dbg_format_timestamp(char *out, size_t out_len) {
  struct tm timeinfo;
  unsigned long ms = (unsigned long)(millis() % 1000UL);
  time_t now = time(nullptr);

  /* Avoid getLocalTime()'s blocking wait on the logging path */
  if (now > (time_t)1600000000 && localtime_r(&now, &timeinfo)) {
    char base[24];
    strftime(base, sizeof(base), "%F %T", &timeinfo);
    snprintf(out, out_len, "%s.%03lu", base, ms);
  } else {
    snprintf(out, out_len, "+%010lums", (unsigned long)millis());
  }
}

void dbgLog(uint16_t pri, const char *fmt, ...) {
  if (!Prefs[PRF_DBG_SERIAL].value.uint8 && !Prefs[PRF_DBG_SYSLOG].value.uint8)
    return;
  if (pri > dbg_max_pri())
    return;

  char message[256];
  va_list args;

  va_start(args, fmt);
  vsnprintf(message, sizeof(message), fmt, args);
  va_end(args);

  size_t len = strlen(message);
  if (len + 1 < sizeof(message) && (len == 0 || message[len - 1] != '\n')) {
    message[len] = '\n';
    message[len + 1] = '\0';
  }

  if (Prefs[PRF_DBG_SERIAL].value.uint8) {
    char ts[28];
    char line[320];
    dbg_format_timestamp(ts, sizeof(ts));
    snprintf(line, sizeof(line), "%-23s %-5s %s", ts, dbg_level_token(pri),
             message);
    Serial.print(line);
  }
#if PK_FEATURE_SYSLOG
  if (Prefs[PRF_DBG_SYSLOG].value.uint8) {
    /* Syslog stamps its own time — send message body only */
    size_t body_len = strlen(message);
    if (body_len > 0 && message[body_len - 1] == '\n')
      message[body_len - 1] = '\0';
    static uint8_t syslog_fails = 0;
    if (!syslog.log(pri, message)) {
      uint8_t lim = Prefs[PRF_SYSLOG_FAIL_DISABLE].value.uint8;
      if (lim && ++syslog_fails >= lim) {
        Prefs[PRF_DBG_SYSLOG].value.uint8 = 0;
        syslog_fails = 0;
        if (Prefs[PRF_DBG_SERIAL].value.uint8)
          Serial.print("WARN  syslog disabled after repeated send failures\n");
      }
    } else {
      syslog_fails = 0;
    }
  }
#endif
}

void initSerial() {
  if (Prefs[PRF_DBG_SERIAL].value.uint8)
    Serial.begin(115200);
}

void Restart_ESP() { ESP.restart(); }

#if PK_FEATURE_SYSLOG
void initSysLog() {
  if (Prefs[PRF_DBG_SYSLOG].value.uint8) {
    DBG dbgLog(LOG_DEBUG, "[LOG] Trying to enable Syslog\n");
    if (!strlen(Prefs[PRF_SYSLOG_SRV].value.str) ||
        !Prefs[PRF_SYSLOG_PORT].value.uint16) {
      Prefs[PRF_DBG_SYSLOG].value.uint8 = 0;
      DBG dbgLog(LOG_ERR,
                 "[LOG] Syslog enabled but not configured - disabling\n");
      return;
    }
    syslog.server(Prefs[PRF_SYSLOG_SRV].value.str,
                  Prefs[PRF_SYSLOG_PORT].value.uint16);
    syslog.deviceHostname("PIDKiln-ESP32");
    syslog.appName("PIDKiln");
    syslog.defaultPriority(LOG_KERN);
    syslog.log(LOG_INFO, "Begin syslog");
    DBG dbgLog(LOG_DEBUG, "[LOG] Syslog enabled\n");
  } else {
    DBG dbgLog(LOG_DEBUG, "[LOG] Syslog disabled\n");
  }
}
#endif
