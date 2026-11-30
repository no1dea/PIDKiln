#pragma once
/*
** In-tree MAX31855 driver: single-SPI sample + decode + fault classify/report.
** Bit layout matches Maxim datasheet / former Adafruit_MAX31855 (TC 0.25 C,
** cold-junction 0.0625 C, fault nibble 0x07). SPI helpers are Arduino-only so
** native Unity can exercise decode/classify without BusIO.
*/
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MAX31855_FAULT_NONE (0x00)
#define MAX31855_FAULT_OPEN (0x01)
#define MAX31855_FAULT_SHORT_GND (0x02)
#define MAX31855_FAULT_SHORT_VCC (0x04)
#define MAX31855_FAULT_ALL (0x07)

typedef enum {
  MAX31855_STATUS_OK = 0,
  MAX31855_STATUS_OPEN,
  MAX31855_STATUS_SHORT_GND,
  MAX31855_STATUS_SHORT_VCC,
  MAX31855_STATUS_FAULT_MULTI,
  MAX31855_STATUS_BUS_DEAD,
} Max31855Status;

struct Max31855Sample {
  double tc_c;
  double internal_c;
  uint8_t fault;
  bool ok;
  uint32_t raw;
};

/* Pack TC (°C/0.25) + CJ (°C/0.0625) + fault bits into one 32-bit word. */
static inline uint32_t Max31855_Pack(int16_t tc_counts, int16_t cj_counts, uint8_t fault_bits) {
  uint32_t tc = ((uint32_t)(tc_counts & 0x3FFF)) << 18;
  uint32_t cj = ((uint32_t)(cj_counts & 0x0FFF)) << 4;
  uint32_t f = (uint32_t)(fault_bits & 0x07);
  uint32_t v = tc | cj | f;
  if (fault_bits & 0x07)
    v |= (1u << 16); /* fault summary bit D16 */
  return v;
}

/* SPI MISO pulled high / no device typically clocks as all ones. */
static inline bool Max31855_IsBusDead(uint32_t raw) {
  return raw == 0xFFFFFFFFu;
}

static inline Max31855Sample Max31855_Decode(uint32_t v, uint8_t fault_mask = MAX31855_FAULT_ALL) {
  Max31855Sample s;
  s.raw = v;
  s.fault = (uint8_t)(v & 0x07);
  s.ok = false;
  s.tc_c = NAN;
  s.internal_c = NAN;

  /* Cold junction — bits [15:4], 0.0625 C LSB */
  {
    uint32_t iv = v >> 4;
    float internal = (float)(iv & 0x7FF);
    if (iv & 0x800) {
      int16_t tmp = (int16_t)(0xF800 | (iv & 0x7FF));
      internal = (float)tmp;
    }
    s.internal_c = internal * 0.0625f;
  }

  if (Max31855_IsBusDead(v) || (v & fault_mask))
    return s;

  int32_t tv = (int32_t)v;
  if (tv & 0x80000000)
    tv = (int32_t)(0xFFFFC000 | ((tv >> 18) & 0x00003FFF));
  else
    tv >>= 18;
  s.tc_c = (double)tv * 0.25;
  s.ok = true;
  return s;
}

static inline Max31855Status Max31855_Classify(const Max31855Sample &s) {
  if (Max31855_IsBusDead(s.raw))
    return MAX31855_STATUS_BUS_DEAD;
  if (s.ok)
    return MAX31855_STATUS_OK;

  uint8_t f = s.fault & MAX31855_FAULT_ALL;
  unsigned bits = 0;
  if (f & MAX31855_FAULT_OPEN)
    bits++;
  if (f & MAX31855_FAULT_SHORT_GND)
    bits++;
  if (f & MAX31855_FAULT_SHORT_VCC)
    bits++;

  if (bits > 1)
    return MAX31855_STATUS_FAULT_MULTI;
  if (f & MAX31855_FAULT_OPEN)
    return MAX31855_STATUS_OPEN;
  if (f & MAX31855_FAULT_SHORT_GND)
    return MAX31855_STATUS_SHORT_GND;
  if (f & MAX31855_FAULT_SHORT_VCC)
    return MAX31855_STATUS_SHORT_VCC;
  /* Masked fault or empty nibble with !ok — treat as multi/unknown probe fault */
  return MAX31855_STATUS_FAULT_MULTI;
}

static inline Max31855Status Max31855_ClassifyRaw(uint32_t raw,
                                                  uint8_t fault_mask = MAX31855_FAULT_ALL) {
  return Max31855_Classify(Max31855_Decode(raw, fault_mask));
}

/* Bus-dead is the only hard (non-graceable by default) classify status. */
static inline bool Max31855_IsHardFault(Max31855Status st) {
  return st == MAX31855_STATUS_BUS_DEAD;
}

static inline const char *Max31855_StatusName(Max31855Status st) {
  switch (st) {
  case MAX31855_STATUS_OK:
    return "ok";
  case MAX31855_STATUS_OPEN:
    return "open";
  case MAX31855_STATUS_SHORT_GND:
    return "short_gnd";
  case MAX31855_STATUS_SHORT_VCC:
    return "short_vcc";
  case MAX31855_STATUS_FAULT_MULTI:
    return "fault_multi";
  case MAX31855_STATUS_BUS_DEAD:
    return "bus_dead";
  default:
    return "unknown";
  }
}

/* Write all set fault flag names into buf ("open|short_gnd" or "none"). */
static inline void Max31855_FaultDescribe(uint8_t fault, char *buf, size_t buflen) {
  if (!buf || buflen == 0)
    return;
  buf[0] = '\0';
  fault = (uint8_t)(fault & MAX31855_FAULT_ALL);
  if (fault == 0) {
    snprintf(buf, buflen, "none");
    return;
  }

  const char *parts[3];
  unsigned nparts = 0;
  if (fault & MAX31855_FAULT_OPEN)
    parts[nparts++] = "open";
  if (fault & MAX31855_FAULT_SHORT_GND)
    parts[nparts++] = "short_gnd";
  if (fault & MAX31855_FAULT_SHORT_VCC)
    parts[nparts++] = "short_vcc";

  size_t n = 0;
  for (unsigned i = 0; i < nparts; i++) {
    size_t plen = strlen(parts[i]);
    if (i > 0 && n + 1 < buflen) {
      buf[n++] = '|';
      buf[n] = '\0';
    }
    if (n + plen < buflen) {
      memcpy(buf + n, parts[i], plen + 1);
      n += plen;
    }
  }
}

#ifdef ARDUINO
#include <Arduino.h>
#include <SPI.h>

static inline void Max31855_Begin(uint8_t cs) {
  pinMode(cs, OUTPUT);
  digitalWrite(cs, HIGH);
}

static inline uint32_t Max31855_SpiRead32(SPIClass *spi, uint8_t cs) {
  uint8_t buf[4];
  spi->beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(cs, LOW);
  for (int i = 0; i < 4; i++)
    buf[i] = spi->transfer(0);
  digitalWrite(cs, HIGH);
  spi->endTransaction();
  return ((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16) | ((uint32_t)buf[2] << 8) |
         (uint32_t)buf[3];
}

static inline Max31855Sample Max31855_Read(SPIClass *spi, uint8_t cs,
                                           uint8_t fault_mask = MAX31855_FAULT_ALL) {
  return Max31855_Decode(Max31855_SpiRead32(spi, cs), fault_mask);
}
#endif /* ARDUINO */
