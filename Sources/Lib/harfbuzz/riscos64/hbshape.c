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

/* hbshape: HarfBuzz shaping text in three scripts, the result compared
 * with the same program's on the host (the expected output, as
 * Sources.Lib.CLib test.c.ftrender's CRCs are).  For each font and string:
 * the glyphs' ids, clusters, advances and offsets, the first eight in
 * full and a CRC-32 of them all.  Fonts are upstream's test fonts (test/
 * api/fonts), given as arguments in the order below.
 *   hbshape NotoSans-Bold.ttf Mada-VF.ttf NotoNastaliqUrdu-Regular.ttf */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include <hb.h>

static uint32_t crc32(uint32_t crc, const void *data, size_t n)
{
	const uint8_t *p = data;
	crc = ~crc;
	while (n--) {
		crc ^= *p++;
		for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & -(crc & 1));
	}
	return ~crc;
}

static int shape(const char *file, const char *text, const char *features, const char *variations)
{
	hb_blob_t *blob = hb_blob_create_from_file_or_fail(file);
	hb_face_t *face;
	hb_font_t *font;
	hb_buffer_t *buf;
	hb_feature_t feats[4];
	hb_variation_t vars[2];
	unsigned nf = 0, nv = 0, n;
	hb_glyph_info_t *info;
	hb_glyph_position_t *pos;
	uint32_t crc = 0;

	if (blob == NULL) {
		printf("%s: cannot open\n", file);
		return 1;
	}
	face = hb_face_create(blob, 0);
	font = hb_font_create(face);
	if (variations != NULL && hb_variation_from_string(variations, -1, &vars[0]))
		nv = 1;
	if (nv) hb_font_set_variations(font, vars, nv);
	if (features != NULL && hb_feature_from_string(features, -1, &feats[0]))
		nf = 1;
	buf = hb_buffer_create();
	hb_buffer_add_utf8(buf, text, -1, 0, -1);
	hb_buffer_guess_segment_properties(buf);
	hb_shape(font, buf, nf ? feats : NULL, nf);
	info = hb_buffer_get_glyph_infos(buf, &n);
	pos = hb_buffer_get_glyph_positions(buf, &n);
	for (unsigned i = 0; i < n; i++) {
		int32_t rec[5] = { (int32_t)info[i].codepoint, (int32_t)info[i].cluster,
		                   pos[i].x_advance, pos[i].x_offset, pos[i].y_offset };
		crc = crc32(crc, rec, sizeof rec);
	}
	printf("%s %s%s%s: %u glyphs, CRC-32 %08X\n ", strrchr(file, '/') ? strrchr(file, '/') + 1 : file,
	       hb_direction_to_string(hb_buffer_get_direction(buf)),
	       variations ? " " : "", variations ? variations : "", n, crc);
	for (unsigned i = 0; i < n && i < 8; i++)
		printf(" %u@%u+%d(%d,%d)", info[i].codepoint, info[i].cluster, pos[i].x_advance,
		       pos[i].x_offset, pos[i].y_offset);
	printf("\n");
	hb_buffer_destroy(buf);
	hb_font_destroy(font);
	hb_face_destroy(face);
	hb_blob_destroy(blob);
	return 0;
}

int main(int argc, char **argv)
{
	int bad = 0;

	if (argc < 4) return 2;
	printf("HarfBuzz %s\n", hb_version_string());
	bad |= shape(argv[1], "office affluent fjord: The quick brown fox, AVA WAVE 1/2", NULL, NULL);
	bad |= shape(argv[1], "office affluent", "-liga", NULL);
	bad |= shape(argv[2], "\xd8\xa8\xd8\xb3\xd9\x85 \xd8\xa7\xd9\x84\xd9\x84\xd9\x87 \xd8\xa7\xd9\x84\xd8\xb1\xd8\xad\xd9\x85\xd9\x86", NULL, NULL);
	bad |= shape(argv[2], "\xd8\xa8\xd8\xb3\xd9\x85 \xd8\xa7\xd9\x84\xd9\x84\xd9\x87 \xd8\xa7\xd9\x84\xd8\xb1\xd8\xad\xd9\x85\xd9\x86", NULL, "wght=900");
	bad |= shape(argv[3], "\xd8\xa7\xd8\xb1\xd8\xaf\xd9\x88 \xd9\x85\xdb\x8c\xda\xba \xd8\xae\xd9\x88\xd8\xb4 \xd8\xa2\xd9\x85\xd8\xaf\xdb\x8c\xd8\xaf", NULL, NULL);
	return bad;
}
