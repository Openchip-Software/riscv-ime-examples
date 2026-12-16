#pragma once

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

enum lambda {
  DYNAMIC  = 0b000,
  LAMBDA_1 = 0b001,
  LAMBDA_2,
  LAMBDA_4,
  LAMBDA_8,
  LAMBDA_16,
  LAMBDA_32,
  LAMBDA_64
};

static const char * const lambda_names[8] =
  { "dyn", "L1", "L2", "L4", "L8", "L16", "L32", "L64" };

/*
 * vtype layout (matches the FIELD definitions in QEMU's
 * target/riscv/cpu.h, in the QEMU of the IME SDK image):
 *
 *   bits  0..2  vlmul
 *   bits  3..5  vsew
 *   bit   6     vta
 *   bit   7     vma
 *   bit   8     altfmt        (3rd FP MACC dispatch dimension, accumulator)
 *   bits  9..56 reserved
 *   bit   57    altfmt_B      (vs2 alternative format)             — XLEN-7
 *   bit   58    altfmt_A      (vs1 alternative format)             — XLEN-6
 *   bit   59    bs            (microscaling block size: 0=32, 1=16) — XLEN-5
 *   bits 60..62 lambda
 *   bit   63    vill
 */
union vtype {
  uint64_t  raw;
  struct {
    uint64_t     vlmul : 3;
    uint64_t     vsew : 3;
    uint64_t     vta : 1;
    uint64_t     vma : 1;
    uint64_t     altfmt : 1;
    uint64_t     __reserved : 48;
    uint64_t     altfmt_B : 1;   /* bit 57 = XLEN-7 */
    uint64_t     altfmt_A : 1;   /* bit 58 = XLEN-6 */
    uint64_t     bs : 1;         /* bit 59 = XLEN-5 */
    enum lambda  lambda : 3;
    uint64_t     vill : 1;
  };
};


static inline uint64_t get_vlenb(void)
{
  uint64_t vlenb;
  asm volatile ("csrr %0, vlenb" : "=r"(vlenb));
  return vlenb;
}

/*
 * Set a valid vtype (e64, m1) and vl = VLMAX. Uses the rd != x0 form:
 * "vsetvli x0, x0, ..." keeps vl and is reserved when the SEW/LMUL ratio
 * changes, which the Sail model rejects by setting vtype.vill.
 */
static inline void rvv_init(void)
{
  uint64_t vl;
  asm volatile ("vsetvli %0, x0, e64, m1" : "=r"(vl));
}

static inline enum lambda lambda_get(void)
{
  union vtype  vtype;
  asm volatile ("csrr %0, vtype" : "=r"(vtype));
  return vtype.lambda;
}

static inline void altfmt_set(int a, int b, int acc)
{
  union vtype vt;
  asm volatile ("csrr %0, vtype" : "=r"(vt));
  vt.altfmt_A = a;
  vt.altfmt_B = b;
  vt.altfmt   = acc;
  asm volatile ("vsetvl x0, x0, %0" :: "r"(vt.raw));
}

static inline void clear_altfmt(void)
{
  altfmt_set(0, 0, 0);
}

static inline bool lambda_set(enum lambda desired_lambda)
{
  union vtype  vtype;
  asm volatile ("csrr %0, vtype" : "=r"(vtype));
  vtype.lambda = desired_lambda;
  asm volatile ("vsetvl x0, x0, %0" : : "r"(vtype));

  /* Return true, if successfully set.  Return false, otherwise. */
  return lambda_get() == desired_lambda;
}

/*
 * vtype_configure() — set SEW, LMUL, and lambda; return VL = VL_max.
 *
 * Avoids the combinatorial SEW×LMUL switch explosion by building
 * the vtype value programmatically and using vsetvl (register form).
 */
static inline uint64_t vtype_configure(int sew_bytes, int lambda_val, int lmul)
{
  /* Set lambda. */
  switch (lambda_val) {
  case 1:  lambda_set(LAMBDA_1);  break;
  case 2:  lambda_set(LAMBDA_2);  break;
  case 4:  lambda_set(LAMBDA_4);  break;
  case 8:  lambda_set(LAMBDA_8);  break;
  case 16: lambda_set(LAMBDA_16); break;
  case 32: lambda_set(LAMBDA_32); break;
  case 64: lambda_set(LAMBDA_64); break;
  }

  /* Read current vtype (has lambda set), modify SEW and LMUL. */
  union vtype vt;
  asm volatile ("csrr %0, vtype" : "=r"(vt));

  switch (sew_bytes) {
  case 1: vt.vsew = 0; break;  /* e8  */
  case 2: vt.vsew = 1; break;  /* e16 */
  case 4: vt.vsew = 2; break;  /* e32 */
  case 8: vt.vsew = 3; break;  /* e64 */
  }

  switch (lmul) {
  case 1: vt.vlmul = 0; break;  /* m1 */
  case 2: vt.vlmul = 1; break;  /* m2 */
  case 4: vt.vlmul = 2; break;  /* m4 */
  case 8: vt.vlmul = 3; break;  /* m8 */
  }

  uint64_t vl;
  asm volatile ("vsetvl %0, x0, %1" : "=r"(vl) : "r"(vt.raw));
  return vl;
}

/*
 * vtype_configure_vl() — same as vtype_configure but with explicit AVL.
 * Returns the actual VL set by hardware (= min(avl, VL_max)).
 */
static inline uint64_t vtype_configure_vl(int sew_bytes, int lambda_val,
                                          int lmul, uint64_t avl)
{
  switch (lambda_val) {
  case 1:  lambda_set(LAMBDA_1);  break;
  case 2:  lambda_set(LAMBDA_2);  break;
  case 4:  lambda_set(LAMBDA_4);  break;
  case 8:  lambda_set(LAMBDA_8);  break;
  case 16: lambda_set(LAMBDA_16); break;
  case 32: lambda_set(LAMBDA_32); break;
  case 64: lambda_set(LAMBDA_64); break;
  }

  union vtype vt;
  asm volatile ("csrr %0, vtype" : "=r"(vt));

  switch (sew_bytes) {
  case 1: vt.vsew = 0; break;
  case 2: vt.vsew = 1; break;
  case 4: vt.vsew = 2; break;
  case 8: vt.vsew = 3; break;
  }

  switch (lmul) {
  case 1: vt.vlmul = 0; break;
  case 2: vt.vlmul = 1; break;
  case 4: vt.vlmul = 2; break;
  case 8: vt.vlmul = 3; break;
  }

  uint64_t vl;
  asm volatile ("vsetvl %0, %1, %2" : "=r"(vl) : "r"(avl), "r"(vt.raw));
  return vl;
}
