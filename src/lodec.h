#pragma once

#ifndef LODEC_H
#define LODEC_H

#include "base.h"

/**
 * Encode signed PCM samples as packed LNS16 values.
 *
 * @param arr Input PCM sample array.
 * @param len Number of samples in @p arr.
 * @param buf Destination byte buffer.
 * @param buflen Capacity of @p buf in bytes.
 * @param verbose Whether to print each sample conversion.
 * @return Number of encoded bytes, or -1 when the destination is too small.
 */
len_t lodec_enc(work_t *arr, len_t len, uint8_t *buf, len_t buflen, bool verbose);

/**
 * Decode packed LNS16 values to signed PCM samples.
 *
 * Values outside the signed 16-bit PCM range are saturated.
 *
 * @param arr Destination PCM sample array.
 * @param arrlen Capacity of @p arr in samples.
 * @param buf Source buffer containing packed LNS16 values.
 * @param buflen Number of encoded bytes in @p buf.
 * @param verbose Whether to print each sample conversion.
 * @return Number of decoded samples, or -1 when the destination is too small.
 */
len_t lodec_dec(work_t *arr, len_t arrlen, uint8_t *buf, len_t buflen, bool verbose);

/**
 * Initialize the LNS16 lookup tables.
 *
 * This function must be called before encoding or decoding.
 *
 * @return true after the tables have been initialized.
 */
bool lodec_init(void);

#endif  // LODEC_H
