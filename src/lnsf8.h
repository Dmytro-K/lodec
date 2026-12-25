// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef LNSF8_H
#define LNSF8_H

#include <stdbool.h>
#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_LNSF8 || defined(DOXYGEN)

/**
 * Prepare the LNSF8 reference converter.
 *
 * LNSF8 has the same packed layout as LNS8, but evaluates every conversion with
 * the double-precision `log()` and `exp()` library functions instead of LUTs.
 * It exists to evaluate the format itself, not to be fast.
 *
 * @return true on success, or false when `LNSF8_BASE` is not greater than one
 * or `LNSF8_OFFSET` is negative.
 */
bool lnsf8_init(void);

/**
 * Convert a signed 16-bit linear sample to packed LNSF8.
 *
 * @param value Signed linear PCM sample.
 * @return Packed LNSF8 representation of @p value.
 */
lns8_t lnsf8_from_linear(work_t value);

/**
 * Convert a packed LNSF8 sample to the signed linear domain.
 *
 * Values beyond the `int32_t` range are saturated.
 *
 * @param value Packed LNSF8 sample.
 * @return Reconstructed signed linear value.
 */
int32_t lnsf8_to_linear(lns8_t value);

/**
 * Encode a non-overlapping PCM sample array to LNSF8 bytes.
 *
 * @param arr Input PCM sample array.
 * @param buf Non-overlapping destination byte buffer.
 * @param len Number of samples to encode.
 */
void lnsf8_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len);

/**
 * Decode LNSF8 bytes to a non-overlapping PCM sample array.
 *
 * @param arr Non-overlapping destination PCM sample array.
 * @param buf Source byte buffer.
 * @param len Number of samples to decode.
 */
void lnsf8_decode(work_t *restrict arr, const uint8_t *restrict buf, len_t len);

#endif

#endif  // LNSF8_H
