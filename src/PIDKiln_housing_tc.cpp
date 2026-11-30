#include <math.h>
#include "PIDKiln.h"
#include "PIDKiln_max31855.h"

extern SPIClass *Kiln_Get_MAX_SPI();

static bool housing_tc_ready = false;

static uint8_t Max31855B_AbortCode(Max31855Status st) {
  switch (st) {
  case MAX31855_STATUS_BUS_DEAD:
    return PR_ERR_MAX31B_NC;
  case MAX31855_STATUS_OPEN:
    return PR_ERR_MAX31B_KPROBE;
  default:
    return PR_ERR_MAX31B_INT_ERR;
  }
}

static void Handle_ThermocoupleB_Sample(const Max31855Sample &sample) {
  Max31855Status st = Max31855_Classify(sample);
  char fault_desc[48];
  Max31855_FaultDescribe(sample.fault, fault_desc, sizeof(fault_desc));

  if (st == MAX31855_STATUS_BUS_DEAD) {
    DBG dbgLog(LOG_ERR,
               "[HOUSING] ThermocoupleB %s faults=%s raw=0x%08X cj=%.2f — abort NC\n",
               Max31855_StatusName(st), fault_desc, (unsigned)sample.raw,
               sample.internal_c);
    ABORT_Program(PR_ERR_MAX31B_NC);
    return;
  }

  uint8_t grace = Prefs[PRF_ERROR_GRACE_COUNT].value.uint8;
  if (TempB_errors < grace) {
    TempB_errors++;
    DBG dbgLog(LOG_ERR,
               "[HOUSING] ThermocoupleB %s faults=%s raw=0x%08X cj=%.2f grace %d of %d\n",
               Max31855_StatusName(st), fault_desc, (unsigned)sample.raw,
               sample.internal_c, TempB_errors, grace);
  } else {
    DBG dbgLog(LOG_ERR,
               "[HOUSING] ThermocoupleB %s faults=%s raw=0x%08X cj=%.2f — abort\n",
               Max31855_StatusName(st), fault_desc, (unsigned)sample.raw,
               sample.internal_c);
    ABORT_Program(Max31855B_AbortCode(st));
  }
}

void Update_TemperatureB() {
  if (!housing_tc_ready)
    return;

  uint8_t cs = Prefs[PRF_PIN_MAXCS2].value.uint8;
  Max31855Sample sample = Max31855_Read(Kiln_Get_MAX_SPI(), cs, MAX31855_FAULT_ALL);

  if (!sample.ok) {
    Handle_ThermocoupleB_Sample(sample);
    return;
  }

  int_temp = (int_temp + sample.internal_c) / 2;
  case_temp = (case_temp * 0.8 + sample.tc_c * 0.2);

  if (TempB_errors > 0)
    TempB_errors--;
}

void Setup_Housing_TC() {
  uint8_t cs = Prefs[PRF_PIN_MAXCS2].value.uint8;
  Max31855_Begin(cs);
  housing_tc_ready = true;
}
