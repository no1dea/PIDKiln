/*
** Program-wide fault bus: latch, stagger (observe→grace→hold→abort), TC policy.
*/
#include "PIDKiln.h"
#include "PIDKiln_max31855.h"
#include <string.h>
#include <time.h>

static PkFaultStage s_stage = PK_STAGE_NONE;
static PkFaultLane s_lane = PK_LANE_SAFETY;
static uint8_t s_soft_code = PR_ERR_NONE;
static uint8_t s_hold_code = PR_ERR_NONE;
static uint16_t s_hold_left = 0;
static uint8_t s_last_log_code = 0xFF;
static PkFaultLane s_last_log_lane = PK_LANE_SAFETY;
static time_t s_last_log_ts = 0;

static uint8_t s_tc_grace[2] = {0, 0};
static uint8_t s_nc_grace[2] = {0, 0};

static bool s_heat_spi_ok = true;
static bool s_program_task_ok = true;

static bool program_active_for_abort(void) {
  return Program_run_state == PR_RUNNING || Program_run_state == PR_PAUSED ||
         Program_run_state == PR_THRESHOLD || Program_run_state == PR_FAULT_HOLD;
}

bool Kiln_HeatSpiOk(void) { return s_heat_spi_ok; }
void Kiln_SetHeatSpiOk(bool ok) { s_heat_spi_ok = ok; }
bool Kiln_ProgramTaskOk(void) { return s_program_task_ok; }
void Kiln_SetProgramTaskOk(bool ok) { s_program_task_ok = ok; }

PkFaultStage pk_fault_stage(void) { return s_stage; }
PkFaultLane pk_fault_lane(void) { return s_lane; }
uint8_t pk_fault_soft_code(void) { return s_soft_code; }

void pk_fault_reset_run(void) {
  s_stage = PK_STAGE_NONE;
  s_soft_code = PR_ERR_NONE;
  s_hold_code = PR_ERR_NONE;
  s_hold_left = 0;
  s_tc_grace[0] = s_tc_grace[1] = 0;
  s_nc_grace[0] = s_nc_grace[1] = 0;
  s_last_log_code = 0xFF;
}

static void latch_soft(uint8_t code, PkFaultLane lane) {
  s_soft_code = code;
  s_lane = lane;
  if (s_stage < PK_STAGE_OBSERVE)
    s_stage = PK_STAGE_OBSERVE;
}

void pk_fault(uint8_t code, PkFaultLane lane, PkFaultSev sev, const char *detail) {
  s_lane = lane;
  if (sev >= PK_SEV_WARN && code)
    latch_soft(code, lane);

  time_t now = time(NULL);
  bool dedupe = (code == s_last_log_code && lane == s_last_log_lane &&
                 now != (time_t)-1 && s_last_log_ts != (time_t)-1 &&
                 (now - s_last_log_ts) < 5);
  if (!dedupe) {
    s_last_log_code = code;
    s_last_log_lane = lane;
    s_last_log_ts = now;
    uint16_t pri = (sev >= PK_SEV_ERROR) ? LOG_ERR
                   : (sev == PK_SEV_WARN)  ? LOG_WARNING
                                           : LOG_INFO;
    if (detail && detail[0]) {
      DBG dbgLog(pri, "[FAULT] lane=%u sev=%u code=%u (%s) %s\n", (unsigned)lane,
                 (unsigned)sev, (unsigned)code, Program_error_name(code), detail);
      Activity_Note("Fault %s: %s", Program_error_name(code), detail);
    } else {
      DBG dbgLog(pri, "[FAULT] lane=%u sev=%u code=%u (%s)\n", (unsigned)lane,
                 (unsigned)sev, (unsigned)code, Program_error_name(code));
      Activity_Note("Fault %s", Program_error_name(code));
    }
  }

  if (lane == PK_LANE_SAFETY && sev == PK_SEV_FATAL && code &&
      program_active_for_abort()) {
    s_stage = PK_STAGE_ABORT;
    ABORT_Program(code);
  }
}

void FAULT_Hold(uint8_t error) {
  if (!program_active_for_abort())
    return;
  if (Program_run_state == PR_FAULT_HOLD)
    return;

  s_hold_code = error ? error : s_soft_code;
  if (!s_hold_code)
    s_hold_code = PR_ERR_MAX31A_INT_ERR;
  s_stage = PK_STAGE_HOLD;
  s_lane = PK_LANE_SAFETY;
  s_hold_left = Prefs[PRF_FAULT_HOLD_TIMEOUT].value.uint16;
  if (!s_hold_left)
    s_hold_left = 60;

  Program_error = s_hold_code;
  Program_run_state = PR_FAULT_HOLD;
  Kiln_SetSSR(false);
  KilnPID.SetMode(MANUAL);
  pid_out = 0;

  pk_fault(s_hold_code, PK_LANE_SAFETY, PK_SEV_ERROR, "fault hold");
}

static void escalate_hold_to_abort(void) {
  uint8_t code = s_hold_code ? s_hold_code : s_soft_code;
  if (!code)
    code = PR_ERR_MAX31A_INT_ERR;
  s_stage = PK_STAGE_ABORT;
  ABORT_Program(code);
}

void pk_fault_tick(void) {
  if (Program_run_state != PR_FAULT_HOLD)
    return;
  if (s_hold_left > 0)
    s_hold_left--;
  if (s_hold_left == 0)
    escalate_hold_to_abort();
}

static uint8_t tc_abort_code(uint8_t channel, Max31855Status st) {
  if (channel == 0) {
    if (st == MAX31855_STATUS_BUS_DEAD)
      return PR_ERR_MAX31A_NC;
    if (st == MAX31855_STATUS_OPEN)
      return PR_ERR_MAX31A_KPROBE;
    return PR_ERR_MAX31A_INT_ERR;
  }
  if (st == MAX31855_STATUS_BUS_DEAD)
    return PR_ERR_MAX31B_NC;
  if (st == MAX31855_STATUS_OPEN)
    return PR_ERR_MAX31B_KPROBE;
  return PR_ERR_MAX31B_INT_ERR;
}

static void safety_abort_or_hold(uint8_t code, bool allow_hold) {
  if (!program_active_for_abort()) {
    latch_soft(code, PK_LANE_SAFETY);
    pk_fault(code, PK_LANE_SAFETY, PK_SEV_ERROR, "inactive run — latched");
    return;
  }
  if (allow_hold && Prefs[PRF_FAULT_HOLD_ENABLE].value.uint8) {
    FAULT_Hold(code);
    return;
  }
  s_stage = PK_STAGE_ABORT;
  pk_fault(code, PK_LANE_SAFETY, PK_SEV_FATAL, nullptr);
}

void Kiln_HandleTcStatus(uint8_t channel, uint8_t status, const char *detail) {
  if (channel > 1)
    return;
  Max31855Status st = (Max31855Status)status;
  uint8_t code = tc_abort_code(channel, st);

  if (st == MAX31855_STATUS_OK) {
    if (s_tc_grace[channel] > 0)
      s_tc_grace[channel]--;
    if (s_nc_grace[channel] > 0)
      s_nc_grace[channel]--;
    if (Program_run_state == PR_FAULT_HOLD && s_tc_grace[channel] == 0 &&
        s_nc_grace[channel] == 0) {
      /* Soft recovery from hold */
      Program_run_state = PR_RUNNING;
      KilnPID.SetMode(AUTOMATIC);
      s_stage = PK_STAGE_NONE;
      s_hold_code = PR_ERR_NONE;
      s_hold_left = 0;
      if (Program_error == s_soft_code)
        Program_error = PR_ERR_NONE;
      pk_fault(PR_ERR_NONE, PK_LANE_SAFETY, PK_SEV_INFO, "fault hold cleared");
    }
    return;
  }

  bool hard = Max31855_IsHardFault(st);
  if (hard) {
    uint8_t nc_lim = Prefs[PRF_NC_GRACE_COUNT].value.uint8;
    if (s_nc_grace[channel] < nc_lim) {
      s_nc_grace[channel]++;
      s_stage = PK_STAGE_GRACE;
      latch_soft(code, PK_LANE_SAFETY);
      pk_fault(code, PK_LANE_SAFETY, PK_SEV_WARN, detail);
      return;
    }
    safety_abort_or_hold(code, false); /* bus-dead never holds */
    return;
  }

  /* Soft bit faults */
  uint8_t grace = Prefs[PRF_ERROR_GRACE_COUNT].value.uint8;
  if (s_tc_grace[channel] < grace) {
    s_tc_grace[channel]++;
    s_stage = PK_STAGE_GRACE;
    latch_soft(code, PK_LANE_SAFETY);
    pk_fault(code, PK_LANE_SAFETY, PK_SEV_WARN, detail);
    return;
  }
  safety_abort_or_hold(code, true);
}
