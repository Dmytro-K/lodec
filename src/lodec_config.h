#pragma once

#ifndef LODEC_CONFIG_H
#define LODEC_CONFIG_H

/** Whether the LNS8 implementation is included in the current build. */
#ifndef LODEC_ENABLE_LNS8
#define LODEC_ENABLE_LNS8 1
#endif

/** Whether the LNSF8 implementation is included in the current build. */
#ifndef LODEC_ENABLE_LNSF8
#define LODEC_ENABLE_LNSF8 1
#endif

/** Whether the LNS16 implementation is included in the current build. */
#ifndef LODEC_ENABLE_LNS16
#define LODEC_ENABLE_LNS16 1
#endif

/**
 * Binary shift of the dyadic anchor used by the LNS16 exponent base.
 *
 * The anchor is `1 + 2^-LNS16_BASE_SHIFT`. The effective base also applies the
 * rational power configured below.
 */
#ifndef LNS16_BASE_SHIFT
#define LNS16_BASE_SHIFT 12u
#endif

/** Numerator of the rational power applied to the LNS16 dyadic anchor. */
#ifndef LNS16_BASE_POWER_NUMERATOR
#define LNS16_BASE_POWER_NUMERATOR 13u
#endif

/** Denominator of the rational power applied to the LNS16 dyadic anchor. */
#ifndef LNS16_BASE_POWER_DENOMINATOR
#define LNS16_BASE_POWER_DENOMINATOR 10u
#endif

/**
 * Binary shift defining the LNS8 exponent base as `1 + 2^-LNS8_BASE_SHIFT`.
 */
#ifndef LNS8_BASE_SHIFT
#define LNS8_BASE_SHIFT 3u
#endif

/**
 * LNSF8 exponent base: any double greater than one. Defaults to the LNS8 base.
 */
#ifndef LNSF8_BASE
#define LNSF8_BASE (1.0 + (1.0 / (double)(1u << LNS8_BASE_SHIFT)))
#endif

#if (0 != LODEC_ENABLE_LNS8) && (1 != LODEC_ENABLE_LNS8)
#error "LODEC_ENABLE_LNS8 must be 0 or 1"
#endif

#if (0 != LODEC_ENABLE_LNSF8) && (1 != LODEC_ENABLE_LNSF8)
#error "LODEC_ENABLE_LNSF8 must be 0 or 1"
#endif

#if (0 != LODEC_ENABLE_LNS16) && (1 != LODEC_ENABLE_LNS16)
#error "LODEC_ENABLE_LNS16 must be 0 or 1"
#endif

#if (0 == LODEC_ENABLE_LNS8) && (0 == LODEC_ENABLE_LNSF8) && (0 == LODEC_ENABLE_LNS16)
#error "At least one LNS format must be enabled"
#endif

#if (1u > LNS16_BASE_SHIFT) || (30u < LNS16_BASE_SHIFT)
#error "LNS16_BASE_SHIFT must be in the range 1 through 30"
#endif

#if (LNS16_BASE_POWER_NUMERATOR <= 0)
#error "LNS16_BASE_POWER_NUMERATOR must be positive"
#endif

#if (LNS16_BASE_POWER_DENOMINATOR <= 0)
#error "LNS16_BASE_POWER_DENOMINATOR must be positive"
#endif

#if (1u > LNS8_BASE_SHIFT) || (30u < LNS8_BASE_SHIFT)
#error "LNS8_BASE_SHIFT must be in the range 1 through 30"
#endif

/** Number of bits in one packed LNS8 sample. */
#define LODEC_LNS8_BITS 8u

/** Number of serialized bytes occupied by one packed LNS8 sample. */
#define LODEC_LNS8_BYTES (LODEC_LNS8_BITS / 8u)

/** Number of bits in one packed LNS16 sample. */
#define LODEC_LNS16_BITS 16u

/** Number of serialized bytes occupied by one packed LNS16 sample. */
#define LODEC_LNS16_BYTES (LODEC_LNS16_BITS / 8u)

#endif  // LODEC_CONFIG_H
