#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <getopt-plus.h>

#include "io.h"
#include "lodec.h"

/**
 * Parse the required `--format` option.
 *
 * @param option Parsed getopt-plus option state.
 * @param format Receives the selected packed LNS format.
 * @return true when the option occurs exactly once with value `8`, `d8`, `f8`, `df8`, or `16`.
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

        case LODEC_FORMAT_LNS16:
            return "LNS16";
    }

    return "unknown format";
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
         "Packed LNS format: 8, d8, f8, df8, or 16",
         0,
         "f:",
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
        fprintf(stderr, "--format must be specified exactly once as 8, d8, f8, df8, or 16\n");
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
    const unsigned format_bytes = lodec_format_bytes(format);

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

    if ((0 > size) || (INT32_MAX / (len_t)format_bytes < size) ||
        (SIZE_MAX / sizeof(work_t) < (size_t)size))
    {
        fprintf(stderr, "Input is too large for the codec length type\n");
        goto cleanup;
    }

    const size_t buflen = (size_t)size * (size_t)format_bytes;
    buf = malloc(buflen);
    if ((0u != buflen) && (NULL == buf))
    {
        fprintf(stderr, "Failed to allocate encoded buffer\n");
        goto cleanup;
    }

    const unsigned channels = (unsigned)info.channels;
    const len_t enc_len = lodec_enc(format, channels, samples, size, buf, (len_t)buflen, verbose);
    if (0 > enc_len)
    {
        fprintf(stderr, "Failed to encode input samples\n");
        goto cleanup;
    }

    const size_t output_size = (size_t)size * sizeof(work_t);
    out = malloc(output_size);
    if ((0u != output_size) && (NULL == out))
    {
        fprintf(stderr, "Failed to allocate decoded buffer\n");
        goto cleanup;
    }

    const len_t dec_len = lodec_dec(format, channels, out, size, buf, enc_len, verbose);
    if (0 > dec_len)
    {
        fprintf(stderr, "Failed to decode packed samples\n");
        goto cleanup;
    }

    if (false == wav_write(output_path, out, dec_len, &info))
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
