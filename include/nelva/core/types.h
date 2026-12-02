/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file types.h
 * @brief Core type definitions and compiler abstraction macros.
 * 
 * This file establishes the foundation of the Nelva codebase. It guarantees
 * architecture independence (32-bit and 64-bit), provides real-time safety
 * compiler hints, and enforces strict data sizes.
 * 
 * @note NEVER use native C types (like `int` or `long`) in the codebase.
 *       Always use the fixed-width types defined here.
 */

#ifndef NELVA_CORE_TYPES_H
#define NELVA_CORE_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* ==========================================================================
 * FIXED-WIDTH INTEGER ALIASES
 * ========================================================================== */

/** @brief Unsigned 8-bit integer. */
typedef uint8_t  u8;
/** @brief Unsigned 16-bit integer. */
typedef uint16_t u16;
/** @brief Unsigned 32-bit integer. */
typedef uint32_t u32;
/** @brief Unsigned 64-bit integer. */
typedef uint64_t u64;

/** @brief Signed 8-bit integer. */
typedef int8_t   i8;
/** @brief Signed 16-bit integer. */
typedef int16_t  i16;
/** @brief Signed 32-bit integer. */
typedef int32_t  i32;
/** @brief Signed 64-bit integer. */
typedef int64_t  i64;

/* ==========================================================================
 * AUDIO & DSP TYPES
 * ========================================================================== */

/** 
 * @brief Internal audio sample format.
 * 
 * Nelva processes all audio as 32-bit floating point, normalized between
 * -1.0f and 1.0f. Conversion to integer formats happens only at I/O.
 */
typedef float    f32;

/** @brief High-precision floating point for timing calculations. */
typedef double   f64;

/** 
 * @brief Memory size and buffer indexing type.
 * 
 * Matches the native pointer width of the target architecture 
 * (32-bit on i386/armhf, 64-bit on x86_64/aarch64). Used for array 
 * indexing and buffer lengths to ensure architecture independence.
 */
typedef size_t   nelva_size_t;

/**
 * @brief Audio sample frame index.
 * 
 * Deliberately 64-bit even on 32-bit systems to prevent overflow during
 * long recording sessions (48kHz * 24h > 2^32).
 */
typedef uint64_t nelva_frame_t; 

/* ==========================================================================
 * COMPILER ABSTRACTION MACROS (REAL-TIME SAFETY)
 * ========================================================================== */

/** 
 * @brief Force a function to be inlined.
 * 
 * Use sparingly, and ONLY on proven hot paths (e.g., DSP inner loops).
 */
#define NELVA_FORCEINLINE static inline __attribute__((always_inline))

/** 
 * @brief Hint to the compiler that a branch is highly likely.
 * @param x Expression to evaluate.
 */
#define NELVA_LIKELY(x)   __builtin_expect(!!(x), 1)

/** 
 * @brief Hint to the compiler that a branch is highly unlikely (e.g., error paths).
 * @param x Expression to evaluate.
 */
#define NELVA_UNLIKELY(x) __builtin_expect(!!(x), 0)

/** @brief Typical cacheline size on x86-64 and aarch64. */
#define NELVA_CACHELINE 64

/** 
 * @brief Align a struct or variable to a specific byte boundary.
 * @param n The alignment boundary (usually NELVA_CACHELINE).
 */
#define NELVA_ALIGNED(n) __attribute__((aligned(n)))

/* ==========================================================================
 * COMPILE-TIME ASSERTIONS
 * ========================================================================== */

/**
 * @brief Enforce a condition at compile time.
 * 
 * C11's `_Static_assert`. If the condition is false, the build fails
 * immediately with the provided message.
 */
#define NELVA_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)

/* Ensure our fundamental types match their expected byte sizes. */
NELVA_STATIC_ASSERT(sizeof(u32) == 4, "u32 must be exactly 4 bytes");
NELVA_STATIC_ASSERT(sizeof(u64) == 8, "u64 must be exactly 8 bytes");
NELVA_STATIC_ASSERT(sizeof(f32)  == 4, "f32 must be exactly 4 bytes");

/* ==========================================================================
 * ARCHITECTURE DETECTION
 * ========================================================================== */

#if UINTPTR_MAX == 0xFFFFFFFF
  /** @brief Defined if compiling for a 32-bit architecture (i386, armhf). */
  #define NELVA_ARCH_32BIT 1
#elif UINTPTR_MAX == 0xFFFFFFFFFFFFFFFF
  /** @brief Defined if compiling for a 64-bit architecture (x86_64, aarch64). */
  #define NELVA_ARCH_64BIT 1
#else
  #error "Unsupported pointer size. Nelva supports 32-bit and 64-bit only."
#endif

/* ==========================================================================
 * VERSION
 * ========================================================================== */

#include "nelva_version.h"

#endif /* NELVA_CORE_TYPES_H */