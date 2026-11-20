/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>
  Copyright 2026 RISC OS Developments Ltd

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/

/* The "riscos" audio driver for RiscOS-64 (Doc.Plans.Audio 3.3): SDL's
 * mixed output as one SoundStream stream (Sources.HWSupport.Sound.
 * SoundStream), which SharedSound mixes with every other program's sound.
 * The device is opened at the output's own rate, 16-bit stereo, so that
 * SDL's converter does any rate and format change; SDL's audio thread
 * writes each buffer with SoundStream_Write, which waits while the
 * stream's ring is full, so the ring paces the thread.  Upstream SDL2's
 * RISC OS port has no audio driver of its own (it uses OSS through
 * UnixLib); this one is RiscOS-64's. */

#include "../../SDL_internal.h"

#ifdef SDL_AUDIO_DRIVER_RISCOS

#include "SDL_audio.h"
#include "SDL_hints.h"
#include "../SDL_audio_c.h"
#include "../SDL_sysaudio.h"

#include <stdint.h>

#define _THIS SDL_AudioDevice *_this

/* SoundStream's SWIs (chunk &81EC0), with the X bit. */
#define XSoundStream_Open  0xA1EC0
#define XSoundStream_Close 0xA1EC1
#define XSoundStream_Write 0xA1EC2
#define XOS_SWINumberFromString 0x20039

struct SDL_PrivateAudioData
{
    long handle;
    Uint8 *mixbuf;
    Uint32 mixlen;
};

/* A SWI with up to four registers in, x10 the number (Doc.Interface.ABI);
 * the V flag (bit 28 of NZCV) set means x0 is an error block. */
typedef struct { long r[4]; } swi_regs;

static int riscos_swi(long number, swi_regs *regs)
{
    register long x0 __asm__("x0") = regs->r[0];
    register long x1 __asm__("x1") = regs->r[1];
    register long x2 __asm__("x2") = regs->r[2];
    register long x3 __asm__("x3") = regs->r[3];
    register long x10 __asm__("x10") = number;
    long nzcv;

    __asm__ volatile("svc #0\n\tmrs %5, nzcv"
                     : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x10), "=r"(nzcv)
                     :
                     : "x4", "x5", "x6", "x7", "x8", "x9", "x11", "x12", "x13", "x14",
                       "x15", "x16", "x17", "memory", "cc");
    regs->r[0] = x0;
    regs->r[1] = x1;
    regs->r[2] = x2;
    regs->r[3] = x3;
    return (nzcv & (1L << 28)) ? -1 : 0;
}

static const char *error_text(long block)
{
    return (const char *)(uintptr_t)(block + 4);
}

static void RISCOSAUDIO_CloseDevice(_THIS)
{
    if (_this->hidden->handle != 0) {
        swi_regs r = { { _this->hidden->handle, 1, 0, 0 } };   /* at once */
        (void)riscos_swi(XSoundStream_Close, &r);
    }
    SDL_free(_this->hidden->mixbuf);
    SDL_free(_this->hidden);
}

static int RISCOSAUDIO_OpenDevice(_THIS, const char *devname)
{
    swi_regs r;
    long out_rate;
    const char *name;

    (void)devname;
    _this->hidden = (struct SDL_PrivateAudioData *)SDL_calloc(1, sizeof(*_this->hidden));
    if (!_this->hidden) {
        return SDL_OutOfMemory();
    }

    /* The output's rate first (a stream opened at 0 Hz is at it), then the
     * stream at that rate with the buffer SDL will give it. */
    _this->spec.format = AUDIO_S16LSB;
    _this->spec.channels = 2;
    r.r[0] = 0; r.r[1] = 0; r.r[2] = (long)(uintptr_t)"SDL"; r.r[3] = 0;
    if (riscos_swi(XSoundStream_Open, &r) != 0) {
        return SDL_SetError("SoundStream_Open: %s", error_text(r.r[0]));
    }
    out_rate = r.r[3];
    {
        swi_regs c = { { r.r[0], 1, 0, 0 } };
        (void)riscos_swi(XSoundStream_Close, &c);
    }
    _this->spec.freq = (int)out_rate;
    SDL_CalculateAudioSpec(&_this->spec);

    r.r[0] = 0;
    r.r[1] = out_rate;
    name = SDL_GetHint(SDL_HINT_AUDIO_DEVICE_APP_NAME);
    if (!name || !*name) {
        name = SDL_GetHint(SDL_HINT_APP_NAME);
    }
    r.r[2] = (long)(uintptr_t)(name && *name ? name : "SDL");
    r.r[3] = (long)_this->spec.size;
    if (riscos_swi(XSoundStream_Open, &r) != 0) {
        return SDL_SetError("SoundStream_Open: %s", error_text(r.r[0]));
    }
    _this->hidden->handle = r.r[0];

    _this->hidden->mixlen = _this->spec.size;
    _this->hidden->mixbuf = (Uint8 *)SDL_malloc(_this->hidden->mixlen);
    if (!_this->hidden->mixbuf) {
        return SDL_OutOfMemory();
    }
    SDL_memset(_this->hidden->mixbuf, _this->spec.silence, _this->spec.size);
    return 0;
}

static void RISCOSAUDIO_PlayDevice(_THIS)
{
    struct SDL_PrivateAudioData *h = _this->hidden;
    Uint32 done = 0;

    while (done < h->mixlen && SDL_AtomicGet(&_this->enabled)) {
        swi_regs r = { { h->handle, (long)(uintptr_t)(h->mixbuf + done), (long)(h->mixlen - done), 1 } };
        if (riscos_swi(XSoundStream_Write, &r) != 0 || r.r[2] == 0) {
            SDL_OpenedAudioDeviceDisconnected(_this);
            return;
        }
        done += (Uint32)r.r[2];
    }
}

static Uint8 *RISCOSAUDIO_GetDeviceBuf(_THIS)
{
    return _this->hidden->mixbuf;
}

static SDL_bool RISCOSAUDIO_Init(SDL_AudioDriverImpl *impl)
{
    swi_regs r = { { 0, (long)(uintptr_t)"SoundStream_Open", 0, 0 } };

    if (riscos_swi(XOS_SWINumberFromString, &r) != 0) {
        SDL_SetError("riscos: no SoundStream module");
        return SDL_FALSE;
    }
    impl->OpenDevice = RISCOSAUDIO_OpenDevice;
    impl->PlayDevice = RISCOSAUDIO_PlayDevice;
    impl->GetDeviceBuf = RISCOSAUDIO_GetDeviceBuf;
    impl->CloseDevice = RISCOSAUDIO_CloseDevice;
    impl->OnlyHasDefaultOutputDevice = SDL_TRUE;
    return SDL_TRUE;
}

AudioBootStrap RISCOSAUDIO_bootstrap = {
    "riscos", "RiscOS-64 SoundStream", RISCOSAUDIO_Init, SDL_FALSE
};

#endif /* SDL_AUDIO_DRIVER_RISCOS */
