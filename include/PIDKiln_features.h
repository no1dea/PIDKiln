#pragma once

/*
** Compile-time feature flags — every PK_FEATURE_* must be set by the PlatformIO env (0 or 1).
** Missing macros fail closed. Illegal combos fail at compile time.
*/

#ifndef PK_FEATURE_LOCAL_UI
#error "PK_FEATURE_LOCAL_UI must be set by the build env (0 or 1)"
#endif
#ifndef PK_FEATURE_WIFI
#error "PK_FEATURE_WIFI must be set by the build env (0 or 1)"
#endif
#ifndef PK_FEATURE_HTTP
#error "PK_FEATURE_HTTP must be set by the build env (0 or 1)"
#endif
#ifndef PK_FEATURE_API
#error "PK_FEATURE_API must be set by the build env (0 or 1)"
#endif
#ifndef PK_FEATURE_RUNS
#error "PK_FEATURE_RUNS must be set by the build env (0 or 1)"
#endif
#ifndef PK_FEATURE_EMR
#error "PK_FEATURE_EMR must be set by the build env (0 or 1)"
#endif
#ifndef PK_FEATURE_ALARM
#error "PK_FEATURE_ALARM must be set by the build env (0 or 1)"
#endif
#ifndef PK_FEATURE_HOUSING_TC
#error "PK_FEATURE_HOUSING_TC must be set by the build env (0 or 1)"
#endif
#ifndef PK_FEATURE_SSR2
#error "PK_FEATURE_SSR2 must be set by the build env (0 or 1)"
#endif
#ifndef PK_FEATURE_ENERGY
#error "PK_FEATURE_ENERGY must be set by the build env (0 or 1)"
#endif
#ifndef PK_FEATURE_SYSLOG
#error "PK_FEATURE_SYSLOG must be set by the build env (0 or 1)"
#endif

#if PK_FEATURE_HTTP && !PK_FEATURE_WIFI
#error "PK_FEATURE_HTTP requires PK_FEATURE_WIFI"
#endif
#if PK_FEATURE_API && !PK_FEATURE_WIFI
#error "PK_FEATURE_API requires PK_FEATURE_WIFI"
#endif
#if PK_FEATURE_SYSLOG && !PK_FEATURE_WIFI
#error "PK_FEATURE_SYSLOG requires PK_FEATURE_WIFI"
#endif

/* Default digital pin map — live values come from prefs (Pin_*) at boot */
#define DEFAULT_PIN_SSR1 19
#define DEFAULT_PIN_MAXCS1 27
#define DEFAULT_PIN_EMR 21
#define DEFAULT_PIN_SSR2 22
#define DEFAULT_PIN_MAXCS2 15
#define DEFAULT_PIN_ENERGY 33
#define DEFAULT_PIN_ALARM 26
#define DEFAULT_PIN_ENC_A 34
#define DEFAULT_PIN_ENC_B 35
#define DEFAULT_PIN_ENC_BTN 32

#define SCREEN_W 128
#define SCREEN_H 64
#define MAX_CHARS_PL (SCREEN_W / 3)

#if PK_FEATURE_LOCAL_UI
#define ENCODER_BUTTON_DELAY 150
#define ENCODER_ROTATE_DELAY 120
#endif
