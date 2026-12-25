#pragma once

#ifndef ADLNS8_H
#define ADLNS8_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_ADLNS8 || defined(DOXYGEN)

/**
 * Generate the ADLNS8 level table with integer arithmetic.
 */
void adlns8_init(void);

/**
 * Encode a non-overlapping PCM sample array to a variable-length ADLNS8 block.
 *
 * Every sample takes 8 bits, or 12 bits for a large prediction error. The
 * prediction starts from zero on every call, so a block must be decoded by
 * exactly one matching adlns8_decode() call.
 *
 * @param arr Input PCM sample array.
 * @param buf Non-overlapping destination with room for 12 bits per sample.
 * @param len Number of interleaved samples to encode.
 * @param channels Number of interleaved channels, one through
 * `ADLNS8_MAX_CHANNELS`.
 * @return Number of bytes written.
 */
size_t adlns8_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len,
                     unsigned channels);

/**
 * Decode a whole ADLNS8 block to a non-overlapping PCM sample array.
 *
 * @param arr Non-overlapping destination PCM sample array.
 * @param arrlen Capacity of @p arr in samples.
 * @param buf Source block produced by one adlns8_encode() call.
 * @param buflen Number of bytes in @p buf.
 * @param channels Channel count passed to adlns8_encode().
 * @return Number of decoded samples, or -1 for a malformed block or
 * insufficient destination space.
 */
len_t adlns8_decode(work_t *restrict arr, len_t arrlen, const uint8_t *restrict buf, len_t buflen,
                    unsigned channels);

/**
 * Encode as many whole frames as fit in a given number of bytes.
 *
 * The first frame is stored as little-endian PCM16, so the result can be decoded
 * without any other data and has no start-up error.
 *
 * @param arr Input PCM sample array.
 * @param frames Number of frames available in @p arr.
 * @param channels Number of interleaved channels, one through
 * `ADLNS8_MAX_CHANNELS`.
 * @param buf Non-overlapping destination byte buffer.
 * @param bytes Capacity of @p buf, replaced with the number of bytes written.
 * @return Number of encoded frames, zero when not even one fits.
 */
size_t adlns8_encode_frames(const work_t *restrict arr, size_t frames, unsigned channels,
                            uint8_t *restrict buf, size_t *bytes);

/**
 * Decode the output of one adlns8_encode_frames() call.
 *
 * @param arr Non-overlapping destination with room for all frames.
 * @param frames Exact number of encoded frames, at least one.
 * @param channels Channel count passed to adlns8_encode_frames().
 * @param buf Source byte buffer.
 * @param bytes Exact number of encoded bytes.
 * @return true on success, or false when the data is malformed or its size does
 * not match @p frames.
 */
bool adlns8_decode_frames(work_t *restrict arr, size_t frames, unsigned channels,
                          const uint8_t *restrict buf, size_t bytes);

#if (1 < ADLNS8_MAX_CHANNELS) || defined(DOXYGEN)
/**
 * Encode as many stereo frames as fit in a given number of bytes, using the
 * mean and the difference of the channels.
 *
 * The mean takes an ordinary ADLNS8 code and the difference a 4-bit code. The
 * first frame is stored like in adlns8_encode_frames().
 *
 * @param arr Input left and right PCM samples.
 * @param frames Number of frames available in @p arr.
 * @param buf Non-overlapping destination byte buffer.
 * @param bytes Capacity of @p buf, replaced with the number of bytes written.
 * @param snr_bits Lowest acceptable ratio of signal to error energy in each
 * channel as a power of two, at most 31.
 * @return Number of encoded frames, or zero when not even one fits or the ratio
 * is too low, so the channels should be coded separately.
 */
size_t adlns8_encode_joint(const work_t *restrict arr, size_t frames, uint8_t *restrict buf,
                           size_t *bytes, unsigned snr_bits);

/**
 * Decode the output of one adlns8_encode_joint() call.
 *
 * @param arr Non-overlapping destination with room for all frames.
 * @param frames Exact number of encoded frames, at least one.
 * @param buf Source byte buffer.
 * @param bytes Exact number of encoded bytes.
 * @return true on success, or false when the data is malformed or its size does
 * not match @p frames.
 */
bool adlns8_decode_joint(work_t *restrict arr, size_t frames, const uint8_t *restrict buf,
                         size_t bytes);
#endif

/**
 * Read the next packed code of an ADLNS8 block.
 *
 * @param buf Source block.
 * @param nibbles Size of the block in 4-bit units.
 * @param position Position of the code in 4-bit units, advanced past it.
 * @param code Receives the code: the first byte in bits 0 through 7 and the
 * optional extension in bits 8 through 11.
 * @return true on success, or false when no complete code is left.
 */
bool adlns8_read(const uint8_t *buf, size_t nibbles, size_t *position, uint32_t *code);

#endif

#endif  // ADLNS8_H
