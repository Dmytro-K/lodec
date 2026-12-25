// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef LNS8_H
#define LNS8_H

#include <stdbool.h>
#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_LNS8 || defined(DOXYGEN)

/**
 * Convert a signed 16-bit linear sample to packed LNS8.
 *
 * @param value Signed linear PCM sample.
 * @return Packed LNS8 representation of @p value.
 */
lns8_t lns8_from_linear(work_t value);

/**
 * Convert a packed LNS8 sample to the signed linear domain.
 *
 * Values beyond the `int32_t` range are saturated.
 *
 * @param value Packed LNS8 sample.
 * @return Reconstructed signed linear value.
 */
int32_t lns8_to_linear(lns8_t value);

/**
 * Encode a non-overlapping PCM sample array to canonical LNS8 bytes.
 *
 * @param arr Input PCM sample array.
 * @param buf Non-overlapping destination byte buffer.
 * @param len Number of samples to encode.
 */
void lns8_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len);

/**
 * Decode canonical LNS8 bytes to a non-overlapping PCM sample array.
 *
 * @param arr Non-overlapping destination PCM sample array.
 * @param buf Source byte buffer.
 * @param len Number of samples to decode.
 */
void lns8_decode(work_t *restrict arr, const uint8_t *restrict buf, len_t len);

#endif

#endif  // LNS8_H
