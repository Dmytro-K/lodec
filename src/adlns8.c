#include "adlns8.h"

#include <stdlib.h>

#include "dpcm.h"
#include "lodec_config.h"

#if LODEC_ENABLE_ADLNS8 || defined(DOXYGEN)

/*
 * A prediction error is stored as a sign and a level number. Levels up to
 * 2^ADLNS8_BASE_SHIFT are the integers themselves. Above that, every level is
 * 1 + 2^-ADLNS8_BASE_SHIFT times the previous one, so no two levels coincide.
 *
 * Small level numbers fit in the seven bits after the sign. The largest
 * ADLNS8_PREFIXES values of these bits are prefixes: each of them is followed
 * by four more bits.
 *
 * The channel difference of joint stereo has only a sign and a three-bit code.
 * Its magnitudes are pure powers, 2^k * (1 + 2^-k)^n with k = ADLNS8_BASE_SHIFT,
 * and n may be negative. The code is added to a scale in the exponent:
 *
 *     n = step * (scale + 3 * code) + constant,  step = 2^(k - 3)
 *
 * so neighboring codes differ about 1.42 to 1.45 times. Every code also moves
 * the scale, which lets it follow the signal without extra data.
 */

/** Bit mask selecting the sign bit of a packed prediction error. */
#define ADLNS8_SIGN_MASK UINT32_C(0x80)

/** Bit mask selecting the level number or prefix of a packed prediction error. */
#define ADLNS8_LEVEL_MASK UINT32_C(0x7f)

/** Largest level number that is equal to its magnitude. */
#define ADLNS8_LINEAR (1u << ADLNS8_BASE_SHIFT)

/**
 * Number of logarithmic levels. One octave needs less than `3/4 * 2^shift` of
 * them, and `16 - shift` octaves reach the largest prediction error.
 */
#define ADLNS8_EXPONENTS ((16u - ADLNS8_BASE_SHIFT) * (3u << (ADLNS8_BASE_SHIFT - 2u)))

/** Largest level number. */
#define ADLNS8_MAX_LEVEL (ADLNS8_LINEAR + ADLNS8_EXPONENTS)

/** Number of seven-bit values followed by a four-bit extension. */
#define ADLNS8_PREFIXES ((128u > ADLNS8_MAX_LEVEL) ? 0u : ((ADLNS8_MAX_LEVEL - 128u + 15u) / 15u))

/** Number of level numbers stored without an extension. */
#define ADLNS8_DIRECT (128u - ADLNS8_PREFIXES)

/** Number of exponent steps between two table entries. */
#define ADLNS8_STEPS 8u

/** Number of negative exponents that reach magnitudes rounded to zero. */
#define ADLNS8_LOW_EXPONENTS ((ADLNS8_BASE_SHIFT + 1u) * (3u << (ADLNS8_BASE_SHIFT - 2u)))

/** Table index of the exponent zero; only joint stereo needs negative exponents. */
#if (1 < ADLNS8_MAX_CHANNELS) || defined(DOXYGEN)
#define ADLNS8_LUT_ZERO ((ADLNS8_LOW_EXPONENTS + ADLNS8_STEPS - 1u) / ADLNS8_STEPS)
#else
#define ADLNS8_LUT_ZERO 0u
#endif

/** Number of table entries. */
#define ADLNS8_LUT_SIZE (ADLNS8_LUT_ZERO + (ADLNS8_EXPONENTS / ADLNS8_STEPS) + 1u)

/** First step of the binary search in the table. */
#define ADLNS8_LUT_SEARCH ((64u < ADLNS8_LUT_SIZE) ? 64u : ((32u < ADLNS8_LUT_SIZE) ? 32u : 16u))

/** Fractional bits of the Q17.15 table magnitudes. */
#define ADLNS8_Q 15u

/** Additional fractional bits used while generating the table. */
#define ADLNS8_GUARD_BITS 25u

#if (1 < ADLNS8_MAX_CHANNELS) || defined(DOXYGEN)
/** Largest magnitude of a difference code, limited to keep Q17.15 in 32 bits. */
#define ADLNS8_JOINT_MAX_MAGNITUDE UINT32_C(65535)

/** Bit mask selecting the sign of a difference code. */
#define ADLNS8_JOINT_SIGN_MASK 8u

/** Largest difference code without the sign. */
#define ADLNS8_JOINT_MAX_CODE 7u

/** Distance between two difference codes in scale units. */
#define ADLNS8_JOINT_STEP 3u

/** Shift converting scale units to exponents. */
#define ADLNS8_JOINT_SHIFT (ADLNS8_BASE_SHIFT - 3u)

/** Largest scale: 17 octaves of six units without the range of the codes. */
#define ADLNS8_JOINT_MAX_SCALE ((17 * 6) - (int32_t)(ADLNS8_JOINT_MAX_CODE * ADLNS8_JOINT_STEP))

/** Number of frames used to choose the first scale. */
#define ADLNS8_JOINT_START_FRAMES 16u

/** Distance from the first scale to the average error in scale units. */
#define ADLNS8_JOINT_START_OFFSET 10

/** Frames per unit of error energy that is always accepted: an RMS error of 0.5. */
#define ADLNS8_JOINT_FLOOR_DIVISOR 4u

/** Change of the scale after every difference code. */
static const int8_t joint_adapt[ADLNS8_JOINT_MAX_CODE + 1u] = {-1, -1, -1, -1, 0, 1, 3, 6};
#endif

/** Every eighth logarithmic magnitude in Q17.15; `ADLNS8_LUT_ZERO` is `ADLNS8_LINEAR`. */
static uint32_t level_lut[ADLNS8_LUT_SIZE];

/**
 * Multiply a Q17.15 magnitude by the exponent base.
 *
 * @param magnitude Q17.15 magnitude.
 * @return Magnitude of the next level.
 */
static inline uint32_t next_level(uint32_t magnitude)
{
    return magnitude + (magnitude >> ADLNS8_BASE_SHIFT);
}

/**
 * Find the logarithmic level closest to a magnitude.
 *
 * @param magnitude Magnitude from one through 65535.
 * @return Exponent, counted from the first table entry.
 */
static inline uint32_t find_exponent(uint32_t magnitude)
{
    const uint32_t target = magnitude << ADLNS8_Q;

    uint32_t index = 0u;
    for (uint32_t step = ADLNS8_LUT_SEARCH; 0u < step; step >>= 1u)
    {
        const uint32_t candidate = index + step;
        if ((ADLNS8_LUT_SIZE > candidate) && (level_lut[candidate] <= target))
        {
            index = candidate;
        }
    }

    uint32_t exponent = index * ADLNS8_STEPS;
    uint32_t level = level_lut[index];
    uint32_t next = next_level(level);
    while (next <= target)
    {
        ++exponent;
        level = next;
        next = next_level(level);
    }

    return ((target - level) < (next - target)) ? exponent : (exponent + 1u);
}

/**
 * Convert an exponent to the magnitude it represents.
 *
 * @param exponent Exponent, counted from the first table entry.
 * @return Rounded magnitude.
 */
static inline int32_t exponent_magnitude(uint32_t exponent)
{
    uint32_t level = level_lut[exponent / ADLNS8_STEPS];
    for (uint32_t step = exponent % ADLNS8_STEPS; 0u < step; --step)
    {
        level = next_level(level);
    }

    return (int32_t)((level + (UINT32_C(1) << (ADLNS8_Q - 1u))) >> ADLNS8_Q);
}

/**
 * Find the level closest to a prediction error.
 *
 * @param magnitude Magnitude of the prediction error, at most 65535.
 * @return Level number.
 */
static inline uint32_t quantize(uint32_t magnitude)
{
    return (ADLNS8_LINEAR >= magnitude)
               ? magnitude
               : (find_exponent(magnitude) - (ADLNS8_LUT_ZERO * ADLNS8_STEPS) + ADLNS8_LINEAR);
}

/**
 * Convert a level number to the magnitude it represents.
 *
 * @param number Level number, at most `ADLNS8_MAX_LEVEL`.
 * @return Magnitude of the prediction error.
 */
static inline int32_t dequantize(uint32_t number)
{
    return (ADLNS8_LINEAR >= number)
               ? (int32_t)number
               : exponent_magnitude(number - ADLNS8_LINEAR + (ADLNS8_LUT_ZERO * ADLNS8_STEPS));
}

#if (1 < ADLNS8_MAX_CHANNELS) || defined(DOXYGEN)
/**
 * Convert scale units to an exponent.
 *
 * @param units Scale, optionally with a code multiplied by `ADLNS8_JOINT_STEP`.
 * @return Exponent, counted from the first table entry.
 */
static inline uint32_t joint_exponent(uint32_t units)
{
    return (units << ADLNS8_JOINT_SHIFT) +
           ((ADLNS8_LUT_ZERO * ADLNS8_STEPS) - ADLNS8_LOW_EXPONENTS);
}

/**
 * Limit a value to a range.
 *
 * @param value Input value.
 * @param low Smallest result.
 * @param high Largest result.
 * @return Limited value.
 */
static inline int32_t clamp(int32_t value, int32_t low, int32_t high)
{
    return (low > value) ? low : ((high < value) ? high : value);
}

/** Decoder state of the channel difference. */
struct _joint_state
{
    /** Previous reconstructed difference. */
    int32_t previous;

    /** Current scale. */
    int32_t scale;
};

/** Decoder state of the channel difference. */
typedef struct _joint_state joint_state_t;

/**
 * Reconstruct the next channel difference and update the state.
 *
 * @param state Decoder state.
 * @param code Four-bit difference code.
 */
static inline void joint_decode_difference(joint_state_t *state, uint32_t code)
{
    const uint32_t number = code & ADLNS8_JOINT_MAX_CODE;
    const int32_t magnitude =
        exponent_magnitude(joint_exponent((uint32_t)state->scale + (number * ADLNS8_JOINT_STEP)));
    const int32_t error = (0u != (code & ADLNS8_JOINT_SIGN_MASK)) ? -magnitude : magnitude;

    state->previous = clamp(dpcm_predict(state->previous, ADLNS8_PREDICTOR_SHIFT) + error,
                            -UINT16_MAX, UINT16_MAX);
    state->scale = clamp(state->scale + joint_adapt[number], 0, ADLNS8_JOINT_MAX_SCALE);
}

/**
 * Encode one channel difference and update the state.
 *
 * @param state Decoder state.
 * @param difference Left sample minus right sample.
 * @return Four-bit difference code.
 */
static inline uint32_t joint_encode_difference(joint_state_t *state, int32_t difference)
{
    const int32_t error = difference - dpcm_predict(state->previous, ADLNS8_PREDICTOR_SHIFT);
    uint32_t magnitude = (uint32_t)abs(error);
    magnitude = (ADLNS8_JOINT_MAX_MAGNITUDE < magnitude) ? ADLNS8_JOINT_MAX_MAGNITUDE : magnitude;

    uint32_t number = 0u;
    if (0u < magnitude)
    {
        /* Round the distance to the scale to the nearest code. */
        const uint32_t step = ADLNS8_JOINT_STEP << ADLNS8_JOINT_SHIFT;
        const uint32_t exponent = find_exponent(magnitude) + (step / 2u);
        const uint32_t base = joint_exponent((uint32_t)state->scale);
        number = (base < exponent) ? ((exponent - base) / step) : 0u;
        number = (ADLNS8_JOINT_MAX_CODE < number) ? ADLNS8_JOINT_MAX_CODE : number;
    }

    const uint32_t code = ((0 > error) ? ADLNS8_JOINT_SIGN_MASK : 0u) | number;
    joint_decode_difference(state, code);
    return code;
}

/**
 * Choose the scale for the first difference code of a block.
 *
 * @param arr Input left and right PCM samples.
 * @param frames Number of frames in @p arr, at least one.
 * @return Scale.
 */
static int32_t joint_first_scale(const work_t *arr, size_t frames)
{
    const uint32_t count =
        (uint32_t)((ADLNS8_JOINT_START_FRAMES < (frames - 1u)) ? ADLNS8_JOINT_START_FRAMES
                                                               : (frames - 1u));
    if (0u == count)
    {
        return 0;
    }

    uint32_t sum = 0u;
    int32_t previous = (int32_t)arr[0] - arr[1];
    for (size_t frame = 1u; frame <= count; ++frame)
    {
        const int32_t difference = (int32_t)arr[frame * 2u] - arr[(frame * 2u) + 1u];
        sum += (uint32_t)abs(difference - dpcm_predict(previous, ADLNS8_PREDICTOR_SHIFT));
        previous = difference;
    }

    const uint32_t average = sum / count;
    if (0u == average)
    {
        return 0;
    }

    const uint32_t exponent = find_exponent(
        (ADLNS8_JOINT_MAX_MAGNITUDE < average) ? ADLNS8_JOINT_MAX_MAGNITUDE : average);
    const int32_t units =
        ((int32_t)exponent - (int32_t)joint_exponent(0u)) / (1 << ADLNS8_JOINT_SHIFT);
    return clamp(units - ADLNS8_JOINT_START_OFFSET, 0, ADLNS8_JOINT_MAX_SCALE);
}

/**
 * Convert a mean and a difference to a stereo frame.
 *
 * @param mean Mean of the channels, rounded down.
 * @param difference Left sample minus right sample.
 * @param frame Receives the left and right samples.
 */
static inline void joint_to_stereo(int32_t mean, int32_t difference, work_t *frame)
{
    const int32_t right = mean - (difference >> 1u);
    frame[0] = (work_t)clamp(right + difference, INT16_MIN, INT16_MAX);
    frame[1] = (work_t)clamp(right, INT16_MIN, INT16_MAX);
}

#endif

/**
 * Append a 4-bit unit to a block, low half of each byte first.
 *
 * @param buf Destination block.
 * @param position Position in 4-bit units, advanced by one.
 * @param nibble Value in the range 0 through 15.
 */
static inline void write_nibble(uint8_t *buf, size_t *position, uint32_t nibble)
{
    uint8_t *byte = &buf[*position / 2u];
    *byte = (uint8_t)((0u == (*position % 2u)) ? nibble : (*byte | (nibble << 4u)));
    ++*position;
}

/**
 * Read a 4-bit unit of a block.
 *
 * @param buf Source block.
 * @param position Position in 4-bit units.
 * @return Value in the range 0 through 15.
 */
static inline uint32_t read_nibble(const uint8_t *buf, size_t position)
{
    return ((uint32_t)buf[position / 2u] >> ((position % 2u) * 4u)) & 0xfu;
}

/**
 * Encode one sample and update the state of its channel.
 *
 * @param sample Input PCM sample.
 * @param previous Previous reconstructed sample, replaced with the new one.
 * @return Packed code in the adlns8_read() layout.
 */
static inline uint32_t encode_sample(int32_t sample, int32_t *previous)
{
    /* Track the decoder output, not the input, so quantization errors cannot accumulate. */
    const int32_t prediction = dpcm_predict(*previous, ADLNS8_PREDICTOR_SHIFT);
    const int32_t error = sample - prediction;
    const uint32_t number = quantize((uint32_t)abs(error));
    const int32_t magnitude = dequantize(number);
    *previous = dpcm_reconstruct(prediction, (0 > error) ? -magnitude : magnitude);

    const uint32_t sign = (0 > error) ? ADLNS8_SIGN_MASK : 0u;
    if (ADLNS8_DIRECT > number)
    {
        return sign | number;
    }

    const uint32_t extension = number - ADLNS8_DIRECT;
    return sign | (ADLNS8_DIRECT + (extension >> 4u)) | ((extension & 0xfu) << 8u);
}

/**
 * Decode one sample.
 *
 * @param code Packed code in the adlns8_read() layout.
 * @param previous Previous reconstructed sample of the channel.
 * @param sample Receives the reconstructed sample.
 * @return true on success, or false for an unknown level.
 */
static inline bool decode_sample(uint32_t code, int32_t previous, work_t *sample)
{
    uint32_t number = code & ADLNS8_LEVEL_MASK;
    if (ADLNS8_DIRECT <= number)
    {
        number = ADLNS8_DIRECT + ((number - ADLNS8_DIRECT) << 4u) + (code >> 8u);
    }

    if (ADLNS8_MAX_LEVEL < number)
    {
        return false;
    }

    const int32_t prediction = dpcm_predict(previous, ADLNS8_PREDICTOR_SHIFT);
    const int32_t magnitude = dequantize(number);
    const bool negative = 0u != (code & ADLNS8_SIGN_MASK);
    *sample = (work_t)dpcm_reconstruct(prediction, negative ? -magnitude : magnitude);
    return true;
}

/**
 * Return the size of a packed code.
 *
 * @param code Packed code in the adlns8_read() layout.
 * @return Two or three 4-bit units.
 */
static inline size_t code_nibbles(uint32_t code)
{
    return (ADLNS8_DIRECT <= (code & ADLNS8_LEVEL_MASK)) ? 3u : 2u;
}

/**
 * Append a packed code to a block.
 *
 * @param buf Destination block.
 * @param position Position in 4-bit units, advanced past the code.
 * @param code Packed code in the adlns8_read() layout.
 */
static inline void write_code(uint8_t *buf, size_t *position, uint32_t code)
{
    write_nibble(buf, position, code & 0xfu);
    write_nibble(buf, position, (code >> 4u) & 0xfu);
    if (3u == code_nibbles(code))
    {
        write_nibble(buf, position, code >> 8u);
    }
}

/**
 * Check that nothing but one zero 4-bit unit of padding follows the last code.
 *
 * @param buf Source block.
 * @param nibbles Size of the block in 4-bit units.
 * @param position Position after the last code.
 * @return true when the block ends correctly.
 */
static bool end_is_valid(const uint8_t *buf, size_t nibbles, size_t position)
{
    const size_t rest = nibbles - position;
    return (0u == rest) || ((1u == rest) && (0u == read_nibble(buf, position)));
}

/**
 * Store a sample as little-endian PCM16.
 *
 * @param buf Destination of two bytes.
 * @param sample PCM sample.
 */
static inline void write_pcm(uint8_t *buf, work_t sample)
{
    buf[0] = (uint8_t)sample;
    buf[1] = (uint8_t)((uint16_t)sample >> 8u);
}

/**
 * Read a little-endian PCM16 sample.
 *
 * @param buf Source of two bytes.
 * @return PCM sample.
 */
static inline work_t read_pcm(const uint8_t *buf)
{
    return (work_t)(uint16_t)((uint32_t)buf[0] | ((uint32_t)buf[1] << 8u));
}

void adlns8_init(void)
{
    const uint64_t zero = (uint64_t)ADLNS8_LINEAR << (ADLNS8_Q + ADLNS8_GUARD_BITS);

    uint64_t level = zero;
    for (uint32_t i = ADLNS8_LUT_ZERO; 0u < i; --i)
    {
        for (uint32_t step = 0u; step < ADLNS8_STEPS; ++step)
        {
            level = (level << ADLNS8_BASE_SHIFT) / (ADLNS8_LINEAR + 1u);
        }

        level_lut[i - 1u] =
            (uint32_t)((level + (UINT64_C(1) << (ADLNS8_GUARD_BITS - 1u))) >> ADLNS8_GUARD_BITS);
    }

    level = zero;
    for (uint32_t i = ADLNS8_LUT_ZERO; i < ADLNS8_LUT_SIZE; ++i)
    {
        level_lut[i] =
            (uint32_t)((level + (UINT64_C(1) << (ADLNS8_GUARD_BITS - 1u))) >> ADLNS8_GUARD_BITS);

        for (uint32_t step = 0u; step < ADLNS8_STEPS; ++step)
        {
            level += level >> ADLNS8_BASE_SHIFT;
        }
    }
}

size_t adlns8_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len,
                     unsigned channels)
{
    int32_t previous[ADLNS8_MAX_CHANNELS] = {0};
    size_t position = 0u;
    unsigned channel = 0u;

    for (len_t i = 0; i < len; ++i)
    {
        write_code(buf, &position, encode_sample(arr[i], &previous[channel]));

        ++channel;
        if (channels == channel)
        {
            channel = 0u;
        }
    }

    return (position + 1u) / 2u;
}

size_t adlns8_encode_frames(const work_t *restrict arr, size_t frames, unsigned channels,
                            uint8_t *restrict buf, size_t *bytes)
{
    const size_t capacity = *bytes * 2u;
    size_t position = (size_t)channels * 4u;
    *bytes = 0u;
    if ((0u == frames) || (capacity < position))
    {
        return 0u;
    }

    int32_t previous[ADLNS8_MAX_CHANNELS];
    for (unsigned channel = 0u; channel < channels; ++channel)
    {
        write_pcm(&buf[channel * 2u], arr[channel]);
        previous[channel] = arr[channel];
    }

    size_t frame = 1u;
    for (; frame < frames; ++frame)
    {
        /* Encode the whole frame before writing: only complete frames are stored. */
        uint32_t codes[ADLNS8_MAX_CHANNELS];
        size_t needed = 0u;
        for (unsigned channel = 0u; channel < channels; ++channel)
        {
            codes[channel] = encode_sample(arr[(frame * channels) + channel], &previous[channel]);
            needed += code_nibbles(codes[channel]);
        }

        if ((capacity - position) < needed)
        {
            break;
        }

        for (unsigned channel = 0u; channel < channels; ++channel)
        {
            write_code(buf, &position, codes[channel]);
        }
    }

    *bytes = (position + 1u) / 2u;
    return frame;
}

bool adlns8_read(const uint8_t *buf, size_t nibbles, size_t *position, uint32_t *code)
{
    if (2u > (nibbles - *position))
    {
        return false;
    }

    const uint32_t first = read_nibble(buf, *position) | (read_nibble(buf, *position + 1u) << 4u);
    if (ADLNS8_DIRECT > (first & ADLNS8_LEVEL_MASK))
    {
        *code = first;
        *position += 2u;
        return true;
    }

    if (3u > (nibbles - *position))
    {
        return false;
    }

    *code = first | (read_nibble(buf, *position + 2u) << 8u);
    *position += 3u;
    return true;
}

len_t adlns8_decode(work_t *restrict arr, len_t arrlen, const uint8_t *restrict buf, len_t buflen,
                    unsigned channels)
{
    const size_t nibbles = (size_t)buflen * 2u;
    size_t position = 0u;
    size_t count = 0u;
    uint32_t code = 0u;

    while (adlns8_read(buf, nibbles, &position, &code))
    {
        const int32_t previous = (channels > count) ? 0 : arr[count - channels];
        if (((size_t)arrlen <= count) || (false == decode_sample(code, previous, &arr[count])))
        {
            return -1;
        }

        ++count;
    }

    if ((false == end_is_valid(buf, nibbles, position)) || (0u != (count % channels)))
    {
        return -1;
    }

    return (len_t)count;
}

bool adlns8_decode_frames(work_t *restrict arr, size_t frames, unsigned channels,
                          const uint8_t *restrict buf, size_t bytes)
{
    const size_t nibbles = bytes * 2u;
    size_t position = (size_t)channels * 4u;
    if (nibbles < position)
    {
        return false;
    }

    for (unsigned channel = 0u; channel < channels; ++channel)
    {
        arr[channel] = read_pcm(&buf[channel * 2u]);
    }

    const size_t count = frames * channels;
    for (size_t i = channels; i < count; ++i)
    {
        uint32_t code = 0u;
        if ((false == adlns8_read(buf, nibbles, &position, &code)) ||
            (false == decode_sample(code, arr[i - channels], &arr[i])))
        {
            return false;
        }
    }

    return end_is_valid(buf, nibbles, position);
}

#if (1 < ADLNS8_MAX_CHANNELS) || defined(DOXYGEN)
/** Number of bytes before the codes of joint stereo: the first frame and the scale. */
#define ADLNS8_JOINT_HEADER_BYTES 5u

size_t adlns8_encode_joint(const work_t *restrict arr, size_t frames, uint8_t *restrict buf,
                           size_t *bytes, unsigned snr_bits)
{
    const size_t capacity = *bytes * 2u;
    size_t position = ADLNS8_JOINT_HEADER_BYTES * 2u;
    *bytes = 0u;
    if ((0u == frames) || (capacity < position))
    {
        return 0u;
    }

    joint_state_t state = {.previous = (int32_t)arr[0] - arr[1],
                           .scale = joint_first_scale(arr, frames)};
    int32_t mean = arr[1] + (state.previous >> 1u);

    write_pcm(&buf[0], arr[0]);
    write_pcm(&buf[2], arr[1]);
    buf[4] = (uint8_t)state.scale;

    uint64_t signal[2] = {0u};
    uint64_t noise[2] = {0u};
    size_t frame = 1u;
    for (; frame < frames; ++frame)
    {
        const work_t *input = &arr[frame * 2u];
        const int32_t difference = (int32_t)input[0] - input[1];
        const uint32_t code = encode_sample(input[1] + (difference >> 1u), &mean);
        const uint32_t difference_code = joint_encode_difference(&state, difference);

        if ((capacity - position) < (code_nibbles(code) + 1u))
        {
            break;
        }

        write_code(buf, &position, code);
        write_nibble(buf, &position, difference_code);

        work_t output[2];
        joint_to_stereo(mean, state.previous, output);
        for (unsigned channel = 0u; channel < 2u; ++channel)
        {
            const int64_t sample = input[channel];
            const int64_t error = sample - output[channel];
            signal[channel] += (uint64_t)(sample * sample);
            noise[channel] += (uint64_t)(error * error);
        }
    }

    /* An error near the rounding error of PCM16 is accepted at any signal level. */
    const uint64_t floor = frame / ADLNS8_JOINT_FLOOR_DIVISOR;
    if (((floor + (signal[0] >> snr_bits)) < noise[0]) ||
        ((floor + (signal[1] >> snr_bits)) < noise[1]))
    {
        return 0u;
    }

    *bytes = (position + 1u) / 2u;
    return frame;
}

bool adlns8_decode_joint(work_t *restrict arr, size_t frames, const uint8_t *restrict buf,
                         size_t bytes)
{
    const size_t nibbles = bytes * 2u;
    size_t position = ADLNS8_JOINT_HEADER_BYTES * 2u;
    if ((nibbles < position) || (ADLNS8_JOINT_MAX_SCALE < buf[4]))
    {
        return false;
    }

    arr[0] = read_pcm(&buf[0]);
    arr[1] = read_pcm(&buf[2]);
    joint_state_t state = {.previous = (int32_t)arr[0] - arr[1], .scale = buf[4]};
    work_t mean = (work_t)(arr[1] + (state.previous >> 1u));

    for (size_t frame = 1u; frame < frames; ++frame)
    {
        uint32_t code = 0u;
        if ((false == adlns8_read(buf, nibbles, &position, &code)) || (nibbles == position) ||
            (false == decode_sample(code, mean, &mean)))
        {
            return false;
        }

        joint_decode_difference(&state, read_nibble(buf, position));
        ++position;
        joint_to_stereo(mean, state.previous, &arr[frame * 2u]);
    }

    return end_is_valid(buf, nibbles, position);
}

#endif

#else

/** Keeps the inactive ADLNS8 translation unit valid. */
typedef int adlns8_inactive_translation_unit_t;

#endif
