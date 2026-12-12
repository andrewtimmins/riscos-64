/* v7uapi.c: the sizes of the host's own <drm/v3d_drm.h> (Linux's uapi,
 * MIT), kept apart from v7host.c so that the two headers never meet in one
 * file (they define the same names).  Copyright 2026 RISC OS Developments
 * Ltd; Apache 2.0, as v7host.c. */

#include <stddef.h>
#include <drm/v3d_drm.h>

extern const size_t host_sizes[8];
const size_t host_sizes[8] = {
	sizeof(struct drm_v3d_submit_cl), sizeof(struct drm_v3d_wait_bo),
	sizeof(struct drm_v3d_create_bo), sizeof(struct drm_v3d_mmap_bo),
	sizeof(struct drm_v3d_get_param), sizeof(struct drm_v3d_get_bo_offset),
	sizeof(struct drm_v3d_submit_tfu), sizeof(struct drm_v3d_submit_csd),
};
