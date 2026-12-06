#include <LittleFS.h>
#include <time.h>
#include <ctype.h>
#include <stdarg.h>
#include "PIDKiln.h"
/*
** Run archive (CSV + .log journal) + live chart ring (RAM).
** CSV writes run on a low-prio logger task so Program_Loop never blocks on LittleFS.
*/

double EnW_last = 0;

/* ~24h at 30s RUN_Window; PSRAM preferred via MALLOC */
#define CHART_RING_CAP 2880
/* Cap full chart HTTP dumps (incremental ?since= stays small) */
#define CHART_HTTP_FULL_MAX_POINTS 720
#define RUN_QUEUE_LEN 16
#define RUN_FLUSH_EVERY 4
#define RUN_STEM_MAX (MAX_FILENAME - 4) /* room for .csv / .log */

struct ChartSample {
  uint32_t t;
  int16_t k;
  int16_t c;
  int16_t e;
};

struct RunQueueItem {
  uint32_t ts;
  int16_t k;
  int16_t c;
  int16_t e;
};

static ChartSample *chart_ring = NULL;
static uint16_t chart_head = 0;
static uint16_t chart_count = 0;
static uint32_t chart_gen = 0;

static QueueHandle_t run_queue = NULL;
static SemaphoreHandle_t run_fs_mutex = NULL;
static uint8_t run_unflushed = 0;

static bool chart_ring_ensure(void) {
  if (chart_ring)
    return true;
  chart_ring = (ChartSample *)MALLOC(sizeof(ChartSample) * CHART_RING_CAP);
  if (!chart_ring)
    chart_ring = (ChartSample *)malloc(sizeof(ChartSample) * CHART_RING_CAP);
  return chart_ring != NULL;
}

void ChartRing_Clear() {
  chart_head = 0;
  chart_count = 0;
  chart_gen++;
  if (!chart_ring)
    chart_ring_ensure();
}

void ChartRing_Push(uint32_t ts, int16_t kiln_c, int16_t case_c, int16_t energy) {
  if (!chart_ring_ensure())
    return;
  chart_ring[chart_head].t = ts;
  chart_ring[chart_head].k = kiln_c;
  chart_ring[chart_head].c = case_c;
  chart_ring[chart_head].e = energy;
  chart_head = (uint16_t)((chart_head + 1) % CHART_RING_CAP);
  if (chart_count < CHART_RING_CAP)
    chart_count++;
}

uint32_t ChartRing_Gen() { return chart_gen; }

size_t ChartRing_Count() { return chart_count; }

void ChartRing_PrintPointsJson(Print &out, uint32_t since_ts) {
  out.print('[');
  if (!chart_ring || !chart_count) {
    out.print(']');
    return;
  }
  uint16_t start =
      (uint16_t)((chart_head + CHART_RING_CAP - chart_count) % CHART_RING_CAP);
  uint16_t emit_from = 0;
  if (since_ts == 0 && chart_count > CHART_HTTP_FULL_MAX_POINTS)
    emit_from = (uint16_t)(chart_count - CHART_HTTP_FULL_MAX_POINTS);

  bool first = true;
  for (uint16_t i = emit_from; i < chart_count; i++) {
    const ChartSample &s = chart_ring[(start + i) % CHART_RING_CAP];
    if (s.t <= since_ts)
      continue;
    if (!first)
      out.print(',');
    first = false;
#if PK_FEATURE_ENERGY
    out.printf("{\"t\":%lu,\"k\":%d,\"c\":%d,\"e\":%d}", (unsigned long)s.t,
               (int)s.k, (int)s.c, (int)s.e);
#else
    out.printf("{\"t\":%lu,\"k\":%d,\"c\":%d}", (unsigned long)s.t, (int)s.k,
               (int)s.c);
#endif
  }
  out.print(']');
}

static void run_fs_lock(void) {
  if (run_fs_mutex)
    xSemaphoreTake(run_fs_mutex, portMAX_DELAY);
}

static void run_fs_unlock(void) {
  if (run_fs_mutex)
    xSemaphoreGive(run_fs_mutex);
}

static void run_journal_stamp(char *out, size_t out_len) {
  struct tm timeinfo;
  time_t now = time(nullptr);
  if (now > (time_t)1600000000 && localtime_r(&now, &timeinfo))
    strftime(out, out_len, "%F %T", &timeinfo);
  else
    snprintf(out, out_len, "+%lus", (unsigned long)(millis() / 1000UL));
}

/* Caller holds run_fs_lock. Same prefix as Activity_Note. */
static void run_journal_line(const char *fmt, ...) {
  char msg[160];
  char ts[24];
  va_list args;

  if (!LOGFile)
    return;
  va_start(args, fmt);
  vsnprintf(msg, sizeof(msg), fmt, args);
  va_end(args);
  run_journal_stamp(ts, sizeof(ts));
  LOGFile.printf("%s  %s\n", ts, msg);
}

void RunLog_Note(const char *line) {
  if (!line || !line[0])
    return;
  run_fs_lock();
  if (LOGFile) {
    LOGFile.println(line);
    LOGFile.flush();
  }
  run_fs_unlock();
}

static void run_write_sample(const RunQueueItem &item) {
  char timestr[32];
  char line[80];
  struct tm timeinfo;

  if (!CSVFile)
    return;

  time_t t = (time_t)item.ts;
  if (localtime_r(&t, &timeinfo))
    strftime(timestr, sizeof(timestr), "%F %T", &timeinfo);
  else
    snprintf(timestr, sizeof(timestr), "%lu", (unsigned long)item.ts);

#if PK_FEATURE_ENERGY
  snprintf(line, sizeof(line), "%s,%d,%d,%d", timestr, (int)item.k, (int)item.c,
           (int)item.e);
#else
  snprintf(line, sizeof(line), "%s,%d,%d", timestr, (int)item.k, (int)item.c);
#endif

  CSVFile.println();
  CSVFile.print(line);
  if (++run_unflushed >= RUN_FLUSH_EVERY) {
    CSVFile.flush();
    run_unflushed = 0;
  }
}

static void Runner_Loop(void *parameter) {
  (void)parameter;
  RunQueueItem item;
  for (;;) {
    if (xQueueReceive(run_queue, &item, portMAX_DELAY) != pdTRUE)
      continue;
    run_fs_lock();
    run_write_sample(item);
    run_fs_unlock();
  }
}

static void Runs_EnsureWorker(void) {
  if (!run_fs_mutex)
    run_fs_mutex = xSemaphoreCreateMutex();
  if (!run_queue) {
    run_queue = xQueueCreate(RUN_QUEUE_LEN, sizeof(RunQueueItem));
    if (run_queue) {
      xTaskCreatePinnedToCore(Runner_Loop, "RunLog", 4096, NULL, 1, NULL, 1);
    }
  }
}

void Setup_Runs(void) { Runs_EnsureWorker(); }

static void run_queue_drain(uint32_t timeout_ms) {
  if (!run_queue)
    return;
  TickType_t start = xTaskGetTickCount();
  TickType_t budget = pdMS_TO_TICKS(timeout_ms);
  while (uxQueueMessagesWaiting(run_queue) > 0) {
    if ((xTaskGetTickCount() - start) > budget)
      break;
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void sanitize_run_program(const char *in, char *out, size_t outlen) {
  size_t j = 0;
  if (!out || outlen < 2)
    return;
  if (!in)
    in = "";
  for (size_t i = 0; in[i] && j + 1 < outlen && j < (size_t)MAX_PROGNAME; i++) {
    char c = in[i];
    bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_';
    if (ok) {
      if (c == '_' && j > 0 && out[j - 1] == '_')
        continue;
      out[j++] = c;
    } else if (c == ' ' || c == '/' || c == '\\') {
      if (j > 0 && out[j - 1] != '_')
        out[j++] = '_';
    }
  }
  while (j > 0 && out[j - 1] == '_')
    j--;
  out[j] = '\0';
  if (!j) {
    strncpy(out, "run", outlen - 1);
    out[outlen - 1] = '\0';
  }
}

void run_stem_program(const char *stem, char *out, size_t outlen) {
  if (!out || outlen < 2)
    return;
  out[0] = '\0';
  if (!stem || !stem[0])
    return;
  size_t n = strlen(stem);
  if (n > 14 && stem[6] == '_' && stem[13] == '_') {
    strncpy(out, stem + 14, outlen - 1);
    out[outlen - 1] = '\0';
    return;
  }
  const char *p = strchr(stem, '_');
  if (p && p[1]) {
    strncpy(out, p + 1, outlen - 1);
    out[outlen - 1] = '\0';
  } else {
    strncpy(out, stem, outlen - 1);
    out[outlen - 1] = '\0';
  }
}

static void strip_run_ext(char *name) {
  size_t n = strlen(name);
  if (n > 4) {
    char *ext = name + n - 4;
    if (!strcasecmp(ext, ".csv") || !strcasecmp(ext, ".log"))
      *ext = '\0';
  }
}

static bool path_exists(const char *path) { return LittleFS.exists(path); }

void Init_run_files() {
  char prog[MAX_PROGNAME + 1];
  char stamp[16];
  char stem[RUN_STEM_MAX + 1];
  char path[64];
  struct tm timeinfo, *tmm;

  Runs_EnsureWorker();
  run_queue_drain(500);
  run_fs_lock();

  ChartRing_Clear();
  run_unflushed = 0;

  if (CSVFile)
    CSVFile.close();
  if (LOGFile)
    LOGFile.close();

  sanitize_run_program(Program_run_name, prog, sizeof(prog));

  if (getLocalTime(&timeinfo))
    strftime(stamp, sizeof(stamp), "%y%m%d_%H%M%S", &timeinfo);
  else
    snprintf(stamp, sizeof(stamp), "%010lu", (unsigned long)millis());

  char base_stem[RUN_STEM_MAX + 1];
  snprintf(base_stem, sizeof(base_stem), "%s_%s", stamp, prog);

  /* Collision: append _2, _3, … */
  for (unsigned n = 0;; n++) {
    if (n == 0)
      strncpy(stem, base_stem, sizeof(stem) - 1);
    else
      snprintf(stem, sizeof(stem), "%s_%u", base_stem, n + 1);
    stem[sizeof(stem) - 1] = '\0';
    snprintf(path, sizeof(path), "%s/%s.csv", RUN_Directory, stem);
    char logpath[64];
    snprintf(logpath, sizeof(logpath), "%s/%s.log", RUN_Directory, stem);
    if (!path_exists(path) && !path_exists(logpath))
      break;
    if (n > 99) {
      DBG dbgLog(LOG_ERR, "[RUN] Could not find free run stem\n");
      run_fs_unlock();
      Activity_Note("Run log failed");
      return;
    }
  }

  DBG dbgLog(LOG_INFO, "[RUN] Trying to create run CSV:%s\n", path);

  bool csv_ok = false;
  if ((CSVFile = LittleFS.open(path, "w"))) {
    csv_ok = true;
    DBG dbgLog(LOG_INFO, "[RUN] Created new run CSV %s\n", path);
#if PK_FEATURE_ENERGY
    CSVFile.print("Date,Temperature,Housing,Energy");
#else
    CSVFile.print("Date,Temperature,Housing");
#endif
  }

  {
    char logpath[64];
    snprintf(logpath, sizeof(logpath), "%s/%s.log", RUN_Directory, stem);
    if ((LOGFile = LittleFS.open(logpath, "w"))) {
      run_journal_line("Program name: %s", Program_run_name ? Program_run_name : "");
      run_journal_line("Program desc: %s", Program_run_desc ? Program_run_desc : "");
      if ((tmm = localtime(&Program_run_start))) {
        char tbuf[32];
        strftime(tbuf, sizeof(tbuf), "%F %T", tmm);
        run_journal_line("Started at: %s", tbuf);
      }
      if (Program_run_end > Program_run_start && (tmm = localtime(&Program_run_end))) {
        char tbuf[32];
        strftime(tbuf, sizeof(tbuf), "%F %T", tmm);
        run_journal_line("Possible end at: %s", tbuf);
      }
      run_journal_line("PID values. Kp:%.2f Ki:%.2f Kd:%.2f",
                       Prefs[PRF_PID_KP].value.vfloat, Prefs[PRF_PID_KI].value.vfloat,
                       Prefs[PRF_PID_KD].value.vfloat);
      run_journal_line("Start temperature: %.1fC", kiln_temp);
      run_journal_line("CSV filename: %s.csv", stem);
      run_journal_line("-=-=-= Starting program =-=-=-=");
      LOGFile.flush();
    } else {
      DBG dbgLog(LOG_ERR, "[RUN] Failed to create .log file: %s\n", logpath);
    }
  }

  EnW_last = 0;
  run_fs_unlock();

  if (csv_ok)
    Activity_Note("Run log: %s", stem);
  else
    Activity_Note("Run log failed");

  Generate_RUNS_INDEX();
}

void Add_run_line() {
  RunQueueItem item;
  int energy_delta = 0;

  item.ts = (uint32_t)time(NULL);
  item.k = (int16_t)kiln_temp;
  item.c = (int16_t)case_temp;

#if PK_FEATURE_ENERGY
  energy_delta = (int)(Energy_Usage - EnW_last);
  EnW_last = Energy_Usage;
#endif
  item.e = (int16_t)energy_delta;

  ChartRing_Push(item.ts, item.k, item.c, item.e);

  Runs_EnsureWorker();
  if (!run_queue || !CSVFile)
    return;

  if (xQueueSend(run_queue, &item, 0) != pdTRUE) {
    DBG dbgLog(LOG_WARNING, "[RUN] Queue full — CSV sample dropped\n");
  }
}

void Close_run_files() {
  run_queue_drain(2000);
  run_fs_lock();

  if (CSVFile) {
    CSVFile.flush();
    CSVFile.close();
  }
  run_unflushed = 0;

  if (LOGFile) {
    if (Program_run_end > (time_t)1600000000) {
      struct tm timeinfo;
      char str[33];
      if (localtime_r(&Program_run_end, &timeinfo)) {
        strftime(str, sizeof(str), "%F %T", &timeinfo);
        run_journal_line("Program ended at: %s", str);
      }
    }
    run_journal_line("End temperature: %.1fC", kiln_temp);
    if (Energy_Wattage)
      run_journal_line("Used power: %.1f W/h", Energy_Wattage);
    LOGFile.flush();
    LOGFile.close();
  }
  run_fs_unlock();

  Clean_RUNS();
  Generate_RUNS_INDEX();
}

void Clean_RUNS() {
  char fname[MAX_FILENAME + 16];
  uint16_t limit = Prefs[PRF_RUN_LIMIT].value.uint16;

  if (Load_RUNS_Dir())
    return;
  if (Runs_DIR_size <= limit)
    return;

  DBG dbgLog(LOG_INFO, "[RUN] Cleaning runs beyond limit %u...\n", (unsigned)limit);
  for (uint16_t a = limit; a < Runs_DIR_size; a++) {
    snprintf(fname, sizeof(fname), "%s/%s.csv", RUN_Directory, Runs_DIR[a].filename);
    if (LittleFS.exists(fname)) {
      DBG dbgLog(LOG_INFO, "[RUN] Deleting file:%s\n", fname);
      LittleFS.remove(fname);
    }
    snprintf(fname, sizeof(fname), "%s/%s.log", RUN_Directory, Runs_DIR[a].filename);
    if (LittleFS.exists(fname)) {
      DBG dbgLog(LOG_INFO, "[RUN] Deleting file:%s\n", fname);
      LittleFS.remove(fname);
    }
  }
  Load_RUNS_Dir();
}

uint8_t Load_RUNS_Dir() {
  uint16_t raw_count = 0;
  File dir, file;

  dir = LittleFS.open(RUN_Directory);
  if (!dir)
    return 1;

  while (dir.openNextFile())
    raw_count++;

  /* Temporary raw file list */
  DIRECTORY *raw = NULL;
  uint16_t raw_size = 0;
  if (raw_count) {
    raw = (DIRECTORY *)MALLOC(sizeof(DIRECTORY) * raw_count);
    if (!raw) {
      dir.close();
      return 1;
    }
  }

  dir.rewindDirectory();
  while ((file = dir.openNextFile()) && raw_size < raw_count) {
    char tmp[MAX_FILENAME + 1];
    vTaskDelay(10);
    strncpy(tmp, file.name(), sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';
    size_t len2 = strlen(tmp);
    if (len2 < 2 || len2 > MAX_FILENAME) {
      file.close();
      continue;
    }
    if (!strcmp(tmp, "index.html")) {
      file.close();
      continue;
    }
    const char *dot = strrchr(tmp, '.');
    if (!dot || (strcasecmp(dot, ".csv") && strcasecmp(dot, ".log"))) {
      file.close();
      continue;
    }

    strncpy(raw[raw_size].filename, tmp, MAX_FILENAME);
    raw[raw_size].filename[MAX_FILENAME] = '\0';
    raw[raw_size].filesize = (uint32_t)file.size();
    raw[raw_size].sel = 0;
    raw[raw_size].name[0] = '\0';
    raw[raw_size].description[0] = '\0';
    raw_size++;
    file.close();
  }
  dir.close();

  /* Group into stems */
  if (Runs_DIR) {
    free(Runs_DIR);
    Runs_DIR = NULL;
  }
  Runs_DIR_size = 0;
  if (!raw_size) {
    if (raw)
      free(raw);
    return 0;
  }

  Runs_DIR = (DIRECTORY *)MALLOC(sizeof(DIRECTORY) * raw_size);
  if (!Runs_DIR) {
    free(raw);
    return 1;
  }

  for (uint16_t i = 0; i < raw_size; i++) {
    char stem[MAX_FILENAME + 1];
    strncpy(stem, raw[i].filename, sizeof(stem) - 1);
    stem[sizeof(stem) - 1] = '\0';
    strip_run_ext(stem);

    int found = -1;
    for (uint16_t j = 0; j < Runs_DIR_size; j++) {
      if (!strcmp(Runs_DIR[j].filename, stem)) {
        found = (int)j;
        break;
      }
    }
    if (found < 0) {
      found = (int)Runs_DIR_size++;
      strncpy(Runs_DIR[found].filename, stem, MAX_FILENAME);
      Runs_DIR[found].filename[MAX_FILENAME] = '\0';
      Runs_DIR[found].filesize = 0;
      Runs_DIR[found].sel = 0;
      Runs_DIR[found].description[0] = '\0';
      run_stem_program(stem, Runs_DIR[found].name, sizeof(Runs_DIR[found].name));
    }
    Runs_DIR[found].filesize += raw[i].filesize;
    /* sel bit0 = has csv, bit1 = has log */
    if (strstr(raw[i].filename, ".csv"))
      Runs_DIR[found].sel |= 1;
    if (strstr(raw[i].filename, ".log"))
      Runs_DIR[found].sel |= 2;
  }
  free(raw);

  /* Newest first by stem (datetime prefix sorts lexicographically) */
  bool nok = true;
  while (nok) {
    nok = false;
    if (Runs_DIR_size > 1)
      for (int a = 0; a < (int)Runs_DIR_size - 1; a++) {
        if (strcmp(Runs_DIR[a].filename, Runs_DIR[a + 1].filename) < 0) {
          DIRECTORY tmp = Runs_DIR[a];
          Runs_DIR[a] = Runs_DIR[a + 1];
          Runs_DIR[a + 1] = tmp;
          nok = true;
        }
      }
  }

  return 0;
}
