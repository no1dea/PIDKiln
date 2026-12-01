#include "PIDKiln.h"

static bool s_alarm_on = false;

void STOP_Alarm() {
  ALARM_countdown = 0;
  digitalWrite(Prefs[PRF_PIN_ALARM].value.uint8, LOW);
  if (s_alarm_on) {
    s_alarm_on = false;
    Activity_Note("Alarm stopped");
  }
}

void START_Alarm() {
  if (!Prefs[PRF_ALARM_TIMEOUT].value.uint16)
    return;
  ALARM_countdown = Prefs[PRF_ALARM_TIMEOUT].value.uint16;
  digitalWrite(Prefs[PRF_PIN_ALARM].value.uint8, HIGH);
  if (!s_alarm_on) {
    s_alarm_on = true;
    Activity_Note("Alarm started");
  }
}

void Setup_Alarm() { pinMode(Prefs[PRF_PIN_ALARM].value.uint8, OUTPUT); }
