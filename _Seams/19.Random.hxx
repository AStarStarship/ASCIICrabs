// Copyright AStarship <https://astarship.net>.
#if _Seam >= _CrabsRandom
#include "../Random.h"
#if _Seam == _CrabsRandom
#include "../_Debug.h"
#else
#include "../_Release.h"
#endif
#endif
namespace CRTest {
using namespace ::_;

static const CHA* RNG(const CHA* args) {
#if _Seam >= _CrabsRandom
  _ATestBegin;

#if _Seam == _CrabsRandom
  /* --- Deterministic per-instance PRNG (Draft 7 §M2). ---------------- */
  {
    PRNGState a, b;
    PRNGSeed(&a, IUD(1234), IUD(7));
    PRNGSeed(&b, IUD(1234), IUD(7));
    BOL same = true;
    for (ISN i = 0; i < 32; ++i)
      if (PRNGNext(&a) != PRNGNext(&b)) same = false;
    _DCheck(same, "PRNG: same (seed, env) -> identical sequence");

    PRNGState solo, slot;
    PRNGSeed(&solo, IUD(99), IUD(5));
    PRNGSeed(&slot, IUD(99), IUD(5));
    BOL inv = true;
    for (ISN i = 0; i < 32; ++i)
      if (PRNGNext(&solo) != PRNGNext(&slot)) inv = false;
    _DCheck(inv, "PRNG: env 5 alone == slot 5 (batch-invariant)");

    PRNGState x, y, x2, y2;
    PRNGSeed(&x, IUD(1), IUD(0));
    PRNGSeed(&y, IUD(1), IUD(1));
    IUD xs[16], ys[16];
    for (ISN i = 0; i < 16; ++i) { xs[i] = PRNGNext(&x); ys[i] = PRNGNext(&y); }
    PRNGSeed(&x2, IUD(1), IUD(0));
    PRNGSeed(&y2, IUD(1), IUD(1));
    BOL inter = true;
    for (ISN i = 0; i < 16; ++i)
      if (PRNGNext(&x2) != xs[i] || PRNGNext(&y2) != ys[i]) inter = false;
    _DCheck(inter, "PRNG: interleaved states == separate states");

    PRNGState r;
    PRNGSeed(&r, IUD(42), IUD(3));
    BOL in_range = true;
    for (ISN i = 0; i < 256; ++i) {
      IUD v = PRNGRange(&r, IUD(10), IUD(20));
      if (v < IUD(10) || v > IUD(20)) in_range = false;
    }
    _DCheck(in_range, "PRNG: PRNGRange stays in [lo, hi]");

    FPC fs[4];
    PRNGFloats(&r, fs, ISC(4));
    BOL fp_ok = true;
    for (ISN i = 0; i < 4; ++i)
      if (fs[i] < FPC(0.0) || fs[i] >= FPC(1.0)) fp_ok = false;
    _DCheck(fp_ok, "PRNG: PRNGFloats in [0, 1)");
  }
#endif

#if _Seam == _CrabsRandom
  enum { PrintCount = 256 };
#else
  enum { PrintCount = 1 };
#endif

  for (ISN i = 0; i < PrintCount; ++i)
    _DROut('\n' << i << ".) " << Random(TISMin<ISN>(), TISMax<ISN>()));

#endif
  return _NilP;
}
}  //< namespace CRTest
