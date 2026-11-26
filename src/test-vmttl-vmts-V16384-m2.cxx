/*
 * Tile round-trip example: vmttl.v -> vmts.v (transposing load, order store),
 * int32, VLEN=16384, LMUL=2, full tile (VL = VLMAX).
 *
 *   lambda   = 8
 *   linesize LS = lambda * LMUL          = 16
 *   VL       = LMUL * VLEN / 32          = 1024
 *   rows     MU = VL / LS                = 64
 *
 *   order       (vmtl/vmts):   element i at (i / LS) * stride + (i % LS)
 *   transposing (vmttl/vmtts): element i at (i % LS) * stride + (i / LS)
 *
 * src is LS x MU, dst is its MU x LS transpose:
 *   dst[r][c] = src[c][r]   (dst row length LS, src row length MU)
 * GUARD words after dst must stay untouched.
 */
#pragma riscv intrinsic "vector"   /* IME + RVV intrinsics */
#include <stdint.h>
#include <stdio.h>
#include "vtype.h"                     /* get_vlenb, rvv_init, lambda_set */

#define LS    16
#define VL    1024
#define MU    64
#define GUARD 16
#define FILL  ((int32_t)0xAAAAAAAA)

static int32_t src[VL];
static int32_t dst[VL + GUARD];

/* splitmix64: deterministic pseudo-random inputs */
static uint64_t rng = 0x15EED;
static int32_t rand32(void)
{
  uint64_t z = (rng += 0x9E3779B97F4A7C15ull);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return (int32_t)(z ^ (z >> 31));
}

int main(void)
{
  if (get_vlenb() * 8 != 16384) {
    printf("SKIP: needs VLEN=16384\n");
    return 77;
  }
  rvv_init();
  if (!lambda_set(LAMBDA_8)) {
    printf("SKIP: lambda=8 not supported\n");
    return 77;
  }

  for (int i = 0; i < VL; ++i) src[i] = rand32();
  for (int i = 0; i < VL + GUARD; ++i) dst[i] = FILL;

  vint32m2_t t = __riscv_vmttl_v_i32m2(src, MU, VL);
  __riscv_vmts_v_i32m2(dst, LS, t, VL);

  int bad = 0;
  for (int i = 0; i < VL; ++i) {
    int32_t expect = src[(i % LS) * MU + i / LS];
    int32_t got = dst[(i / LS) * LS + i % LS];
    if (got != expect) {
      if (bad < 8)
        printf("  element %d: expected 0x%08x got 0x%08x\n", i, (unsigned)expect, (unsigned)got);
      ++bad;
    }
  }
  for (int i = VL; i < VL + GUARD; ++i)
    if (dst[i] != FILL) {
      printf("  guard dst[%d] overwritten\n", i);
      ++bad;
    }
  printf("%s vmttl-vmts VLEN=16384 LMUL=2: %d errors\n", bad ? "FAIL" : "PASS", bad);
  return bad ? 1 : 0;
}
