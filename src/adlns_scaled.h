// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef ADLNS_SCALED_H
#define ADLNS_SCALED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_ADLNS_SCALED || defined(DOXYGEN)

/** Constant layout of the blocks of one format. */
struct _adlns_layout
{
    /** Code size: 5, 6, or 8 bits with 32 samples, 6 bits with 16. */
    unsigned bits;

    /** Number of samples of one channel in a block, 16 or 32. */
    unsigned samples;
};

/** Constant layout of the blocks of one format. */
typedef struct _adlns_layout adlns_layout_t;

/**
 * Return the size of a block: one scale byte and the codes.
 *
 * @param layout Block layout.
 * @return Number of bytes.
 */
static inline size_t adlns_scaled_block_bytes(adlns_layout_t layout)
{
    return 1u + ((layout.samples / 8u) * (size_t)layout.bits);
}

/**
 * Encode PCM samples to scaled ADLNS blocks.
 *
 * Blocks of the channels alternate. The prediction starts from zero on every
 * call and continues from block to block.
 *
 * @param arr Input interleaved PCM samples.
 * @param buf Non-overlapping destination with room for all blocks.
 * @param blocks Number of blocks per channel.
 * @param channels Number of interleaved channels, at least one.
 * @param layout Block layout.
 * @return true on success, or false for an unsupported layout.
 */
bool adlns_scaled_encode(const work_t *restrict arr, uint8_t *restrict buf, size_t blocks,
                         unsigned channels, adlns_layout_t layout);

/**
 * Decode scaled ADLNS blocks to PCM samples.
 *
 * @param arr Non-overlapping destination with room for all samples.
 * @param buf Source blocks produced by adlns_scaled_encode().
 * @param blocks Number of blocks per channel.
 * @param channels Channel count passed to adlns_scaled_encode().
 * @param layout Block layout passed to adlns_scaled_encode().
 * @return true on success, or false for an unsupported layout or when a block
 * has an invalid scale.
 */
bool adlns_scaled_decode(work_t *restrict arr, const uint8_t *restrict buf, size_t blocks,
                         unsigned channels, adlns_layout_t layout);

/**
 * Read one code of a block.
 *
 * @param block Source block.
 * @param index Sample number in the block, less than the block size.
 * @param bits Code size, 5, 6, or 8.
 * @return Sign in the highest bit and the level number in the other ones.
 */
uint32_t adlns_scaled_read(const uint8_t *block, unsigned index, unsigned bits);

#endif

#endif  // ADLNS_SCALED_H
