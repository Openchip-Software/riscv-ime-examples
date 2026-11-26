/*
 * vmmacc.vv example: int32 C += A * B^T, signed, VLEN=16384, LMUL=2.
 *
 *   lambda = 8
 *   K      = lambda * LMUL               = 16
 *   M      = VLEN / (32 * lambda)        = 64     A, B: M x K, row-major
 *   MUL_C  = VLEN / (32 * lambda^2)      = 8     C: M x M, row-major, register group m8
 *
 *   C[r][c] = C_init[r][c] + sum_k A[r][k] * B[c][k]   (mod 2^32)
 */
#pragma riscv intrinsic "vector"   /* IME + RVV intrinsics */
#include <stdint.h>
#include <stdio.h>
#include "vtype.h"                     /* get_vlenb, rvv_init, lambda_set */

#define M 64
#define K 16

static int32_t A[M * K], B[M * K];
static int32_t C_init[M * M], C[M * M];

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

  for (int i = 0; i < M * K; ++i) A[i] = rand32();
  for (int i = 0; i < M * K; ++i) B[i] = rand32();
  for (int i = 0; i < M * M; ++i) C_init[i] = rand32();

  vint32m2_t a = __riscv_vmtl_v_i32m2(A, K, M * K);
  vint32m2_t b = __riscv_vmtl_v_i32m2(B, K, M * K);
  vint32m8_t c = __riscv_vmtl_v_i32m8(C_init, M, M * M);
  c = __riscv_vmmacc_vv_i32m8_lm2(c, a, b, M * K);
  __riscv_vmts_v_i32m8(C, M, c, M * M);

  int bad = 0;
  for (int r = 0; r < M; ++r)
    for (int j = 0; j < M; ++j) {
      uint32_t expect = (uint32_t)C_init[r * M + j];
      for (int k = 0; k < K; ++k)
        expect += (uint32_t)A[r * K + k] * (uint32_t)B[j * K + k];
      if ((uint32_t)C[r * M + j] != expect) {
        if (bad < 8)
          printf("  C[%d][%d]: expected 0x%08x got 0x%08x\n", r, j,
                 (unsigned)expect, (unsigned)C[r * M + j]);
        ++bad;
      }
    }
  printf("%s vmmacc VLEN=16384 LMUL=2: %d of %d elements wrong\n",
         bad ? "FAIL" : "PASS", bad, M * M);
  return bad ? 1 : 0;
}
