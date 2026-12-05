/* Decode a local fast-start MP4 through the Xbox FFmpeg package's custom I/O. */
#include <hal/debug.h>
#include <hal/video.h>
#include <windows.h>
#include <stdio.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>

/* Inspectable from xemu even when the dashboard has no writable E: mount. */
static volatile struct {
    char signature[16];
    unsigned frames;
    unsigned elapsed_ms;
    int status;
} result = {"KODI_VIDEO_PROBE", 0, 0, 1};

static int read_clip(void *file, uint8_t *buffer, int capacity)
{
    DWORD bytes;
    if (!ReadFile(file, buffer, capacity, &bytes, NULL)) return AVERROR(EIO);
    return bytes ? (int)bytes : AVERROR_EOF;
}

static int receive_frames(AVCodecContext *decoder, AVFrame *frame, unsigned *count)
{
    int rc;
    while ((rc = avcodec_receive_frame(decoder, frame)) == 0) {
        ++*count;
        result.frames = *count;
        av_frame_unref(frame);
    }
    return rc == AVERROR(EAGAIN) || rc == AVERROR_EOF ? 0 : rc;
}

int main(void)
{
    XVideoSetMode(640, 480, 32, REFRESH_DEFAULT);
    HANDLE file = CreateFileA("D:\\clip.mp4", GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    AVFormatContext *format = avformat_alloc_context();
    AVCodecContext *decoder = NULL;
    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    uint8_t *buffer = av_malloc(32768);
    AVIOContext *io = NULL;
    unsigned frames = 0;
    DWORD elapsed = 0;
    int rc = AVERROR(ENOMEM);
    if (!format || !packet || !frame || !buffer) goto done;
    if (file == INVALID_HANDLE_VALUE) { rc = AVERROR(ENOENT); goto done; }
    io = avio_alloc_context(buffer, 32768, 0, file, read_clip, NULL, NULL);
    if (!io) goto done;
    buffer = NULL;
    format->pb = io;
    format->flags |= AVFMT_FLAG_CUSTOM_IO;
    if ((rc = avformat_open_input(&format, NULL, NULL, NULL)) < 0) goto done;
    /* The fast-start MP4 header already describes each stream. */
    const AVCodec *codec = NULL;
    int stream = av_find_best_stream(format, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
    if (stream < 0) { rc = stream; goto done; }
    decoder = avcodec_alloc_context3(codec);
    if (!decoder) { rc = AVERROR(ENOMEM); goto done; }
    if ((rc = avcodec_parameters_to_context(decoder, format->streams[stream]->codecpar)) < 0 ||
        (rc = avcodec_open2(decoder, codec, NULL)) < 0) goto done;
    debugPrint("%s %dx%d\n", codec->name, decoder->width, decoder->height);
    DWORD start = GetTickCount();
    while ((rc = av_read_frame(format, packet)) >= 0) {
        if (packet->stream_index == stream) {
            rc = avcodec_send_packet(decoder, packet);
            if (rc >= 0) rc = receive_frames(decoder, frame, &frames);
        }
        av_packet_unref(packet);
        if (rc < 0) break;
    }
    if (rc == AVERROR_EOF && (rc = avcodec_send_packet(decoder, NULL)) >= 0)
        rc = receive_frames(decoder, frame, &frames);
    elapsed = GetTickCount() - start;
done:
    result.elapsed_ms = elapsed;
    result.status = rc;
    debugPrint("decode only: %u frames, %lu ms, rc %d\n", frames, (unsigned long)elapsed, rc);
    FILE *log = fopen("E:\\kodi-ffmpeg-probe.txt", "wb");
    if (log) {
        fprintf(log, "KODI_FFMPEG_RESULT frames=%u elapsed_ms=%lu rc=%d\n",
                frames, (unsigned long)elapsed, rc);
        fclose(log);
    }
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&decoder);
    avformat_close_input(&format);
    if (io) av_freep(&io->buffer);
    avio_context_free(&io);
    av_free(buffer);
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    Sleep(15000);
    return rc < 0;
}
