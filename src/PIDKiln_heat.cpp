/*
** Core heater path: SSR1 + primary MAX31855
*/
#include <math.h>
#include "PIDKiln.h"
#include "PIDKiln_max31855.h"

SPIClass *ESP32_SPI = new SPIClass(HSPI);

boolean SSR_On;

uint16_t Energy_Wattage = 0;
double Energy_Usage = 0;

void Enable_SSR() {
  if (!SSR_On) {
    digitalWrite(Prefs[PRF_PIN_SSR1].value.uint8, HIGH);
    Kiln_SSR2_Set(true);
    SSR_On = true;
  }
}

void Disable_SSR() {
  if (SSR_On) {
    digitalWrite(Prefs[PRF_PIN_SSR1].value.uint8, LOW);
    Kiln_SSR2_Set(false);
    SSR_On = false;
  }
}

void Kiln_SetSSR(boolean on) {
  if (on)
    Enable_SSR();
  else
    Disable_SSR();
}

static uint8_t Max31855A_AbortCode(Max31855Status st) {
  switch (st) {
  case MAX31855_STATUS_BUS_DEAD:
    return PR_ERR_MAX31A_NC;
  case MAX31855_STATUS_OPEN:
    return PR_ERR_MAX31A_KPROBE;
  default:
    return PR_ERR_MAX31A_INT_ERR;
  }
}

static void Handle_ThermocoupleA_Sample(const Max31855Sample &sample) {
  Max31855Status st = Max31855_Classify(sample);
  char fault_desc[48];
  Max31855_FaultDescribe(sample.fault, fault_desc, sizeof(fault_desc));

  if (st == MAX31855_STATUS_BUS_DEAD) {
    DBG dbgLog(LOG_ERR,
               "[HEAT] ThermocoupleA %s faults=%s raw=0x%08X cj=%.2f — abort NC\n",
               Max31855_StatusName(st), fault_desc, (unsigned)sample.raw,
               sample.internal_c);
    ABORT_Program(PR_ERR_MAX31A_NC);
    return;
  }

  uint8_t grace = Prefs[PRF_ERROR_GRACE_COUNT].value.uint8;
  if (TempA_errors < grace) {
    TempA_errors++;
    DBG dbgLog(LOG_ERR,
               "[HEAT] ThermocoupleA %s faults=%s raw=0x%08X cj=%.2f grace %d of %d\n",
               Max31855_StatusName(st), fault_desc, (unsigned)sample.raw,
               sample.internal_c, TempA_errors, grace);
  } else {
    DBG dbgLog(LOG_ERR,
               "[HEAT] ThermocoupleA %s faults=%s raw=0x%08X cj=%.2f — abort\n",
               Max31855_StatusName(st), fault_desc, (unsigned)sample.raw,
               sample.internal_c);
    ABORT_Program(Max31855A_AbortCode(st));
  }
}

void Update_TemperatureA() {
  uint8_t cs = Prefs[PRF_PIN_MAXCS1].value.uint8;
  Max31855Sample sample = Max31855_Read(ESP32_SPI, cs, MAX31855_FAULT_ALL);

  if (!sample.ok) {
    Handle_ThermocoupleA_Sample(sample);
    return;
  }

  int_temp = (int_temp + sample.internal_c) / 2;
  kiln_temp = (kiln_temp * 0.9 + sample.tc_c * 0.1);

  if (TempA_errors > 0)
    TempA_errors--;
}

void Setup_Heat() {
  uint8_t ssr = Prefs[PRF_PIN_SSR1].value.uint8;
  uint8_t cs = Prefs[PRF_PIN_MAXCS1].value.uint8;
  pinMode(ssr, OUTPUT);
  Max31855_Begin(cs);
  SSR_On = false;
  ESP32_SPI->begin(14, 12, 13);
}

void Setup_Addons() {
  Setup_Heat();
  Setup_EMR();
  Setup_Alarm();
  Setup_Housing_TC();
  Setup_SSR2();
  Setup_Energy();
}

/* Shared SPI for optional housing TC */
SPIClass *Kiln_Get_MAX_SPI() { return ESP32_SPI; }
