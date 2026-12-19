// Copyright AStarship <https://astarship.net>.
#pragma once
#ifndef _CrabsPrngH
#define _CrabsPrngH
#include <_Config.h>
namespace _ {

/* ---- Deterministic per-instance PRNG (Draft 7 §1.1 / §M2, seam 19) ----
   The static Mersenne twister above is order-dependent across environments:
   two envs drawing from it interleave, so batch-invariance fails by design.
   These functions carry their own state, so env k run alone and env k inside
   a batch are bit-identical. No <random>, no global/static RNG. */

/* One environment's SplitMix64 state. Exactly one ISX, because GymSlabLayout
   reserves env_count * sizeof(ISX) for the per-env RNG slot; a wider struct
   would silently corrupt the slab. */
struct PRNGState {
  IUD state;
};

/* Seeds one environment from (base_seed, env_index). No global state. */
inline void PRNGSeed(PRNGState* s, IUD base_seed, IUD env_index) {
  s->state = base_seed ^ (env_index * IUD(0x9E3779B97F4A7C15ULL));
}

/* SplitMix64 step: advances *s and returns the next 64-bit value. */
inline IUD PRNGNext(PRNGState* s) {
  s->state += IUD(0x9E3779B97F4A7C15ULL);
  IUD z = s->state;
  z = (z ^ (z >> 30)) * IUD(0xBF58476D1CE4E5B9ULL);
  z = (z ^ (z >> 27)) * IUD(0x94D049BB133111EBULL);
  return z ^ (z >> 31);
}

/* Uniform integer in [lo, hi] with rejection (unbiased), for action sampling. */
inline IUD PRNGRange(PRNGState* s, IUD lo, IUD hi) {
  if (hi <= lo) return lo;
  const IUD span = hi - lo + IUD(1);
  if (span == IUD(0)) return PRNGNext(s);  // full 64-bit range
  const IUD limit = (IUD(0) - span) % span;
  IUD v = PRNGNext(s);
  while (v < limit) v = PRNGNext(s);
  return lo + (v % span);
}

/* Fills `count` floats in [0, 1); each draw advances the state. */
inline void PRNGFloats(PRNGState* s, FPC* out, ISC count) {
  for (ISC i = 0; i < count; ++i) {
    const IUD v = PRNGNext(s);
    out[i] = FPC(FPD(v >> 11) * (FPD(1.0) / FPD(9007199254740992.0)));
  }
}

static_assert(sizeof(PRNGState) == sizeof(ISX),
              "PRNGState must fill exactly one ISX slab rng slot");

}  //< namespace _
#endif  //< _CrabsPrngH
