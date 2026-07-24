#pragma once

#ifndef BASE_H
#define BASE_H

#include <stdint.h>

/** Signed type used for sample counts, buffer lengths, and function results. */
typedef int32_t len_t;

/** Signed 16-bit PCM sample used by the codec working buffers. */
typedef int16_t work_t;

/** Packed 16-bit logarithmic-number-system sample. */
typedef uint16_t lns_t;

#endif  // BASE_H
