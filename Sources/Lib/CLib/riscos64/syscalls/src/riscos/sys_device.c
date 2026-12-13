/* Devices that modules answer for under /dev: a GPU's DRM device
 * (/dev/dri/renderD128), a V4L2 decoder, encoder or camera
 * (/dev/video<n>), a pad's evdev (/dev/input/event<n>).
 *
 * Each is a source of descriptors named by its module's SWI chunk, and
 * answers the device convention: its chunk + &E takes the ioctl (R0 0),
 * the map (1), the export (2) and the munmap question (3), and its errors
 * are the chunk plus Linux's errno.  Which sources are devices the kernel
 * says (OS_Descriptor 43, DeviceSources; Doc.Interface.Programs), so no
 * module is named here: a new GPU or camera needs nothing in this file.
 *
 * What the kernel said is kept, a word for each source (its chunk, and
 * whether its devices are under input/), and asked again whenever a
 * source is not found in it, since devices come and go.  The words are
 * written and read whole, so the threads of a task share them unlocked. */

#include <string.h>
#include "riscos.h"

#define KNOWN       16
#define KNOWN_INPUT (1ul << 32)

static unsigned long known[KNOWN];

static void ask_kernel(void)
{
	unsigned long found[KNOWN];
	unsigned      n = 0;
	long          r[10], index = 0;
	char          name[48];

	while (n < KNOWN) {
		__riscos_regs(r);
		r[0] = 43; r[1] = index; r[2] = (long)name; r[3] = sizeof name;
		if (__riscos_call(OS_Descriptor, r) < 0 || r[0] == -1) break;
		index = r[1];
		unsigned long word = (unsigned long)(unsigned)r[0] |
		                     (strncmp(name, "input/", 6) == 0 ? KNOWN_INPUT : 0);
		unsigned i;
		for (i = 0; i < n && found[i] != word; i++);
		if (i == n) found[n++] = word;
	}
	for (unsigned i = 0; i < KNOWN; i++)
		__atomic_store_n(&known[i], i < n ? found[i] : 0, __ATOMIC_RELAXED);
}

/* The word for source, 0 if it is no device's; the kernel asked once more
 * if it is not known. */
static unsigned long word_of(unsigned long source)
{
	for (int pass = 0; pass < 2; pass++) {
		for (unsigned i = 0; i < KNOWN; i++) {
			unsigned long w = __atomic_load_n(&known[i], __ATOMIC_RELAXED);
			if (w != 0 && (w & 0xFFFFFFFFul) == source) return w;
		}
		if (pass == 0) ask_kernel();
	}
	return 0;
}

hidden unsigned long riscos_drm_swi(long source)
{
	return source > 0 && word_of((unsigned long)source) != 0
	       ? (unsigned long)source + RISCOS_DRM_SWI_OFFSET : 0;
}

hidden int riscos_device_is_input(long source)
{
	return source > 0 && (word_of((unsigned long)source) & KNOWN_INPUT) != 0;
}

/* Linux's errno for a device's error, 0 if number is no device's.  The
 * errors run from the chunk to the chunk + &7F, so into the next chunk:
 * the error's own chunk is looked at first, then the one before.  An
 * input device's error 1 is its own (5.30 Joystick's BadJoy, &43F41),
 * not EPERM.  Only what is known already: no SWI on an error's way. */
hidden int riscos_device_errno(unsigned number)
{
	for (unsigned back = 0; back < 2; back++) {
		unsigned long chunk = (number & ~0x3Fu) - back * 0x40u;
		for (unsigned i = 0; i < KNOWN; i++) {
			unsigned long w = __atomic_load_n(&known[i], __ATOMIC_RELAXED);
			if (w == 0 || (w & 0xFFFFFFFFul) != chunk || number <= chunk) continue;
			if ((w & KNOWN_INPUT) != 0 && number == chunk + 1) return 0;
			return (int)(number - chunk);
		}
	}
	return 0;
}

/* munmap of a range no mapping of the task's has: whether some device's
 * buffer it was (each device's chunk + &E, reason 3), 1 if one says so. */
hidden int riscos_device_unmap(unsigned long at, unsigned long length)
{
	long r[10];

	ask_kernel();
	for (unsigned i = 0; i < KNOWN; i++) {
		unsigned long w = __atomic_load_n(&known[i], __ATOMIC_RELAXED);
		if (w == 0 || (w & KNOWN_INPUT) != 0) continue;
		__riscos_regs(r);
		r[0] = 3; r[1] = (long)at; r[2] = (long)length;
		if (__riscos_call((w & 0xFFFFFFFFul) + RISCOS_DRM_SWI_OFFSET, r) == 0 && r[0] == 1)
			return 1;
	}
	return 0;
}
