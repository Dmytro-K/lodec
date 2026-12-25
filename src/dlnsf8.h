// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef DLNSF8_H
#define DLNSF8_H

#include <stdbool.h>
#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_DLNSF8 || defined(DOXYGEN)

/**
 * Prepare the experimental differential LNSF8 converter.
 *
 * DLNSF8 predicts every sample from the previous reconstructed one of the same
 * channel and stores only the prediction error, in the LNS8 layout. Like LNSF8, it evaluates
 * double-precision `log()` and `exp()` for every sample instead of using LUTs.
 *
 * @return true on success, or false when `DLNSF8_BASE` is not greater than one.
 */
bool dlnsf8_init(void);

/**
 * Encode a non-overlapping PCM sample array to DLNSF8 bytes.
 *
 * The prediction starts from zero on every call, so a block must be decoded by
 * exactly one matching dlnsf8_decode() call.
 *
 * @param arr Input PCM sample array.
 * @param buf Non-overlapping destination byte buffer.
 * @param len Number of interleaved samples to encode.
 * @param channels Number of interleaved channels, at least one.
 */
void dlnsf8_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len,
                   unsigned channels);

/**
 * Decode DLNSF8 bytes to a non-overlapping PCM sample array.
 *
 * @param arr Non-overlapping destination PCM sample array.
 * @param buf Source byte buffer produced by one dlnsf8_encode() call.
 * @param len Number of interleaved samples to decode.
 * @param channels Channel count passed to dlnsf8_encode().
 */
void dlnsf8_decode(work_t *restrict arr, const uint8_t *restrict buf, len_t len,
                   unsigned channels);

#endif

#endif  // DLNSF8_H
