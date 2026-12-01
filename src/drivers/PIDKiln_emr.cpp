#include "PIDKiln.h"

void Enable_EMR() { digitalWrite(Prefs[PRF_PIN_EMR].value.uint8, HIGH); }

void Disable_EMR() { digitalWrite(Prefs[PRF_PIN_EMR].value.uint8, LOW); }

void Setup_EMR() { pinMode(Prefs[PRF_PIN_EMR].value.uint8, OUTPUT); }
