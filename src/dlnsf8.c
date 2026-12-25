// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#include "dlnsf8.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>

#include "dpcm.h"
#include "lodec_config.h"

#if LODEC_ENABLE_DLNSF8 || defined(DOXYGEN)

/** Bit mask selecting the sign bit of a packed prediction error. */
#define DLNSF8_SIGN_MASK UINT8_C(0x80)

/** Bit mask selecting the stored exponent of a packed prediction error. */
#define DLNSF8_EXPONENT_MASK UINT8_C(0x7f)

/** Largest unbiased exponent; stored exponent zero is reserved for no error. */
#define DLNSF8_MAX_EXPONENT 126.0

/** Natural logarithm of `DLNSF8_BASE`, set by `dlnsf8_init()`. */
static double log_base;

/**
 * Quantize a prediction error to its packed logarithmic code.
 *
 * Errors above the largest representable magnitude are clamped.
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

    const double exponent = floor((log((double)abs(error)) / log_base) + 0.5);
    const uint8_t stored_exponent = (uint8_t)(fmin(exponent, DLNSF8_MAX_EXPONENT) + 1.0);
    return (uint8_t)(stored_exponent | ((0 > error) ? DLNSF8_SIGN_MASK : 0u));
}

/**
 * Convert a packed code to the prediction error it represents.
 *
 * @param code Packed prediction error.
 * @return Dequantized prediction error.
 */
static inline int32_t dequantize(uint8_t code)
{
    const int stored_exponent = code & DLNSF8_EXPONENT_MASK;
    if (0 == stored_exponent)
    {
        return 0;
    }

    /* Twice the PCM16 range always saturates, so larger errors need no exact value. */
    const double magnitude = floor(exp((double)(stored_exponent - 1) * log_base) + 0.5);
    const int32_t error = (int32_t)fmin(magnitude, 2.0 * (double)UINT16_MAX);
    return (0 != (code & DLNSF8_SIGN_MASK)) ? -error : error;
}

bool dlnsf8_init(void)
{
    log_base = log(DLNSF8_BASE);
    return 0.0 < log_base;
}

void dlnsf8_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len, unsigned channels)
{
    const size_t count = (size_t)len;

    for (size_t channel = 0u; (channel < channels) && (channel < count); ++channel)
    {
        int32_t previous = 0;

        for (size_t i = channel; i < count; i += channels)
        {
            /* Track the decoder output, not the input, so quantization errors cannot accumulate.
             */
            const int32_t prediction = dpcm_predict(previous, DLNSF8_PREDICTOR_SHIFT);
            buf[i] = quantize((int32_t)arr[i] - prediction);
            previous = dpcm_reconstruct(prediction, dequantize(buf[i]));
        }
    }
}

void dlnsf8_decode(work_t *restrict arr, const uint8_t *restrict buf, len_t len, unsigned channels)
{
    const size_t count = (size_t)len;

    for (size_t channel = 0u; (channel < channels) && (channel < count); ++channel)
    {
        int32_t previous = 0;

        for (size_t i = channel; i < count; i += channels)
        {
            const int32_t prediction = dpcm_predict(previous, DLNSF8_PREDICTOR_SHIFT);
            previous = dpcm_reconstruct(prediction, dequantize(buf[i]));
            arr[i] = (work_t)previous;
        }
    }
}

#else

/** Keeps the inactive DLNSF8 translation unit valid. */
typedef int dlnsf8_inactive_translation_unit_t;

#endif
