#pragma once

#ifndef LNS16_H
#define LNS16_H

#include <stdbool.h>
#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_LNS16 || defined(DOXYGEN)

/**
 * Generate the lookup tables used by the LNS16 converter.
 *
 * @return true on success, or false if the configured base cannot be
 * represented safely by the lookup-table implementation.
 */
bool lns16_init(void);

/**
 * Convert a signed 16-bit linear sample to packed LNS16.
 *
 * @param value Signed linear PCM sample.
 * @return Packed LNS16 representation of @p value.
 */
lns16_t lns16_from_linear(work_t value);

/**
 * Convert a packed LNS16 sample to the signed linear domain.
 *
 * Values beyond the `int32_t` range are saturated.
 *
 * @param value Packed LNS16 sample.
 * @return Reconstructed signed linear value.
 */
int32_t lns16_to_linear(lns16_t value);

#endif

#endif  // LNS16_H
