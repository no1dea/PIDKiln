#include "PIDKiln.h"

void Kiln_SSR2_Set(boolean on) {
  digitalWrite(Prefs[PRF_PIN_SSR2].value.uint8, on ? HIGH : LOW);
}

void Setup_SSR2() { pinMode(Prefs[PRF_PIN_SSR2].value.uint8, OUTPUT); }
