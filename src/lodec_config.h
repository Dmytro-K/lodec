#pragma once

#ifndef LODEC_CONFIG_H
#define LODEC_CONFIG_H

/** Whether the LNS8 implementation is included in the current build. */
#ifndef LODEC_ENABLE_LNS8
#define LODEC_ENABLE_LNS8 1
#endif

/** Whether the DLNS8 implementation is included in the current build. */
#ifndef LODEC_ENABLE_DLNS8
#define LODEC_ENABLE_DLNS8 1
#endif

/** Whether the variable-length ADLNS8 implementation is included in the current build. */
#ifndef LODEC_ENABLE_ADLNS8
#define LODEC_ENABLE_ADLNS8 1
#endif

/** Whether the LNSF8 implementation is included in the current build. */
#ifndef LODEC_ENABLE_LNSF8
#define LODEC_ENABLE_LNSF8 1
#endif

/** Whether the experimental DLNSF8 implementation is included in the current build. */
#ifndef LODEC_ENABLE_DLNSF8
#define LODEC_ENABLE_DLNSF8 1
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

/**
 * Magnitude offset `c` of the LNSF8 logarithm, in PCM16 units.
 *
 * Zero selects the plain LNS8 logarithm. A positive value encodes
 * `log(1 + |x| / c)`, which is nearly linear below `c` and logarithmic above
 * it. `LNSF8_BASE` is not adjusted automatically.
 */
#ifndef LNSF8_OFFSET
#define LNSF8_OFFSET 0.0
#endif

/**
 * DLNSF8 exponent base: any double greater than one. Prediction errors reach
 * twice the PCM16 range, so a base below `65536^(1/126)`, about 1.092, clamps
 * the largest ones.
 */
#ifndef DLNSF8_BASE
#define DLNSF8_BASE (1.0 + (1.0 / (1 << 3)))
#endif

/** The DLNS8 predictor is `1 - 2^-DLNS8_PREDICTOR_SHIFT` of the last sample. */
#ifndef DLNS8_PREDICTOR_SHIFT
#define DLNS8_PREDICTOR_SHIFT 4
#endif

/**
 * Binary shift defining the ADLNS8 base as `1 + 2^-ADLNS8_BASE_SHIFT`.
 *
 * Larger shifts give finer levels and more 12-bit codes.
 */
#ifndef ADLNS8_BASE_SHIFT
#define ADLNS8_BASE_SHIFT 4u
#endif

/**
 * Default size limit of one block in bytes, including its header.
 *
 * It leaves room for IP, UDP, and tunnel headers in a 1500-byte Ethernet frame.
 */
#ifndef LODEC_BLOCK_SIZE
#define LODEC_BLOCK_SIZE 1400
#endif

/**
 * Lowest signal-to-error energy ratio of joint stereo blocks as a power of two.
 *
 * One bit is about 3 dB. A stereo block codes the channels separately when either
 * channel would be less accurate, unless its RMS error is at most half a PCM16
 * step. Zero disables joint stereo; the maximum is 31.
 */
#ifndef LODEC_BLOCK_JOINT_SNR_BITS
#define LODEC_BLOCK_JOINT_SNR_BITS 10u
#endif

/**
 * Largest number of interleaved ADLNS8 channels, 1 through 64.
 *
 * It sets the stack usage of the encoder. With one channel, joint stereo is not
 * built, and stereo blocks cannot be decoded.
 */
#ifndef ADLNS8_MAX_CHANNELS
#define ADLNS8_MAX_CHANNELS 64u
#endif

/** Shift of the ADLNS8 predictor. Defaults to the DLNS8 one. */
#ifndef ADLNS8_PREDICTOR_SHIFT
#define ADLNS8_PREDICTOR_SHIFT DLNS8_PREDICTOR_SHIFT
#endif

/** Shift of the DLNSF8 predictor. Defaults to the DLNS8 one. */
#ifndef DLNSF8_PREDICTOR_SHIFT
#define DLNSF8_PREDICTOR_SHIFT DLNS8_PREDICTOR_SHIFT
#endif

#if (0 != LODEC_ENABLE_LNS8) && (1 != LODEC_ENABLE_LNS8)
#error "LODEC_ENABLE_LNS8 must be 0 or 1"
#endif

#if (0 != LODEC_ENABLE_DLNS8) && (1 != LODEC_ENABLE_DLNS8)
#error "LODEC_ENABLE_DLNS8 must be 0 or 1"
#endif

#if (0 != LODEC_ENABLE_ADLNS8) && (1 != LODEC_ENABLE_ADLNS8)
#error "LODEC_ENABLE_ADLNS8 must be 0 or 1"
#endif

#if (0 != LODEC_ENABLE_LNSF8) && (1 != LODEC_ENABLE_LNSF8)
#error "LODEC_ENABLE_LNSF8 must be 0 or 1"
#endif

#if (0 != LODEC_ENABLE_DLNSF8) && (1 != LODEC_ENABLE_DLNSF8)
#error "LODEC_ENABLE_DLNSF8 must be 0 or 1"
#endif

#if (0 != LODEC_ENABLE_LNS16) && (1 != LODEC_ENABLE_LNS16)
#error "LODEC_ENABLE_LNS16 must be 0 or 1"
#endif

#if (0 == LODEC_ENABLE_LNS8) && (0 == LODEC_ENABLE_LNSF8) && (0 == LODEC_ENABLE_DLNSF8) &&        \
    (0 == LODEC_ENABLE_DLNS8) && (0 == LODEC_ENABLE_ADLNS8) && (0 == LODEC_ENABLE_LNS16)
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

#if (1 > DLNS8_PREDICTOR_SHIFT) || (15 < DLNS8_PREDICTOR_SHIFT)
#error "DLNS8_PREDICTOR_SHIFT must be in the range 1 through 15"
#endif

#if (3u > ADLNS8_BASE_SHIFT) || (6u < ADLNS8_BASE_SHIFT)
#error "ADLNS8_BASE_SHIFT must be in the range 3 through 6"
#endif

#if (1 > ADLNS8_MAX_CHANNELS) || (64 < ADLNS8_MAX_CHANNELS)
#error "ADLNS8_MAX_CHANNELS must be in the range 1 through 64"
#endif

#if 0 > LODEC_BLOCK_SIZE
#error "LODEC_BLOCK_SIZE must not be negative"
#endif

#if (1 > ADLNS8_PREDICTOR_SHIFT) || (15 < ADLNS8_PREDICTOR_SHIFT)
#error "ADLNS8_PREDICTOR_SHIFT must be in the range 1 through 15"
#endif

#if (1 > DLNSF8_PREDICTOR_SHIFT) || (15 < DLNSF8_PREDICTOR_SHIFT)
#error "DLNSF8_PREDICTOR_SHIFT must be in the range 1 through 15"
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
