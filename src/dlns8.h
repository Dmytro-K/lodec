// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef DLNS8_H
#define DLNS8_H

#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_DLNS8 || defined(DOXYGEN)

/**
 * Encode a non-overlapping PCM sample array to DLNS8 bytes.
 *
 * DLNS8 is the integer implementation of DLNSF8 with the fixed base 9/8. It
 * needs no initialization and one constant 24-entry table. The prediction
 * starts from zero on every call, so a block must be decoded by exactly one
 * matching dlns8_decode() call.
 *
 * @param arr Input PCM sample array.
 * @param buf Non-overlapping destination byte buffer.
 * @param len Number of interleaved samples to encode.
 * @param channels Number of interleaved channels, at least one.
 */
void dlns8_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len, unsigned channels);

/**
 * Decode DLNS8 bytes to a non-overlapping PCM sample array.
 *
 * @param arr Non-overlapping destination PCM sample array.
 * @param buf Source byte buffer produced by one dlns8_encode() call.
 * @param len Number of interleaved samples to decode.
 * @param channels Channel count passed to dlns8_encode().
 */
void dlns8_decode(work_t *restrict arr, const uint8_t *restrict buf, len_t len, unsigned channels);

#endif

#endif  // DLNS8_H
