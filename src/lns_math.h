// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef LNS_MATH_H
#define LNS_MATH_H

#include <limits.h>
#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_LNS8 || LODEC_ENABLE_LNS16 || defined(DOXYGEN)

/*
 * Integer logarithm and exponent shared by LNS8 and LNS16.
 *
 * The tables hold log2 and 2^x, which do not depend on the base of a format. A
 * format only multiplies by one of two constants to change the base:
 *
 *     exponent  = round(log2(magnitude) * to_exponent)
 *     magnitude = round(2^(exponent * to_log2))
 */

/** Fractional bits of base-2 logarithms. */
#define LNS_LOG2_Q 27u

/** Number of leading fraction bits used as a table index. */
#define LNS_SEGMENT_BITS 7u

/** Number of table entries, including the end of the last segment. */
#define LNS_MATH_LUT_SIZE ((1u << LNS_SEGMENT_BITS) + 1u)

/** Fractional bits of the table entries. */
#define LNS_MATH_LUT_Q 19u

/** Number of fraction bits used to interpolate between two entries. */
#define LNS_WEIGHT_BITS 12u

/** `log2(1 + x) - x` in Q19 for x = i / 128. */
extern const uint16_t lns_log2_lut[LNS_MATH_LUT_SIZE];

/** `x - (2^x - 1)` in Q19 for x = i / 128. */
extern const uint16_t lns_exp2_lut[LNS_MATH_LUT_SIZE];

/** Constants converting between base-2 logarithms and exponents of a format. */
struct _lns_base
{
    /** `1 / log2(base)` scaled by `2^to_exponent_shift`. */
    uint32_t to_exponent;

    /** `log2(base)` scaled by `2^to_log2_shift`. */
    uint32_t to_log2;

    /** Fractional bits of `to_exponent`. */
    unsigned to_exponent_shift;

    /** Fractional bits of `to_log2`. */
    unsigned to_log2_shift;
};

/** Constants converting between base-2 logarithms and exponents of a format. */
typedef struct _lns_base lns_base_t;

/**
 * Interpolate a table of differences.
 *
 * @param lut Table with `LNS_MATH_LUT_SIZE` entries.
 * @param fraction Position in the table as a Q27 fraction.
 * @return Interpolated value in Q27.
 */
static inline uint32_t lns_interpolate(const uint16_t *lut, uint32_t fraction)
{
    const uint32_t index = fraction >> (LNS_LOG2_Q - LNS_SEGMENT_BITS);
    const int32_t weight =
        (int32_t)((fraction >> (LNS_LOG2_Q - LNS_SEGMENT_BITS - LNS_WEIGHT_BITS)) &
                  ((1u << LNS_WEIGHT_BITS) - 1u));
    const int32_t first = lut[index];
    const int32_t second = lut[index + 1u];
    const uint32_t value =
        (uint32_t)((first * (1 << LNS_WEIGHT_BITS)) + ((second - first) * weight));
    const unsigned shift = LNS_MATH_LUT_Q + LNS_WEIGHT_BITS - LNS_LOG2_Q;
    return (value + (1u << (shift - 1u))) >> shift;
}

/**
 * Find the zero-based index of the most significant set bit.
 *
 * @param value Non-zero unsigned integer.
 * @return Index in the range 0 through 31.
 */
static inline unsigned lns_msb_index(uint32_t value)
{
#if defined(__GNUC__) || defined(__clang__)
    const unsigned unsigned_bits = (unsigned)(sizeof(unsigned) * CHAR_BIT);
    return (unsigned_bits - 1u) - (unsigned)__builtin_clz((unsigned)value);
#else
    unsigned index = 0u;

    while (value >>= 1u)
    {
        ++index;
    }

    return index;
#endif
}

/**
 * Convert a magnitude to a stored exponent.
 *
 * @param magnitude Magnitude in the range zero through 32768.
 * @param base Constants of the exponent base.
 * @param max_exponent Largest unbiased exponent of the format.
 * @return Unbiased exponent plus one, or zero for a zero magnitude.
 */
static inline uint32_t lns_from_magnitude(uint32_t magnitude, const lns_base_t *base,
                                          uint32_t max_exponent)
{
    if (0u == magnitude)
    {
        return 0u;
    }

    const unsigned msb = lns_msb_index(magnitude);
    const uint32_t fraction = (magnitude << (LNS_LOG2_Q - msb)) - (1u << LNS_LOG2_Q);
    const uint32_t log2_value =
        ((uint32_t)msb << LNS_LOG2_Q) + fraction + lns_interpolate(lns_log2_lut, fraction);

    const unsigned shift = LNS_LOG2_Q + base->to_exponent_shift;
    const uint64_t exponent =
        (((uint64_t)log2_value * base->to_exponent) + (UINT64_C(1) << (shift - 1u))) >> shift;
    return ((max_exponent < exponent) ? max_exponent : (uint32_t)exponent) + 1u;
}

/**
 * Convert a stored exponent to a magnitude.
 *
 * @param stored_exponent Unbiased exponent plus one, or zero for zero.
 * @param base Constants of the exponent base.
 * @return Rounded magnitude, saturated to `INT32_MAX`.
 */
static inline int32_t lns_to_magnitude(uint32_t stored_exponent, const lns_base_t *base)
{
    if (0u == stored_exponent)
    {
        return 0;
    }

    const unsigned shift = base->to_log2_shift - LNS_LOG2_Q;
    const uint64_t log2_value =
        (((uint64_t)(stored_exponent - 1u) * base->to_log2) + (UINT64_C(1) << (shift - 1u))) >>
        shift;
    if ((UINT64_C(31) << LNS_LOG2_Q) <= log2_value)
    {
        return INT32_MAX;
    }

    const uint32_t fraction = (uint32_t)log2_value & ((1u << LNS_LOG2_Q) - 1u);
    const uint32_t mantissa =
        (1u << LNS_LOG2_Q) + fraction - lns_interpolate(lns_exp2_lut, fraction);
    const uint64_t scaled = (uint64_t)mantissa << (log2_value >> LNS_LOG2_Q);
    return (int32_t)((scaled + (1u << (LNS_LOG2_Q - 1u))) >> LNS_LOG2_Q);
}

#endif

#endif  // LNS_MATH_H
