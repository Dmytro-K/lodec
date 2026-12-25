#include "lns8.h"

#include <limits.h>
#include <math.h>

#include "lodec_config.h"

#if LODEC_ENABLE_LNS8 || defined(DOXYGEN)

/** Canonical packed LNS8 representation of zero. */
#define LNS8_ZERO UINT8_C(0x00)

/** Bit mask selecting the sign bit of a packed LNS8 value. */
#define LNS8_SIGN_MASK UINT8_C(0x80)

/** Bit mask selecting the stored exponent of a packed LNS8 value. */
#define LNS8_EXPONENT_MASK UINT8_C(0x7f)

/** Largest unbiased exponent accepted by the LNS8 encoder. */
#define LNS8_MAX_EXPONENT UINT32_C(126)

/** Number of normalized-mantissa bits used as a logarithm LUT index. */
#define LNS8_MANTISSA_LUT_BITS 8u

/** Shift from a Q1.31 normalized mantissa to its LUT index. */
#define LNS8_MANTISSA_INDEX_SHIFT (31u - LNS8_MANTISSA_LUT_BITS)

/** Bias used to round a normalized mantissa to its nearest LUT index. */
#define LNS8_MANTISSA_ROUND_BIAS (UINT32_C(1) << (LNS8_MANTISSA_INDEX_SHIFT - 1u))

/** Number of MSB positions possible in a non-zero signed 16-bit magnitude. */
#define LNS8_LOG2_LUT_SIZE 16u

/** Number of equal intervals in the normalized-mantissa LUT. */
#define LNS8_MANTISSA_SEGMENTS (1u << LNS8_MANTISSA_LUT_BITS)

/** Mantissa LUT size, including the exact 2.0 endpoint. */
#define LNS8_MANTISSA_LUT_SIZE (LNS8_MANTISSA_SEGMENTS + 1u)

/** Number of entries in the direct stored-exponent decode LUT. */
#define LNS8_EXP_LUT_SIZE ((uint32_t)LNS8_EXPONENT_MASK + 1u)

/** Number of signed PCM16 magnitudes, including the magnitude of `INT16_MIN`. */
#define LNS8_LINEAR_MAGNITUDE_LUT_SIZE ((uint32_t)INT16_MAX + 2u)

/** Fractional-bit count used by the logarithm contribution LUTs. */
#define LNS8_LOG_LUT_Q 16u

/** Q16 scale used by the logarithm contribution LUTs. */
#define LNS8_LOG_LUT_SCALE (UINT64_C(1) << LNS8_LOG_LUT_Q)

/** Bias used for the single Q16-to-integer exponent rounding operation. */
#define LNS8_LOG_LUT_ROUND (UINT64_C(1) << (LNS8_LOG_LUT_Q - 1u))

/** Largest exactly representable unsigned-conversion boundary for double. */
#define LNS8_DOUBLE_UINT64_LIMIT 0x1p64

/** Q16 contribution of every possible signed-PCM magnitude MSB. */
static uint64_t log2_lut[LNS8_LOG2_LUT_SIZE];

/** Q16 contribution of every quantized normalized mantissa. */
static uint64_t log_mantissa_lut[LNS8_MANTISSA_LUT_SIZE];

/** Rounded linear magnitude for every stored LNS8 exponent, including zero. */
static uint32_t exp_lut[LNS8_EXP_LUT_SIZE];

/** Gather-friendly positive packed value for every signed PCM16 magnitude. */
static uint32_t linear_magnitude_lut[LNS8_LINEAR_MAGNITUDE_LUT_SIZE];

/**
 * Calculate the natural logarithm of the configured LNS8 base.
 *
 * @param log_base Receives `ln(1 + 2^-LNS8_BASE_SHIFT)`.
 * @return true when the configured base is finite and greater than one.
 */
static bool make_log_base(double *log_base)
{
    const double increment = ldexp(1.0, -(int)LNS8_BASE_SHIFT);
    const double value = log1p(increment);

    if ((false == isfinite(value)) || (0.0 >= value))
    {
        return false;
    }

    *log_base = value;
    return true;
}

/**
 * Round a non-negative floating-point value to an unsigned Q-table entry.
 *
 * @param value Non-negative value that is already scaled to the target Q format.
 * @param result Receives the rounded integer.
 * @return true when the conversion fits in `uint64_t`.
 */
static bool round_q(double value, uint64_t *result)
{
    if ((false == isfinite(value)) || (0.0 > value) || (LNS8_DOUBLE_UINT64_LIMIT <= value))
    {
        return false;
    }

    *result = (uint64_t)floor(value + 0.5);
    return true;
}

/**
 * Verify that every possible pair of Q16 contributions can be rounded safely.
 *
 * @return true when adding two table entries and the rounding bias cannot
 * overflow `uint64_t`.
 */
static bool log_luts_fit(void)
{
    for (unsigned k = 0u; k < LNS8_LOG2_LUT_SIZE; ++k)
    {
        if (UINT64_MAX - LNS8_LOG_LUT_ROUND < log2_lut[k])
        {
            return false;
        }

        const uint64_t remaining = UINT64_MAX - LNS8_LOG_LUT_ROUND - log2_lut[k];
        for (unsigned i = 0u; i < LNS8_MANTISSA_LUT_SIZE; ++i)
        {
            if (remaining < log_mantissa_lut[i])
            {
                return false;
            }
        }
    }

    return true;
}

/**
 * Find the zero-based index of the most significant set bit.
 *
 * @param value Non-zero unsigned integer.
 * @return Index in the range 0 through 31.
 */
static inline unsigned msb_index_u32(uint32_t value)
{
#if defined(__GNUC__) || defined(__clang__)
    const unsigned unsigned_bits = (unsigned)(sizeof(unsigned) * CHAR_BIT);
    return (unsigned_bits - 1u) - (unsigned)__builtin_clz((unsigned)value);
#else
    unsigned index = 0u;

    while (value >>= 1u)
    {
        ++index;
    }

    return index;
#endif
}

/**
 * Convert an unsigned PCM16 magnitude to a positive packed LNS8 value.
 *
 * @param magnitude Magnitude in the range zero through 32768.
 * @return Positive packed LNS8 value widened to `uint32_t`.
 */
static uint32_t encode_magnitude(uint32_t magnitude)
{
    if (0u == magnitude)
    {
        return LNS8_ZERO;
    }

    const unsigned k = msb_index_u32(magnitude);
    const uint32_t normalized = magnitude << (31u - k);
    const uint32_t fraction_q31 = normalized - UINT32_C(0x80000000);
    const unsigned mantissa_index =
        (unsigned)((fraction_q31 + LNS8_MANTISSA_ROUND_BIAS) >> LNS8_MANTISSA_INDEX_SHIFT);

    const uint64_t contribution = log2_lut[k] + log_mantissa_lut[mantissa_index];
    uint64_t exponent = (contribution + LNS8_LOG_LUT_ROUND) >> LNS8_LOG_LUT_Q;
    if (LNS8_MAX_EXPONENT < exponent)
    {
        exponent = LNS8_MAX_EXPONENT;
    }

    return (uint32_t)exponent + 1u;
}

bool lns8_init(void)
{
    double log_base = 0.0;
    if (false == make_log_base(&log_base))
    {
        return false;
    }

    const double log_scale = (double)LNS8_LOG_LUT_SCALE;
    const double log2_in_lns_units = log(2.0) / log_base;

    for (unsigned k = 0u; k < LNS8_LOG2_LUT_SIZE; ++k)
    {
        const double scaled = (double)k * log2_in_lns_units * log_scale;
        if (false == round_q(scaled, &log2_lut[k]))
        {
            return false;
        }
    }

    for (unsigned i = 0u; i < LNS8_MANTISSA_LUT_SIZE; ++i)
    {
        const double fraction = (double)i / (double)LNS8_MANTISSA_SEGMENTS;
        const double scaled = (log1p(fraction) / log_base) * log_scale;
        if (false == round_q(scaled, &log_mantissa_lut[i]))
        {
            return false;
        }
    }

    if (false == log_luts_fit())
    {
        return false;
    }

    const double max_linear = (double)INT32_MAX;
    const double log_max_linear = log(max_linear);

    exp_lut[0] = 0u;
    for (uint32_t exponent = 0u; exponent <= LNS8_MAX_EXPONENT; ++exponent)
    {
        const double log_magnitude = (double)exponent * log_base;
        if (log_max_linear <= log_magnitude)
        {
            exp_lut[exponent + 1u] = (uint32_t)INT32_MAX;
            continue;
        }

        const double magnitude = exp(log_magnitude);
        if ((false == isfinite(magnitude)) || (0.0 > magnitude))
        {
            return false;
        }

        const double rounded = floor(magnitude + 0.5);
        exp_lut[exponent + 1u] = (max_linear < rounded) ? (uint32_t)INT32_MAX : (uint32_t)rounded;
    }

    for (uint32_t magnitude = 0u; magnitude < LNS8_LINEAR_MAGNITUDE_LUT_SIZE; ++magnitude)
    {
        linear_magnitude_lut[magnitude] = encode_magnitude(magnitude);
    }

    return true;
}

lns8_t lns8_from_linear(work_t value)
{
    if (0 == value)
    {
        return LNS8_ZERO;
    }

    const uint8_t sign = (uint8_t)((0 > value) ? LNS8_SIGN_MASK : UINT8_C(0));
    const int32_t sample = (int32_t)value;
    const uint32_t magnitude = (0 > sample) ? (UINT32_C(0) - (uint32_t)sample) : (uint32_t)sample;
    return (lns8_t)(sign | (uint8_t)linear_magnitude_lut[magnitude]);
}

int32_t lns8_to_linear(lns8_t value)
{
    const uint8_t stored_exponent = (uint8_t)(value & LNS8_EXPONENT_MASK);
    if (0u == stored_exponent)
    {
        return 0;
    }

    const uint32_t magnitude = exp_lut[stored_exponent];
    if (0u != (value & LNS8_SIGN_MASK))
    {
        return -(int32_t)magnitude;
    }

    return (int32_t)magnitude;
}

void lns8_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len)
{
    for (len_t i = 0; i < len; ++i)
    {
        const int32_t sample = (int32_t)arr[i];
        const uint32_t magnitude =
            (0 > sample) ? (UINT32_C(0) - (uint32_t)sample) : (uint32_t)sample;
        const uint32_t sign = (0 > sample) ? LNS8_SIGN_MASK : 0u;
        buf[i] = (uint8_t)(linear_magnitude_lut[magnitude] | sign);
    }
}

void lns8_decode(work_t *restrict arr, const uint8_t *restrict buf, len_t len)
{
    for (len_t i = 0; i < len; ++i)
    {
        const uint8_t value = buf[i];
        const int32_t magnitude = (int32_t)exp_lut[value & LNS8_EXPONENT_MASK];
        const int32_t positive = (INT16_MAX < magnitude) ? INT16_MAX : magnitude;
        const int32_t negative = (-(int32_t)INT16_MIN < magnitude) ? INT16_MIN : -magnitude;
        arr[i] = (work_t)((0u != (value & LNS8_SIGN_MASK)) ? negative : positive);
    }
}

#else

/** Keeps the inactive LNS8 translation unit valid without allocating its LUTs. */
typedef int lns8_inactive_translation_unit_t;

#endif
