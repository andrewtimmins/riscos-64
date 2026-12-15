/* wintone.exe [seconds] [amplitude]: a Windows ARM64 console program that
 * plays 48 kHz 16-bit stereo through winmm's waveOut for the given time
 * (default 20 s), so that Wine's sound path (winmm, mmdevapi, winepulse.drv,
 * our libpulse, SoundStream) can be watched in *SoundStreams.  The default
 * signal is inaudible: +-8 (about -72 dBFS) at half the sample rate, which
 * is not digital silence (a driver that stops on silence keeps running).
 * An amplitude of 3000 or so gives a 1 kHz tone that can be heard.
 * Doc.Plans.WindowsSubsystem 5. */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>

#define RATE    48000
#define BUFS    4
#define FRAMES  (RATE / 20)                     /* 50 ms a buffer */

static short data[BUFS][FRAMES * 2];

static void fill(short *p, int amp, unsigned long *phase)
{
  for (int i = 0; i < FRAMES; i++, (*phase)++) {
    short v;
    if (amp <= 64)
      v = (short)((*phase & 1) ? -amp : amp);   /* half the sample rate */
    else
      v = (short)(((*phase / 24) & 1) ? -amp : amp); /* a 1 kHz square */
    p[2 * i] = p[2 * i + 1] = v;
  }
}

int main(int argc, char **argv)
{
  int           seconds = argc > 1 ? atoi(argv[1]) : 20;
  int           amp = argc > 2 ? atoi(argv[2]) : 8;
  WAVEFORMATEX  wf = { WAVE_FORMAT_PCM, 2, RATE, RATE * 4, 4, 16, 0 };
  HWAVEOUT      wo;
  WAVEHDR       h[BUFS];
  HANDLE        ev = CreateEventA(NULL, FALSE, FALSE, NULL);
  unsigned long phase = 0, queued = 0, total = (unsigned long)seconds * 20;
  MMRESULT      r;

  printf("wintone: %u wave out device(s)\n", waveOutGetNumDevs());
  r = waveOutOpen(&wo, WAVE_MAPPER, &wf, (DWORD_PTR)ev, 0, CALLBACK_EVENT);
  if (r != MMSYSERR_NOERROR) {
    printf("wintone: waveOutOpen failed: %u\n", r);
    return 1;
  }
  for (int b = 0; b < BUFS; b++) {
    ZeroMemory(&h[b], sizeof h[b]);
    h[b].lpData = (LPSTR)data[b];
    h[b].dwBufferLength = sizeof data[b];
    waveOutPrepareHeader(wo, &h[b], sizeof h[b]);
    fill(data[b], amp, &phase);
    waveOutWrite(wo, &h[b], sizeof h[b]);
    queued++;
  }
  while (queued < total) {
    WaitForSingleObject(ev, 1000);
    for (int b = 0; b < BUFS && queued < total; b++)
      if (h[b].dwFlags & WHDR_DONE) {
        fill(data[b], amp, &phase);
        waveOutWrite(wo, &h[b], sizeof h[b]);
        queued++;
      }
  }
  for (int b = 0; b < BUFS; b++)
    while (!(h[b].dwFlags & WHDR_DONE))
      WaitForSingleObject(ev, 1000);
  for (int b = 0; b < BUFS; b++)
    waveOutUnprepareHeader(wo, &h[b], sizeof h[b]);
  waveOutClose(wo);
  printf("wintone: played %lu buffers (%lu bytes)\n", queued, queued * (unsigned long)sizeof data[0]);
  return 0;
}
