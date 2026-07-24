#pragma once

#ifndef LNS8_H
#define LNS8_H

#include <stdbool.h>
#include <stdint.h>

#include "base.h"

#if LODEC_ENABLE_LNS8 || defined(DOXYGEN)

/**
 * Generate the lookup tables used by the LNS8 converter.
 *
 * @return true on success, or false if the configured base cannot be
 * represented safely by the lookup-table implementation.
 */
bool lns8_init(void);

/**
 * Convert a signed 16-bit linear sample to packed LNS8.
 *
 * @param value Signed linear PCM sample.
 * @return Packed LNS8 representation of @p value.
 */
lns8_t lns8_from_linear(work_t value);

/**
 * Convert a packed LNS8 sample to the signed linear domain.
 *
 * Values beyond the `int32_t` range are saturated.
 *
 * @param value Packed LNS8 sample.
 * @return Reconstructed signed linear value.
 */
int32_t lns8_to_linear(lns8_t value);

#endif

#endif  // LNS8_H
