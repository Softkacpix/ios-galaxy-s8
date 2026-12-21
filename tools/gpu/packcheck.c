#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "v6_pack.h"

static void dump(const char *n, uint32_t *w, int cnt, int start)
{
	printf("%-14s", n);
	for (int i = 0; i < cnt; i++) printf(" %08x", w[start + i]);
	printf("\n");
}

int main(void)
{
	uint32_t b[64];

	memset(b, 0, sizeof b);
	struct MALI_ATTRIBUTE_BUFFER ab = {
		.type = MALI_ATTRIBUTE_TYPE_1D, .pointer = 0x1004700ULL,
		.stride = 8, .size = 24, .divisor = 1,
	};
	MALI_ATTRIBUTE_BUFFER_pack(b, &ab);
	dump("attr_buffer", b, 4, 0);

	memset(b, 0, sizeof b);
	struct MALI_ATTRIBUTE at = {
		.buffer_index = 0, .offset_enable = true, .format = 175, .offset = 0,
	};
	MALI_ATTRIBUTE_pack(b, &at);
	dump("attribute", b, 2, 0);

	memset(b, 0, sizeof b);
	struct MALI_DRAW dr;
	memset(&dr, 0, sizeof dr);
	dr.four_components_per_vertex = true;
	dr.instance_size = 1;
	dr.instance_primitive_size = 1;
	dr.position = 0x1004740ULL;
	dr.uniform_buffers = 0x10047d0ULL;
	dr.textures = 0x10047e0ULL;
	dr.samplers = 0x10047f0ULL;
	dr.push_uniforms = 0x10047d0ULL;
	dr.state = 0x1004000ULL;
	dr.attribute_buffers = 0x1004180ULL;
	dr.attributes = 0x1004140ULL;
	dr.varying_buffers = 0x10047a0ULL;
	dr.varyings = 0x1004790ULL;
	dr.viewport = 0x1004100ULL;
	dr.thread_storage = 0x1004780ULL;
	MALI_DRAW_pack(b, &dr);
	dump("draw", b, 32, 0);

	memset(b, 0, sizeof b);
	struct MALI_FRAMEBUFFER_PARAMETERS fb;
	memset(&fb, 0, sizeof fb);
	fb.sample_locations = 0x10047c0ULL;
	fb.width = 64; fb.height = 64;
	fb.bound_max_x = 63; fb.bound_max_y = 63;
	fb.sample_count = 1;
	fb.tie_break_rule = 2;
	fb.effective_tile_size = 256;
	fb.render_target_count = 1;
	fb.color_buffer_allocation = 4096;
	fb.z_internal_format = MALI_Z_INTERNAL_FORMAT_D24;
	fb.tiler = 0x1004240ULL;
	MALI_FRAMEBUFFER_PARAMETERS_pack(b, &fb);
	dump("framebuffer", b, 16, 0);

	memset(b, 0, sizeof b);
	struct MALI_RENDER_TARGET rt;
	memset(&rt, 0, sizeof rt);
	rt.internal_format = (enum mali_color_buffer_internal_format)1;
	rt.write_enable = true;
	rt.writeback_format = (enum mali_color_format)19;
	rt.writeback_block_format = (enum mali_block_format)2;
	rt.dithering_enable = true;
	rt.swizzle = 0x6c8;
	rt.rgb.base = 0x1005000ULL;
	rt.rgb.row_stride = 256;
	MALI_RENDER_TARGET_pack(b, &rt);
	dump("render_target", b, 16, 0);

	memset(b, 0, sizeof b);
	struct MALI_TILER_CONTEXT tc;
	memset(&tc, 0, sizeof tc);
	tc.hierarchy_mask = 0x4;
	tc.fb_width = 64; tc.fb_height = 64;
	tc.heap = 0x1004200ULL;
	MALI_TILER_CONTEXT_pack(b, &tc);
	dump("tiler_ctx", b, 12, 0);

	memset(b, 0, sizeof b);
	struct MALI_FRAGMENT_JOB_PAYLOAD fp;
	memset(&fp, 0, sizeof fp);
	fp.bound_max_x = 3; fp.bound_max_y = 3;
	fp.framebuffer = 0x1004300ULL;
	MALI_FRAGMENT_JOB_PAYLOAD_pack(b, &fp);
	dump("frag_payload", b, 8, 0);

	memset(b, 0, sizeof b);
	struct MALI_INVOCATION inv;
	memset(&inv, 0, sizeof inv);
	inv.invocations = 3;
	inv.workgroups_z_shift = 32;
	inv.thread_group_split = MALI_SPLIT_MIN_EFFICIENT;
	MALI_INVOCATION_pack(b, &inv);
	dump("invocation", b, 4, 0);

	memset(b, 0, sizeof b);
	struct MALI_PRIMITIVE pr;
	memset(&pr, 0, sizeof pr);
	pr.draw_mode = (enum mali_draw_mode)8;
	pr.first_provoking_vertex = true;
	pr.low_depth_cull = true;
	pr.high_depth_cull = true;
	pr.job_task_split = 6;
	pr.index_count = 3;
	MALI_PRIMITIVE_pack(b, &pr);
	dump("primitive", b, 8, 0);

	memset(b, 0, sizeof b);
	struct MALI_LOCAL_STORAGE ls;
	memset(&ls, 0, sizeof ls);
	ls.wls_instances = MALI_LOCAL_STORAGE_NO_WORKGROUP_MEM;
	MALI_LOCAL_STORAGE_pack(b, &ls);
	dump("local_storage", b, 4, 0);
	return 0;
}
