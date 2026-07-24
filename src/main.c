#include <inttypes.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include <sndfile.h>

typedef int32_t len_t;
typedef int16_t work_t;
typedef uint16_t lns_t;
// typedef float lns_t;

work_t *wav_read(const char *file, len_t *size, SF_INFO *info)
{
    SNDFILE *in_file = sf_open(file, SFM_READ, info);
    if (NULL == in_file)
    {
        fprintf(stderr, "Failed to open '%s': %s\n", file, sf_strerror(NULL));
        return NULL;
    }
    
    const sf_count_t frame_count = info->frames;
    const sf_count_t sample_count = frame_count * info->channels;
    work_t *samples = malloc(sizeof(*samples) * (size_t)sample_count);
    if (NULL == samples)
    {
        fprintf(stderr, "Failed to allocate %" PRId64 " samples\n", sample_count);
        sf_close(in_file);
        return NULL;
    }
    
    const sf_count_t frames_read = sf_readf_short(in_file, samples, frame_count);
    if (frames_read != frame_count)
    {
        fprintf(stderr, "Short read from '%s': %s\n", file, sf_strerror(in_file));
        free(samples);
        sf_close(in_file);
        return NULL;
    }
    
    sf_close(in_file);
    
    work_t *work_samples = malloc(sizeof(work_t) * (size_t)sample_count);
    
    if (NULL == work_samples)
    {
        free(samples);
        return NULL;
    }
    
    for (sf_count_t i = 0; i < sample_count; ++i)
    {
        work_samples[i] = samples[i];
    }
    
    free(samples);
    
    *size = (len_t)sample_count;
    
    return work_samples;
}

bool wav_write(const char *file, work_t *work_samples, len_t len, SF_INFO *info)
{
    /* sf_open() resets info.frames to 0 in SFM_WRITE mode, so frame_count
     * (captured before this call) is the only reliable frame total. */
    SNDFILE *out_file = sf_open(file, SFM_WRITE, info);
    if (NULL == out_file)
    {
        fprintf(stderr, "Failed to open '%s': %s\n", file, sf_strerror(NULL));
        return false;
    }
    
    const sf_count_t frames_written = sf_writef_short(out_file, work_samples, len);
    if (frames_written != len)
    {
        fprintf(stderr, "Short write to '%s': %s\n", file, sf_strerror(out_file));
        sf_close(out_file);
        return false;
    }
    sf_close(out_file);
    
    return true;
}

#define LNS16_ZERO UINT16_C(0x0000)
#define LNS16_RESERVED_NEG_ZERO UINT16_C(0x8000)

#define LNS16_SIGN_MASK UINT16_C(0x8000)
#define LNS16_EXPONENT_MASK UINT16_C(0x7fff)

#define LNS16_BASE_SHIFT 11u
#define LNS16_MAX_EXPONENT UINT16_C(32766)
#define LNS16_MAX_STORED_EXPONENT UINT16_C(32767)

#define LNS16_MANTISSA_LUT_BITS 8u

/*
 * The normalized mantissa fraction has 31 bits.
 * Eight upper bits are used as the LUT index.
 */
#define LNS16_MANTISSA_INDEX_SHIFT (31u - LNS16_MANTISSA_LUT_BITS)

/*
 * Rounding bias before shifting the normalized fraction
 * to an 8-bit LUT index.
 */
#define LNS16_MANTISSA_ROUND_BIAS (UINT32_C(1) << (LNS16_MANTISSA_INDEX_SHIFT - 1u))

#define LNS16_LOG2_K_LUT_SIZE 32u

#define LNS16_MANTISSA_SEGMENTS (1u << LNS16_MANTISSA_LUT_BITS)
#define LNS16_MANTISSA_LUT_SIZE (LNS16_MANTISSA_SEGMENTS + 1u)

static uint16_t lns16_log2_k_lut[LNS16_LOG2_K_LUT_SIZE];
static uint16_t lns16_log_mantissa_lut[LNS16_MANTISSA_LUT_SIZE];

#define LNS16_FRACTION_BITS 11u
#define LNS16_FRACTION_MASK UINT16_C(0x07ff)

#define LNS16_EXP_LUT_SIZE 16u

/*
 * LUT values use Q22.10 fixed-point format.
 *
 * Q10 is the largest fractional precision that allows exp(15)
 * to fit into uint32_t.
 */
#define LNS16_EXP_LUT_Q 10u
#define LNS16_EXP_LUT_SCALE (UINT32_C(1) << LNS16_EXP_LUT_Q)
#define LNS16_EXP_LUT_ROUND (UINT64_C(1) << (LNS16_EXP_LUT_Q - 1u))

static uint32_t lns16_exp_integer_lut[LNS16_EXP_LUT_SIZE];

/*
 * Rounds a non-negative double to the nearest integer.
 * Exact half-way cases are rounded upward.
 */
static uint32_t lns16_round_positive(double value)
{
    return (uint32_t)floor(value + 0.5);
}

/*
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
     *      *   LUT[k] = round(exp(k) * 2^10)
     *      * Floating-point arithmetic is used only during initialization.
     */
    for (unsigned k = 0u; k < LNS16_EXP_LUT_SIZE; ++k)
    {
        const double scaled = exp((double)k) * (double)LNS16_EXP_LUT_SCALE;
        
        lns16_exp_integer_lut[k] = (uint32_t)floor(scaled + 0.5);
    }
}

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

/*
 * Converts packed signed LNS16 to int32_t using:
 *
 *   E = E_integer * 2048 + E_fraction
 *
 *   exp(E / 2048)
 *     = exp(E_integer) * exp(E_fraction / 2048)
 *
 *   exp(E_fraction / 2048)
 *     ~= 1 + E_fraction / 2048
 *
 * Runtime operations:
 *
 *   - one LUT read
 *   - one 32 x 11-bit multiplication
 *   - shifts and additions
 *   - conditional sign application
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
     * exp(integer_part), stored in Q22.10.
     */
    const uint32_t base_q10 = lns16_exp_integer_lut[integer_part];

    /*
     * Compute:
     *
     *   base * fractional_part / 2048
     *
     * The result remains in Q22.10.
     */
    const uint64_t correction_q10 =
        ((uint64_t)base_q10 * fractional_part + (UINT64_C(1) << (LNS16_FRACTION_BITS - 1u))) >>
        LNS16_FRACTION_BITS;

    /*
     * base * (1 + fractional_part / 2048)
     */
    const uint64_t magnitude_q10 = (uint64_t)base_q10 + correction_q10;

    /*
     * Convert Q22.10 to an integer with rounding.
     */
    const int32_t magnitude = (int32_t)((magnitude_q10 + LNS16_EXP_LUT_ROUND) >> LNS16_EXP_LUT_Q);

    /*
     * Apply the sign without a branch.
     */
    const int32_t sign_mask = -(int32_t)((uint32_t)value >> 15u);

    return (magnitude ^ sign_mask) - sign_mask;
}
#endif

// static const lns_t BASE = 1 + (1.0 / (1<<11));

len_t lodec_enc(work_t *arr, len_t len, uint8_t *buf, len_t buflen)
{
    if (buflen < (len * (len_t)sizeof(lns_t)))
    {
        return -1;
    }

    lns_t *out = (lns_t *)buf;

    for (len_t i = 0; i < len; ++i)
    {
        // arr[i] = arr[i] >> 16;
        out[i] = int32_to_lns16_fast(arr[i]);
        printf("in: %d out: %d\n", arr[i], out[i]);
    }
    
    // log(a, b) = log(a, e) / log(b. e)
    
            // lns_t b = logf(BASE);
    // printf("BASE: %f b: %f\n", BASE, b);
    
    // for (len_t i = 0; i < len; ++i)
    // {
    //     if (0 == arr[i])
    //     {
    //         out[i] = 0;
    //     }
    //     else
    //     {
    //         out[i] = logf(fabsf((float)arr[i])) / b;
    //         out[i] = copysignf(out[i], (float)arr[i]);
    //     }
    //     printf("in: %d out: %f\n", arr[i], out[i]);
    // }

    return len * (len_t)sizeof(lns_t);
}

len_t lodec_dec(work_t *arr, len_t arrlen, uint8_t *buf, len_t buflen)
{
    len_t len = buflen / (len_t)sizeof(lns_t);

    if (arrlen < len)
    {
        return -1;
    }
    
    printf("\ndec:\n");

    lns_t *in = (lns_t *)buf;

    for (len_t i = 0; i < len; ++i)
    {
        arr[i] = (work_t)lns16_to_int32_fast(in[i]);
        printf("%d %d\n", in[i], arr[i]);
    }
    
    // for (len_t i = 0; i < len; ++i)
    // {
    //     if (0 == in[i])
    //     {
    //         arr[i] = 0;
    //     }
    //     else
    //     {
    //         arr[i] = (work_t)copysignf(powf(BASE, fabsf(in[i])), in[i]);
    //     }
    //     printf("%f %d\n", in[i], arr[i]);
    // }

    return len;
}

int main(int argc, char *argv[])
{
    if (3 != argc)
    {
        fprintf(stderr, "Usage: %s <input.wav> <output.wav>\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *input_path = argv[1];
    const char *output_path = argv[2];
    
    lns16_init_luts();
    

    len_t size = 0;
    SF_INFO info = {0};
    work_t *samples = wav_read(input_path, &size, &info);
    if (NULL == samples)
    {
        return EXIT_FAILURE;
    }

    size_t buflen = (size_t)size * sizeof(lns_t);
    uint8_t *buf = malloc(buflen);

    len_t enc_len = lodec_enc(samples, size, buf, (len_t)buflen);
    
    work_t *out = malloc((size_t)size * sizeof(work_t));
    if (NULL == out)
    {
        free(samples);
        free(buf);
        return EXIT_FAILURE;
    }
    
    len_t dec_len = lodec_dec(out, size, buf, enc_len);

    bool write_res = wav_write(output_path, out, dec_len, &info);
    if (false == write_res)
    {
        free(samples);
        free(buf);
        free(out);
        return EXIT_FAILURE;
    }

    free(samples);
    free(buf);
    free(out);

    return EXIT_SUCCESS;
}
