// SSE intrinsics on Windows on ARM64. The recompiled code (recomp/emit.py), ppu/recomp.h and
// spu/spu_ops.h are written with SSE intrinsics; on ARM64 sse2neon (MIT, fetched by
// CMakeLists.txt) maps them to NEON. x64 includes the real SSE headers instead and never sees
// this file.
//
// Semantics we rely on, checked against sse2neon 1.9.1:
// - _mm_min_ps / _mm_max_ps: x86 returns the second operand when either is NaN or both are
//   zero; NEON's fmin/fmax don't. SSE2NEON_PRECISE_MINMAX selects the compare+select version,
//   which matches x86 exactly (vminfp/vmaxfp keep their x64 results).
// - _mm_shuffle_epi8: masks the index with 0x8F before tbl, so a set bit 7 zeroes the byte as on
//   x86 (shufb in spu_ops.h and the byte swaps only use indices 0-15 anyway).
// - _mm_blendv_epi8: selects on each mask byte's sign bit, as on x86 (selb's special cases in
//   SHUFB rely on that).
// - _mm_div_ps / _mm_sqrt_ps: plain fdiv / fsqrt on AArch64, correctly rounded like x86.
// - _mm_cmp*_ps: ordered compares (false for NaN), as on x86.
#pragma once

#if !(defined(_M_ARM64) || defined(__aarch64__))
#error "host_sse.h is for ARM64 builds only"
#endif

#define SSE2NEON_PRECISE_MINMAX 1
#include <sse2neon.h>
