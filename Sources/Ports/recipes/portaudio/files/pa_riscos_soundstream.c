/*
 * PortAudio host API for RiscOS-64: output through SoundStream
 * (Sources.HWSupport.Sound.SoundStream), the stream SharedSound mixes with
 * every other program's sound (Doc.Plans.Audio 3.3), as SDL's "riscos"
 * driver does (recipes/sdl2).  One output device, 16-bit stereo at the
 * rate the program asks for, any from 8 kHz to 192 kHz: SoundStream_Open
 * takes it and SharedSound resamples each stream to the output's rate.
 * Until 24/11/2026 only the output's own rate was accepted, and on the
 * Pinebook Pro that is 46875 Hz (12 MHz / 256), which no program asks
 * for: Audacity said "Error opening sound device" for every project
 * rate, where the Pi's 48000 Hz worked; mono is
 * written as both channels.  No input (SoundStream has none).  A callback
 * stream runs a thread that calls the program's callback and writes each
 * buffer with SoundStream_Write, which waits while the ring is full, so
 * the ring paces it.  Blocking streams write the same way.
 *
 * Written for RiscOS-64 (recipes/portaudio, tports6 21/11/2026), under
 * PortAudio's own licence (MIT-style, LICENSE.txt), starting from
 * src/hostapi/skeleton.
 */
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include <time.h>
#include "pa_util.h"
#include "pa_allocation.h"
#include "pa_hostapi.h"
#include "pa_stream.h"
#include "pa_cpuload.h"
#include "pa_process.h"

PaError PaRiscOS_Initialize( PaUtilHostApiRepresentation **hostApi, PaHostApiIndex index );

#define XSoundStream_Open  0xA1EC0
#define XSoundStream_Close 0xA1EC1
#define XSoundStream_Write 0xA1EC2

typedef struct { long r[4]; } swi_regs;

/* A SWI with up to four registers in, x10 the number; the V flag (bit 28
 * of NZCV) set means x0 is an error block. */
static int riscos_swi( long number, swi_regs *regs )
{
    register long x0 __asm__("x0") = regs->r[0];
    register long x1 __asm__("x1") = regs->r[1];
    register long x2 __asm__("x2") = regs->r[2];
    register long x3 __asm__("x3") = regs->r[3];
    register long x10 __asm__("x10") = number;
    long nzcv;
    __asm__ volatile( "svc #0\n\tmrs %5, nzcv"
                      : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x10), "=r"(nzcv)
                      : : "memory", "cc", "x4", "x5", "x6", "x7", "x8", "x9", "x11", "x12",
                          "x13", "x14", "x15", "x16", "x17" );
    regs->r[0] = x0; regs->r[1] = x1; regs->r[2] = x2; regs->r[3] = x3;
    return ( nzcv >> 28 ) & 1;
}

typedef struct
{
    PaUtilHostApiRepresentation inheritedHostApiRep;
    PaUtilStreamInterface callbackStreamInterface;
    PaUtilStreamInterface blockingStreamInterface;
    PaUtilAllocationGroup *allocations;
    double outputRate;
} PaRiscOSHostApi;

typedef struct
{
    PaUtilStreamRepresentation streamRepresentation;
    PaUtilCpuLoadMeasurer cpuLoadMeasurer;
    PaUtilBufferProcessor bufferProcessor;
    long handle;                 /* the SoundStream stream, 0 when closed */
    int channels;                /* the caller's, 1 or 2 */
    unsigned long framesPerHostBuffer;
    int16_t *hostBuffer;         /* the caller's channels */
    int16_t *stereoBuffer;       /* what is written */
    pthread_t thread;
    volatile int threadRunning, stopRequested, abortRequested, active, isCallback;
    double rate, startTime;
} PaRiscOSStream;

static double now( void )
{
    struct timespec t;
    clock_gettime( CLOCK_MONOTONIC, &t );
    return t.tv_sec + t.tv_nsec / 1e9;
}

static double query_rate( void )
{
    swi_regs r = { { 0, 0, (long)(uintptr_t)"PortAudio", 0 } };
    double rate;
    if( riscos_swi( XSoundStream_Open, &r ) ) return 0.;
    rate = (double)r.r[3];
    { swi_regs c = { { r.r[0], 1, 0, 0 } }; (void)riscos_swi( XSoundStream_Close, &c ); }
    return rate;
}

/* Write frames of the caller's channels, as stereo. */
static int write_frames( PaRiscOSStream *s, const int16_t *src, unsigned long frames )
{
    const int16_t *out = src;
    size_t bytes = frames * 4, done = 0;
    if( s->channels == 1 )
    {
        unsigned long i;
        for( i = 0; i < frames; i++ ) s->stereoBuffer[2*i] = s->stereoBuffer[2*i+1] = src[i];
        out = s->stereoBuffer;
    }
    while( done < bytes && !s->abortRequested )
    {
        swi_regs r = { { s->handle, (long)(uintptr_t)((const char *)out + done), (long)(bytes - done), 1 } };
        if( riscos_swi( XSoundStream_Write, &r ) || r.r[2] == 0 ) return -1;
        done += (size_t)r.r[2];
    }
    return 0;
}

static void *callback_thread( void *arg )
{
    PaRiscOSStream *s = arg;
    int result = paContinue;
    while( !s->stopRequested && !s->abortRequested && result == paContinue )
    {
        PaStreamCallbackTimeInfo timeInfo = { 0, 0, 0 };
        unsigned long frames;
        timeInfo.currentTime = now() - s->startTime;
        timeInfo.outputBufferDacTime = timeInfo.currentTime;
        PaUtil_BeginCpuLoadMeasurement( &s->cpuLoadMeasurer );
        PaUtil_BeginBufferProcessing( &s->bufferProcessor, &timeInfo, 0 );
        PaUtil_SetOutputFrameCount( &s->bufferProcessor, s->framesPerHostBuffer );
        PaUtil_SetInterleavedOutputChannels( &s->bufferProcessor, 0, s->hostBuffer, s->channels );
        frames = PaUtil_EndBufferProcessing( &s->bufferProcessor, &result );
        PaUtil_EndCpuLoadMeasurement( &s->cpuLoadMeasurer, frames );
        if( frames > 0 && write_frames( s, s->hostBuffer, frames ) != 0 ) break;
    }
    s->active = 0;
    if( s->streamRepresentation.streamFinishedCallback )
        s->streamRepresentation.streamFinishedCallback( s->streamRepresentation.userData );
    return NULL;
}

static void Terminate( struct PaUtilHostApiRepresentation *hostApi )
{
    PaRiscOSHostApi *h = (PaRiscOSHostApi *)hostApi;
    if( h->allocations )
    {
        PaUtil_FreeAllAllocations( h->allocations );
        PaUtil_DestroyAllocationGroup( h->allocations );
    }
    PaUtil_FreeMemory( h );
}

/* Any rate SharedSound can resample from (SoundStream_Open R1). */
static int rate_ok( double rate )
{
    return rate >= 8000. && rate <= 192000.;
}

static PaError IsFormatSupported( struct PaUtilHostApiRepresentation *hostApi,
                                  const PaStreamParameters *in, const PaStreamParameters *out,
                                  double sampleRate )
{
    (void)hostApi;
    if( in ) return paInvalidDevice;
    if( !out ) return paInvalidDevice;
    if( out->device != 0 ) return paInvalidDevice;
    if( out->channelCount < 1 || out->channelCount > 2 ) return paInvalidChannelCount;
    if( out->hostApiSpecificStreamInfo ) return paIncompatibleHostApiSpecificStreamInfo;
    if( !rate_ok( sampleRate ) ) return paInvalidSampleRate;
    return paFormatIsSupported;
}

static PaError CloseStream( PaStream *stream );
static PaError StartStream( PaStream *stream );
static PaError StopStream( PaStream *stream );
static PaError AbortStream( PaStream *stream );
static PaError IsStreamStopped( PaStream *s ) { return !((PaRiscOSStream *)s)->active; }
static PaError IsStreamActive( PaStream *s ) { return ((PaRiscOSStream *)s)->active; }
static PaTime GetStreamTime( PaStream *s ) { return now() - ((PaRiscOSStream *)s)->startTime; }
static double GetStreamCpuLoad( PaStream *s )
{
    return PaUtil_GetCpuLoad( &((PaRiscOSStream *)s)->cpuLoadMeasurer );
}

static PaError WriteStream( PaStream *stream, const void *buffer, unsigned long frames )
{
    PaRiscOSStream *s = stream;
    /* The caller's format through the buffer processor, a host buffer at a time. */
    const void *userBuffer = buffer;
    while( frames > 0 )
    {
        unsigned long n = frames < s->framesPerHostBuffer ? frames : s->framesPerHostBuffer;
        PaUtil_SetOutputFrameCount( &s->bufferProcessor, n );
        PaUtil_SetInterleavedOutputChannels( &s->bufferProcessor, 0, s->hostBuffer, s->channels );
        n = PaUtil_CopyOutput( &s->bufferProcessor, &userBuffer, n );
        if( n == 0 || write_frames( s, s->hostBuffer, n ) != 0 ) return paUnanticipatedHostError;
        frames -= n;
    }
    return paNoError;
}

static PaError ReadStream( PaStream *s, void *b, unsigned long f ) { (void)s; (void)b; (void)f; return paCanNotReadFromAnOutputOnlyStream; }
static signed long GetStreamReadAvailable( PaStream *s ) { (void)s; return paCanNotReadFromAnOutputOnlyStream; }
static signed long GetStreamWriteAvailable( PaStream *s ) { return (signed long)((PaRiscOSStream *)s)->framesPerHostBuffer; }

static PaError OpenStream( struct PaUtilHostApiRepresentation *hostApi, PaStream **out,
                           const PaStreamParameters *in, const PaStreamParameters *outp,
                           double sampleRate, unsigned long framesPerBuffer, PaStreamFlags flags,
                           PaStreamCallback *callback, void *userData )
{
    PaRiscOSHostApi *h = (PaRiscOSHostApi *)hostApi;
    PaRiscOSStream *s;
    PaError e;
    swi_regs r;
    unsigned long hostFrames;

    if( in || !outp ) return paInvalidDevice;
    if( outp->device != 0 ) return paInvalidDevice;
    if( outp->channelCount < 1 || outp->channelCount > 2 ) return paInvalidChannelCount;
    if( outp->hostApiSpecificStreamInfo ) return paIncompatibleHostApiSpecificStreamInfo;
    if( !rate_ok( sampleRate ) ) return paInvalidSampleRate;
    if( flags & paPlatformSpecificFlags ) return paInvalidFlag;

    /* A host buffer of the latency asked for, at least 10 ms. */
    hostFrames = (unsigned long)( outp->suggestedLatency * sampleRate );
    if( hostFrames < sampleRate / 100 ) hostFrames = (unsigned long)( sampleRate / 100 );
    if( framesPerBuffer != paFramesPerBufferUnspecified && hostFrames < framesPerBuffer ) hostFrames = framesPerBuffer;

    s = PaUtil_AllocateMemory( sizeof *s );
    if( !s ) return paInsufficientMemory;
    memset( s, 0, sizeof *s );
    s->channels = outp->channelCount;
    s->framesPerHostBuffer = hostFrames;
    s->rate = sampleRate;
    s->hostBuffer = PaUtil_AllocateMemory( hostFrames * 2 * sizeof(int16_t) );
    s->stereoBuffer = PaUtil_AllocateMemory( hostFrames * 2 * sizeof(int16_t) );
    if( !s->hostBuffer || !s->stereoBuffer ) { e = paInsufficientMemory; goto fail; }

    PaUtil_InitializeStreamRepresentation( &s->streamRepresentation,
        callback ? &h->callbackStreamInterface : &h->blockingStreamInterface, callback, userData );
    PaUtil_InitializeCpuLoadMeasurer( &s->cpuLoadMeasurer, sampleRate );
    e = PaUtil_InitializeBufferProcessor( &s->bufferProcessor, 0, 0, 0,
            outp->channelCount, outp->sampleFormat, paInt16, sampleRate, flags,
            framesPerBuffer, hostFrames, paUtilFixedHostBufferSize, callback, userData );
    if( e != paNoError ) goto fail;
    s->streamRepresentation.streamInfo.inputLatency = 0;
    s->streamRepresentation.streamInfo.outputLatency =
        (PaTime)( 3 * hostFrames + PaUtil_GetBufferProcessorOutputLatencyFrames( &s->bufferProcessor ) ) / sampleRate;
    s->streamRepresentation.streamInfo.sampleRate = sampleRate;
    s->isCallback = callback != NULL;

    r.r[0] = 0; r.r[1] = (long)sampleRate; r.r[2] = (long)(uintptr_t)"PortAudio"; r.r[3] = (long)( hostFrames * 4 );
    if( riscos_swi( XSoundStream_Open, &r ) )
    {
        PaUtil_TerminateBufferProcessor( &s->bufferProcessor );
        e = paDeviceUnavailable;
        goto fail;
    }
    s->handle = r.r[0];
    *out = (PaStream *)s;
    return paNoError;
fail:
    if( s->hostBuffer ) PaUtil_FreeMemory( s->hostBuffer );
    if( s->stereoBuffer ) PaUtil_FreeMemory( s->stereoBuffer );
    PaUtil_FreeMemory( s );
    return e;
}

static PaError StartStream( PaStream *stream )
{
    PaRiscOSStream *s = stream;
    PaUtil_ResetBufferProcessor( &s->bufferProcessor );
    s->stopRequested = s->abortRequested = 0;
    s->startTime = now();
    s->active = 1;
    if( s->isCallback )
    {
        if( pthread_create( &s->thread, NULL, callback_thread, s ) != 0 ) { s->active = 0; return paUnanticipatedHostError; }
        s->threadRunning = 1;
    }
    return paNoError;
}

static PaError finish( PaRiscOSStream *s )
{
    if( s->threadRunning ) { pthread_join( s->thread, NULL ); s->threadRunning = 0; }
    s->active = 0;
    return paNoError;
}

static PaError StopStream( PaStream *stream ) { PaRiscOSStream *s = stream; s->stopRequested = 1; return finish( s ); }
static PaError AbortStream( PaStream *stream ) { PaRiscOSStream *s = stream; s->abortRequested = 1; return finish( s ); }

static PaError CloseStream( PaStream *stream )
{
    PaRiscOSStream *s = stream;
    if( s->active ) AbortStream( stream );
    if( s->handle ) { swi_regs c = { { s->handle, 1, 0, 0 } }; (void)riscos_swi( XSoundStream_Close, &c ); }
    PaUtil_TerminateBufferProcessor( &s->bufferProcessor );
    PaUtil_TerminateStreamRepresentation( &s->streamRepresentation );
    PaUtil_FreeMemory( s->hostBuffer );
    PaUtil_FreeMemory( s->stereoBuffer );
    PaUtil_FreeMemory( s );
    return paNoError;
}

PaError PaRiscOS_Initialize( PaUtilHostApiRepresentation **hostApi, PaHostApiIndex hostApiIndex )
{
    PaRiscOSHostApi *h;
    PaDeviceInfo *d;
    double rate = query_rate();

    h = PaUtil_AllocateMemory( sizeof *h );
    if( !h ) return paInsufficientMemory;
    memset( h, 0, sizeof *h );
    h->allocations = PaUtil_CreateAllocationGroup();
    if( !h->allocations ) { PaUtil_FreeMemory( h ); return paInsufficientMemory; }
    *hostApi = &h->inheritedHostApiRep;
    (*hostApi)->info.structVersion = 1;
    (*hostApi)->info.type = paInDevelopment;
    (*hostApi)->info.name = "RiscOS-64 SoundStream";
    (*hostApi)->info.defaultInputDevice = paNoDevice;
    (*hostApi)->info.defaultOutputDevice = paNoDevice;
    (*hostApi)->info.deviceCount = 0;
    h->outputRate = rate;
    if( rate > 0. )
    {
        (*hostApi)->deviceInfos = PaUtil_GroupAllocateMemory( h->allocations, sizeof(PaDeviceInfo *) );
        d = PaUtil_GroupAllocateMemory( h->allocations, sizeof(PaDeviceInfo) );
        if( !(*hostApi)->deviceInfos || !d ) { Terminate( *hostApi ); return paInsufficientMemory; }
        memset( d, 0, sizeof *d );
        d->structVersion = 2;
        d->hostApi = hostApiIndex;
        d->name = "SharedSound";
        d->maxInputChannels = 0;
        d->maxOutputChannels = 2;
        d->defaultLowOutputLatency = 0.04;
        d->defaultHighOutputLatency = 0.1;
        d->defaultLowInputLatency = d->defaultHighInputLatency = 0.;
        d->defaultSampleRate = rate;
        (*hostApi)->deviceInfos[0] = d;
        (*hostApi)->info.deviceCount = 1;
        (*hostApi)->info.defaultOutputDevice = 0;
    }
    (*hostApi)->Terminate = Terminate;
    (*hostApi)->OpenStream = OpenStream;
    (*hostApi)->IsFormatSupported = IsFormatSupported;
    PaUtil_InitializeStreamInterface( &h->callbackStreamInterface, CloseStream, StartStream, StopStream,
                                      AbortStream, IsStreamStopped, IsStreamActive, GetStreamTime,
                                      GetStreamCpuLoad, PaUtil_DummyRead, PaUtil_DummyWrite,
                                      PaUtil_DummyGetReadAvailable, PaUtil_DummyGetWriteAvailable );
    PaUtil_InitializeStreamInterface( &h->blockingStreamInterface, CloseStream, StartStream, StopStream,
                                      AbortStream, IsStreamStopped, IsStreamActive, GetStreamTime,
                                      PaUtil_DummyGetCpuLoad, ReadStream, WriteStream,
                                      GetStreamReadAvailable, GetStreamWriteAvailable );
    return paNoError;
}
