#include "block.h"

#include <stddef.h>

#include "adlns8.h"
#include "lodec.h"

#if LODEC_ENABLE_ADLNS8 || defined(DOXYGEN)

/*
 * Block header, 8 bytes:
 *
 *   byte 0     bits 4-7: LODEC_BLOCK_VERSION, bits 0-3: channel mode
 *   byte 1     bits 6-7: ADLNS8_BASE_SHIFT - 3, bits 0-5: channels - 1
 *   bytes 2-3  number of frames, little-endian
 *   bytes 4-7  position of the first frame, little-endian
 *
 * The rest of the block is written by adlns8_encode_frames() or, in
 * `LODEC_BLOCK_MODE_JOINT`, by adlns8_encode_joint().
 */

/** Version of the block layout. */
#define LODEC_BLOCK_VERSION 1u

/** Base shift field of the second header byte. */
#define LODEC_BLOCK_SHIFT_FIELD (ADLNS8_BASE_SHIFT - 3u)

static_assert(31u >= LODEC_BLOCK_JOINT_SNR_BITS, "the energy ratio must be at most 2^31");

len_t lodec_block_enc(const work_t *restrict arr, len_t frames, unsigned channels,
                      uint32_t first_frame, uint8_t *restrict buf, len_t size, len_t *written)
{
    if ((false == lodec_format_initialized(LODEC_FORMAT_ADLNS8)) || (NULL == arr) ||
        (NULL == buf) || (NULL == written))
    {
        return -1;
    }

    if ((1 > frames) || (0u == channels) || (ADLNS8_MAX_CHANNELS < channels) ||
        ((len_t)LODEC_BLOCK_HEADER_BYTES > size))
    {
        return -1;
    }

    const size_t available =
        ((len_t)LODEC_BLOCK_MAX_FRAMES < frames) ? LODEC_BLOCK_MAX_FRAMES : (size_t)frames;
    const size_t capacity = (size_t)size - LODEC_BLOCK_HEADER_BYTES;
    uint8_t *data = &buf[LODEC_BLOCK_HEADER_BYTES];

    block_mode_t mode = LODEC_BLOCK_MODE_JOINT;
    size_t bytes = capacity;
    size_t count = 0u;
#if 1 < ADLNS8_MAX_CHANNELS
    if ((2u == channels) && (0u != LODEC_BLOCK_JOINT_SNR_BITS))
    {
        count = adlns8_encode_joint(arr, available, data, &bytes, LODEC_BLOCK_JOINT_SNR_BITS);
    }
#endif

    if (0u == count)
    {
        mode = LODEC_BLOCK_MODE_SEPARATE;
        bytes = capacity;
        count = adlns8_encode_frames(arr, available, channels, data, &bytes);
    }

    if (0u == count)
    {
        return -1;
    }

    buf[0] = (uint8_t)((LODEC_BLOCK_VERSION << 4u) | (unsigned)mode);
    buf[1] = (uint8_t)((LODEC_BLOCK_SHIFT_FIELD << 6u) | (channels - 1u));
    buf[2] = (uint8_t)count;
    buf[3] = (uint8_t)(count >> 8u);
    for (unsigned byte = 0u; byte < 4u; ++byte)
    {
        buf[4u + byte] = (uint8_t)(first_frame >> (byte * 8u));
    }

    *written = (len_t)(LODEC_BLOCK_HEADER_BYTES + bytes);
    return (len_t)count;
}

bool lodec_block_info(const uint8_t *buf, len_t buflen, block_info_t *info)
{
    if ((NULL == buf) || (NULL == info) || ((len_t)LODEC_BLOCK_HEADER_BYTES > buflen))
    {
        return false;
    }

    const uint32_t frames = (uint32_t)buf[2] | ((uint32_t)buf[3] << 8u);
    const unsigned mode = buf[0] & 0xfu;
    const unsigned channels = (buf[1] & 0x3fu) + 1u;
    if ((LODEC_BLOCK_VERSION != ((unsigned)buf[0] >> 4u)) ||
        (LODEC_BLOCK_SHIFT_FIELD != ((unsigned)buf[1] >> 6u)) || (0u == frames) ||
        (ADLNS8_MAX_CHANNELS < channels))
    {
        return false;
    }

    if ((LODEC_BLOCK_MODE_SEPARATE != mode) &&
        ((LODEC_BLOCK_MODE_JOINT != mode) || (2u != channels)))
    {
        return false;
    }

    info->mode = (block_mode_t)mode;
    info->frames = (uint16_t)frames;
    info->channels = (uint8_t)channels;
    info->first_frame = 0u;
    for (unsigned byte = 0u; byte < 4u; ++byte)
    {
        info->first_frame |= (uint32_t)buf[4u + byte] << (byte * 8u);
    }

    return true;
}

len_t lodec_block_dec(work_t *restrict arr, len_t arrlen, const uint8_t *restrict buf,
                      len_t buflen, block_info_t *info)
{
    block_info_t header = {0};
    if ((false == lodec_format_initialized(LODEC_FORMAT_ADLNS8)) || (NULL == arr) ||
        (NULL == info) || (0 > arrlen) || (false == lodec_block_info(buf, buflen, &header)))
    {
        return -1;
    }

    if ((size_t)arrlen < ((size_t)header.frames * header.channels))
    {
        return -1;
    }

    const uint8_t *data = &buf[LODEC_BLOCK_HEADER_BYTES];
    const size_t bytes = (size_t)buflen - LODEC_BLOCK_HEADER_BYTES;
#if 1 < ADLNS8_MAX_CHANNELS
    if (LODEC_BLOCK_MODE_JOINT == header.mode)
    {
        if (false == adlns8_decode_joint(arr, header.frames, data, bytes))
        {
            return -1;
        }

        *info = header;
        return (len_t)header.frames;
    }
#endif

    if (false == adlns8_decode_frames(arr, header.frames, header.channels, data, bytes))
    {
        return -1;
    }

    *info = header;
    return (len_t)header.frames;
}

#else

/** Keeps the inactive block translation unit valid. */
typedef int block_inactive_translation_unit_t;

#endif
