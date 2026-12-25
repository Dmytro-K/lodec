#include "lnsf8.h"

#include <math.h>

#include "lodec_config.h"

#if LODEC_ENABLE_LNSF8 || defined(DOXYGEN)

/** Bit mask selecting the sign bit of a packed LNSF8 value. */
#define LNSF8_SIGN_MASK UINT8_C(0x80)

/** Bit mask selecting the stored exponent of a packed LNSF8 value. */
#define LNSF8_EXPONENT_MASK UINT8_C(0x7f)

/** Largest unbiased exponent; stored exponent zero is reserved for silence. */
#define LNSF8_MAX_EXPONENT 126.0

/** Natural logarithm of `LNSF8_BASE`, set by `lnsf8_init()`. */
static double log_base;

bool lnsf8_init(void)
{
    log_base = log(LNSF8_BASE);
    return 0.0 < log_base;
}

lns8_t lnsf8_from_linear(work_t value)
{
    if (0 == value)
    {
        return 0u;
    }

    const double exponent = floor((log(fabs((double)value)) / log_base) + 0.5);
    const double clamped = fmin(exponent, LNSF8_MAX_EXPONENT);
    const uint8_t sign = (uint8_t)((0 > value) ? LNSF8_SIGN_MASK : UINT8_C(0));
    return (lns8_t)(sign | (uint8_t)(clamped + 1.0));
}

int32_t lnsf8_to_linear(lns8_t value)
{
    const int stored_exponent = value & LNSF8_EXPONENT_MASK;
    if (0 == stored_exponent)
    {
        return 0;
    }

    const double magnitude = floor(exp((double)(stored_exponent - 1) * log_base) + 0.5);
    const int32_t linear = (int32_t)fmin(magnitude, (double)INT32_MAX);
    return (0 != (value & LNSF8_SIGN_MASK)) ? -linear : linear;
}

void lnsf8_encode(const work_t *restrict arr, uint8_t *restrict buf, len_t len)
{
    for (len_t i = 0; i < len; ++i)
    {
        buf[i] = lnsf8_from_linear(arr[i]);
    }
}

void lnsf8_decode(work_t *restrict arr, const uint8_t *restrict buf, len_t len)
{
    for (len_t i = 0; i < len; ++i)
    {
        int32_t linear = lnsf8_to_linear(buf[i]);

        if (INT16_MAX < linear)
        {
            linear = INT16_MAX;
        }
        else if (INT16_MIN > linear)
        {
            linear = INT16_MIN;
        }

        arr[i] = (work_t)linear;
    }
}

#else

/** Keeps the inactive LNSF8 translation unit valid. */
typedef int lnsf8_inactive_translation_unit_t;

#endif
