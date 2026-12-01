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

boolean Kiln_SSRIsOn(void) { return SSR_On; }

void Update_TemperatureA() {
  uint8_t cs = Prefs[PRF_PIN_MAXCS1].value.uint8;
  Max31855Sample sample = Max31855_Read(ESP32_SPI, cs, MAX31855_FAULT_ALL);
  Max31855Status st = Max31855_Classify(sample);

  if (st != MAX31855_STATUS_OK) {
    char fault_desc[48];
    Max31855_FaultDescribe(sample.fault, fault_desc, sizeof(fault_desc));
    char detail[96];
    snprintf(detail, sizeof(detail), "A %s faults=%s raw=0x%08X cj=%.2f",
             Max31855_StatusName(st), fault_desc, (unsigned)sample.raw,
             sample.internal_c);
    Kiln_HandleTcStatus(0, (uint8_t)st, detail);
    return;
  }

  int_temp = (int_temp + sample.internal_c) / 2;
  kiln_temp = (kiln_temp * 0.9 + sample.tc_c * 0.1);
  Kiln_HandleTcStatus(0, (uint8_t)MAX31855_STATUS_OK, nullptr);
}

void Setup_Heat() {
  uint8_t ssr = Prefs[PRF_PIN_SSR1].value.uint8;
  uint8_t cs = Prefs[PRF_PIN_MAXCS1].value.uint8;
  pinMode(ssr, OUTPUT);
  Max31855_Begin(cs);
  SSR_On = false;
  bool ok = ESP32_SPI->begin(14, 12, 13);
  Kiln_SetHeatSpiOk(ok);
  if (!ok)
    pk_fault(PR_ERR_MAX31A_NC, PK_LANE_BOOT, PK_SEV_ERROR, "HSPI begin failed");
}

void Setup_Addons() {
  Setup_Heat();
  Setup_EMR();
  Setup_Alarm();
  Setup_Housing_TC();
  Setup_SSR2();
  Setup_Energy();
}

SPIClass *Kiln_Get_MAX_SPI() { return ESP32_SPI; }
