#include <unity.h>
#include <math.h>
#include "../src/wiggle.h"

void setUp(void) {}
void tearDown(void) {}

void test_golden_vector(void) {
  struct TestCase {
    uint32_t s;
    uint32_t i;
    uint32_t f;
    uint32_t expected_hash;
    float expected_ox;
    float expected_oy;
  };

  const TestCase table[] = {
    {0, 0, 0, 0x441767DD, 1.026882f, -0.082796f},
    {0, 0, 1, 0xA2FDDB19, 0.605376f, 0.805376f},
    {0, 1, 0, 0x557CEBE5, 1.044086f, 0.676344f},
    {1, 0, 0, 0xD53BCDA6, -0.192473f, 0.523656f},
    {3, 17, 2, 0xC5A2749E, -0.760215f, -0.762366f},
    {39, 199, 1, 0xF9326013, -1.059140f, -0.773118f}
  };

  const float amp = 1.1f;
  const float epsilon = 1e-4f;

  for (size_t idx = 0; idx < sizeof(table)/sizeof(table[0]); idx++) {
    const auto &tc = table[idx];
    uint32_t h = wp_hash(tc.s * 131u + 7u, tc.i, tc.f + 1u);
    TEST_ASSERT_EQUAL_HEX32(tc.expected_hash, h);

    float ox = 0.0f, oy = 0.0f;
    wp_jitter(tc.s, tc.i, tc.f, amp, &ox, &oy);
    TEST_ASSERT_FLOAT_WITHIN(epsilon, tc.expected_ox, ox);
    TEST_ASSERT_FLOAT_WITHIN(epsilon, tc.expected_oy, oy);
  }
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_golden_vector);
  return UNITY_END();
}
