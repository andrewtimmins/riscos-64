/* The host APIs PortAudio offers on RiscOS-64 (recipes/portaudio): only
 * SoundStream (pa_riscos_soundstream.c), in place of pa_unix_hostapis.c's
 * ALSA, OSS and JACK, none of which is here. */
#include "pa_hostapi.h"
PaError PaRiscOS_Initialize( PaUtilHostApiRepresentation **hostApi, PaHostApiIndex index );
PaUtilHostApiInitializer *paHostApiInitializers[] = { PaRiscOS_Initialize, 0 };
int paDefaultHostApiIndex = 0;
