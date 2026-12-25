// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef IO_H
#define IO_H

#include <stdbool.h>

#include <sndfile.h>

#include "base.h"

/**
 * Read all PCM samples from an audio file.
 *
 * libsndfile converts the input to signed 16-bit PCM samples. The caller owns
 * the returned buffer and must release it with free().
 *
 * @param file Path to the input audio file.
 * @param size Receives the total number of interleaved samples.
 * @param info Receives the input stream metadata.
 * @return A heap-allocated sample buffer, or NULL on failure.
 */
work_t *wav_read(const char *file, len_t *size, SF_INFO *info);

/**
 * Write signed 16-bit PCM samples to an audio file.
 *
 * @param file Path to the output audio file.
 * @param work_samples Interleaved samples to write.
 * @param len Total number of interleaved samples.
 * @param info Stream metadata and output format.
 * @return true on success, or false on failure.
 */
bool wav_write(const char *file, work_t *work_samples, len_t len, SF_INFO *info);

#endif  // IO_H
