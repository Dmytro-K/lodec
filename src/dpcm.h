// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef DPCM_H
#define DPCM_H

#include <stdint.h>

/**
 * Predict a sample from the previous reconstructed one.
 *
 * The leak `1 - 2^-shift` lets the decoder forget errors.
 *
 * @param previous Previous reconstructed sample.
 * @param shift Leak shift, at least one.
 * @return Predicted sample.
 */
static inline int32_t dpcm_predict(int32_t previous, unsigned shift)
{
    return previous - ((previous + (1 << (shift - 1u))) >> shift);
}

/**
 * Add a dequantized prediction error; encoder and decoder must both use this step.
 *
 * @param prediction Predicted sample.
 * @param error Dequantized prediction error.
 * @return Reconstructed sample saturated to the PCM16 range.
 */
static inline int32_t dpcm_reconstruct(int32_t prediction, int32_t error)
{
    const int32_t sample = prediction + error;

    if (INT16_MAX < sample)
    {
        return INT16_MAX;
    }

    return (INT16_MIN > sample) ? INT16_MIN : sample;
}

#endif  // DPCM_H
