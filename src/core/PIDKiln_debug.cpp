#include "PIDKiln.h"
#include <LittleFS.h>
#include <stdarg.h>
#include <time.h>

#define ACTIVITY_CAP 48
#define ACTIVITY_LINE 160
#define ACTIVITY_PATH "/activity.log"
#define ACTIVITY_MAX_BYTES (48UL * 1024UL)

struct ActivitySlot {
  uint32_t seq;
  char text[ACTIVITY_LINE];
};

static ActivitySlot s_act[ACTIVITY_CAP];
static uint8_t s_act_head = 0;
static uint8_t s_act_count = 0;
static uint32_t s_act_seq = 0;
static SemaphoreHandle_t s_act_mtx = NULL;

void Activity_Init(void) {
  if (!s_act_mtx)
    s_act_mtx = xSemaphoreCreateMutex();
}

static void activity_lock(void) {
  if (!s_act_mtx)
    Activity_Init();
  if (s_act_mtx)
    xSemaphoreTake(s_act_mtx, portMAX_DELAY);
}

static void activity_unlock(void) {
  if (s_act_mtx)
    xSemaphoreGive(s_act_mtx);
}

static void activity_stamp(char *out, size_t out_len) {
  struct tm timeinfo;
  time_t now = time(nullptr);
  if (now > (time_t)1600000000 && localtime_r(&now, &timeinfo))
    strftime(out, out_len, "%F %T", &timeinfo);
  else
    snprintf(out, out_len, "+%lus", (unsigned long)(millis() / 1000UL));
}

/* Drop the oldest half once the file exceeds the cap. Caller holds s_act_mtx. */
static void activity_trim_file(void) {
  File in = LittleFS.open(ACTIVITY_PATH, "r");
  if (!in)
    return;
  size_t total = in.size();
  if (total <= ACTIVITY_MAX_BYTES) {
    in.close();
    return;
  }
  size_t keep_from = total / 2;
  if (!in.seek(keep_from)) {
    in.close();
    return;
  }
  while (in.available()) {
    int c = in.read();
    if (c < 0 || c == '\n')
      break;
  }
  size_t remain = in.size() - in.position();
  char *buf = remain ? (char *)malloc(remain) : NULL;
  size_t n = 0;
  if (buf)
    n = in.read(reinterpret_cast<uint8_t *>(buf), remain);
  in.close();
  if (!buf || !n) {
    free(buf);
    return;
  }
  File out = LittleFS.open(ACTIVITY_PATH, "w");
  if (out) {
    out.write(reinterpret_cast<const uint8_t *>(buf), n);
    out.close();
  }
  free(buf);
}

static void activity_append_file(const char *line) {
  File f = LittleFS.open(ACTIVITY_PATH, "a");
  if (f) {
    f.println(line);
    f.close();
  }
  activity_trim_file();
}

void Activity_Note(const char *fmt, ...) {
  char msg[120];
  char ts[24];
  char line[ACTIVITY_LINE];
  va_list args;

  va_start(args, fmt);
  vsnprintf(msg, sizeof(msg), fmt, args);
  va_end(args);

  size_t len = strlen(msg);
  while (len && (msg[len - 1] == '\n' || msg[len - 1] == '\r'))
    msg[--len] = '\0';

  activity_stamp(ts, sizeof(ts));
  snprintf(line, sizeof(line), "%s  %s", ts, msg);

  activity_lock();
  s_act_seq++;
  ActivitySlot &slot = s_act[s_act_head];
  slot.seq = s_act_seq;
  strncpy(slot.text, line, ACTIVITY_LINE - 1);
  slot.text[ACTIVITY_LINE - 1] = '\0';
  s_act_head = (uint8_t)((s_act_head + 1) % ACTIVITY_CAP);
  if (s_act_count < ACTIVITY_CAP)
    s_act_count++;
  activity_append_file(line);
  activity_unlock();
  RunLog_Note(line);
}

static void activity_json_escape(Print &out, const char *s) {
  out.print('"');
  if (!s)
    s = "";
  for (; *s; s++) {
    if (*s == '"' || *s == '\\')
      out.print('\\');
    if (*s == '\n' || *s == '\r')
      continue;
    out.print(*s);
  }
  out.print('"');
}

void Activity_PrintJson(Print &out, uint32_t since) {
  activity_lock();
  uint8_t start =
      (uint8_t)((s_act_head + ACTIVITY_CAP - s_act_count) % ACTIVITY_CAP);
  out.print("{\"seq\":");
  out.print(s_act_seq);
  out.print(",\"lines\":[");
  bool first = true;
  for (uint8_t i = 0; i < s_act_count; i++) {
    const ActivitySlot &slot = s_act[(start + i) % ACTIVITY_CAP];
    if (slot.seq <= since)
      continue;
    if (!first)
      out.print(',');
    first = false;
    activity_json_escape(out, slot.text);
  }
  out.print("]}");
  activity_unlock();
}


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

void Restart_ESP(const char *reason) {
  if (reason && reason[0])
    Activity_Note("Restart: %s", reason);
  else
    Activity_Note("Restart");
  delay(50);
  ESP.restart();
}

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
