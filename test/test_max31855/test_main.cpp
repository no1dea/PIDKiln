#include <unity.h>
#include <math.h>
#include <string.h>

#include "PIDKiln_max31855.h"

static const float TC_EPS = 1e-4f;
static const float CJ_EPS = 1e-4f;

static void test_zero_temps(void) {
  uint32_t raw = Max31855_Pack(0, 0, 0);
  Max31855Sample s = Max31855_Decode(raw, MAX31855_FAULT_ALL);
  TEST_ASSERT_TRUE(s.ok);
  TEST_ASSERT_EQUAL_UINT8(0, s.fault);
  TEST_ASSERT_EQUAL_HEX32(raw, s.raw);
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, 0.0f, (float)s.tc_c);
  TEST_ASSERT_FLOAT_WITHIN(CJ_EPS, 0.0f, (float)s.internal_c);
  TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_OK, Max31855_Classify(s));
  TEST_ASSERT_FALSE(Max31855_IsBusDead(raw));
}

static void test_positive_tc_fractional(void) {
  /* 25 C = 100 * 0.25; also 0.25 / 0.5 / 0.75 LSBs */
  Max31855Sample s25 = Max31855_Decode(Max31855_Pack(100, 0, 0));
  TEST_ASSERT_TRUE(s25.ok);
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, 25.0f, (float)s25.tc_c);

  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, 0.25f, (float)Max31855_Decode(Max31855_Pack(1, 0, 0)).tc_c);
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, 0.50f, (float)Max31855_Decode(Max31855_Pack(2, 0, 0)).tc_c);
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, 0.75f, (float)Max31855_Decode(Max31855_Pack(3, 0, 0)).tc_c);
}

static void test_negative_tc(void) {
  /* 14-bit two's complement: -1 count = 0x3FFF */
  Max31855Sample s = Max31855_Decode(Max31855_Pack(-1, 0, 0));
  TEST_ASSERT_TRUE(s.ok);
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, -0.25f, (float)s.tc_c);

  s = Max31855_Decode(Max31855_Pack(-4, 0, 0));
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, -1.0f, (float)s.tc_c);

  s = Max31855_Decode(Max31855_Pack(-1000, 0, 0));
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, -250.0f, (float)s.tc_c);
}

static void test_cold_junction_positive_negative(void) {
  /* 25 C CJ = 400 * 0.0625 */
  Max31855Sample s = Max31855_Decode(Max31855_Pack(0, 400, 0));
  TEST_ASSERT_TRUE(s.ok);
  TEST_ASSERT_FLOAT_WITHIN(CJ_EPS, 25.0f, (float)s.internal_c);

  s = Max31855_Decode(Max31855_Pack(0, -1, 0));
  TEST_ASSERT_FLOAT_WITHIN(CJ_EPS, -0.0625f, (float)s.internal_c);

  s = Max31855_Decode(Max31855_Pack(0, 640, 0)); /* 40 C */
  TEST_ASSERT_FLOAT_WITHIN(CJ_EPS, 40.0f, (float)s.internal_c);
  s = Max31855_Decode(Max31855_Pack(0, -320, 0)); /* -20 C */
  TEST_ASSERT_FLOAT_WITHIN(CJ_EPS, -20.0f, (float)s.internal_c);
}

static void test_tc_and_cj_together(void) {
  uint32_t raw = Max31855_Pack(80, 320, 0); /* TC 20 C, CJ 20 C */
  Max31855Sample s = Max31855_Decode(raw);
  TEST_ASSERT_TRUE(s.ok);
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, 20.0f, (float)s.tc_c);
  TEST_ASSERT_FLOAT_WITHIN(CJ_EPS, 20.0f, (float)s.internal_c);
}

static void test_reserved_bits_ignored(void) {
  uint32_t raw = Max31855_Pack(40, 160, 0);
  raw |= (1u << 17); /* D17 reserved */
  raw |= (1u << 3);  /* D3 reserved */
  Max31855Sample s = Max31855_Decode(raw);
  TEST_ASSERT_TRUE(s.ok);
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, 10.0f, (float)s.tc_c);
  TEST_ASSERT_FLOAT_WITHIN(CJ_EPS, 10.0f, (float)s.internal_c);
  TEST_ASSERT_EQUAL_UINT8(0, s.fault);
}

static void assert_fault_nan_tc_cj_ok(Max31855Sample s, uint8_t expect_fault) {
  TEST_ASSERT_FALSE(s.ok);
  TEST_ASSERT_EQUAL_UINT8(expect_fault, s.fault);
  TEST_ASSERT_TRUE(isnan(s.tc_c));
  TEST_ASSERT_FALSE(isnan(s.internal_c));
}

static void test_fault_open(void) {
  uint32_t raw = Max31855_Pack(100, 400, MAX31855_FAULT_OPEN);
  Max31855Sample s = Max31855_Decode(raw, MAX31855_FAULT_ALL);
  assert_fault_nan_tc_cj_ok(s, MAX31855_FAULT_OPEN);
  TEST_ASSERT_FLOAT_WITHIN(CJ_EPS, 25.0f, (float)s.internal_c);
  TEST_ASSERT_EQUAL_HEX32(raw, s.raw);
  TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_OPEN, Max31855_Classify(s));
}

static void test_fault_short_gnd(void) {
  Max31855Sample s = Max31855_Decode(Max31855_Pack(0, 0, MAX31855_FAULT_SHORT_GND));
  assert_fault_nan_tc_cj_ok(s, MAX31855_FAULT_SHORT_GND);
  TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_SHORT_GND, Max31855_Classify(s));
}

static void test_fault_short_vcc(void) {
  Max31855Sample s = Max31855_Decode(Max31855_Pack(0, 0, MAX31855_FAULT_SHORT_VCC));
  assert_fault_nan_tc_cj_ok(s, MAX31855_FAULT_SHORT_VCC);
  TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_SHORT_VCC, Max31855_Classify(s));
}

static void test_fault_combinations(void) {
  uint8_t combos[] = {
      (uint8_t)(MAX31855_FAULT_OPEN | MAX31855_FAULT_SHORT_GND),
      (uint8_t)(MAX31855_FAULT_OPEN | MAX31855_FAULT_SHORT_VCC),
      (uint8_t)(MAX31855_FAULT_SHORT_GND | MAX31855_FAULT_SHORT_VCC),
      MAX31855_FAULT_ALL,
  };
  for (unsigned i = 0; i < sizeof(combos) / sizeof(combos[0]); i++) {
    Max31855Sample s = Max31855_Decode(Max31855_Pack(0, 0, combos[i]));
    assert_fault_nan_tc_cj_ok(s, combos[i]);
    TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_FAULT_MULTI, Max31855_Classify(s));
  }
}

static void test_fault_mask_none_ignores(void) {
  Max31855Sample s =
      Max31855_Decode(Max31855_Pack(100, 0, MAX31855_FAULT_OPEN), MAX31855_FAULT_NONE);
  TEST_ASSERT_TRUE(s.ok);
  TEST_ASSERT_EQUAL_UINT8(MAX31855_FAULT_OPEN, s.fault);
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, 25.0f, (float)s.tc_c);
  TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_OK, Max31855_Classify(s));
}

static void test_fault_mask_selective(void) {
  Max31855Sample ok =
      Max31855_Decode(Max31855_Pack(40, 0, MAX31855_FAULT_SHORT_VCC), MAX31855_FAULT_OPEN);
  TEST_ASSERT_TRUE(ok.ok);
  TEST_ASSERT_FLOAT_WITHIN(TC_EPS, 10.0f, (float)ok.tc_c);

  Max31855Sample bad =
      Max31855_Decode(Max31855_Pack(40, 0, MAX31855_FAULT_OPEN), MAX31855_FAULT_OPEN);
  TEST_ASSERT_FALSE(bad.ok);
  TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_OPEN, Max31855_Classify(bad));
}

static void test_bus_dead(void) {
  TEST_ASSERT_TRUE(Max31855_IsBusDead(0xFFFFFFFFu));
  TEST_ASSERT_FALSE(Max31855_IsBusDead(0x00000000u));
  TEST_ASSERT_FALSE(Max31855_IsBusDead(Max31855_Pack(0, 0, 0)));

  Max31855Sample s = Max31855_Decode(0xFFFFFFFFu, MAX31855_FAULT_ALL);
  TEST_ASSERT_FALSE(s.ok);
  TEST_ASSERT_TRUE(isnan(s.tc_c));
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFu, s.raw);
  TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_BUS_DEAD, Max31855_Classify(s));
  TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_BUS_DEAD, Max31855_ClassifyRaw(0xFFFFFFFFu));
}

static void test_all_zero_is_ok_not_bus_dead(void) {
  Max31855Sample s = Max31855_Decode(0u);
  TEST_ASSERT_TRUE(s.ok);
  TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_OK, Max31855_Classify(s));
  TEST_ASSERT_FALSE(Max31855_IsBusDead(0u));
}

static void test_fault_describe_single_and_multi(void) {
  char buf[64];
  Max31855_FaultDescribe(0, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("none", buf);

  Max31855_FaultDescribe(MAX31855_FAULT_OPEN, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("open", buf);

  Max31855_FaultDescribe(MAX31855_FAULT_SHORT_GND, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("short_gnd", buf);

  Max31855_FaultDescribe(MAX31855_FAULT_SHORT_VCC, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("short_vcc", buf);

  uint8_t open_gnd = (uint8_t)(MAX31855_FAULT_OPEN | MAX31855_FAULT_SHORT_GND);
  Max31855_FaultDescribe(open_gnd, buf, sizeof(buf));
  TEST_ASSERT_NOT_NULL(strstr(buf, "open"));
  TEST_ASSERT_NOT_NULL(strstr(buf, "short_gnd"));
  TEST_ASSERT_NULL(strstr(buf, "short_vcc"));

  Max31855_FaultDescribe(MAX31855_FAULT_ALL, buf, sizeof(buf));
  TEST_ASSERT_NOT_NULL(strstr(buf, "open"));
  TEST_ASSERT_NOT_NULL(strstr(buf, "short_gnd"));
  TEST_ASSERT_NOT_NULL(strstr(buf, "short_vcc"));
}

static void test_status_names_stable(void) {
  TEST_ASSERT_EQUAL_STRING("ok", Max31855_StatusName(MAX31855_STATUS_OK));
  TEST_ASSERT_EQUAL_STRING("open", Max31855_StatusName(MAX31855_STATUS_OPEN));
  TEST_ASSERT_EQUAL_STRING("short_gnd", Max31855_StatusName(MAX31855_STATUS_SHORT_GND));
  TEST_ASSERT_EQUAL_STRING("short_vcc", Max31855_StatusName(MAX31855_STATUS_SHORT_VCC));
  TEST_ASSERT_EQUAL_STRING("fault_multi", Max31855_StatusName(MAX31855_STATUS_FAULT_MULTI));
  TEST_ASSERT_EQUAL_STRING("bus_dead", Max31855_StatusName(MAX31855_STATUS_BUS_DEAD));
}

static void test_is_hard_fault(void) {
  TEST_ASSERT_TRUE(Max31855_IsHardFault(MAX31855_STATUS_BUS_DEAD));
  TEST_ASSERT_FALSE(Max31855_IsHardFault(MAX31855_STATUS_OK));
  TEST_ASSERT_FALSE(Max31855_IsHardFault(MAX31855_STATUS_OPEN));
  TEST_ASSERT_FALSE(Max31855_IsHardFault(MAX31855_STATUS_SHORT_GND));
  TEST_ASSERT_FALSE(Max31855_IsHardFault(MAX31855_STATUS_SHORT_VCC));
  TEST_ASSERT_FALSE(Max31855_IsHardFault(MAX31855_STATUS_FAULT_MULTI));
}

static void test_unconnected_style_open(void) {
  /* Datasheet-ish: TC field often all-ones when open; OPEN bit set */
  uint32_t raw = Max31855_Pack(0x3FFF, 0, MAX31855_FAULT_OPEN);
  Max31855Sample s = Max31855_Decode(raw);
  TEST_ASSERT_FALSE(s.ok);
  TEST_ASSERT_EQUAL_INT(MAX31855_STATUS_OPEN, Max31855_Classify(s));
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_zero_temps);
  RUN_TEST(test_positive_tc_fractional);
  RUN_TEST(test_negative_tc);
  RUN_TEST(test_cold_junction_positive_negative);
  RUN_TEST(test_tc_and_cj_together);
  RUN_TEST(test_reserved_bits_ignored);
  RUN_TEST(test_fault_open);
  RUN_TEST(test_fault_short_gnd);
  RUN_TEST(test_fault_short_vcc);
  RUN_TEST(test_fault_combinations);
  RUN_TEST(test_fault_mask_none_ignores);
  RUN_TEST(test_fault_mask_selective);
  RUN_TEST(test_bus_dead);
  RUN_TEST(test_all_zero_is_ok_not_bus_dead);
  RUN_TEST(test_fault_describe_single_and_multi);
  RUN_TEST(test_status_names_stable);
  RUN_TEST(test_is_hard_fault);
  RUN_TEST(test_unconnected_style_open);
  return UNITY_END();
}
