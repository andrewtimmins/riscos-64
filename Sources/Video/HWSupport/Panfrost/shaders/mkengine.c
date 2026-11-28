/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* mkengine: PanEngine's shaders and descriptor templates, made on the
 * build machine (Doc.Plans.GPUCompositor 5.3, stage 3).  A host program,
 * linked with the build machine's own build of Mesa 25.2.8's NIR and
 * Midgard compiler (MIT; see build.sh), never with anything that reaches
 * the target.  Its output, h.engine_bin, is checked in: the Panfrost
 * module copies the shader words into a buffer object and patches the
 * GPU addresses into the templates.
 *
 * The engine is compute only: each invocation is PXS[op] destination
 * pixels side by side, 16 by 8 invocations a workgroup (Midgard's limit is 128), and reads and
 * writes memory with global loads and stores (no textures, no tiler, no
 * framebuffer descriptor).  Its parameters are uniform buffer 0:
 *
 *   word 0 dst address low, 1 high, 2 dst stride (bytes), 3 src address low
 *        4 src address high, 5 src stride, 6 width, 7 height
 *        8 colour (FILL), 9 alpha 0-255, 10 flags: 1 swap red and blue,
 *          2 use the source's alpha, 11 unused
 *
 * The operations, all exact against the CPU (c.engine's reference):
 *   COPY   d = s (red and blue swapped if asked)
 *   FILL   d = over(colour, d, alpha)
 *   BLEND  d = over(s, d, a), a = alpha, or muld(alpha, s's alpha) if flag 2
 * where over() is the V3D engine's, on all four bytes:
 *   muld(s, a) + muld(d, 255 - a), clamped to 255; muld(x, y) = (x y + 127) / 255.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "compiler/nir/nir.h"
#include "compiler/nir/nir_builder.h"
#include "panfrost/midgard/midgard_compile.h"
#include "panfrost/util/pan_ir.h"
#include "util/u_dynarray.h"

#define PAN_ARCH 5
#include "genxml/gen_macros.h"
#include "lib/pan_shader.h"

#define GPU_ID   (0x0860u << 16)          /* Mali-T860 */
#define WG_X     16u
#define WG_Y     8u

/* Fill and blend five ways each: scalar at 1 and 2 pixels an invocation
 * (14.12), and with the four bytes of a pixel as one vector (Midgard's
 * ALUs are 4 by 32 bits wide, so over() is a handful of vector
 * instructions instead of four times as many scalar ones) at 1, 2 and 4
 * pixels an invocation (14.13).  The module times them all at its start
 * and uses the fastest of those its self-test found exact. */
enum { OP_COPY, OP_FILL, OP_BLEND, OP_FILL2, OP_BLEND2,
       OP_FILLV, OP_BLENDV, OP_FILLV2, OP_BLENDV2, OP_FILLV4, OP_BLENDV4, OPS };
static const char *const op_name[OPS] = { "copy", "fill", "blend", "fill2", "blend2",
	"fillv", "blendv", "fillv2", "blendv2", "fillv4", "blendv4" };
static const unsigned op_kind[OPS] = { OP_COPY, OP_FILL, OP_BLEND, OP_FILL, OP_BLEND,
	OP_FILL, OP_BLEND, OP_FILL, OP_BLEND, OP_FILL, OP_BLEND };
static const bool op_vec[OPS] = { false, false, false, false, false,
	true, true, true, true, true, true };
/* Pixels an invocation, side by side, by operation: 4 for the copy (414
 * against 260 Mpx/s), 1 or 2 for scalar fill and blend (they need more
 * registers, and fewer threads ran: 14.9), 1, 2 or 4 for the vector ones. */
static const unsigned PXS[OPS] = { 4u, 1u, 1u, 2u, 2u, 1u, 1u, 2u, 2u, 4u, 4u };

/* (x * y + 127) / 255 for x, y in 0..255, without a divide:
 * floor(t / 255) = (t + 1 + (t >> 8)) >> 8 for 0 <= t < 65536. */
static nir_def *muld(nir_builder *b, nir_def *x, nir_def *y)
{
	nir_def *t = nir_iadd_imm(b, nir_imul(b, x, y), 127);
	return nir_ushr_imm(b, nir_iadd(b, nir_iadd_imm(b, t, 1), nir_ushr_imm(b, t, 8)), 8);
}

static nir_def *byte_of(nir_builder *b, nir_def *v, unsigned sh)
{
	return nir_iand_imm(b, nir_ushr_imm(b, v, sh), 0xFF);
}

static nir_def *over(nir_builder *b, nir_def *s, nir_def *d, nir_def *a)
{
	nir_def *na = nir_isub(b, nir_imm_int(b, 255), a), *out = nir_imm_int(b, 0);

	for (unsigned sh = 0; sh < 32; sh += 8) {
		nir_def *m = nir_iadd(b, muld(b, byte_of(b, s, sh), a), muld(b, byte_of(b, d, sh), na));
		m = nir_umin(b, m, nir_imm_int(b, 255));
		out = nir_ior(b, out, nir_ishl_imm(b, m, sh));
	}
	return out;
}

/* The same on all four bytes at once: the pixel's bytes as a vector of
 * four 32-bit lanes, each lane's arithmetic exactly the scalar's. */
static nir_def *over_vec(nir_builder *b, nir_def *s, nir_def *d, nir_def *a)
{
	nir_def *sh = nir_imm_ivec4(b, 0, 8, 16, 24);
	nir_def *sv = nir_iand_imm(b, nir_ushr(b, nir_vec4(b, s, s, s, s), sh), 0xFF);
	nir_def *dv = nir_iand_imm(b, nir_ushr(b, nir_vec4(b, d, d, d, d), sh), 0xFF);
	nir_def *av = nir_vec4(b, a, a, a, a);
	nir_def *nav = nir_isub(b, nir_imm_ivec4(b, 255, 255, 255, 255), av);
	nir_def *m = nir_umin(b, nir_iadd(b, muld(b, sv, av), muld(b, dv, nav)),
			      nir_imm_ivec4(b, 255, 255, 255, 255));

	m = nir_ishl(b, m, sh);
	return nir_ior(b, nir_ior(b, nir_channel(b, m, 0), nir_channel(b, m, 1)),
		       nir_ior(b, nir_channel(b, m, 2), nir_channel(b, m, 3)));
}

static nir_def *addr64(nir_builder *b, nir_def *lo, nir_def *hi, nir_def *off)
{
	return nir_iadd(b, nir_pack_64_2x32_split(b, lo, hi), nir_u2u64(b, off));
}

static nir_shader *build(unsigned op)
{
	nir_def *(*ov)(nir_builder *, nir_def *, nir_def *, nir_def *) = op_vec[op] ? over_vec : over;
	nir_builder b = nir_builder_init_simple_shader(MESA_SHADER_COMPUTE, &midgard_nir_options,
						       "panengine_%s", op_name[op]);
	nir_def *gid, *x, *y, *p0, *p1, *p2, *dst, *doff;

	b.shader->info.workgroup_size[0] = WG_X;
	b.shader->info.workgroup_size[1] = WG_Y;
	b.shader->info.workgroup_size[2] = 1;
	b.shader->info.num_ubos = 1;
	b.shader->info.internal = true;

	gid = nir_load_global_invocation_id(&b, 32);
	x = nir_channel(&b, gid, 0);
	y = nir_channel(&b, gid, 1);
	p0 = nir_load_ubo(&b, 4, 32, nir_imm_int(&b, 0), nir_imm_int(&b, 0), .align_mul = 16,
			  .align_offset = 0, .range_base = 0, .range = 48);
	p1 = nir_load_ubo(&b, 4, 32, nir_imm_int(&b, 0), nir_imm_int(&b, 16), .align_mul = 16,
			  .align_offset = 0, .range_base = 0, .range = 48);
	p2 = nir_load_ubo(&b, 4, 32, nir_imm_int(&b, 0), nir_imm_int(&b, 32), .align_mul = 16,
			  .align_offset = 0, .range_base = 0, .range = 48);

	x = nir_imul_imm(&b, x, PXS[op]);
	for (unsigned k = 0; k < PXS[op]; k++) {
		nir_def *xk = nir_iadd_imm(&b, x, k);

		nir_push_if(&b, nir_iand(&b, nir_ult(&b, xk, nir_channel(&b, p1, 2)),
					 nir_ult(&b, y, nir_channel(&b, p1, 3))));
		{
			doff = nir_iadd(&b, nir_imul(&b, y, nir_channel(&b, p0, 2)), nir_ishl_imm(&b, xk, 2));
			dst = addr64(&b, nir_channel(&b, p0, 0), nir_channel(&b, p0, 1), doff);
			if (op_kind[op] == OP_FILL) {
				nir_def *d = nir_load_global(&b, dst, 4, 1, 32);
				nir_store_global(&b, dst, 4, ov(&b, nir_channel(&b, p2, 0), d,
								  nir_channel(&b, p2, 1)), 1);
			} else {
				nir_def *soff = nir_iadd(&b, nir_imul(&b, y, nir_channel(&b, p1, 1)),
							 nir_ishl_imm(&b, xk, 2));
				nir_def *src = addr64(&b, nir_channel(&b, p0, 3), nir_channel(&b, p1, 0), soff);
				nir_def *s = nir_load_global(&b, src, 4, 1, 32);
				nir_def *flags = nir_channel(&b, p2, 2);
				nir_def *sw = nir_ior(&b, nir_iand_imm(&b, s, 0xFF00FF00u),
						      nir_ior(&b, nir_ishl_imm(&b, nir_iand_imm(&b, s, 0xFF), 16),
							      byte_of(&b, s, 16)));
				s = nir_bcsel(&b, nir_ine_imm(&b, nir_iand_imm(&b, flags, 1), 0), sw, s);
				if (op_kind[op] == OP_COPY) {
					nir_store_global(&b, dst, 4, s, 1);
				} else {
					nir_def *ga = nir_channel(&b, p2, 1);
					nir_def *a = nir_bcsel(&b, nir_ine_imm(&b, nir_iand_imm(&b, flags, 2), 0),
							       muld(&b, ga, nir_ushr_imm(&b, s, 24)), ga);
					nir_def *d = nir_load_global(&b, dst, 4, 1, 32);
					nir_store_global(&b, dst, 4, ov(&b, s, d, a), 1);
				}
			}
		}
		nir_pop_if(&b, NULL);
	}
	return b.shader;
}

static void words(FILE *f, const char *name, const void *p, size_t bytes)
{
	const uint32_t *w = p;

	fprintf(f, "static const uint32_t %s[%zu] = {", name, bytes / 4);
	for (size_t i = 0; i < bytes / 4; i++)
		fprintf(f, "%s0x%08Xu,", i % 6 ? " " : "\n\t", w[i]);
	fprintf(f, "\n};\n");
}

/* Where a 64-bit address field of a packed descriptor is: pack it with a
 * marker and look for it. */
static unsigned find64(const void *p, size_t bytes, uint64_t marker)
{
	for (size_t i = 0; i + 8 <= bytes; i += 4)
		if (memcmp((const uint8_t *)p + i, &marker, 8) == 0)
			return (unsigned)i;
	fprintf(stderr, "mkengine: marker %llx not found\n", (unsigned long long)marker);
	exit(1);
}

int main(int argc, char **argv)
{
	FILE *f;

	if (argc != 2) {
		fprintf(stderr, "Usage: mkengine <output header>\n");
		return 2;
	}
	/* The divide, checked for every input. */
	for (unsigned x = 0; x < 256; x++)
		for (unsigned y = 0; y < 256; y++) {
			unsigned t = x * y + 127;
			if (((t + 1 + (t >> 8)) >> 8) != t / 255) {
				fprintf(stderr, "mkengine: the divide is wrong at %u, %u\n", x, y);
				return 1;
			}
		}
	glsl_type_singleton_init_or_ref();
	f = fopen(argv[1], "w");
	if (f == NULL)
		return 1;
	fprintf(f, "/* h.engine_bin: made by shaders.mkengine (shaders.build.sh) with Mesa 25.2.8's\n"
		   " * Midgard compiler on the build machine.  Do not edit: run build.sh. */\n\n");
	fprintf(f, "#define PE_WG_X %uu\n#define PE_WG_Y %uu\n#define PE_OPS %u\n"
		   "static const uint32_t pe_px[PE_OPS] = {", WG_X, WG_Y, OPS);
	for (unsigned op = 0; op < OPS; op++)
		fprintf(f, " %uu,", PXS[op]);
	fprintf(f, " };\n\n");

	for (unsigned op = 0; op < OPS; op++) {
		nir_shader *s = build(op);
		struct pan_compile_inputs in = { .gpu_id = GPU_ID };
		struct pan_shader_info info;
		struct util_dynarray bin;
		struct mali_renderer_state_packed rsd;
		char name[64];

		NIR_PASS(_, s, nir_lower_vars_to_ssa);
		midgard_preprocess_nir(s, GPU_ID);
		memset(&info, 0, sizeof info);
		util_dynarray_init(&bin, NULL);
		midgard_compile_shader_nir(s, &in, &bin, &info);
		info.stage = MESA_SHADER_COMPUTE;
		info.writes_global = true;
		info.ubo_count = 1;
		if (getenv("MKENGINE_DISASM") != NULL)
			pan_shader_disassemble(stderr, bin.data, bin.size, GPU_ID, false);
		if (info.tls_size != 0 || info.wls_size != 0) {
			fprintf(stderr, "mkengine: %s needs thread or workgroup storage (%u, %u)\n",
				op_name[op], info.tls_size, info.wls_size);
			return 1;
		}
		pan_pack(&rsd, RENDERER_STATE, cfg) {
			pan_shader_prepare_rsd(&info, 0, &cfg);
		}
		fprintf(stderr, "mkengine: %s: %u bytes, %u work registers, %u push words, ubos %u, "
			"first tag %u\n", op_name[op], bin.size, info.work_reg_count, info.push.count,
			info.ubo_count, info.midgard.first_tag);
		snprintf(name, sizeof name, "pe_shader_%s", op_name[op]);
		words(f, name, bin.data, ALIGN_POT(bin.size, 4));
		snprintf(name, sizeof name, "pe_rsd_%s", op_name[op]);
		words(f, name, &rsd, sizeof rsd);
		fprintf(f, "static const uint16_t pe_push_%s[%u] = {", op_name[op], info.push.count + 1);
		for (unsigned i = 0; i < info.push.count; i++) {
			if (info.push.words[i].ubo != 0) {
				fprintf(stderr, "mkengine: push word from UBO %u\n", info.push.words[i].ubo);
				return 1;
			}
			fprintf(f, " %u,", info.push.words[i].offset);
		}
		fprintf(f, " 0xFFFF };\n#define PE_PUSH_%s %uu\n\n", op_name[op], info.push.count);
		util_dynarray_fini(&bin);
		ralloc_free(s);
	}
	{
		static const char *const arr[4][2] = { { "uint32_t *", "pe_shader" },
			{ "uint32_t *", "pe_rsd" }, { "uint16_t *", "pe_push" }, { "", "" } };
		for (unsigned k = 0; k < 3; k++) {
			fprintf(f, "static const %sconst %s[PE_OPS] = {", arr[k][0], arr[k][1]);
			for (unsigned op = 0; op < OPS; op++)
				fprintf(f, " %s_%s,", arr[k][1], op_name[op]);
			fprintf(f, " };\n");
		}
		fprintf(f, "static const uint32_t pe_shader_words[PE_OPS] = {");
		for (unsigned op = 0; op < OPS; op++)
			fprintf(f, " sizeof pe_shader_%s / 4,", op_name[op]);
		fprintf(f, " };\nstatic const uint32_t pe_push_count[PE_OPS] = {");
		for (unsigned op = 0; op < OPS; op++)
			fprintf(f, " PE_PUSH_%s,", op_name[op]);
		fprintf(f, " };\n\n");
	}

	/* The compute job: a header (64-bit, type compute, index 1, no next),
	 * the invocation and task split (patched per job), and the draw
	 * section's pointers (patched: the offsets found with markers). */
	{
		struct mali_compute_job_packed job;
		struct mali_local_storage_packed ls;
		const uint64_t M_STATE = 0x1111111100ull, M_UBO = 0x2222222200ull,
			       M_PUSH = 0x3333333300ull, M_TLS = 0x4444444400ull;

		memset(&job, 0, sizeof job);
		pan_section_pack(&job, COMPUTE_JOB, HEADER, cfg) {
			cfg.type = MALI_JOB_TYPE_COMPUTE;
			cfg.index = 1;
		}
		pan_section_pack(&job, COMPUTE_JOB, PARAMETERS, cfg) {
			cfg.job_task_split = 0;
		}
		pan_section_pack(&job, COMPUTE_JOB, DRAW, cfg) {
			cfg.state = M_STATE;
			cfg.uniform_buffers = M_UBO;
			cfg.push_uniforms = M_PUSH;
			cfg.thread_storage = M_TLS;
		}
		fprintf(f, "#define PE_JOB_BYTES %zuu\n", sizeof job);
		fprintf(f, "#define PE_JOB_INVOCATION %uu\n", (unsigned)MALI_COMPUTE_JOB_SECTION_INVOCATION_OFFSET);
		fprintf(f, "#define PE_JOB_PARAMETERS %uu\n", (unsigned)MALI_COMPUTE_JOB_SECTION_PARAMETERS_OFFSET);
		fprintf(f, "#define PE_JOB_STATE %uu\n", find64(&job, sizeof job, M_STATE));
		fprintf(f, "#define PE_JOB_UBO %uu\n", find64(&job, sizeof job, M_UBO));
		fprintf(f, "#define PE_JOB_PUSH %uu\n", find64(&job, sizeof job, M_PUSH));
		fprintf(f, "#define PE_JOB_TLS %uu\n", find64(&job, sizeof job, M_TLS));
		*(uint64_t *)((uint8_t *)&job + find64(&job, sizeof job, M_STATE)) = 0;
		*(uint64_t *)((uint8_t *)&job + find64(&job, sizeof job, M_UBO)) = 0;
		*(uint64_t *)((uint8_t *)&job + find64(&job, sizeof job, M_PUSH)) = 0;
		*(uint64_t *)((uint8_t *)&job + find64(&job, sizeof job, M_TLS)) = 0;
		words(f, "pe_job", &job, sizeof job);
		pan_pack(&ls, LOCAL_STORAGE, cfg) {
			cfg.tls_size = 0;
			cfg.wls_instances = MALI_LOCAL_STORAGE_NO_WORKGROUP_MEM;
		}
		fprintf(f, "#define PE_LS_BYTES %zuu\n", sizeof ls);
		words(f, "pe_local_storage", &ls, sizeof ls);
	}
	fclose(f);
	glsl_type_singleton_decref();
	return 0;
}
