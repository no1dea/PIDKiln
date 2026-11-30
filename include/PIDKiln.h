#pragma once

#include <Arduino.h>
#include <FS.h>
#include <SPI.h>
#include <PID_v1.h>
#include "PIDKiln_features.h"
#include <PIDKilnLogic.h>

#if PK_FEATURE_SYSLOG
#include <Syslog.h>
#include <WiFiUdp.h>
#else
/* Priority constants normally from Syslog.h — needed by dbgLog callers */
#ifndef LOG_EMERG
#define LOG_EMERG 0
#define LOG_ALERT 1
#define LOG_CRIT 2
#define LOG_ERR 3
#define LOG_WARNING 4
#define LOG_NOTICE 5
#define LOG_INFO 6
#define LOG_DEBUG 7
#endif
#endif

extern const uint16_t Long_Press;
extern const int MAX_Prog_File_Size;

extern uint16_t ALARM_countdown;

extern double int_temp, kiln_temp, case_temp;
extern double set_temp, pid_out;
extern float temp_incr;
extern uint32_t windowStartTime;
#define PID_WINDOW_DIVIDER 1

extern PID KilnPID;

extern uint16_t Energy_Wattage;
extern double Energy_Usage;

/*
** LCD / local UI types (always declared; unused when LOCAL_UI=0)
*/
typedef enum {
  SCR_MAIN_VIEW,
  SCR_MENU,
  SCR_PROGRAM_LIST,
  SCR_PROGRAM_SHOW,
  SCR_PROGRAM_DELETE,
  SCR_PROGRAM_FULL,
  SCR_QUICK_PROGRAM,
  SCR_ABOUT,
  SCR_PREFERENCES,
  SCR_OTHER
} LCD_State_enum;

typedef enum {
  MAIN_VIEW1,
  MAIN_VIEW2,
  MAIN_VIEW3,
  MAIN_end
} LCD_MAIN_View_enum;

typedef enum {
  M_SCR_MAIN_VIEW,
  M_LIST_PROGRAMS,
  M_QUICK_PROGRAM,
  M_INFORMATIONS,
  M_PREFERENCES,
  M_CONNECT_WIFI,
  M_ABOUT,
  M_RESTART,
  M_END
} LCD_SCR_MENU_Item_enum;

extern LCD_State_enum LCD_State;
extern LCD_MAIN_View_enum LCD_Main;
extern LCD_SCR_MENU_Item_enum LCD_Menu;
extern const char *Menu_Names[];

typedef enum {
  P_EXIT,
  P_SHOW,
  P_LOAD,
  P_DELETE,
  P_end
} LCD_PSCR_MENU_Item_enum;

extern const char *Prog_Menu_Names[];
extern const uint8_t Prog_Menu_Size;

extern const uint8_t SCR_MENU_LINES;
extern const uint8_t SCR_MENU_SPACE;
extern const uint8_t SCR_MENU_MIDDLE;

/* Same layout as PIDKiln_ProgramStep — single source of truth in PIDKilnLogic. */
typedef PIDKiln_ProgramStep PROGRAM;
#define MAX_PRG_LENGTH PIDKILN_PROGRAM_MAX_STEPS
static_assert(sizeof(PROGRAM) == sizeof(PIDKiln_ProgramStep),
              "PROGRAM must stay identical to PIDKiln_ProgramStep");

extern PROGRAM Program[MAX_PRG_LENGTH];
extern uint16_t Program_rate_c_per_h[MAX_PRG_LENGTH]; /* 0 = ramp_min authored */
extern uint8_t Program_size;
extern String Program_desc, Program_name;

extern PROGRAM *Program_run;
extern uint16_t *Program_run_rate_c_per_h;
extern uint8_t Program_run_size;
extern char *Program_run_desc, *Program_run_name;
extern time_t Program_run_start;
extern time_t Program_run_end;
extern int Program_run_step;
extern uint16_t Program_start_temp;
extern uint8_t Program_error;

typedef enum {
  PR_NONE,
  PR_READY,
  PR_RUNNING,
  PR_PAUSED,
  PR_FAULT_HOLD,
  PR_ABORTED,
  PR_ENDED,
  PR_THRESHOLD,
  PR_end
} PROGRAM_RUN_STATE;
extern PROGRAM_RUN_STATE Program_run_state;
extern const char *Prog_Run_Names[];

/* Abort / fault-hold reason codes (breaking renumber — no legacy slots). */
typedef enum {
  PR_ERR_NONE = 0,
  PR_ERR_TOO_COLD,
  PR_ERR_TOO_HOT,
  PR_ERR_TOO_HOT_HOUSING,
  PR_ERR_MAX31A_NC,
  PR_ERR_MAX31A_INT_ERR,
  PR_ERR_MAX31A_KPROBE,
  PR_ERR_MAX31B_NC,
  PR_ERR_MAX31B_INT_ERR,
  PR_ERR_MAX31B_KPROBE,
  PR_ERR_USER_ABORT,
  PR_ERR_THERMAL_RUNAWAY,
  PR_ERR_STUCK_HEAT,
  PR_ERR_end
} PROGRAM_ERROR_STATE;
extern const char *Prog_Error_Names[];
const char *Program_error_name(uint8_t err);

typedef enum {
  PK_LANE_SAFETY = 0,
  PK_LANE_RUN,
  PK_LANE_OPS,
  PK_LANE_BOOT
} PkFaultLane;

typedef enum {
  PK_SEV_INFO = 0,
  PK_SEV_WARN,
  PK_SEV_ERROR,
  PK_SEV_FATAL
} PkFaultSev;

typedef enum {
  PK_STAGE_NONE = 0,
  PK_STAGE_OBSERVE,
  PK_STAGE_GRACE,
  PK_STAGE_HOLD,
  PK_STAGE_ABORT
} PkFaultStage;

#define MAX_FILENAME 48
#define MAX_PROGNAME 20
#define allowed_chars_in_filename PIDKILN_ALLOWED_FILENAME_CHARS

struct DIRECTORY {
  char filename[MAX_FILENAME + 1];
  char name[PIDKILN_PROGRAM_NAME_MAX];
  char description[PIDKILN_PROGRAM_DESC_MAX];
  uint32_t filesize;
  uint8_t sel;
};

extern DIRECTORY *Programs_DIR;
extern uint16_t Programs_DIR_size;
extern DIRECTORY *Runs_DIR;
extern uint16_t Runs_DIR_size;

#define PRG_DIRECTORY "/programs"
#define PRG_DIRECTORY_X(x) PRG_DIRECTORY x
#define RUN_DIRECTORY "/runs"
extern const char *PRG_Directory;
extern const char *RUN_Directory;

#define PREFS_FILE "/etc/pidkiln.conf"

typedef enum {
  PRF_NONE,
  PRF_WIFI_SSID,
  PRF_WIFI_PASS,
  PRF_WIFI_MODE,
  PRF_WIFI_RETRY_CNT,
  PRF_WIFI_AP_NAME,
  PRF_WIFI_AP_PASS,
  PRF_HTTP_JS_LOCAL,
  PRF_AUTH_USER,
  PRF_AUTH_PASS,
  PRF_NTPSERVER1,
  PRF_NTPSERVER2,
  PRF_NTPSERVER3,
  PRF_GMT_OFFSET,
  PRF_DAYLIGHT_OFFSET,
  PRF_INIT_DATE,
  PRF_INIT_TIME,
  PRF_PID_WINDOW,
  PRF_PID_KP,
  PRF_PID_KI,
  PRF_PID_KD,
  PRF_PID_POE,
  PRF_PID_TEMP_THRESHOLD,
  PRF_RUN_WINDOW,
  PRF_RUN_LIMIT,
  PRF_MIN_TEMP,
  PRF_MAX_TEMP,
  PRF_MAX_HOUSING_TEMP,
  PRF_THERMAL_RUN,
  PRF_ALARM_TIMEOUT,
  PRF_ALARM_ON_END,
  PRF_ERROR_GRACE_COUNT,
  PRF_NC_GRACE_COUNT,
  PRF_FAULT_HOLD_ENABLE,
  PRF_FAULT_HOLD_TIMEOUT,
  PRF_STUCK_HEAT_WATCH,
  PRF_WIFI_RECONNECT,
  PRF_SYSLOG_FAIL_DISABLE,
  PRF_DBG_SERIAL,
  PRF_DBG_LEVEL,
  PRF_DBG_SYSLOG,
  PRF_SYSLOG_SRV,
  PRF_SYSLOG_PORT,
  PRF_PIN_SSR1,
  PRF_PIN_MAXCS1,
  PRF_PIN_EMR,
  PRF_PIN_SSR2,
  PRF_PIN_MAXCS2,
  PRF_PIN_ENERGY,
  PRF_PIN_ALARM,
  PRF_PIN_ENC_A,
  PRF_PIN_ENC_B,
  PRF_PIN_ENC_BTN,
  PRF_end
} PREFERENCES;

extern const char *PrefsName[];

typedef enum {
  NONE,
  UINT8,
  UINT16,
  INT16,
  INT32,
  STRING,
  VFLOAT,
} TYPE;

struct PrefsStruct {
  TYPE type;
  union {
    uint8_t uint8;
    uint16_t uint16;
    int16_t int16;
    int32_t int32;
    char *str;
    double vfloat;
  } value;
};

extern struct PrefsStruct Prefs[PRF_end];
extern File CSVFile, LOGFile;
extern const char *PVer;
extern const char *PDate;

#ifndef DEBUG
#define DEBUG 1
#endif
/* Format empty flash on first boot when DEBUG; release never auto-wipes data. */
#if DEBUG
#define FORMAT_LITTLEFS_IF_FAILED true
#else
#define FORMAT_LITTLEFS_IF_FAILED false
#endif
#ifndef MALLOC
#define MALLOC ps_malloc
#endif
#ifndef REALLOC
#define REALLOC ps_realloc
#endif
#define DBG if (DEBUG)

#if PK_FEATURE_SYSLOG
extern WiFiUDP udpClient;
extern Syslog syslog;
#endif

#define JS_UPLOT "https://cdn.jsdelivr.net/npm/uplot@1.6.31/dist/uPlot.iife.min.js"
#define CSS_UPLOT "https://cdn.jsdelivr.net/npm/uplot@1.6.31/dist/uPlot.min.css"

/* Local UI */
void load_msg(char msg[MAX_CHARS_PL]);
boolean return_LCD_string(char *msg, char *rest, int mod, uint16_t screen_w = SCREEN_W);
void LCD_Display_program_summary(int dir = 0, byte load_prg = 0);
void LCD_Display_quick_program(int dir = 0, byte pos = 0);
void LCD_display_mainv1();
void LCD_display_mainv2();
void LCD_display_mainv3(int dir = 0, byte ctrl = 0);
void LCD_display_main_view();
void LCD_display_menu();
void LCD_display_programs();
void LCD_Display_program_delete(int dir = 0, boolean pressed = 0);
void LCD_Display_program_full(int dir = 0);
void LCD_Display_info();
void LCD_Display_prefs(int dir = 0);
void LCD_Display_about();
void Setup_LCD(void);
void Setup_Input(void);
void LCD_Reconect_WiFi();

/* Program */
uint8_t Cleanup_program(uint8_t err = 0);
uint8_t Load_program(char *file = 0);
uint8_t Load_programs_dir();
void ABORT_Program(uint8_t error = 0);
void END_Program();
void PAUSE_Program();
void RESUME_Program();
void START_Program();
void Program_Setup();
void Load_program_to_run();
void Initialize_program_to_run();
void Update_program_step(uint8_t sstep, uint16_t stemp, uint16_t stime, uint16_t sdwell);
void rotate_selected_program(int dir);
int Find_selected_program();
boolean Erase_program_file();
void Program_recalculate_ETA(boolean dwell = false);
void Program_calculate_steps(boolean prg_start = false);
void SAFETY_Check();

/* Fault bus */
void pk_fault(uint8_t code, PkFaultLane lane, PkFaultSev sev, const char *detail = nullptr);
void pk_fault_reset_run(void);
void pk_fault_tick(void);
void FAULT_Hold(uint8_t error);
PkFaultStage pk_fault_stage(void);
PkFaultLane pk_fault_lane(void);
uint8_t pk_fault_soft_code(void);
bool Kiln_HeatSpiOk(void);
void Kiln_SetHeatSpiOk(bool ok);
bool Kiln_ProgramTaskOk(void);
void Kiln_SetProgramTaskOk(bool ok);
void Kiln_HandleTcStatus(uint8_t channel, uint8_t status, const char *detail);
void WiFi_Maintain(void);

/* Heat / SSR */
void Kiln_SetSSR(boolean on);
boolean Kiln_SSRIsOn(void);
void Enable_SSR();
void Disable_SSR();
void Kiln_SSR2_Set(boolean on);
void Update_TemperatureA();
void Update_TemperatureB();
void Read_Energy_INPUT();
void Setup_Heat();
void Setup_Addons();
SPIClass *Kiln_Get_MAX_SPI();

/* EMR / alarm */
void Enable_EMR();
void Disable_EMR();
void START_Alarm();
void STOP_Alarm();
void Setup_EMR();
void Setup_Alarm();
void Setup_Housing_TC();
void Setup_SSR2();
void Setup_Energy();

/* Prefs / time / net / http */
void Setup_prefs(void);
void Load_prefs();
boolean Save_prefs();
boolean Change_prefs_value(String item, String value);
void Prefs_updated_hook();
void Setup_start_date();
void Return_Current_IP(IPAddress &lip);
void Disable_WiFi();
boolean Setup_WiFi();
boolean Restart_WiFi();
void SETUP_WebServer(void);
void STOP_WebServer();
void SETUP_Api(void);
void WebHost_Begin();
void WebHost_End();
void Generate_INDEX();
void Generate_RUNS_INDEX();

/* Runs archive / debug */
void Setup_Runs();
void Init_run_files();
void Add_run_line();
void Close_run_files();
void Clean_RUNS();
uint8_t Load_RUNS_Dir();
void sanitize_run_program(const char *in, char *out, size_t outlen);
void run_stem_program(const char *stem, char *out, size_t outlen);

/* Live chart ring (RAM); CSV on LittleFS remains the durable archive */
void ChartRing_Clear();
void ChartRing_Push(uint32_t ts, int16_t kiln_c, int16_t case_c, int16_t energy);
uint32_t ChartRing_Gen();
size_t ChartRing_Count();
void ChartRing_PrintPointsJson(Print &out, uint32_t since_ts);
void dbgLog(uint16_t pri, const char *fmt, ...);
void initSysLog();
void initSerial();
void Restart_ESP();
#define PK_LOGE(...) DBG dbgLog(LOG_ERR, __VA_ARGS__)
#define PK_LOGW(...) DBG dbgLog(LOG_WARNING, __VA_ARGS__)
#define PK_LOGI(...) DBG dbgLog(LOG_INFO, __VA_ARGS__)
#define PK_LOGD(...) DBG dbgLog(LOG_DEBUG, __VA_ARGS__)

/* Telemetry snapshot — Program_Loop publishes; HTTP (and others) read under spinlock */
struct KilnTelemetry {
  double kiln_temp;
  double case_temp;
  double int_temp;
  double set_temp;
  double pid_out;
  float temp_incr;
  uint16_t pid_window;
  uint16_t program_start_temp;
  int program_run_step;
  uint8_t program_run_size;
  uint8_t program_run_state;
  uint8_t program_error;
  uint8_t fault_stage;
  uint8_t fault_lane;
  time_t program_run_start;
  time_t program_run_end;
};
void Kiln_PublishTelemetry();
void Kiln_ReadTelemetry(KilnTelemetry *out);

/* LCD refresh requests — Program_Loop signals; Input_Loop draws (keeps UI off control path) */
#define LCD_REFRESH_NONE 0
#define LCD_REFRESH_MAIN_V1 1
#define LCD_REFRESH_MAIN_V2 2
void Kiln_RequestLcdRefresh(uint8_t which);
uint8_t Kiln_TakeLcdRefresh(void);
