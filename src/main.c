#include <stdio.h>
#include <stdlib.h>

#include <getopt-plus.h>

#include "io.h"
#include "lodec.h"

int main(int argc, char *argv[])
{
    int long_arg = 0;
    // int help = 0;
    arg_t options[] = {
        /* These options set a flag. */
        {{"verbose", optional_argument, &long_arg, 1}, "Some long argument", 0, "v", NULL},
        {{0, 0, 0, 0}, NULL, 0, 0, NULL},
    };

    const char *posargs[2] = {0};

    int posargs_count =
        args_parse(argc, argv, options, (const char *[]){"INPUT", "OUTPUT", NULL}, posargs, 2);
    if (posargs_count < 0)
    {
        args_cleanup(options);
        return posargs_count;
    }

    printf("longarg: %d\n", long_arg);
    args_dbg(options);
    printf("posargs:");
    for (size_t i = 0; i < 2; ++i)
    {
        if (posargs[i] == NULL)
        {
            break;
        }
        printf(" %s", posargs[i]);
    }
    printf("\n");

    bool verbose = 0 != options[0].count;

    const char *input_path = posargs[0];
    const char *output_path = posargs[1];

    lodec_init();

    len_t size = 0;
    SF_INFO info = {0};
    work_t *samples = wav_read(input_path, &size, &info);
    if (NULL == samples)
    {
        return EXIT_FAILURE;
    }

    size_t buflen = (size_t)size * sizeof(lns_t);
    uint8_t *buf = malloc(buflen);

    len_t enc_len = lodec_enc(samples, size, buf, (len_t)buflen, verbose);

    work_t *out = malloc((size_t)size * sizeof(work_t));
    if (NULL == out)
    {
        free(samples);
        free(buf);
        return EXIT_FAILURE;
    }

    len_t dec_len = lodec_dec(out, size, buf, enc_len, verbose);

    bool write_res = wav_write(output_path, out, dec_len, &info);
    if (false == write_res)
    {
        free(samples);
        free(buf);
        free(out);
        return EXIT_FAILURE;
    }

    free(samples);
    free(buf);
    free(out);

    args_cleanup(options);

    return EXIT_SUCCESS;
}
