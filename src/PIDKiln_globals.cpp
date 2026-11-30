/*
** Single definition site for PIDKiln globals (header keeps extern + types).
*/
#include <Arduino.h>
#include <FS.h>
#include <PID_v1.h>
#include "PIDKiln.h"

const uint16_t Long_Press = 400;
const int MAX_Prog_File_Size = 10240;

uint16_t ALARM_countdown = 0;

double int_temp = 20, kiln_temp = 20, case_temp = 20;
double set_temp, pid_out;
float temp_incr = 0;
uint32_t windowStartTime;

PID KilnPID(&kiln_temp, &pid_out, &set_temp, 0, 0, 0, P_ON_E, DIRECT);

LCD_State_enum LCD_State = SCR_MAIN_VIEW;
LCD_MAIN_View_enum LCD_Main = MAIN_VIEW1;
LCD_SCR_MENU_Item_enum LCD_Menu = M_SCR_MAIN_VIEW;

const char *Menu_Names[] = {
  "1) Main view", "2) List programs", "3) Quick program", "4) Information",
  "5) Preferences", "6) Reconnect WiFi", "7) About", "8) Restart"
};

const char *Prog_Menu_Names[] = {"Exit", "Show", "Load", "Del."};
const uint8_t Prog_Menu_Size = 4;

const uint8_t SCR_MENU_LINES = 5;
const uint8_t SCR_MENU_SPACE = 2;
const uint8_t SCR_MENU_MIDDLE = 3;

PROGRAM Program[MAX_PRG_LENGTH];
uint16_t Program_rate_c_per_h[MAX_PRG_LENGTH];
uint8_t Program_size = 0;
String Program_desc, Program_name;

PROGRAM *Program_run = nullptr;
uint16_t *Program_run_rate_c_per_h = nullptr;
uint8_t Program_run_size = 0;
char *Program_run_desc = NULL, *Program_run_name = NULL;
time_t Program_run_start = 0;
time_t Program_run_end = 0;
int Program_run_step = -1;
uint16_t Program_start_temp = 0;
uint8_t Program_error = 0;

PROGRAM_RUN_STATE Program_run_state = PR_NONE;
const char *Prog_Run_Names[] = {
  "unknown", "Ready", "Running", "Paused", "Fault hold", "Aborted", "Ended", "Waiting"
};

const char *Prog_Error_Names[] = {
  "none",
  "kiln too cold",
  "kiln too hot",
  "housing too hot",
  "thermocouple A not connected",
  "thermocouple A internal error",
  "thermocouple A probe fault",
  "thermocouple B not connected",
  "thermocouple B internal error",
  "thermocouple B probe fault",
  "user abort",
  "thermal runaway",
  "stuck heat",
};

const char *Program_error_name(uint8_t err) {
  if (err >= PR_ERR_end)
    return "unknown";
  return Prog_Error_Names[err];
}

DIRECTORY *Programs_DIR = NULL;
uint16_t Programs_DIR_size = 0;
DIRECTORY *Runs_DIR = NULL;
uint16_t Runs_DIR_size = 0;

const char *PRG_Directory = PRG_DIRECTORY;
const char *RUN_Directory = RUN_DIRECTORY;

const char *PrefsName[] = {
  "None", "WiFi_SSID", "WiFi_Password", "WiFi_Mode", "WiFi_Retry_cnt", "WiFi_AP_Name",
  "WiFi_AP_Pass", "HTTP_Local_JS", "Auth_Username", "Auth_Password",
  "NTP_Server1", "NTP_Server2", "NTP_Server3", "GMT_Offset_sec", "Daylight_Offset_sec",
  "Initial_Date", "Initial_Time", "PID_Window", "PID_Kp", "PID_Ki", "PID_Kd", "PID_POE",
  "PID_Temp_Threshold", "RUN_Window", "RUN_Limit", "MIN_Temperature", "MAX_Temperature",
  "MAX_Housing_Temperature", "Thermal_Runaway", "Alarm_Timeout", "Alarm_On_End",
  "MAX31855_Error_Grace_Count", "MAX31855_NC_Grace_Count", "Fault_Hold_Enable",
  "Fault_Hold_Timeout", "Stuck_Heat_Watch", "WiFi_Reconnect", "Syslog_Fail_Disable",
  "DBG_Serial", "DBG_Level", "DBG_Syslog", "DBG_Syslog_Srv", "DBG_Syslog_Port",
  "Pin_SSR1", "Pin_MAXCS1", "Pin_EMR", "Pin_SSR2", "Pin_MAXCS2", "Pin_Energy", "Pin_Alarm",
  "Pin_EncA", "Pin_EncB", "Pin_EncBtn",
};

struct PrefsStruct Prefs[PRF_end];

File CSVFile, LOGFile;

const char *PVer = "PIDKiln v1.6";
const char *PDate = "2026.11.30";

#if PK_FEATURE_SYSLOG
WiFiUDP udpClient;
Syslog syslog(udpClient, SYSLOG_PROTO_IETF);
#endif

static portMUX_TYPE s_telem_mux = portMUX_INITIALIZER_UNLOCKED;
static KilnTelemetry s_telem = {};
static portMUX_TYPE s_lcd_mux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_lcd_refresh = LCD_REFRESH_NONE;

void Kiln_PublishTelemetry() {
  portENTER_CRITICAL(&s_telem_mux);
  s_telem.kiln_temp = kiln_temp;
  s_telem.case_temp = case_temp;
  s_telem.int_temp = int_temp;
  s_telem.set_temp = set_temp;
  s_telem.pid_out = pid_out;
  s_telem.temp_incr = temp_incr;
  s_telem.pid_window = Prefs[PRF_PID_WINDOW].value.uint16;
  s_telem.program_start_temp = Program_start_temp;
  s_telem.program_run_step = Program_run_step;
  s_telem.program_run_size = Program_run_size;
  s_telem.program_run_state = (uint8_t)Program_run_state;
  s_telem.program_error = Program_error;
  s_telem.fault_stage = (uint8_t)pk_fault_stage();
  s_telem.fault_lane = (uint8_t)pk_fault_lane();
  s_telem.program_run_start = Program_run_start;
  s_telem.program_run_end = Program_run_end;
  portEXIT_CRITICAL(&s_telem_mux);
}

void Kiln_ReadTelemetry(KilnTelemetry *out) {
  if (!out)
    return;
  portENTER_CRITICAL(&s_telem_mux);
  *out = s_telem;
  portEXIT_CRITICAL(&s_telem_mux);
}

void Kiln_RequestLcdRefresh(uint8_t which) {
  if (which == LCD_REFRESH_NONE)
    return;
  portENTER_CRITICAL(&s_lcd_mux);
  /* Prefer newer request; V2 can overwrite V1 within the same second tick */
  s_lcd_refresh = which;
  portEXIT_CRITICAL(&s_lcd_mux);
}

uint8_t Kiln_TakeLcdRefresh(void) {
  uint8_t which;
  portENTER_CRITICAL(&s_lcd_mux);
  which = s_lcd_refresh;
  s_lcd_refresh = LCD_REFRESH_NONE;
  portEXIT_CRITICAL(&s_lcd_mux);
  return which;
}
