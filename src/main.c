// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <getopt-plus.h>

#include "block.h"
#include "io.h"
#include "lodec.h"

/**
 * Parse the required `--format` option.
 *
 * @param option Parsed getopt-plus option state.
 * @param format Receives the selected packed LNS format.
 * @return true when the option occurs exactly once with value `8`, `d8`, `ad8`, `ad8-b32`,
 * `ad6-b32`, `ad6-b16`, `ad5-b32`, `f8`, `df8`, or `16`.
 */
static bool parse_format(const arg_t *option, lodec_format_t *format)
{
    if ((1u != option->count) || (NULL == option->arg) || (NULL != option->arg->next))
    {
        return true;
    }

    if (0 == strcmp("8", option->arg->head))
    {
        *format = LODEC_FORMAT_LNS8;
        return true;
    }

    if (0 == strcmp("d8", option->arg->head))
    {
        *format = LODEC_FORMAT_DLNS8;
        return true;
    }

    if (0 == strcmp("ad8", option->arg->head))
    {
        *format = LODEC_FORMAT_ADLNS8;
        return true;
    }

    if (0 == strcmp("ad8-b32", option->arg->head))
    {
        *format = LODEC_FORMAT_ADLNS8_B32;
        return true;
    }

    if (0 == strcmp("ad6-b32", option->arg->head))
    {
        *format = LODEC_FORMAT_ADLNS6_B32;
        return true;
    }

    if (0 == strcmp("ad6-b16", option->arg->head))
    {
        *format = LODEC_FORMAT_ADLNS6_B16;
        return true;
    }

    if (0 == strcmp("ad5-b32", option->arg->head))
    {
        *format = LODEC_FORMAT_ADLNS5_B32;
        return true;
    }

    if (0 == strcmp("f8", option->arg->head))
    {
        *format = LODEC_FORMAT_LNSF8;
        return true;
    }

    if (0 == strcmp("df8", option->arg->head))
    {
        *format = LODEC_FORMAT_DLNSF8;
        return true;
    }

    if (0 == strcmp("16", option->arg->head))
    {
        *format = LODEC_FORMAT_LNS16;
        return true;
    }

    return false;
}

/**
 * Return the printable name of a packed format.
 *
 * @param format Packed LNS format.
 * @return Static format name.
 */
static const char *format_name(lodec_format_t format)
{
    switch (format)
    {
        case LODEC_FORMAT_LNS8:
            return "LNS8";

        case LODEC_FORMAT_LNSF8:
            return "LNSF8";

        case LODEC_FORMAT_DLNSF8:
            return "DLNSF8";

        case LODEC_FORMAT_DLNS8:
            return "DLNS8";

        case LODEC_FORMAT_ADLNS8:
            return "ADLNS8";

        case LODEC_FORMAT_ADLNS8_B32:
            return "ADLNS8-B32";

        case LODEC_FORMAT_ADLNS6_B32:
            return "ADLNS6-B32";

        case LODEC_FORMAT_ADLNS6_B16:
            return "ADLNS6-B16";

        case LODEC_FORMAT_ADLNS5_B32:
            return "ADLNS5-B32";

        case LODEC_FORMAT_LNS16:
            return "LNS16";
    }

    return "unknown format";
}

/**
 * Parse the optional `--block-size` option.
 *
 * @param option Parsed getopt-plus option state.
 * @param size Receives the block size; unchanged when the option is absent.
 * @return true when the option is absent or is one non-negative number.
 */
static bool parse_block_size(const arg_t *option, len_t *size)
{
    if (0u == option->count)
    {
        return true;
    }

    if ((1u != option->count) || (NULL == option->arg))
    {
        return false;
    }

    char *end = NULL;
    errno = 0;
    const long value = strtol(option->arg->head, &end, 10);
    if ((0 != errno) || (end == option->arg->head) || ('\0' != *end) || (0 > value) ||
        (INT32_MAX < value))
    {
        return false;
    }

    *size = (len_t)value;
    return true;
}

#if LODEC_ENABLE_ADLNS8 || defined(DOXYGEN)
/**
 * Encode samples to self-contained blocks and decode every block.
 *
 * @param samples Input interleaved PCM samples.
 * @param size Number of samples of all channels.
 * @param channels Number of interleaved channels.
 * @param block_size Largest block size in bytes.
 * @param out Destination with room for @p size samples.
 * @param verbose Whether to print every block.
 * @return true on success.
 */
static bool round_trip_blocks(const work_t *samples, len_t size, unsigned channels,
                              len_t block_size, work_t *out, bool verbose)
{
    uint8_t *block = malloc((size_t)block_size);
    if (NULL == block)
    {
        fprintf(stderr, "Failed to allocate block buffer\n");
        return false;
    }

    double bytes = 0.0;
    len_t blocks = 0;
    len_t joint_blocks = 0;
    len_t position = 0;
    while (position < size)
    {
        const len_t left = (size - position) / (len_t)channels;
        const uint32_t first_frame = (uint32_t)position / channels;
        len_t written = 0;
        const len_t frames = lodec_block_enc(&samples[position], left, channels, first_frame,
                                             block, block_size, &written);
        if (1 > frames)
        {
            fprintf(stderr, "Failed to encode a block of %d bytes\n", (int)block_size);
            break;
        }

        block_info_t info = {0};
        if (frames != lodec_block_dec(&out[position], size - position, block, written, &info))
        {
            fprintf(stderr, "Failed to decode a block\n");
            break;
        }

        if (verbose)
        {
            printf("block: %d first frame: %u frames: %u bytes: %d mode: %s\n", (int)blocks,
                   (unsigned)info.first_frame, (unsigned)info.frames, (int)written,
                   (LODEC_BLOCK_MODE_JOINT == info.mode) ? "joint" : "separate");
        }

        bytes += written;
        ++blocks;
        joint_blocks += (LODEC_BLOCK_MODE_JOINT == info.mode) ? 1 : 0;
        position += frames * (len_t)channels;
    }

    free(block);

    if (position < size)
    {
        return false;
    }

    if (0 < size)
    {
        printf("Encoded size: %.3f bits per sample in %d blocks, %d joint stereo\n",
               (8.0 * bytes) / size, (int)blocks, (int)joint_blocks);
    }

    return true;
}
#endif

/**
 * Repeat the last frame until the samples fill whole blocks.
 *
 * @param samples Interleaved PCM samples, reallocated when they have to grow.
 * @param size Number of samples of all channels.
 * @param channels Number of interleaved channels.
 * @param block_samples Number of samples of each channel in a block.
 * @return New number of samples, or -1 on failure.
 */
static len_t pad_to_blocks(work_t **samples, len_t size, unsigned channels, unsigned block_samples)
{
    const size_t block = (size_t)channels * block_samples;
    const size_t padded = (((size_t)size + block - 1u) / block) * block;
    if ((size_t)size == padded)
    {
        return size;
    }

    if ((size_t)INT32_MAX < padded)
    {
        return -1;
    }

    work_t *grown = realloc(*samples, padded * sizeof(work_t));
    if (NULL == grown)
    {
        return -1;
    }

    for (size_t i = (size_t)size; i < padded; ++i)
    {
        grown[i] = grown[i - channels];
    }

    *samples = grown;
    return (len_t)padded;
}

/**
 * Run a selected LNS format as a WAV-file round-trip command-line tool.
 *
 * @param argc Number of command-line arguments.
 * @param argv Command-line argument vector.
 * @return `EXIT_SUCCESS` on success, or `EXIT_FAILURE`/a parser error on
 * failure.
 */
int main(int argc, char *argv[])
{
    arg_t options[] = {
        {{"verbose", no_argument, NULL, 0}, "Print every sample conversion", 0, "v", NULL},
        {{"format", required_argument, NULL, 0},
         "Packed LNS format: 8, d8, ad8, ad8-b32, ad6-b32, ad6-b16, ad5-b32, f8, df8, or 16",
         0,
         "f:",
         NULL},
        {{"block-size", required_argument, NULL, 0},
         "Largest ad8 block in bytes, 0 for one unframed stream",
         0,
         "b:",
         NULL},
        {{0, 0, 0, 0}, NULL, 0, 0, NULL},
    };

    const char *posargs_names[] = {"INPUT", "OUTPUT", NULL};
    const char *posargs[2] = {0};

    const int posargs_count = args_parse(argc, argv, options, posargs_names, posargs, 2);
    if (posargs_count < 0)
    {
        args_cleanup(options);
        return posargs_count;
    }

    lodec_format_t format = LODEC_FORMAT_LNS16;
    if (false == parse_format(&options[1], &format))
    {
        fprintf(stderr, "--format must be specified exactly once as 8, d8, ad8, ad8-b32, ad6-b32, "
                        "ad6-b16, ad5-b32, "
                        "f8, df8, or 16\n");
        args_print_usage(argv[0], options, posargs_names);
        args_cleanup(options);
        return EXIT_FAILURE;
    }

    len_t block_size = LODEC_BLOCK_SIZE;
    if ((false == parse_block_size(&options[2], &block_size)) ||
        ((0u != options[2].count) && (LODEC_FORMAT_ADLNS8 != format)))
    {
        fprintf(stderr,
                "--block-size must be one non-negative number and requires --format ad8\n");
        args_print_usage(argv[0], options, posargs_names);
        args_cleanup(options);
        return EXIT_FAILURE;
    }

    if (false == lodec_format_available(format))
    {
        fprintf(stderr, "%s is not enabled in this build\n", format_name(format));
        args_cleanup(options);
        return EXIT_FAILURE;
    }

    const bool verbose = 0u != options[0].count;

    const char *input_path = posargs[0];
    const char *output_path = posargs[1];

    work_t *samples = NULL;
    uint8_t *buf = NULL;
    work_t *out = NULL;
    int result = EXIT_FAILURE;

    if (false == lodec_init(format))
    {
        fprintf(stderr, "Failed to initialize %s\n", format_name(format));
        goto cleanup;
    }

    len_t size = 0;
    SF_INFO info = {0};
    samples = wav_read(input_path, &size, &info);
    if (NULL == samples)
    {
        goto cleanup;
    }

    const unsigned channels = (unsigned)info.channels;
    const len_t output_len = size;
    const unsigned block_samples = lodec_format_block_samples(format);
    if (1u < block_samples)
    {
        size = pad_to_blocks(&samples, size, channels, block_samples);
        if (0 > size)
        {
            fprintf(stderr, "Failed to pad the input to whole blocks\n");
            goto cleanup;
        }
    }

    const len_t buflen = lodec_enc_bound(format, size);
    if ((0 > buflen) || (SIZE_MAX / sizeof(work_t) < (size_t)size))
    {
        fprintf(stderr, "Input is too large for the codec length type\n");
        goto cleanup;
    }

    const size_t output_size = (size_t)size * sizeof(work_t);
    out = malloc(output_size);
    if ((0u != output_size) && (NULL == out))
    {
        fprintf(stderr, "Failed to allocate decoded buffer\n");
        goto cleanup;
    }

#if LODEC_ENABLE_ADLNS8
    if ((LODEC_FORMAT_ADLNS8 == format) && (ADLNS8_MAX_CHANNELS < channels))
    {
        fprintf(stderr, "ADLNS8 supports up to %u channel(s) in this build, the input has %u\n",
                (unsigned)ADLNS8_MAX_CHANNELS, channels);
        goto cleanup;
    }

    if ((LODEC_FORMAT_ADLNS8 == format) && (0 != block_size))
    {
        if (round_trip_blocks(samples, size, channels, block_size, out, verbose) &&
            wav_write(output_path, out, size, &info))
        {
            result = EXIT_SUCCESS;
        }
        goto cleanup;
    }
#endif

    buf = malloc((size_t)buflen);
    if ((0 != buflen) && (NULL == buf))
    {
        fprintf(stderr, "Failed to allocate encoded buffer\n");
        goto cleanup;
    }

    const len_t enc_len = lodec_enc(format, channels, samples, size, buf, buflen, verbose);
    if (0 > enc_len)
    {
        fprintf(stderr, "Failed to encode input samples\n");
        goto cleanup;
    }

    if ((0u == lodec_format_bytes(format)) && (0 < size))
    {
        printf("Encoded size: %.3f bits per sample\n", (8.0 * enc_len) / size);
    }

    const len_t dec_len = lodec_dec(format, channels, out, size, buf, enc_len, verbose);
    if (size != dec_len)
    {
        fprintf(stderr, "Failed to decode packed samples\n");
        goto cleanup;
    }

    if (false == wav_write(output_path, out, output_len, &info))
    {
        goto cleanup;
    }

    result = EXIT_SUCCESS;

cleanup:
    free(samples);
    free(buf);
    free(out);

    args_cleanup(options);

    return result;
}
