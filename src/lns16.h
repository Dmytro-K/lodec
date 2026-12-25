// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef LNS16_H
#define LNS16_H

#include <stdbool.h>
#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_LNS16 || defined(DOXYGEN)

/**
 * Convert a signed 16-bit linear sample to packed LNS16.
 *
 * @param value Signed linear PCM sample.
 * @return Packed LNS16 representation of @p value.
 */
lns16_t lns16_from_linear(work_t value);

/**
 * Convert a packed LNS16 sample to the signed linear domain.
 *
 * Values beyond the `int32_t` range are saturated.
 *
 * @param value Packed LNS16 sample.
 * @return Reconstructed signed linear value.
 */
int32_t lns16_to_linear(lns16_t value);

/**
 * Encode a non-overlapping PCM sample array to canonical LNS16 bytes.
 *
 * @param arr Input PCM sample array.
 * @param buf Non-overlapping destination byte buffer.
 * @param len Number of samples to encode.
 */
void lns16_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len);

/**
 * Decode canonical LNS16 bytes to a non-overlapping PCM sample array.
 *
 * @param arr Non-overlapping destination PCM sample array.
 * @param buf Source byte buffer.
 * @param len Number of samples to decode.
 */
void lns16_decode(work_t *restrict arr, const uint8_t *restrict buf, len_t len);

#endif

#endif  // LNS16_H
