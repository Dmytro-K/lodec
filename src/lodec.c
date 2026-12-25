#include "lodec.h"

#include <inttypes.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>

#include "lns16.h"
#include "lns8.h"
#include "lnsf8.h"

#if LODEC_ENABLE_LNS8 || defined(DOXYGEN)
/** Whether the LNS8 lookup tables initialized successfully. */
static bool lns8_initialized = false;
#endif

#if LODEC_ENABLE_LNSF8 || defined(DOXYGEN)
/** Whether the LNSF8 converter initialized successfully. */
static bool lnsf8_initialized = false;
#endif

#if LODEC_ENABLE_LNS16 || defined(DOXYGEN)
/** Whether the LNS16 lookup tables initialized successfully. */
static bool lns16_initialized = false;
#endif

/**
 * Check whether the requested format has initialized lookup tables.
 *
 * @param format Packed LNS format.
 * @return true when @p format is available and initialized.
 */
static bool format_initialized(lodec_format_t format)
{
    switch (format)
    {
        case LODEC_FORMAT_LNS8:
#if LODEC_ENABLE_LNS8
            return lns8_initialized;
#else
            return false;
#endif

        case LODEC_FORMAT_LNSF8:
#if LODEC_ENABLE_LNSF8
            return lnsf8_initialized;
#else
            return false;
#endif

        case LODEC_FORMAT_LNS16:
#if LODEC_ENABLE_LNS16
            return lns16_initialized;
#else
            return false;
#endif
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
static inline uint32_t from_linear(lodec_format_t format, work_t value)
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
static inline int32_t to_linear(lodec_format_t format, uint32_t value)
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

bool lodec_format_available(lodec_format_t format)
{
    switch (format)
    {
        case LODEC_FORMAT_LNS8:
            return 0 != LODEC_ENABLE_LNS8;

        case LODEC_FORMAT_LNSF8:
            return 0 != LODEC_ENABLE_LNSF8;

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

        case LODEC_FORMAT_LNS16:
            return LODEC_LNS16_BYTES;
    }

    return 0u;
}

len_t lodec_enc(lodec_format_t format, const work_t *restrict arr, len_t len,
                uint8_t *restrict buf, len_t buflen, bool verbose)
{
    const unsigned bytes = lodec_format_bytes(format);
    if ((false == format_initialized(format)) || (0u == bytes) || (0 > len) || (0 > buflen))
    {
        return -1;
    }

    if ((0 < len) && ((NULL == arr) || (NULL == buf)))
    {
        return -1;
    }

    if (INT32_MAX / (len_t)bytes < len)
    {
        return -1;
    }

    const len_t required = len * (len_t)bytes;
    if (required > buflen)
    {
        return -1;
    }

    if (false == verbose)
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

        printf("in: %-6" PRId32 " out: %-6" PRIu32 "\n", (int32_t)arr[i], encoded);
    }

    return required;
}

len_t lodec_dec(lodec_format_t format, work_t *restrict arr, len_t arrlen,
                const uint8_t *restrict buf, len_t buflen, bool verbose)
{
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

    if ((0 < len) && ((NULL == arr) || (NULL == buf)))
    {
        return -1;
    }

    if (false == verbose)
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

        printf("in: %-6" PRIu32 " out: %-6" PRId32 "\n", encoded, decoded);
    }

    return len;
}

bool lodec_init(lodec_format_t format)
{
    switch (format)
    {
        case LODEC_FORMAT_LNS8:
#if LODEC_ENABLE_LNS8
            lns8_initialized = lns8_init();
            return lns8_initialized;
#else
            return false;
#endif

        case LODEC_FORMAT_LNSF8:
#if LODEC_ENABLE_LNSF8
            lnsf8_initialized = lnsf8_init();
            return lnsf8_initialized;
#else
            return false;
#endif

        case LODEC_FORMAT_LNS16:
#if LODEC_ENABLE_LNS16
            lns16_initialized = lns16_init();
            return lns16_initialized;
#else
            return false;
#endif
    }

    return false;
}
