// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#include "lodec.h"

#include <inttypes.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>

#include "adlns8.h"
#include "adlns_scaled.h"
#include "dlns8.h"
#include "dlnsf8.h"
#include "lns16.h"
#include "lns8.h"
#include "lnsf8.h"

#if LODEC_ENABLE_LNSF8 || defined(DOXYGEN)
/** Whether the LNSF8 converter initialized successfully. */
static bool lnsf8_initialized = false;
#endif

#if LODEC_ENABLE_DLNSF8 || defined(DOXYGEN)
/** Whether the DLNSF8 converter initialized successfully. */
static bool dlnsf8_initialized = false;
#endif

/**
 * Check whether lodec_init() has succeeded for a format.
 *
 * @param format Packed LNS format.
 * @return true when @p format is ready for encoding and decoding.
 */
static bool format_initialized(lodec_format_t format)
{
    switch (format)
    {
        case LODEC_FORMAT_LNS8:
            return 0 != LODEC_ENABLE_LNS8;

        case LODEC_FORMAT_LNSF8:
#if LODEC_ENABLE_LNSF8
            return lnsf8_initialized;
#else
            return false;
#endif

        case LODEC_FORMAT_DLNSF8:
#if LODEC_ENABLE_DLNSF8
            return dlnsf8_initialized;
#else
            return false;
#endif

        case LODEC_FORMAT_DLNS8:
            /* Its only table is constant. */
            return 0 != LODEC_ENABLE_DLNS8;

        case LODEC_FORMAT_ADLNS8:
            /* Its tables are constant. */
            return 0 != LODEC_ENABLE_ADLNS8;

        case LODEC_FORMAT_ADLNS5_B32:
        case LODEC_FORMAT_ADLNS6_B16:
        case LODEC_FORMAT_ADLNS6_B32:
        case LODEC_FORMAT_ADLNS8_B32:
            return 0 != LODEC_ENABLE_ADLNS_SCALED;

        case LODEC_FORMAT_LNS16:
            return 0 != LODEC_ENABLE_LNS16;
    }

    return false;
}

/**
 * Convert one linear sample with the requested packed LNS implementation.
 *
 * @param format Packed LNS format.
 * @param value Signed linear PCM sample.
 * @return Packed sample widened to `uint32_t`, or zero for an unavailable
 * format.
 */
static inline uint32_t from_linear(lodec_format_t format, [[maybe_unused]] work_t value)
{
    switch (format)
    {
        case LODEC_FORMAT_LNS8:
#if LODEC_ENABLE_LNS8
            return (uint32_t)lns8_from_linear(value);
#else
            return 0u;
#endif

        case LODEC_FORMAT_LNSF8:
#if LODEC_ENABLE_LNSF8
            return (uint32_t)lnsf8_from_linear(value);
#else
            return 0u;
#endif

        case LODEC_FORMAT_DLNS8:
        case LODEC_FORMAT_ADLNS8:
        case LODEC_FORMAT_ADLNS5_B32:
        case LODEC_FORMAT_ADLNS6_B16:
        case LODEC_FORMAT_ADLNS6_B32:
        case LODEC_FORMAT_ADLNS8_B32:
        case LODEC_FORMAT_DLNSF8:
            /* Stateful: only converted in bulk. */
            return 0u;

        case LODEC_FORMAT_LNS16:
#if LODEC_ENABLE_LNS16
            return (uint32_t)lns16_from_linear(value);
#else
            return 0u;
#endif
    }

    return 0u;
}

/**
 * Convert one packed sample back to the signed linear domain.
 *
 * @param format Packed LNS format.
 * @param value Packed sample widened to `uint32_t`.
 * @return Reconstructed signed linear value, or zero for an unavailable
 * format.
 */
static inline int32_t to_linear(lodec_format_t format, [[maybe_unused]] uint32_t value)
{
    switch (format)
    {
        case LODEC_FORMAT_LNS8:
#if LODEC_ENABLE_LNS8
            return lns8_to_linear((lns8_t)value);
#else
            return 0;
#endif

        case LODEC_FORMAT_LNSF8:
#if LODEC_ENABLE_LNSF8
            return lnsf8_to_linear((lns8_t)value);
#else
            return 0;
#endif

        case LODEC_FORMAT_DLNS8:
        case LODEC_FORMAT_ADLNS8:
        case LODEC_FORMAT_ADLNS5_B32:
        case LODEC_FORMAT_ADLNS6_B16:
        case LODEC_FORMAT_ADLNS6_B32:
        case LODEC_FORMAT_ADLNS8_B32:
        case LODEC_FORMAT_DLNSF8:
            /* Stateful: only converted in bulk. */
            return 0;

        case LODEC_FORMAT_LNS16:
#if LODEC_ENABLE_LNS16
            return lns16_to_linear((lns16_t)value);
#else
            return 0;
#endif
    }

    return 0;
}

/**
 * Store a packed LNS value in canonical little-endian byte order.
 *
 * @param destination Destination with room for @p bytes bytes.
 * @param value Packed LNS value to serialize.
 * @param bytes Number of serialized bytes.
 */
static inline void store_little_endian(uint8_t *destination, uint32_t value, unsigned bytes)
{
    for (unsigned byte = 0u; byte < bytes; ++byte)
    {
        const unsigned shift = byte * 8u;
        destination[byte] = (uint8_t)(value >> shift);
    }
}

/**
 * Load a packed LNS value from canonical little-endian byte order.
 *
 * @param source Source containing @p bytes bytes.
 * @param bytes Number of serialized bytes.
 * @return Deserialized packed LNS value widened to `uint32_t`.
 */
static inline uint32_t load_little_endian(const uint8_t *source, unsigned bytes)
{
    uint32_t value = 0u;

    for (unsigned byte = 0u; byte < bytes; ++byte)
    {
        const unsigned shift = byte * 8u;
        value |= (uint32_t)source[byte] << shift;
    }

    return value;
}

/**
 * Print one verbose encoder conversion.
 *
 * @param sample Input PCM sample.
 * @param encoded Packed sample widened to `uint32_t`.
 */
static void print_encoded(int32_t sample, uint32_t encoded)
{
    printf("in: %-6" PRId32 " out: %-6" PRIu32 "\n", sample, encoded);
}

/**
 * Print one verbose decoder conversion.
 *
 * @param encoded Packed sample widened to `uint32_t`.
 * @param decoded Reconstructed PCM sample.
 */
static void print_decoded(uint32_t encoded, int32_t decoded)
{
    printf("in: %-6" PRIu32 " out: %-6" PRId32 "\n", encoded, decoded);
}

#if LODEC_ENABLE_DLNS8 || LODEC_ENABLE_DLNSF8 || defined(DOXYGEN)
/**
 * Print every conversion of a block encoded to one-byte samples.
 *
 * @param arr Input PCM samples.
 * @param buf Packed samples.
 * @param len Number of samples.
 */
static void print_encoded_bytes(const work_t *arr, const uint8_t *buf, len_t len)
{
    for (len_t i = 0; i < len; ++i)
    {
        print_encoded(arr[i], buf[i]);
    }
}

/**
 * Print every conversion of a block decoded from one-byte samples.
 *
 * @param arr Reconstructed PCM samples.
 * @param buf Packed samples.
 * @param len Number of samples.
 */
static void print_decoded_bytes(const work_t *arr, const uint8_t *buf, len_t len)
{
    for (len_t i = 0; i < len; ++i)
    {
        print_decoded(buf[i], arr[i]);
    }
}
#endif

/**
 * Check whether samples of a format depend on previous samples.
 *
 * Such formats have no per-sample conversion and always run in bulk.
 *
 * @param format Packed LNS format.
 * @return true for the differential formats.
 */
static bool format_is_stateful(lodec_format_t format)
{
    return (LODEC_FORMAT_DLNS8 == format) || (LODEC_FORMAT_ADLNS8 == format) ||
           (LODEC_FORMAT_ADLNS5_B32 == format) || (LODEC_FORMAT_ADLNS6_B32 == format) ||
           (LODEC_FORMAT_ADLNS8_B32 == format) || (LODEC_FORMAT_ADLNS6_B16 == format) ||
           (LODEC_FORMAT_DLNSF8 == format);
}

#if LODEC_ENABLE_ADLNS_SCALED || defined(DOXYGEN)
/**
 * Return the block layout of a scaled ADLNS format.
 *
 * @param format Packed LNS format.
 * @return Block layout, with zeros for any other format.
 */
static adlns_layout_t adlns_scaled_layout(lodec_format_t format)
{
    switch (format)
    {
        case LODEC_FORMAT_ADLNS5_B32:
            return (adlns_layout_t){.bits = 5u, .samples = 32u};

        case LODEC_FORMAT_ADLNS6_B16:
            return (adlns_layout_t){.bits = 6u, .samples = 16u};

        case LODEC_FORMAT_ADLNS6_B32:
            return (adlns_layout_t){.bits = 6u, .samples = 32u};

        case LODEC_FORMAT_ADLNS8_B32:
            return (adlns_layout_t){.bits = 8u, .samples = 32u};

        default:
            return (adlns_layout_t){0};
    }
}
#endif

bool lodec_format_available(lodec_format_t format)
{
    switch (format)
    {
        case LODEC_FORMAT_LNS8:
            return 0 != LODEC_ENABLE_LNS8;

        case LODEC_FORMAT_LNSF8:
            return 0 != LODEC_ENABLE_LNSF8;

        case LODEC_FORMAT_DLNSF8:
            return 0 != LODEC_ENABLE_DLNSF8;

        case LODEC_FORMAT_DLNS8:
            return 0 != LODEC_ENABLE_DLNS8;

        case LODEC_FORMAT_ADLNS8:
            return 0 != LODEC_ENABLE_ADLNS8;

        case LODEC_FORMAT_ADLNS5_B32:
        case LODEC_FORMAT_ADLNS6_B16:
        case LODEC_FORMAT_ADLNS6_B32:
        case LODEC_FORMAT_ADLNS8_B32:
            return 0 != LODEC_ENABLE_ADLNS_SCALED;

        case LODEC_FORMAT_LNS16:
            return 0 != LODEC_ENABLE_LNS16;
    }

    return false;
}

unsigned lodec_format_bytes(lodec_format_t format)
{
    if (false == lodec_format_available(format))
    {
        return 0u;
    }

    switch (format)
    {
        case LODEC_FORMAT_LNS8:
            return LODEC_LNS8_BYTES;

        case LODEC_FORMAT_LNSF8:
            return LODEC_LNS8_BYTES;

        case LODEC_FORMAT_DLNSF8:
            return LODEC_LNS8_BYTES;

        case LODEC_FORMAT_DLNS8:
            return LODEC_LNS8_BYTES;

        case LODEC_FORMAT_LNS16:
            return LODEC_LNS16_BYTES;

        case LODEC_FORMAT_ADLNS8:
            /* Variable-length codes. */
            return 0u;

        case LODEC_FORMAT_ADLNS5_B32:
        case LODEC_FORMAT_ADLNS6_B16:
        case LODEC_FORMAT_ADLNS6_B32:
        case LODEC_FORMAT_ADLNS8_B32:
            /* Whole blocks only. */
            return 0u;
    }

    return 0u;
}

unsigned lodec_format_block_samples(lodec_format_t format)
{
    if (false == lodec_format_available(format))
    {
        return 0u;
    }

#if LODEC_ENABLE_ADLNS_SCALED
    const adlns_layout_t layout = adlns_scaled_layout(format);
    if (0u != layout.samples)
    {
        return layout.samples;
    }
#endif

    return 1u;
}

len_t lodec_enc_bound(lodec_format_t format, len_t len)
{
    if ((false == lodec_format_available(format)) || (0 > len))
    {
        return -1;
    }

#if LODEC_ENABLE_ADLNS_SCALED
    const adlns_layout_t layout = adlns_scaled_layout(format);
    if (0u != layout.bits)
    {
        const uint64_t size =
            ((uint64_t)len / layout.samples) * (uint64_t)adlns_scaled_block_bytes(layout);
        return ((0u != ((size_t)len % layout.samples)) || ((uint64_t)INT32_MAX < size))
                   ? -1
                   : (len_t)size;
    }
#endif

    /* ADLNS8 codes take at most 12 bits. */
    const uint64_t bytes = (LODEC_FORMAT_ADLNS8 == format)
                               ? (((uint64_t)len * 3u) + 1u) / 2u
                               : (uint64_t)len * lodec_format_bytes(format);
    return ((uint64_t)INT32_MAX < bytes) ? -1 : (len_t)bytes;
}

#if LODEC_ENABLE_ADLNS8 || defined(DOXYGEN)
/**
 * Print every conversion of an ADLNS8 block.
 *
 * @param arr PCM samples.
 * @param buf ADLNS8 block.
 * @param buflen Number of bytes in @p buf.
 * @param decoding Whether to print decoder instead of encoder conversions.
 */
static void print_adlns8(const work_t *arr, const uint8_t *buf, len_t buflen, bool decoding)
{
    size_t position = 0u;
    uint32_t code = 0u;

    for (len_t i = 0; adlns8_read(buf, (size_t)buflen * 2u, &position, &code); ++i)
    {
        if (decoding)
        {
            print_decoded(code, arr[i]);
        }
        else
        {
            print_encoded(arr[i], code);
        }
    }
}
#endif

#if LODEC_ENABLE_ADLNS_SCALED || defined(DOXYGEN)
/**
 * Print every conversion of scaled ADLNS blocks.
 *
 * @param arr PCM samples.
 * @param buf Source blocks.
 * @param len Number of samples.
 * @param channels Number of interleaved channels.
 * @param layout Block layout.
 * @param decoding Whether to print decoder instead of encoder conversions.
 */
static void print_adlns_scaled(const work_t *arr, const uint8_t *buf, len_t len, unsigned channels,
                               adlns_layout_t layout, bool decoding)
{
    for (size_t i = 0u; i < (size_t)len; ++i)
    {
        const size_t frame = i / channels;
        const size_t block = ((frame / layout.samples) * channels) + (i % channels);
        const uint32_t code = adlns_scaled_read(&buf[block * adlns_scaled_block_bytes(layout)],
                                                (unsigned)(frame % layout.samples), layout.bits);
        if (decoding)
        {
            print_decoded(code, arr[i]);
        }
        else
        {
            print_encoded(arr[i], code);
        }
    }
}
#endif

len_t lodec_enc(lodec_format_t format, unsigned channels, const work_t *restrict arr, len_t len,
                uint8_t *restrict buf, len_t buflen, bool verbose)
{
    const unsigned bytes = lodec_format_bytes(format);
    const len_t required = lodec_enc_bound(format, len);
    if ((false == format_initialized(format)) || (0 > required) || (required > buflen))
    {
        return -1;
    }

    if ((0u == channels) || (0u != ((size_t)len % channels)))
    {
        return -1;
    }

    if ((0 < len) && ((NULL == arr) || (NULL == buf)))
    {
        return -1;
    }

    if ((false == verbose) || format_is_stateful(format))
    {
        switch (format)
        {
            case LODEC_FORMAT_LNS8:
#if LODEC_ENABLE_LNS8
                lns8_encode(arr, buf, len);
                return required;
#else
                return -1;
#endif

            case LODEC_FORMAT_LNSF8:
#if LODEC_ENABLE_LNSF8
                lnsf8_encode(arr, buf, len);
                return required;
#else
                return -1;
#endif

            case LODEC_FORMAT_DLNS8:
#if LODEC_ENABLE_DLNS8
                dlns8_encode(arr, buf, len, channels);
                if (verbose)
                {
                    print_encoded_bytes(arr, buf, len);
                }
                return required;
#else
                return -1;
#endif

            case LODEC_FORMAT_DLNSF8:
#if LODEC_ENABLE_DLNSF8
                dlnsf8_encode(arr, buf, len, channels);
                if (verbose)
                {
                    print_encoded_bytes(arr, buf, len);
                }
                return required;
#else
                return -1;
#endif

            case LODEC_FORMAT_ADLNS8:
#if LODEC_ENABLE_ADLNS8
            {
                if (ADLNS8_MAX_CHANNELS < channels)
                {
                    return -1;
                }

                const len_t written = (len_t)adlns8_encode(arr, buf, len, channels);
                if (verbose)
                {
                    print_adlns8(arr, buf, written, false);
                }
                return written;
            }
#else
                return -1;
#endif

            case LODEC_FORMAT_ADLNS5_B32:
            case LODEC_FORMAT_ADLNS6_B16:
            case LODEC_FORMAT_ADLNS6_B32:
            case LODEC_FORMAT_ADLNS8_B32:
#if LODEC_ENABLE_ADLNS_SCALED
            {
                const adlns_layout_t layout = adlns_scaled_layout(format);
                const size_t frames = (size_t)len / channels;
                if (0u != (frames % layout.samples))
                {
                    return -1;
                }

                if (false ==
                    adlns_scaled_encode(arr, buf, frames / layout.samples, channels, layout))
                {
                    return -1;
                }

                if (verbose)
                {
                    print_adlns_scaled(arr, buf, len, channels, layout, false);
                }
                return required;
            }
#else
                return -1;
#endif

            case LODEC_FORMAT_LNS16:
#if LODEC_ENABLE_LNS16
                lns16_encode(arr, buf, len);
                return required;
#else
                return -1;
#endif
        }

        return -1;
    }

    for (len_t i = 0; i < len; ++i)
    {
        const uint32_t encoded = from_linear(format, arr[i]);
        const size_t offset = (size_t)i * (size_t)bytes;
        store_little_endian(&buf[offset], encoded, bytes);

        print_encoded(arr[i], encoded);
    }

    return required;
}

#if LODEC_ENABLE_ADLNS8 || defined(DOXYGEN)
/**
 * Decode an ADLNS8 block after checking the lodec_dec() arguments.
 *
 * @param channels Channel count used for encoding.
 * @param arr Destination PCM sample array.
 * @param arrlen Capacity of @p arr in samples.
 * @param buf ADLNS8 block.
 * @param buflen Number of bytes in @p buf.
 * @param verbose Whether to print each sample conversion.
 * @return Number of decoded samples, or -1 on failure.
 */
static len_t decode_adlns8(unsigned channels, work_t *restrict arr, len_t arrlen,
                           const uint8_t *restrict buf, len_t buflen, bool verbose)
{
    if ((0u == channels) || (ADLNS8_MAX_CHANNELS < channels) || (0 > arrlen) || (0 > buflen))
    {
        return -1;
    }

    if ((0 < buflen) && ((NULL == arr) || (NULL == buf)))
    {
        return -1;
    }

    const len_t len = adlns8_decode(arr, arrlen, buf, buflen, channels);
    if (verbose && (0 < len))
    {
        print_adlns8(arr, buf, buflen, true);
    }

    return len;
}
#endif

#if LODEC_ENABLE_ADLNS_SCALED || defined(DOXYGEN)
/**
 * Decode scaled ADLNS blocks after checking the lodec_dec() arguments.
 *
 * @param layout Block layout.
 * @param channels Channel count used for encoding.
 * @param arr Destination PCM sample array.
 * @param arrlen Capacity of @p arr in samples.
 * @param buf Source blocks.
 * @param buflen Number of bytes in @p buf.
 * @param verbose Whether to print each sample conversion.
 * @return Number of decoded samples, or -1 on failure.
 */
static len_t decode_adlns_scaled(adlns_layout_t layout, unsigned channels, work_t *restrict arr,
                                 len_t arrlen, const uint8_t *restrict buf, len_t buflen,
                                 bool verbose)
{
    if ((0u == channels) || (0 > arrlen) || (0 > buflen))
    {
        return -1;
    }

    const size_t frame_bytes = adlns_scaled_block_bytes(layout) * channels;
    const size_t blocks = (size_t)buflen / frame_bytes;
    const size_t len = blocks * channels * layout.samples;
    if ((0u != ((size_t)buflen % frame_bytes)) || ((size_t)arrlen < len))
    {
        return -1;
    }

    if ((0u < len) && ((NULL == arr) || (NULL == buf)))
    {
        return -1;
    }

    if (false == adlns_scaled_decode(arr, buf, blocks, channels, layout))
    {
        return -1;
    }

    if (verbose)
    {
        print_adlns_scaled(arr, buf, (len_t)len, channels, layout, true);
    }

    return (len_t)len;
}
#endif

len_t lodec_dec(lodec_format_t format, unsigned channels, work_t *restrict arr, len_t arrlen,
                const uint8_t *restrict buf, len_t buflen, bool verbose)
{
#if LODEC_ENABLE_ADLNS8
    if (LODEC_FORMAT_ADLNS8 == format)
    {
        return decode_adlns8(channels, arr, arrlen, buf, buflen, verbose);
    }
#endif

#if LODEC_ENABLE_ADLNS_SCALED
    const adlns_layout_t layout = adlns_scaled_layout(format);
    if (0u != layout.bits)
    {
        return decode_adlns_scaled(layout, channels, arr, arrlen, buf, buflen, verbose);
    }
#endif

    const unsigned bytes = lodec_format_bytes(format);
    if ((false == format_initialized(format)) || (0u == bytes) || (0 > arrlen) || (0 > buflen))
    {
        return -1;
    }

    if (0 != (buflen % (len_t)bytes))
    {
        return -1;
    }

    const len_t len = buflen / (len_t)bytes;
    if (arrlen < len)
    {
        return -1;
    }

    if ((0u == channels) || (0u != ((size_t)len % channels)))
    {
        return -1;
    }

    if ((0 < len) && ((NULL == arr) || (NULL == buf)))
    {
        return -1;
    }

    if ((false == verbose) || format_is_stateful(format))
    {
        switch (format)
        {
            case LODEC_FORMAT_LNS8:
#if LODEC_ENABLE_LNS8
                lns8_decode(arr, buf, len);
                return len;
#else
                return -1;
#endif

            case LODEC_FORMAT_LNSF8:
#if LODEC_ENABLE_LNSF8
                lnsf8_decode(arr, buf, len);
                return len;
#else
                return -1;
#endif

            case LODEC_FORMAT_DLNS8:
#if LODEC_ENABLE_DLNS8
                dlns8_decode(arr, buf, len, channels);
                if (verbose)
                {
                    print_decoded_bytes(arr, buf, len);
                }
                return len;
#else
                return -1;
#endif

            case LODEC_FORMAT_DLNSF8:
#if LODEC_ENABLE_DLNSF8
                dlnsf8_decode(arr, buf, len, channels);
                if (verbose)
                {
                    print_decoded_bytes(arr, buf, len);
                }
                return len;
#else
                return -1;
#endif

            case LODEC_FORMAT_ADLNS8:
            case LODEC_FORMAT_ADLNS5_B32:
            case LODEC_FORMAT_ADLNS6_B16:
            case LODEC_FORMAT_ADLNS6_B32:
            case LODEC_FORMAT_ADLNS8_B32:
                /* Handled above. */
                return -1;

            case LODEC_FORMAT_LNS16:
#if LODEC_ENABLE_LNS16
                lns16_decode(arr, buf, len);
                return len;
#else
                return -1;
#endif
        }

        return -1;
    }

    for (len_t i = 0; i < len; ++i)
    {
        const size_t offset = (size_t)i * (size_t)bytes;
        const uint32_t encoded = load_little_endian(&buf[offset], bytes);
        int32_t decoded = to_linear(format, encoded);

        if (INT16_MAX < decoded)
        {
            decoded = INT16_MAX;
        }
        else if (INT16_MIN > decoded)
        {
            decoded = INT16_MIN;
        }

        arr[i] = (work_t)decoded;

        print_decoded(encoded, decoded);
    }

    return len;
}

bool lodec_init(lodec_format_t format)
{
    switch (format)
    {
        case LODEC_FORMAT_LNS8:
            return 0 != LODEC_ENABLE_LNS8;

        case LODEC_FORMAT_LNSF8:
#if LODEC_ENABLE_LNSF8
            lnsf8_initialized = lnsf8_init();
            return lnsf8_initialized;
#else
            return false;
#endif

        case LODEC_FORMAT_DLNSF8:
#if LODEC_ENABLE_DLNSF8
            dlnsf8_initialized = dlnsf8_init();
            return dlnsf8_initialized;
#else
            return false;
#endif

        case LODEC_FORMAT_DLNS8:
            return 0 != LODEC_ENABLE_DLNS8;

        case LODEC_FORMAT_ADLNS8:
            return 0 != LODEC_ENABLE_ADLNS8;

        case LODEC_FORMAT_ADLNS5_B32:
        case LODEC_FORMAT_ADLNS6_B16:
        case LODEC_FORMAT_ADLNS6_B32:
        case LODEC_FORMAT_ADLNS8_B32:
            return 0 != LODEC_ENABLE_ADLNS_SCALED;

        case LODEC_FORMAT_LNS16:
            return 0 != LODEC_ENABLE_LNS16;
    }

    return false;
}
