// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef LODEC_H
#define LODEC_H

#include "base.h"

/** Packed logarithmic sample format selected at runtime. */
typedef enum _lodec_format
{
    /** Eight-bit packed LNS format. */
    LODEC_FORMAT_LNS8 = 8,

    /** Sixteen-bit packed LNS format. */
    LODEC_FORMAT_LNS16 = 16,

    /** LNS8 layout converted with double `log()`/`exp()`; not a bit width. */
    LODEC_FORMAT_LNSF8 = 0x108,

    /**
     * Experimental differential LNSF8. Every sample depends on the previous
     * ones of its channel, so each lodec_enc() output must be decoded by one lodec_dec() call.
     */
    LODEC_FORMAT_DLNSF8 = 0x208,

    /**
     * Integer DLNSF8 with the fixed base 9/8 and a small constant table. The
     * same block rule applies as for `LODEC_FORMAT_DLNSF8`.
     */
    LODEC_FORMAT_DLNS8 = 0x308,

    /**
     * Integer differential LNS with 8-bit codes that grow to 12 bits for large
     * prediction errors. The same block rule applies as for
     * `LODEC_FORMAT_DLNSF8`.
     */
    LODEC_FORMAT_ADLNS8 = 0x408,

    /**
     * Integer differential LNS in blocks of 32 samples per channel: a scale byte
     * and 5-bit codes, 21 bytes. Only whole blocks can be encoded. The same block
     * rule applies as for `LODEC_FORMAT_DLNSF8`.
     */
    LODEC_FORMAT_ADLNS5_B32 = 0x505,

    /** Like `LODEC_FORMAT_ADLNS5_B32` with 6-bit codes, 25 bytes per block. */
    LODEC_FORMAT_ADLNS6_B32 = 0x506,

    /** Like `LODEC_FORMAT_ADLNS5_B32` with 8-bit codes, 33 bytes per block. */
    LODEC_FORMAT_ADLNS8_B32 = 0x508,

    /** Like `LODEC_FORMAT_ADLNS6_B32` in blocks of 16 samples, 13 bytes per block. */
    LODEC_FORMAT_ADLNS6_B16 = 0x606,
} lodec_format_t;

/**
 * Check whether a packed format was included in this build.
 *
 * @param format Packed LNS format.
 * @return true when @p format is available.
 */
bool lodec_format_available(lodec_format_t format);

/**
 * Return the serialized size of one sample in a packed format.
 *
 * @param format Packed LNS format.
 * @return Bytes per packed sample, or zero when @p format is unavailable or its
 * samples do not take a constant number of whole bytes.
 */
unsigned lodec_format_bytes(lodec_format_t format);

/**
 * Return the number of samples of each channel that are always encoded together.
 *
 * @param format Packed LNS format.
 * @return 32 or 16 for the scaled ADLNS formats, one for the other ones, or zero
 * when @p format is unavailable.
 */
unsigned lodec_format_block_samples(lodec_format_t format);

/**
 * Return the destination size required by lodec_enc().
 *
 * It is exact for fixed-size formats and the worst case for
 * `LODEC_FORMAT_ADLNS8`.
 *
 * @param format Packed LNS format.
 * @param len Number of samples to encode, a multiple of
 * lodec_format_block_samples().
 * @return Required bytes, or -1 when @p format is unavailable, @p len is
 * invalid, or the size does not fit in `len_t`.
 */
len_t lodec_enc_bound(lodec_format_t format, len_t len);

/**
 * Encode signed PCM samples using a runtime-selected packed LNS format.
 *
 * Packed samples use canonical little-endian order. `lodec_init()` must
 * succeed for the same @p format before this function is called.
 *
 * @param format Packed LNS format.
 * @param channels Number of interleaved channels, at least one.
 * @param arr Input PCM sample array that does not overlap @p buf.
 * @param len Number of samples in @p arr, a multiple of @p channels times
 * lodec_format_block_samples().
 * @param buf Destination byte buffer that does not overlap @p arr.
 * @param buflen Capacity of @p buf in bytes, at least lodec_enc_bound().
 * @param verbose Whether to print each sample conversion.
 * @return Number of encoded bytes, or -1 for invalid arguments, an
 * uninitialized codec, integer overflow, or insufficient destination space.
 */
len_t lodec_enc(lodec_format_t format, unsigned channels, const work_t *restrict arr, len_t len,
                uint8_t *restrict buf, len_t buflen, bool verbose);

/**
 * Decode runtime-selected packed LNS values to signed PCM samples.
 *
 * Packed samples are read in canonical little-endian order. Values outside the
 * signed 16-bit PCM range are saturated, and a trailing partial packed sample
 * is rejected.
 *
 * @param format Packed LNS format.
 * @param channels Channel count used for encoding, at least one.
 * @param arr Destination PCM sample array that does not overlap @p buf.
 * @param arrlen Capacity of @p arr in samples.
 * @param buf Source buffer that does not overlap @p arr and contains
 * selected-format packed values.
 * @param buflen Number of encoded bytes in @p buf.
 * @param verbose Whether to print each sample conversion.
 * @return Number of decoded samples, or -1 for invalid arguments, an
 * uninitialized codec, malformed byte length, or insufficient destination
 * space.
 */
len_t lodec_dec(lodec_format_t format, unsigned channels, work_t *restrict arr, len_t arrlen,
                const uint8_t *restrict buf, len_t buflen, bool verbose);

/**
 * Prepare one runtime-selected LNS format.
 *
 * This function must be called before encoding or decoding.
 *
 * @param format Packed LNS format.
 * @return true after successful initialization, or false when @p format is not
 * built in or its configured base is invalid.
 */
bool lodec_init(lodec_format_t format);

#endif  // LODEC_H
