/* Host tests for Z-index ringing blanking. */
#include "gate_z.h"

#include <stdio.h>

static int failures;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
      failures++;                                                            \
    }                                                                        \
  } while (0)

static void test_ringing_after_first_z(void)
{
  gate_z_t z;

  gate_z_init(&z);
  CHECK(gate_z_on_edge(&z, 0) == 1u);
  CHECK(z.z_count == 1u);
  CHECK(z.last_z_pos == 0);
  CHECK(z.counts_per_rev == 0);

  CHECK(gate_z_on_edge(&z, 0) == 0u);
  CHECK(gate_z_on_edge(&z, 1) == 0u);
  CHECK(gate_z_on_edge(&z, 5) == 0u);
  CHECK(z.z_count == 1u);
  CHECK(z.last_z_pos == 0);
  CHECK(z.counts_per_rev == 0);
}

static void test_forward_revolution(void)
{
  gate_z_t z;

  gate_z_init(&z);
  CHECK(gate_z_on_edge(&z, 10) == 1u);
  CHECK(gate_z_on_edge(&z, 10) == 0u);
  CHECK(gate_z_on_edge(&z, 11) == 0u);
  CHECK(gate_z_on_edge(&z, 15) == 0u);

  CHECK(gate_z_on_edge(&z, 10010) == 1u);
  CHECK(z.z_count == 2u);
  CHECK(z.counts_per_rev == 10000);
  CHECK(z.last_z_pos == 10010);

  CHECK(gate_z_on_edge(&z, 10010) == 0u);
  CHECK(gate_z_on_edge(&z, 10011) == 0u);
  CHECK(gate_z_on_edge(&z, 10015) == 0u);
  CHECK(z.z_count == 2u);
  CHECK(z.counts_per_rev == 10000);
}

static void test_reverse_revolution(void)
{
  gate_z_t z;

  gate_z_init(&z);
  CHECK(gate_z_on_edge(&z, 0) == 1u);
  CHECK(gate_z_on_edge(&z, -1) == 0u);
  CHECK(gate_z_on_edge(&z, -5) == 0u);

  CHECK(gate_z_on_edge(&z, -10000) == 1u);
  CHECK(z.z_count == 2u);
  CHECK(z.counts_per_rev == -10000);
  CHECK(z.last_z_pos == -10000);

  CHECK(gate_z_on_edge(&z, -10000) == 0u);
  CHECK(gate_z_on_edge(&z, -10001) == 0u);
  CHECK(gate_z_on_edge(&z, -10005) == 0u);
  CHECK(z.z_count == 2u);
  CHECK(z.counts_per_rev == -10000);
}

static void test_three_turns_with_ringing(void)
{
  gate_z_t z;
  int turn;

  gate_z_init(&z);
  CHECK(gate_z_on_edge(&z, 0) == 1u);
  CHECK(gate_z_on_edge(&z, 1) == 0u);
  CHECK(gate_z_on_edge(&z, 5) == 0u);

  for (turn = 1; turn <= 3; turn++) {
    int32_t pos = (int32_t)turn * 10000;
    CHECK(gate_z_on_edge(&z, pos) == 1u);
    CHECK(gate_z_on_edge(&z, pos) == 0u);
    CHECK(gate_z_on_edge(&z, pos + 1) == 0u);
    CHECK(gate_z_on_edge(&z, pos + 5) == 0u);
    CHECK(z.counts_per_rev == 10000);
  }

  CHECK(z.z_count == 4u);
}

int main(void)
{
  test_ringing_after_first_z();
  test_forward_revolution();
  test_reverse_revolution();
  test_three_turns_with_ringing();

  if (failures != 0) {
    fprintf(stderr, "%d gate Z checks failed\n", failures);
    return 1;
  }
  printf("gate Z host tests passed\n");
  return 0;
}
