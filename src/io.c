#include "io.h"

#include "inttypes.h"
#include <stdlib.h>

work_t *wav_read(const char *file, len_t *size, SF_INFO *info)
{
    SNDFILE *in_file = sf_open(file, SFM_READ, info);
    if (NULL == in_file)
    {
        fprintf(stderr, "Failed to open '%s': %s\n", file, sf_strerror(NULL));
        return NULL;
    }

    const sf_count_t frame_count = info->frames;
    const sf_count_t sample_count = frame_count * info->channels;
    work_t *samples = malloc(sizeof(*samples) * (size_t)sample_count);
    if (NULL == samples)
    {
        fprintf(stderr, "Failed to allocate %" PRId64 " samples\n", sample_count);
        sf_close(in_file);
        return NULL;
    }

    const sf_count_t frames_read = sf_readf_short(in_file, samples, frame_count);
    if (frames_read != frame_count)
    {
        fprintf(stderr, "Short read from '%s': %s\n", file, sf_strerror(in_file));
        free(samples);
        sf_close(in_file);
        return NULL;
    }

    sf_close(in_file);

    work_t *work_samples = malloc(sizeof(work_t) * (size_t)sample_count);

    if (NULL == work_samples)
    {
        free(samples);
        return NULL;
    }

    for (sf_count_t i = 0; i < sample_count; ++i)
    {
        work_samples[i] = samples[i];
    }

    free(samples);

    *size = (len_t)sample_count;

    return work_samples;
}

bool wav_write(const char *file, work_t *work_samples, len_t len, SF_INFO *info)
{
    /* sf_open() resets info.frames to 0 in SFM_WRITE mode, so frame_count
     * (captured before this call) is the only reliable frame total. */
    SNDFILE *out_file = sf_open(file, SFM_WRITE, info);
    if (NULL == out_file)
    {
        fprintf(stderr, "Failed to open '%s': %s\n", file, sf_strerror(NULL));
        return false;
    }

    const sf_count_t frames_written = sf_writef_short(out_file, work_samples, len);
    if (frames_written != len)
    {
        fprintf(stderr, "Short write to '%s': %s\n", file, sf_strerror(out_file));
        sf_close(out_file);
        return false;
    }
    sf_close(out_file);

    return true;
}
