// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#include "dlns8.h"

#include <stddef.h>
#include <stdlib.h>

#include "dpcm.h"
#include "lodec_config.h"

#if LODEC_ENABLE_DLNS8 || defined(DOXYGEN)

/** Bit mask selecting the sign bit of a packed prediction error. */
#define DLNS8_SIGN_MASK UINT8_C(0x80)

/** Bit mask selecting the stored exponent of a packed prediction error. */
#define DLNS8_EXPONENT_MASK UINT8_C(0x7f)

/** Fractional bits of the Q17.15 magnitudes used by the exponent search. */
#define DLNS8_Q 15u

/** Number of table entries; together they cover every PCM16 prediction error. */
#define DLNS8_LEVELS 24u

/** Number of exponent steps between two table entries. */
#define DLNS8_STEPS 4u

/** Largest useful exponent; its magnitude saturates any reconstruction. */
#define DLNS8_MAX_EXPONENT ((DLNS8_LEVELS * DLNS8_STEPS) - 1u)

/** Every fourth magnitude in Q17.15: `round((9/8)^(4 * i) * 2^15)`. */
static const uint32_t level_lut[DLNS8_LEVELS] = {
    32768u,    52488u,    84076u,     134673u,    215720u,    345542u,    553491u,     886585u,
    1420138u,  2274787u,  3643769u,   5836613u,   9349126u,   14975492u,  23987843u,   38423886u,
    61547635u, 98587411u, 157917969u, 252954052u, 405183481u, 649025590u, 1039613500u, 1665259808u,
};

/**
 * Multiply a Q17.15 magnitude by the exponent base 9/8.
 *
 * @param magnitude Q17.15 magnitude.
 * @return Magnitude of the next exponent.
 */
static inline uint32_t next_level(uint32_t magnitude)
{
    return magnitude + (magnitude >> 3u);
}

/**
 * Quantize a prediction error to its packed logarithmic code.
 *
 * @param error Difference between a sample and its prediction.
 * @return Packed prediction error.
 */
static inline uint8_t quantize(int32_t error)
{
    if (0 == error)
    {
        return 0u;
    }

    /* Rounding log(m) to the nearest exponent equals flooring log(m * sqrt(9/8)).
     * The target is about m * 34755.69, close enough to 2^15 * sqrt(9/8) to select
     * the exact exponent for every 16-bit m. */
    const uint32_t magnitude = (uint32_t)abs(error);
    const uint32_t target = (magnitude * 34756u) - (magnitude >> 2u) - (magnitude >> 4u);

    uint32_t index = 0u;
    for (uint32_t step = 16u; 0u < step; step >>= 1u)
    {
        const uint32_t candidate = index + step;
        if ((DLNS8_LEVELS > candidate) && (level_lut[candidate] <= target))
        {
            index = candidate;
        }
    }

    uint32_t exponent = index * DLNS8_STEPS;
    uint32_t level = next_level(level_lut[index]);
    for (uint32_t step = 1u; (DLNS8_STEPS > step) && (level <= target); ++step)
    {
        ++exponent;
        level = next_level(level);
    }

    return (uint8_t)((exponent + 1u) | ((0 > error) ? DLNS8_SIGN_MASK : 0u));
}

/**
 * Convert a packed code to the prediction error it represents.
 *
 * @param code Packed prediction error.
 * @return Dequantized prediction error.
 */
static inline int32_t dequantize(uint8_t code)
{
    const uint32_t stored_exponent = code & DLNS8_EXPONENT_MASK;
    if (0u == stored_exponent)
    {
        return 0;
    }

    uint32_t exponent = stored_exponent - 1u;
    if (DLNS8_MAX_EXPONENT < exponent)
    {
        exponent = DLNS8_MAX_EXPONENT;
    }

    uint32_t level = level_lut[exponent / DLNS8_STEPS];
    for (uint32_t step = exponent % DLNS8_STEPS; 0u < step; --step)
    {
        level = next_level(level);
    }

    const int32_t error = (int32_t)((level + (UINT32_C(1) << (DLNS8_Q - 1u))) >> DLNS8_Q);
    return (0 != (code & DLNS8_SIGN_MASK)) ? -error : error;
}

void dlns8_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len, unsigned channels)
{
    const size_t count = (size_t)len;

    for (size_t channel = 0u; (channel < channels) && (channel < count); ++channel)
    {
        int32_t previous = 0;

        for (size_t i = channel; i < count; i += channels)
        {
            /* Track the decoder output, not the input, so quantization errors cannot accumulate.
             */
            const int32_t prediction = dpcm_predict(previous, DLNS8_PREDICTOR_SHIFT);
            buf[i] = quantize((int32_t)arr[i] - prediction);
            previous = dpcm_reconstruct(prediction, dequantize(buf[i]));
        }
    }
}

void dlns8_decode(work_t *restrict arr, const uint8_t *restrict buf, len_t len, unsigned channels)
{
    const size_t count = (size_t)len;

    for (size_t channel = 0u; (channel < channels) && (channel < count); ++channel)
    {
        int32_t previous = 0;

        for (size_t i = channel; i < count; i += channels)
        {
            const int32_t prediction = dpcm_predict(previous, DLNS8_PREDICTOR_SHIFT);
            previous = dpcm_reconstruct(prediction, dequantize(buf[i]));
            arr[i] = (work_t)previous;
        }
    }
}

#else

/** Keeps the inactive DLNS8 translation unit valid. */
typedef int dlns8_inactive_translation_unit_t;

#endif
