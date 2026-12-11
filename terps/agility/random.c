/* random.c -- the game's random numbers.

   This file is not part of AGiliTy as Robert Masenten released it: there,
   get_random() asked the port (agt_rand).  Here every random number the
   game draws comes from the shared erkyrath_random()
   (terps/common_utils/randomness.c), the generator the Scott, TaylorMade,
   Plus and Comprehend ports use. */

#include <stdint.h>

#include "agility.h"
#include "interp.h"
#include "randomness.h"

/* Fixed seed used whenever reproducible randomness is requested: the AGT
   `stable_random' option (set in batch/test mode), or the port's testing
   mode (agt_deterministic).  This matches the convention shared with the
   Scott and Comprehend ports.  A zero seed instead lets erkyrath_random()
   pick a platform-native seed. */
#define AGILITY_DETERMINISTIC_SEED 1234

static rbool random_seeded = 0;

static void seed_random(void)
{
  rbool deterministic = stable_random || agt_deterministic();
  set_erkyrath_random(deterministic ? AGILITY_DETERMINISTIC_SEED : 0);
  random_seeded = 1;
}

void reset_random(void)
{
  /* AGT resets the generator to a standard state on RESTART/RESTORE. */
  seed_random();
}

int get_random(int a, int b)
{
  if (b <= a) return a;
  if (!random_seeded) seed_random();
  return a + (int)(erkyrath_random() % (uint32_t)(b - a + 1));
}
