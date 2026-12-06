/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libavformat/avformat.h>

enum { PACKETS = 8 };
typedef struct Sample {
    int64_t pos, dts;
    int size;
} Sample;

static AVFormatContext *open_movie(const char *path, int compact)
{
    AVFormatContext *fmt = NULL;
    AVDictionary *opts = NULL;
    av_dict_set(&opts, "compact_mp3_index", compact ? "1" : "0", 0);
    int result = avformat_open_input(&fmt, path, NULL, &opts);
    if (result < 0 || av_dict_count(opts)) {
        fprintf(stderr, "Unable to open the AVI using the patched demuxer\n");
        exit(1);
    }
    av_dict_free(&opts);
    return fmt;
}

static int sample(AVFormatContext *fmt, int64_t us, Sample records[2][PACKETS])
{
    if (av_seek_frame(fmt, -1, us, AVSEEK_FLAG_BACKWARD) < 0)
        return 0;
    AVPacket *pkt = av_packet_alloc();
    unsigned counts[2] = {0};
    while (pkt && (counts[0] < PACKETS || counts[1] < PACKETS) &&
           av_read_frame(fmt, pkt) >= 0) {
        int i = pkt->stream_index;
        if ((unsigned)i < 2 && counts[i] < PACKETS && pkt->dts != AV_NOPTS_VALUE &&
            av_compare_ts(pkt->dts, fmt->streams[i]->time_base, us, AV_TIME_BASE_Q) >= 0) {
            Sample *out = &records[i][counts[i]++];
            out->pos = pkt->pos;
            out->dts = pkt->dts;
            out->size = pkt->size;
        }
        av_packet_unref(pkt);
    }
    av_packet_free(&pkt);
    return counts[0] == PACKETS && counts[1] == PACKETS;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: avi-seek interleaved-opendml-mpeg4-mp3.avi\n");
        return 2;
    }
    AVFormatContext *dense = open_movie(argv[1], 0);
    AVFormatContext *small = open_movie(argv[1], 1);
    if (dense->nb_streams != 2 || small->nb_streams != 2) {
        fprintf(stderr, "Expected two AVI streams\n");
        return 1;
    }
    int64_t duration = dense->duration;
    if (duration <= 0)
        duration = av_rescale_q(dense->streams[0]->duration, dense->streams[0]->time_base, AV_TIME_BASE_Q);
    if (duration <= AV_TIME_BASE) {
        fprintf(stderr, "Expected a clip longer than one second\n");
        return 1;
    }
    int entries = avformat_index_get_entries_count(dense->streams[1]);
    int compact = avformat_index_get_entries_count(small->streams[1]);
    if (!compact || compact >= entries / 2) {
        fprintf(stderr, "Expected a compact audio index, got %d of %d entries\n", compact, entries);
        return 1;
    }
    const int percentages[] = {0, 79, 23, 51, 91, 5, 79};
    for (unsigned n = 0; n < sizeof(percentages)/sizeof(percentages[0]); ++n) {
        int64_t target = (duration - AV_TIME_BASE) / 100 * percentages[n];
        Sample a[2][PACKETS], b[2][PACKETS];
        if (!sample(dense, target, a) || !sample(small, target, b)) {
            fprintf(stderr, "Missing packets at %" PRId64 " us\n", target);
            return 1;
        }
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < PACKETS; ++j)
                if (a[i][j].pos != b[i][j].pos || a[i][j].dts != b[i][j].dts ||
                    a[i][j].size != b[i][j].size) {
                    fprintf(stderr, "Different packet at %" PRId64 " us, stream %d\n", target, i);
                    return 1;
                }
    }
    if (av_seek_frame(small, 1, 16, AVSEEK_FLAG_BACKWARD) < 0 ||
        avformat_index_get_entries_count(small->streams[1]) != entries)
        return 1;
    printf("Seven seeks matched both streams. Audio index %d -> %d, dense fallback verified.\n",
           entries, compact);
    avformat_close_input(&dense);
    avformat_close_input(&small);
    return 0;
}
