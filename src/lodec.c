#include "lodec.h"

#include <math.h>
#include <stdio.h>

/** Canonical LNS16 representation of zero. */
#define LNS16_ZERO UINT16_C(0x0000)

/** Reserved negative-zero representation, decoded as zero. */
#define LNS16_RESERVED_NEG_ZERO UINT16_C(0x8000)

/** Bit mask selecting the sign bit of an LNS16 value. */
#define LNS16_SIGN_MASK UINT16_C(0x8000)

/** Bit mask selecting the stored exponent of an LNS16 value. */
#define LNS16_EXPONENT_MASK UINT16_C(0x7fff)

/** Binary shift defining the LNS base as 1 + 2^-11. */
#define LNS16_BASE_SHIFT 11u

/** Largest unbiased exponent accepted by the LNS16 encoder. */
#define LNS16_MAX_EXPONENT UINT16_C(32766)

/** Largest biased exponent representable in the LNS16 exponent field. */
#define LNS16_MAX_STORED_EXPONENT UINT16_C(32767)

/** Number of high normalized-mantissa bits used as the logarithm LUT index. */
#define LNS16_MANTISSA_LUT_BITS 8u

/**
 * The normalized mantissa fraction has 31 bits.
 * Eight upper bits are used as the LUT index.
 */
#define LNS16_MANTISSA_INDEX_SHIFT (31u - LNS16_MANTISSA_LUT_BITS)

/**
 * Rounding bias before shifting the normalized fraction
 * to an 8-bit LUT index.
 */
#define LNS16_MANTISSA_ROUND_BIAS (UINT32_C(1) << (LNS16_MANTISSA_INDEX_SHIFT - 1u))

/** Number of entries in the integer binary-logarithm LUT. */
#define LNS16_LOG2_K_LUT_SIZE 32u

/** Number of equal segments used to quantize a normalized mantissa. */
#define LNS16_MANTISSA_SEGMENTS (1u << LNS16_MANTISSA_LUT_BITS)

/** Number of entries in the mantissa logarithm LUT, including the 2.0 endpoint. */
#define LNS16_MANTISSA_LUT_SIZE (LNS16_MANTISSA_SEGMENTS + 1u)

/** Number of low exponent bits assigned to the fractional part. */
#define LNS16_FRACTION_BITS 11u

/** Bit mask selecting the fractional part of an unbiased exponent. */
#define LNS16_FRACTION_MASK UINT16_C(0x07ff)

/** Number of entries in the integer exponent reconstruction LUT. */
#define LNS16_EXP_LUT_SIZE 16u

/**
 * LUT values use Q22.10 fixed-point format.
 *
 * Q10 is the largest fractional precision that allows exp(15)
 * to fit into uint32_t.
 */
#define LNS16_EXP_LUT_Q 10u

/** Scale factor for values stored in Q22.10 or Q2.10 format. */
#define LNS16_EXP_LUT_SCALE (UINT32_C(1) << LNS16_EXP_LUT_Q)

/** Rounding bias used when converting a Q10 value to an integer. */
#define LNS16_EXP_LUT_ROUND (UINT64_C(1) << (LNS16_EXP_LUT_Q - 1u))

/**
 * Reconstructs the fractional part of the exponent exactly as
 * b^fractional_part (one entry per representable fractional_part),
 * replacing the old first-order 1 + x approximation on decode.
 *
 * Values are Q2.10 fixed-point in the range [1024, 2781]
 * (b^0 = 1.0 .. b^2047 ~= 2.716), so they fit uint16_t with headroom.
 */
#define LNS16_EXP_FRACTION_LUT_SIZE (1u << LNS16_FRACTION_BITS)

/**
 * The decode magnitude is base_q10 (Q.10) * frac_q10 (Q.10), a Q.20
 * product that is rounded straight down to an integer magnitude.
 */
#define LNS16_EXP_PRODUCT_Q (LNS16_EXP_LUT_Q + LNS16_EXP_LUT_Q)

/** Rounding bias used when converting the Q20 exponent product to an integer. */
#define LNS16_EXP_PRODUCT_ROUND (UINT64_C(1) << (LNS16_EXP_PRODUCT_Q - 1u))

/** Integer binary-logarithm contribution for each possible magnitude MSB. */
static uint16_t lns16_log2_k_lut[LNS16_LOG2_K_LUT_SIZE];

/** Logarithm contribution for each quantized normalized mantissa. */
static uint16_t lns16_log_mantissa_lut[LNS16_MANTISSA_LUT_SIZE];

/** Q22.10 reconstruction factor for each integer exponent part. */
static uint32_t lns16_exp_integer_lut[LNS16_EXP_LUT_SIZE];

/** Q2.10 reconstruction factor for each fractional exponent part. */
static uint16_t lns16_exp_fraction_lut[LNS16_EXP_FRACTION_LUT_SIZE];

/**
 * Rounds a non-negative double to the nearest integer.
 * Exact half-way cases are rounded upward.
 *
 * @param value Non-negative value to round.
 * @return The nearest unsigned integer.
 */
static uint32_t lns16_round_positive(double value)
{
    return (uint32_t)floor(value + 0.5);
}

/**
 * Generates all LNS conversion tables.
 *
 * This function uses floating-point arithmetic, but it only needs to be
 * called once during initialization. Runtime integer-to-LNS conversion
 * does not use floating-point operations.
 */
static void lns16_init_luts(void)
{
    /*
     * ln(1 + 2^-11) is evaluated with log1p() to avoid precision loss
     * caused by adding a small value to 1.0 before taking the logarithm.
     */
    const double base_increment = ldexp(1.0, -(int)LNS16_BASE_SHIFT);
    const double log_base = log1p(base_increment);

    const double log2_in_lns_units = log(2.0) / log_base;

    /*
     * Generate:
     *
     *   LUT[K] = round(K * log_b(2))
     *
     * where:
     *
     *   b = 1 + 2^-11
     */
    for (unsigned k = 0u; k < LNS16_LOG2_K_LUT_SIZE; ++k)
    {
        const double value = (double)k * log2_in_lns_units;

        lns16_log2_k_lut[k] = (uint16_t)lns16_round_positive(value);
    }

    /*
     * Generate:
     *
     *   LUT[i] = round(log_b(1 + i/256))
     *
     * The extra entry at index 256 represents a mantissa value of 2.0.
     */
    for (unsigned i = 0u; i < LNS16_MANTISSA_LUT_SIZE; ++i)
    {
        const double fraction = (double)i / (double)LNS16_MANTISSA_SEGMENTS;

        const double log_mantissa = log1p(fraction) / log_base;

        lns16_log_mantissa_lut[i] = (uint16_t)lns16_round_positive(log_mantissa);
    }

    /*
     * Generates:
     *
     *   LUT[k] = round(b^(k * 2^11) * 2^10)
     *          = round(exp(k * 2^11 * log_base) * 2^10)
     *
     * The stored exponent E = integer_part * 2^11 + fractional_part, so
     * the integer part contributes b^(integer_part * 2^11). Using exp(k)
     * here would wrongly assume 2^11 * log_base == 1 (it is 0.99976),
     * biasing every octave; scale by log_base explicitly instead.
     *
     * Floating-point arithmetic is used only during initialization.
     */
    for (unsigned k = 0u; k < LNS16_EXP_LUT_SIZE; ++k)
    {
        const double exponent = (double)k * (double)(1u << LNS16_FRACTION_BITS) * log_base;
        const double scaled = exp(exponent) * (double)LNS16_EXP_LUT_SCALE;

        lns16_exp_integer_lut[k] = (uint32_t)lns16_round_positive(scaled);
    }

    /*
     * Generates:
     *
     *   LUT[i] = round(b^i * 2^10)
     *          = round(exp(i * log_base) * 2^10)
     *
     * This reconstructs b^fractional_part exactly across the whole
     * fractional interval, replacing the old 1 + x linear approximation.
     */
    for (unsigned i = 0u; i < LNS16_EXP_FRACTION_LUT_SIZE; ++i)
    {
        const double scaled = exp((double)i * log_base) * (double)LNS16_EXP_LUT_SCALE;

        lns16_exp_fraction_lut[i] = (uint16_t)lns16_round_positive(scaled);
    }
}

/**
 * Find the zero-based index of the most significant set bit.
 *
 * @param value Non-zero unsigned integer.
 * @return Index in the range 0 through 31.
 */
static inline unsigned lns16_msb_index_u32(uint32_t value)
{
#if defined(__GNUC__) || defined(__clang__)
    return 31u - (unsigned)__builtin_clz((unsigned)value);
#else
    unsigned index = 0u;

    while (value >>= 1u)
    {
        ++index;
    }

    return index;
#endif
}

#if 1
/**
 * Convert a signed integer sample to packed LNS16.
 *
 * @param x Signed linear-domain sample.
 * @return Packed LNS16 representation of @p x.
 */
static inline lns_t int32_to_lns16_fast(int32_t x)
{
    if (x == 0)
    {
        return LNS16_ZERO;
    }

    const uint16_t sign = (uint16_t)((x < 0) ? LNS16_SIGN_MASK : UINT16_C(0));

    /*
     * Unsigned subtraction computes the absolute value safely,
     * including for INT32_MIN.
     */
    const uint32_t magnitude = (x < 0) ? (UINT32_C(0) - (uint32_t)x) : (uint32_t)x;

    const unsigned k = lns16_msb_index_u32(magnitude);

    /*
     * Normalize the magnitude to Q1.31.
     * Bit 31 contains the implicit leading one.
     */
    const uint32_t normalized = magnitude << (31u - k);
    const uint32_t fraction_q31 = normalized - UINT32_C(0x80000000);

    /*
     * Round the normalized mantissa to the nearest 1/256 bucket.
     */
    const unsigned mantissa_index = (unsigned)((fraction_q31 + (UINT32_C(1) << 22)) >> 23);

    uint32_t exponent =
        (uint32_t)lns16_log2_k_lut[k] + (uint32_t)lns16_log_mantissa_lut[mantissa_index];

    if (exponent > LNS16_MAX_EXPONENT)
    {
        exponent = LNS16_MAX_EXPONENT;
    }

    const uint16_t stored_exponent = (uint16_t)(exponent + 1u);

    return (lns_t)(sign | stored_exponent);
}

/**
 * Converts packed signed LNS16 back to int32_t.
 *
 *   E = integer_part * 2^11 + fractional_part
 *
 *   magnitude = b^E
 *             = b^(integer_part * 2^11) * b^fractional_part
 *
 * Both factors are read from precomputed LUTs (no runtime exp), so the
 * fractional part is reconstructed exactly rather than via the old
 * first-order 1 + x approximation.
 *
 * Runtime operations:
 *
 *   - two LUT reads
 *   - one 32 x 12-bit multiplication
 *   - one round + shift
 *   - conditional sign application
 *
 * @param value Packed LNS16 sample.
 * @return Reconstructed signed linear-domain sample.
 */
static inline int32_t lns16_to_int32_fast(lns_t value)
{
    const uint16_t stored_exponent = (uint16_t)(value & LNS16_EXPONENT_MASK);

    /*
     * Both 0x0000 and reserved 0x8000 decode as zero.
     */
    if (stored_exponent == 0u)
    {
        return 0;
    }

    /*
     * The packed format stores E + 1.
     */
    const uint16_t exponent = (uint16_t)(stored_exponent - 1u);

    const unsigned integer_part = (unsigned)(exponent >> LNS16_FRACTION_BITS);

    const uint32_t fractional_part = (uint32_t)(exponent & LNS16_FRACTION_MASK);

    /*
     * base = b^(integer_part * 2^11), Q22.10
     * frac = b^fractional_part,       Q2.10
     */
    const uint32_t base_q10 = lns16_exp_integer_lut[integer_part];
    const uint32_t frac_q10 = lns16_exp_fraction_lut[fractional_part];

    /*
     * Q.10 * Q.10 = Q.20 product; round once to an integer magnitude.
     * The product needs up to 44 bits, so it must stay 64-bit.
     */
    const uint64_t product_q20 = (uint64_t)base_q10 * (uint64_t)frac_q10;
    const int32_t magnitude =
        (int32_t)((product_q20 + LNS16_EXP_PRODUCT_ROUND) >> LNS16_EXP_PRODUCT_Q);

    /*
     * Apply the sign without a branch.
     */
    const int32_t sign_mask = -(int32_t)((uint32_t)value >> 15u);

    return (magnitude ^ sign_mask) - sign_mask;
}
#endif

len_t lodec_enc(work_t *arr, len_t len, uint8_t *buf, len_t buflen, bool verbose)
{
    if (buflen < (len * (len_t)sizeof(lns_t)))
    {
        return -1;
    }

    lns_t *out = (lns_t *)buf;

    for (len_t i = 0; i < len; ++i)
    {
        out[i] = int32_to_lns16_fast(arr[i]);

        if (true == verbose)
        {
            printf("in: %-6d out: %-6d\n", arr[i], out[i]);
        }
    }

    return len * (len_t)sizeof(lns_t);
}

len_t lodec_dec(work_t *arr, len_t arrlen, uint8_t *buf, len_t buflen, bool verbose)
{
    len_t len = buflen / (len_t)sizeof(lns_t);

    if (arrlen < len)
    {
        return -1;
    }

    lns_t *in = (lns_t *)buf;

    for (len_t i = 0; i < len; ++i)
    {
        /*
         * The corrected decode can reach the true magnitude, which may
         * exceed the int16_t range at full scale; saturate rather than
         * let the narrowing cast wrap.
         */
        int32_t decoded = lns16_to_int32_fast(in[i]);
        if (INT16_MAX < decoded)
        {
            decoded = INT16_MAX;
        }
        else if (INT16_MIN > decoded)
        {
            decoded = INT16_MIN;
        }

        arr[i] = (work_t)decoded;

        if (true == verbose)
        {
            printf("%-6d %-6d\n", in[i], arr[i]);
        }
    }

    return len;
}

bool lodec_init(void)
{
    lns16_init_luts();
    return true;
}
