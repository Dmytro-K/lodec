#pragma once

#ifndef BLOCK_H
#define BLOCK_H

#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_ADLNS8 || defined(DOXYGEN)

/** Number of bytes in a block header. */
#define LODEC_BLOCK_HEADER_BYTES 8u

/** Largest number of frames in one block. */
#define LODEC_BLOCK_MAX_FRAMES UINT16_MAX

/** Channel coding of a block. */
enum _block_mode
{
    /** Every channel is coded on its own. */
    LODEC_BLOCK_MODE_SEPARATE = 0,

    /** The mean and the difference of two channels are coded. */
    LODEC_BLOCK_MODE_JOINT = 1,
};

/** Channel coding of a block. */
typedef enum _block_mode block_mode_t;

/** Decoded block header. */
struct _block_info
{
    /** Position of the first frame in the stream, modulo 2^32. */
    uint32_t first_frame;

    /** Number of frames in the block. */
    uint16_t frames;

    /** Number of interleaved channels. */
    uint8_t channels;

    /** Channel coding. */
    block_mode_t mode;
};

/** Decoded block header. */
typedef struct _block_info block_info_t;

/**
 * Encode the beginning of a PCM sample array to one self-contained ADLNS8 block.
 *
 * The block receives as many whole frames as fit. Call the function again with
 * the remaining frames to get the next block. Stereo uses
 * `LODEC_BLOCK_MODE_JOINT` when it is accurate enough for both channels, see
 * `LODEC_BLOCK_JOINT_SNR_BITS`. `lodec_init()` must succeed for
 * `LODEC_FORMAT_ADLNS8` first.
 *
 * @param arr Input interleaved PCM samples that do not overlap @p buf.
 * @param frames Number of frames available in @p arr, at least one.
 * @param channels Number of interleaved channels, one through
 * `ADLNS8_MAX_CHANNELS`.
 * @param first_frame Position of the first frame in the stream.
 * @param buf Destination that does not overlap @p arr.
 * @param size Largest allowed block size in bytes, including the header.
 * @param written Receives the size of the block in bytes.
 * @return Number of frames in the block, or -1 for invalid arguments, an
 * uninitialized codec, or a @p size too small for one frame.
 */
len_t lodec_block_enc(const work_t *restrict arr, len_t frames, unsigned channels,
                      uint32_t first_frame, uint8_t *restrict buf, len_t size, len_t *written);

/**
 * Read and check a block header without decoding the samples.
 *
 * @param buf Source block.
 * @param buflen Exact size of the block in bytes.
 * @param info Receives the header on success.
 * @return true on success, or false when the header is malformed or this build
 * cannot decode the block.
 */
bool lodec_block_info(const uint8_t *buf, len_t buflen, block_info_t *info);

/**
 * Decode one self-contained ADLNS8 block.
 *
 * Blocks can be decoded in any order. `lodec_init()` must succeed for
 * `LODEC_FORMAT_ADLNS8` first.
 *
 * @param arr Destination interleaved PCM samples that do not overlap @p buf.
 * @param arrlen Capacity of @p arr in samples of all channels.
 * @param buf Source block.
 * @param buflen Exact size of the block in bytes.
 * @param info Receives the block header on success.
 * @return Number of decoded frames, or -1 for invalid arguments, an
 * uninitialized codec, a malformed block, or insufficient destination space.
 */
len_t lodec_block_dec(work_t *restrict arr, len_t arrlen, const uint8_t *restrict buf,
                      len_t buflen, block_info_t *info);

#endif

#endif  // BLOCK_H
