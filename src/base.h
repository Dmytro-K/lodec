// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef BASE_H
#define BASE_H

#include <limits.h>
#include <stdint.h>

#include "lodec_config.h"

/** Signed type used for sample counts, buffer lengths, and function results. */
typedef int32_t len_t;

/** Signed 16-bit PCM sample used by the codec working buffers. */
typedef int16_t work_t;

/** Packed 8-bit logarithmic-number-system sample. */
typedef uint8_t lns8_t;

/** Packed 16-bit logarithmic-number-system sample. */
typedef uint16_t lns16_t;

static_assert(8 == CHAR_BIT, "lodec requires 8-bit bytes");
static_assert(LODEC_LNS8_BITS == (sizeof(lns8_t) * CHAR_BIT),
              "lns8_t must match the packed LNS8 format");
static_assert(LODEC_LNS16_BITS == (sizeof(lns16_t) * CHAR_BIT),
              "lns16_t must match the packed LNS16 format");

#endif  // BASE_H
