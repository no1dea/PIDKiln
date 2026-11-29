#include "PIDKiln.h"

void STOP_Alarm() {
  ALARM_countdown = 0;
  digitalWrite(Prefs[PRF_PIN_ALARM].value.uint8, LOW);
}

void START_Alarm() {
  if (!Prefs[PRF_ALARM_TIMEOUT].value.uint16)
    return;
  ALARM_countdown = Prefs[PRF_ALARM_TIMEOUT].value.uint16;
  digitalWrite(Prefs[PRF_PIN_ALARM].value.uint8, HIGH);
}

void Setup_Alarm() { pinMode(Prefs[PRF_PIN_ALARM].value.uint8, OUTPUT); }
