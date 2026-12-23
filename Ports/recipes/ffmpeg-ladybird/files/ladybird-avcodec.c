/*
 * Copyright (c) 2026, the RiscOS-64 developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

// ladybird-avcodec: !Web's FFmpeg, in !Unix. The only program that links FFmpeg (libavcodec, libavutil and
// libswresample, LGPL, as !Unix's shared libraries); the engine asks it over the socket at fd 3 and has no FFmpeg code
// of its own. One process serves one engine process; each decoder session or resampler is a channel (AVCH_OPEN_CHANNEL)
// served on a thread of its own, so sessions decode in parallel and a video starts without a process start. It exits
// when the socket at fd 3 closes. The protocol is LibMediaCodecs/FFmpeg/AVCodecHelperProtocol.h.

#include <stdint.h>
#include <errno.h>
#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>

#include "AVCodecHelperProtocol.h"

static __thread int s_fd = AVCH_HELPER_FD;
static __thread AVCodecContext* s_codec_context;
static __thread AVPacket* s_packet;
static __thread AVFrame* s_frame;
static __thread SwrContext* s_resampler;
static __thread int s_resampler_input_channels;
static __thread int s_resampler_output_channels;

static __thread unsigned char* s_buffer;
static __thread size_t s_buffer_size;

// Each channel's state is its thread's (__thread). The frame buffer the engine shares (AVCH_DECODER_SET_FRAME_BUFFER), and the descriptor that came with the last
// request that carried one.
static __thread unsigned char* s_frame_buffer;
static __thread size_t s_frame_buffer_size;
static __thread int s_received_fd = -1;
static __thread int s_frame_pending;

static int read_all(void* data, size_t size)
{
    unsigned char* bytes = data;
    while (size > 0) {
        struct iovec vector = { bytes, size };
        union {
            struct cmsghdr header;
            char space[CMSG_SPACE(sizeof(int))];
        } control;
        struct msghdr message;
        memset(&message, 0, sizeof(message));
        message.msg_iov = &vector;
        message.msg_iovlen = 1;
        message.msg_control = control.space;
        message.msg_controllen = sizeof(control.space);
        ssize_t got = recvmsg(s_fd, &message, 0);
        if (got > 0 && message.msg_controllen >= sizeof(struct cmsghdr)) {
            for (struct cmsghdr* header = CMSG_FIRSTHDR(&message); header; header = CMSG_NXTHDR(&message, header)) {
                if (header->cmsg_level == SOL_SOCKET && header->cmsg_type == SCM_RIGHTS) {
                    if (s_received_fd >= 0)
                        close(s_received_fd);
                    memcpy(&s_received_fd, CMSG_DATA(header), sizeof(int));
                }
            }
        }
        if (got < 0 && errno == EINTR)
            continue;
        if (got <= 0)
            return -1;
        bytes += got;
        size -= (size_t)got;
    }
    return 0;
}

static int write_all(void const* data, size_t size)
{
    unsigned char const* bytes = data;
    while (size > 0) {
        ssize_t put = write(s_fd, bytes, size);
        if (put < 0 && errno == EINTR)
            continue;
        if (put <= 0)
            return -1;
        bytes += put;
        size -= (size_t)put;
    }
    return 0;
}

static unsigned char* buffer_of(size_t size)
{
    if (size > s_buffer_size) {
        unsigned char* buffer = realloc(s_buffer, size);
        if (!buffer)
            return NULL;
        s_buffer = buffer;
        s_buffer_size = size;
    }
    return s_buffer;
}

static int reply(int32_t status, int32_t value, int64_t value64, void const* data, uint32_t length)
{
    struct avch_reply header = { status, value, value64, length, 0 };
    if (write_all(&header, sizeof(header)) < 0)
        return -1;
    if (length > 0 && write_all(data, length) < 0)
        return -1;
    return 0;
}

static int layout_from(struct avch_channel_layout const* from, AVChannelLayout* layout)
{
    memset(layout, 0, sizeof(*layout));
    if (from->channel_count <= 0 || from->channel_count > AVCH_MAX_CHANNELS)
        return -1;
    if (from->order == AV_CHANNEL_ORDER_CUSTOM) {
        layout->u.map = av_calloc((size_t)from->channel_count, sizeof(AVChannelCustom));
        if (!layout->u.map)
            return -1;
        layout->order = AV_CHANNEL_ORDER_CUSTOM;
        layout->nb_channels = from->channel_count;
        for (int i = 0; i < from->channel_count; i++)
            layout->u.map[i].id = from->ids[i];
        return 0;
    }
    if (from->order == AV_CHANNEL_ORDER_NATIVE)
        return av_channel_layout_from_mask(layout, from->mask);
    av_channel_layout_default(layout, from->channel_count);
    return 0;
}

static void layout_to(AVChannelLayout const* layout, struct avch_channel_layout* to)
{
    memset(to, 0, sizeof(*to));
    to->order = layout->order;
    to->channel_count = layout->nb_channels;
    if (layout->order == AV_CHANNEL_ORDER_NATIVE || layout->order == AV_CHANNEL_ORDER_AMBISONIC)
        to->mask = layout->u.mask;
    for (int i = 0; i < layout->nb_channels && i < AVCH_MAX_CHANNELS; i++)
        to->ids[i] = av_channel_layout_channel_from_index(layout, (unsigned)i);
}

static int hello(void)
{
    int32_t ids[512];
    uint32_t count = 0;
    void* iterator = NULL;
    AVCodec const* codec;
    while ((codec = av_codec_iterate(&iterator)) != NULL && count < 512) {
        if (av_codec_is_decoder(codec))
            ids[count++] = codec->id;
    }
    return reply(AVCH_PROTOCOL_VERSION, 0, avcodec_version(), ids, count * sizeof(int32_t));
}

static int decoder_create(unsigned char const* payload, uint32_t length)
{
    struct avch_decoder_create request;
    if (length < sizeof(request))
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    memcpy(&request, payload, sizeof(request));
    if (sizeof(request) + request.extradata_size > length || s_codec_context)
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    unsigned char const* extradata = payload + sizeof(request);

    AVCodec const* codec = avcodec_find_decoder(request.codec_id);
    if (!codec)
        return reply(AVCH_STATUS_DECODER_NOT_FOUND, 0, 0, NULL, 0);
    AVCodecContext* context = avcodec_alloc_context3(codec);
    if (!context)
        return reply(AVCH_STATUS_CONTEXT_ALLOCATION_FAILED, 0, 0, NULL, 0);

    if (request.extradata_size > 0) {
        AVCodecParameters* parameters = avcodec_parameters_alloc();
        if (!parameters)
            goto out_of_memory;
        parameters->codec_type = request.media_type;
        parameters->codec_id = request.codec_id;
        parameters->extradata = av_malloc(request.extradata_size + AV_INPUT_BUFFER_PADDING_SIZE);
        if (!parameters->extradata) {
            avcodec_parameters_free(&parameters);
            goto out_of_memory;
        }
        parameters->extradata_size = (int)request.extradata_size;
        memcpy(parameters->extradata, extradata, request.extradata_size);
        memset(parameters->extradata + request.extradata_size, 0, AV_INPUT_BUFFER_PADDING_SIZE);
        int result = avcodec_parameters_to_context(context, parameters);
        avcodec_parameters_free(&parameters);
        if (result < 0) {
            avcodec_free_context(&context);
            return reply(AVCH_STATUS_EXTRADATA_FAILED, 0, 0, NULL, 0);
        }
    }

    av_opt_set_int(context, "threads", request.thread_count, 0);
    if (request.decodes_with_low_delay) {
        av_opt_set_int(context, "thread_type", FF_THREAD_SLICE, 0);
        int64_t flags = 0;
        av_opt_get_int(context, "flags", 0, &flags);
        av_opt_set_int(context, "flags", flags | AV_CODEC_FLAG_LOW_DELAY, 0);
    }
    if (request.limits_pixel_count)
        av_opt_set_int(context, "max_pixels", request.max_pixel_count, 0);
    if (request.sets_sample_rate)
        av_opt_set_int(context, "ar", request.sample_rate, 0);
    if (request.sets_channel_layout) {
        AVChannelLayout layout;
        if (layout_from(&request.channel_layout, &layout) < 0) {
            avcodec_free_context(&context);
            return reply(AVCH_STATUS_CHANNEL_LAYOUT_FAILED, 0, 0, NULL, 0);
        }
        int result = av_opt_set_chlayout(context, "ch_layout", &layout, 0);
        av_channel_layout_uninit(&layout);
        if (result != 0) {
            avcodec_free_context(&context);
            return reply(AVCH_STATUS_CHANNEL_LAYOUT_FAILED, 0, 0, NULL, 0);
        }
    }

    if (avcodec_open2(context, codec, NULL) < 0) {
        avcodec_free_context(&context);
        return reply(AVCH_STATUS_CODEC_OPEN_FAILED, 0, 0, NULL, 0);
    }
    s_packet = av_packet_alloc();
    s_frame = av_frame_alloc();
    if (!s_packet || !s_frame) {
        av_packet_free(&s_packet);
        av_frame_free(&s_frame);
        goto out_of_memory;
    }
    s_codec_context = context;
    return reply(0, 0, 0, NULL, 0);

out_of_memory:
    avcodec_free_context(&context);
    return reply(AVCH_STATUS_OUT_OF_MEMORY, 0, 0, NULL, 0);
}

static int send_packet(unsigned char const* payload, uint32_t length)
{
    struct avch_packet request;
    if (!s_codec_context || length < sizeof(request))
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    memcpy(&request, payload, sizeof(request));
    if (sizeof(request) + (uint64_t)request.data_size + request.new_extradata_size > length)
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);

    // A copy with FFmpeg's padding after it.
    unsigned char* data = av_malloc(request.data_size + AV_INPUT_BUFFER_PADDING_SIZE);
    if (!data)
        return reply(AVERROR(ENOMEM), 0, 0, NULL, 0);
    memcpy(data, payload + sizeof(request), request.data_size);
    memset(data + request.data_size, 0, AV_INPUT_BUFFER_PADDING_SIZE);
    if (av_packet_from_data(s_packet, data, (int)request.data_size) < 0) {
        av_free(data);
        return reply(AVERROR(ENOMEM), 0, 0, NULL, 0);
    }
    s_packet->pts = request.presentation_timestamp;
    s_packet->dts = request.has_decode_timestamp ? request.decode_timestamp : AV_NOPTS_VALUE;
    if (request.new_extradata_size > 0) {
        uint8_t* side_data = av_packet_new_side_data(s_packet, AV_PKT_DATA_NEW_EXTRADATA, request.new_extradata_size);
        if (!side_data) {
            av_packet_unref(s_packet);
            return reply(AVERROR(ENOMEM), 0, 0, NULL, 0);
        }
        memcpy(side_data, payload + sizeof(request) + request.data_size, request.new_extradata_size);
    }
    int result = avcodec_send_packet(s_codec_context, s_packet);
    av_packet_unref(s_packet);
    return reply(result, 0, 0, NULL, 0);
}

static int send_end_of_stream(void)
{
    if (!s_codec_context)
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    return reply(avcodec_send_packet(s_codec_context, NULL), 0, 0, NULL, 0);
}

// Describes the frame received and writes its planes into the frame buffer; or says how big a buffer it needs.
static int copy_out_frame(void)
{
    struct avch_frame frame;
    memset(&frame, 0, sizeof(frame));
    frame.format = s_frame->format;
    frame.width = s_frame->width;
    frame.height = s_frame->height;
    frame.presentation_timestamp = s_frame->pts;
    frame.color_primaries = s_codec_context->color_primaries;
    frame.color_trc = s_codec_context->color_trc;
    frame.colorspace = s_codec_context->colorspace;
    frame.color_range = s_codec_context->color_range;

    uint64_t total = 0;
    unsigned char const* planes[AVCH_MAX_CHANNELS];
    uint32_t sizes[AVCH_MAX_CHANNELS];
    int plane_count = 0;
    if (s_codec_context->codec_type == AVMEDIA_TYPE_AUDIO) {
        frame.is_audio = 1;
        frame.frame_count = s_frame->nb_samples;
        frame.is_planar = av_sample_fmt_is_planar(s_frame->format);
        frame.planar_format = av_get_planar_sample_fmt(s_frame->format);
        frame.sample_rate = s_codec_context->sample_rate;
        layout_to(&s_codec_context->ch_layout, &frame.channel_layout);
        int channels = s_frame->ch_layout.nb_channels;
        plane_count = frame.is_planar ? channels : 1;
        if (plane_count > AVCH_MAX_CHANNELS)
            return reply(AVCH_STATUS_CHANNEL_LAYOUT_FAILED, 0, 0, NULL, 0);
        int bytes_per_sample = av_get_bytes_per_sample(s_frame->format);
        uint32_t plane_size = (uint32_t)s_frame->nb_samples * (uint32_t)bytes_per_sample * (frame.is_planar ? 1u : (uint32_t)channels);
        frame.plane_count = plane_count;
        frame.line_sizes[0] = (int32_t)plane_size;
        frame.plane_sizes[0] = plane_size;
        for (int plane = 0; plane < plane_count; plane++) {
            planes[plane] = s_frame->extended_data[plane];
            sizes[plane] = plane_size;
        }
        total = (uint64_t)plane_size * (uint64_t)plane_count;
    } else {
        size_t plane_sizes[4] = { 0, 0, 0, 0 };
        ptrdiff_t line_sizes[4];
        for (int plane = 0; plane < 4; plane++)
            line_sizes[plane] = s_frame->linesize[plane];
        if (av_image_fill_plane_sizes(plane_sizes, s_frame->format, s_frame->height, line_sizes) < 0)
            return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
        for (int plane = 0; plane < 4; plane++) {
            frame.line_sizes[plane] = s_frame->linesize[plane];
            frame.plane_sizes[plane] = s_frame->data[plane] ? (uint32_t)plane_sizes[plane] : 0;
            planes[plane] = s_frame->data[plane];
            sizes[plane] = frame.plane_sizes[plane];
            total += frame.plane_sizes[plane];
        }
        plane_count = 4;
    }

    if (total > s_frame_buffer_size) {
        s_frame_pending = 1;
        return reply(AVCH_STATUS_NEEDS_FRAME_BUFFER, 0, (int64_t)total, NULL, 0);
    }
    s_frame_pending = 0;
    unsigned char* into = s_frame_buffer;
    for (int plane = 0; plane < plane_count; plane++) {
        if (sizes[plane] > 0)
            memcpy(into, planes[plane], sizes[plane]);
        into += sizes[plane];
    }
    return reply(0, 0, 0, &frame, sizeof(frame));
}

static int receive_frame(void)
{
    if (!s_codec_context)
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    s_frame_pending = 0;
    av_frame_unref(s_frame);
    int result = avcodec_receive_frame(s_codec_context, s_frame);
    if (result != 0)
        return reply(result, 0, 0, NULL, 0);
    return copy_out_frame();
}

static int copy_frame(void)
{
    if (!s_codec_context || !s_frame_pending)
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    return copy_out_frame();
}

static int set_frame_buffer(unsigned char const* payload, uint32_t length)
{
    uint64_t size;
    int fd = s_received_fd;
    s_received_fd = -1;
    if (fd < 0 || length < sizeof(size)) {
        if (fd >= 0)
            close(fd);
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    }
    memcpy(&size, payload, sizeof(size));
    void* mapping = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (mapping == MAP_FAILED)
        return reply(AVERROR(errno), 0, 0, NULL, 0);
    if (s_frame_buffer)
        munmap(s_frame_buffer, s_frame_buffer_size);
    s_frame_buffer = mapping;
    s_frame_buffer_size = size;
    return reply(0, 0, 0, NULL, 0);
}

static int resampler_init(unsigned char const* payload, uint32_t length)
{
    struct avch_resampler_init request;
    if (length < sizeof(request))
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    memcpy(&request, payload, sizeof(request));
    AVChannelLayout output, input;
    if (layout_from(&request.output_layout, &output) < 0)
        return reply(AVCH_STATUS_CHANNEL_LAYOUT_FAILED, 0, 0, NULL, 0);
    if (layout_from(&request.input_layout, &input) < 0) {
        av_channel_layout_uninit(&output);
        return reply(AVCH_STATUS_CHANNEL_LAYOUT_FAILED, 0, 0, NULL, 0);
    }
    swr_free(&s_resampler);
    int result = swr_alloc_set_opts2(&s_resampler, &output, AV_SAMPLE_FMT_FLTP, request.output_sample_rate,
        &input, AV_SAMPLE_FMT_FLTP, request.input_sample_rate, 0, NULL);
    if (result >= 0)
        result = swr_init(s_resampler);
    s_resampler_output_channels = output.nb_channels;
    s_resampler_input_channels = input.nb_channels;
    av_channel_layout_uninit(&output);
    av_channel_layout_uninit(&input);
    if (result < 0)
        swr_free(&s_resampler);
    return reply(result < 0 ? result : 0, 0, 0, NULL, 0);
}

static int resampler_get_delay(unsigned char const* payload, uint32_t length)
{
    int64_t base;
    if (!s_resampler || length < sizeof(base))
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    memcpy(&base, payload, sizeof(base));
    return reply(0, 0, swr_get_delay(s_resampler, base), NULL, 0);
}

static int resampler_convert(unsigned char const* payload, uint32_t length)
{
    struct avch_resampler_convert request;
    if (!s_resampler || length < sizeof(request))
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    memcpy(&request, payload, sizeof(request));
    if (request.output_frame_capacity < 0 || request.input_frame_count < 0 || request.input_channel_count != s_resampler_input_channels)
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    uint64_t input_plane = (uint64_t)request.input_frame_count * sizeof(float);
    if (request.has_input && sizeof(request) + input_plane * (uint64_t)request.input_channel_count > length)
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);

    uint8_t const* input_planes[AVCH_MAX_CHANNELS];
    for (int channel = 0; channel < request.input_channel_count; channel++)
        input_planes[channel] = payload + sizeof(request) + input_plane * (uint64_t)channel;

    uint64_t output_plane = (uint64_t)request.output_frame_capacity * sizeof(float);
    float* output = malloc(output_plane * (uint64_t)s_resampler_output_channels + 1);
    if (!output)
        return reply(AVERROR(ENOMEM), 0, 0, NULL, 0);
    uint8_t* output_planes[AVCH_MAX_CHANNELS];
    for (int channel = 0; channel < s_resampler_output_channels; channel++)
        output_planes[channel] = (uint8_t*)output + output_plane * (uint64_t)channel;

    int converted = swr_convert(s_resampler, output_planes, request.output_frame_capacity,
        request.has_input ? input_planes : NULL, request.has_input ? request.input_frame_count : 0);
    int status;
    if (converted < 0) {
        status = reply(converted, 0, 0, NULL, 0);
    } else {
        // The planes back to back, each of the frames converted.
        uint64_t used = (uint64_t)converted * sizeof(float);
        for (int channel = 1; channel < s_resampler_output_channels; channel++)
            memmove((uint8_t*)output + used * (uint64_t)channel, output_planes[channel], used);
        status = reply(converted, 0, 0, output, (uint32_t)(used * (uint64_t)s_resampler_output_channels));
    }
    free(output);
    return status;
}

static void* serve(void* argument);

// AVCH_OPEN_CHANNEL: serve the socket that came with the request on a thread of its own.
static int open_channel(void)
{
    int fd = s_received_fd;
    s_received_fd = -1;
    if (fd < 0)
        return reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, 2 * 1024 * 1024);
    pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    pthread_t thread;
    int error = pthread_create(&thread, &attributes, serve, (void*)(intptr_t)fd);
    pthread_attr_destroy(&attributes);
    if (error != 0) {
        close(fd);
        return reply(AVERROR(error), 0, 0, NULL, 0);
    }
    return reply(0, 0, 0, NULL, 0);
}

// One channel's requests, until its socket closes; then its decoder or resampler goes.
static void* serve(void* argument)
{
    s_fd = (int)(intptr_t)argument;
    for (;;) {
        struct avch_request request;
        if (read_all(&request, sizeof(request)) < 0)
            break;
        unsigned char* payload = buffer_of(request.length + 1);
        if (!payload || read_all(payload, request.length) < 0)
            break;
        int result;
        switch (request.op) {
        case AVCH_HELLO:
            result = hello();
            break;
        case AVCH_DECODER_CREATE:
            result = decoder_create(payload, request.length);
            break;
        case AVCH_DECODER_SEND_PACKET:
            result = send_packet(payload, request.length);
            break;
        case AVCH_DECODER_SEND_END_OF_STREAM:
            result = send_end_of_stream();
            break;
        case AVCH_DECODER_RECEIVE_FRAME:
            result = receive_frame();
            break;
        case AVCH_DECODER_SET_FRAME_BUFFER:
            result = set_frame_buffer(payload, request.length);
            break;
        case AVCH_DECODER_COPY_FRAME:
            result = copy_frame();
            break;
        case AVCH_DECODER_FLUSH:
            if (s_codec_context)
                avcodec_flush_buffers(s_codec_context);
            result = reply(0, 0, 0, NULL, 0);
            break;
        case AVCH_RESAMPLER_INIT:
            result = resampler_init(payload, request.length);
            break;
        case AVCH_RESAMPLER_GET_DELAY:
            result = resampler_get_delay(payload, request.length);
            break;
        case AVCH_OPEN_CHANNEL:
            result = open_channel();
            break;
        case AVCH_RESAMPLER_CONVERT:
            result = resampler_convert(payload, request.length);
            break;
        default:
            result = reply(AVCH_STATUS_BAD_REQUEST, 0, 0, NULL, 0);
            break;
        }
        if (result < 0)
            break;
    }


    av_packet_free(&s_packet);
    av_frame_free(&s_frame);
    avcodec_free_context(&s_codec_context);
    swr_free(&s_resampler);
    if (s_frame_buffer)
        munmap(s_frame_buffer, s_frame_buffer_size);
    s_frame_buffer = NULL;
    if (s_received_fd >= 0)
        close(s_received_fd);
    s_received_fd = -1;
    free(s_buffer);
    s_buffer = NULL;
    s_buffer_size = 0;
    if (s_fd != AVCH_HELPER_FD)
        close(s_fd);
    return NULL;
}

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    signal(SIGPIPE, SIG_IGN);
    av_log_set_level(AV_LOG_ERROR);
    // The engine's process holds fd 3 open while it lives; when it goes, so does this, channels and all.
    serve((void*)(intptr_t)AVCH_HELPER_FD);
    return 0;
}
