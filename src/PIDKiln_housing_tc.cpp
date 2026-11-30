#include <math.h>
#include "PIDKiln.h"
#include "PIDKiln_max31855.h"

extern SPIClass *Kiln_Get_MAX_SPI();

static bool housing_tc_ready = false;

void Update_TemperatureB() {
  if (!housing_tc_ready)
    return;

  uint8_t cs = Prefs[PRF_PIN_MAXCS2].value.uint8;
  Max31855Sample sample = Max31855_Read(Kiln_Get_MAX_SPI(), cs, MAX31855_FAULT_ALL);
  Max31855Status st = Max31855_Classify(sample);

  if (st != MAX31855_STATUS_OK) {
    char fault_desc[48];
    Max31855_FaultDescribe(sample.fault, fault_desc, sizeof(fault_desc));
    char detail[96];
    snprintf(detail, sizeof(detail), "B %s faults=%s raw=0x%08X cj=%.2f",
             Max31855_StatusName(st), fault_desc, (unsigned)sample.raw,
             sample.internal_c);
    Kiln_HandleTcStatus(1, (uint8_t)st, detail);
    return;
  }

  int_temp = (int_temp + sample.internal_c) / 2;
  case_temp = (case_temp * 0.8 + sample.tc_c * 0.2);
  Kiln_HandleTcStatus(1, (uint8_t)MAX31855_STATUS_OK, nullptr);
}

void Setup_Housing_TC() {
  uint8_t cs = Prefs[PRF_PIN_MAXCS2].value.uint8;
  Max31855_Begin(cs);
  housing_tc_ready = true;
}
