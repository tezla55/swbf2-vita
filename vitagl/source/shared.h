/*
 * This file is part of vitaGL
 * Copyright 2017, 2018, 2019, 2020 Rinnegatamante
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published
 * by the Free Software Foundation, version 3 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef _SHARED_H_
#define _SHARED_H_
#include <vitasdk.h>
#include "vitaGL.h"

#define TEXTURES_NUM 16384
#define TEXTURE_IMAGE_UNITS_NUM 16
#ifdef HAVE_HIGH_FFP_TEXUNITS
#define TEXTURE_COORDS_NUM 3
#else
#define TEXTURE_COORDS_NUM 2
#endif
#define COMBINED_TEXTURE_IMAGE_UNITS_NUM 16
#define VERTEX_ATTRIBS_NUM 16
#define UBOS_NUM 14
#define MODELVIEW_STACK_DEPTH 32
#define GENERIC_STACK_DEPTH 2
#define DISPLAY_WIDTH_DEF 960
#define DISPLAY_HEIGHT_DEF 544
#define DISPLAY_MAX_BUFFER_COUNT 5
#define GXM_TEX_MAX_SIZE 4096
#define FRAME_PURGE_LIST_SIZE 16384
#define FRAME_PURGE_RENDERTARGETS_LIST_SIZE 128
#define FRAME_PURGE_FREQ 4
#define BUFFERS_NUM 256
#ifdef HAVE_HIGH_FFP_TEXUNITS
#define FFP_VERTEX_ATTRIBS_NUM 9
#else
#define FFP_VERTEX_ATTRIBS_NUM 8
#endif
#define MEM_ALIGNMENT 16
#define MAX_CLIP_PLANES_NUM 7
#define LEGACY_VERTEX_STRIDE 24
#define LEGACY_MT_VERTEX_STRIDE 26
#define LEGACY_NT_VERTEX_STRIDE 22
#define MAX_LIGHTS_NUM 8
#define MAX_IDX_NUMBER 0xC000
#define MAX_QUERIES_NUM (128)

#define OBJ_NOT_USED 0xFFFFFFFF
#define OBJ_CACHED 0xFFFFFFFE

#include "utils/mem_utils.h"

#ifndef MAX
#define MAX(a, b) (((a) < (b)) ? (b) : (a))
#endif
#ifndef MIN
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#endif

#ifdef SAFER_DRAW_SPEEDHACK
#define SAFE_DRAW_SIZE_THRESHOLD (0x8000)
#endif

#ifdef DEBUG_THREAD_SAFENESS
static inline __attribute__((always_inline)) uint32_t __get_arm_cp15_tls(void) {
	uint32_t val;
	__asm__ __volatile__("mrc p15, 0, %0, c13, c0, 3" : "=r" (val));
	return val;
}
#define vgl_is_main_thread *(int*)(__get_arm_cp15_tls() - 1984)
#define THREAD_SAFE() \
	if (!vgl_is_main_thread) { \
		vgl_log("%s:%d %s: A thread unsafe function has been called from an invalid thread.\n", __FILE__, __LINE__, __func__); \
		return; \
	}
#else
#define THREAD_SAFE()
#endif

#if !defined(DISABLE_CIRCULAR_POOL) && !defined(CIRCULAR_POOL_SPEEDHACK)
extern uint8_t *circular_data_pool[DISPLAY_MAX_BUFFER_COUNT];
extern uint8_t *circular_data_pool_ptr[DISPLAY_MAX_BUFFER_COUNT];
extern uint8_t *circular_data_pool_limit[DISPLAY_MAX_BUFFER_COUNT];
extern int vgl_circular_idx;
#ifdef HAVE_DEBUG_INTERFACE
extern uint32_t vgl_circular_pool_frame_peak;
extern uint32_t vgl_circular_pool_global_peak;
extern uint32_t circular_data_pool_size;
#endif
#endif
#if defined(HAVE_SCRATCH_MEMORY) && !defined(DISABLE_CIRCULAR_POOL)
extern GLboolean vgl_dynamic_wants_scratch;
extern GLboolean vgl_stream_wants_scratch;
#endif

enum {
	VGL_CONTEXT_MAIN,
	VGL_CONTEXT_SPLASHSCREEN
};

#ifdef SKIP_SPLASHSCREEN
#define GXM_CONTEXTS_NUM (1)
#else
#define GXM_CONTEXTS_NUM (2)
#endif
extern void *context_host_mem[GXM_CONTEXTS_NUM];
extern void *vdm_ring_buffer_addr[GXM_CONTEXTS_NUM];
extern void *vertex_ring_buffer_addr[GXM_CONTEXTS_NUM];
extern void *fragment_ring_buffer_addr[GXM_CONTEXTS_NUM];
extern void *fragment_usse_ring_buffer_addr[GXM_CONTEXTS_NUM];
extern SceGxmShaderPatcher *gxm_shader_patcher;

struct display_queue_callback_data { void *addr; uint64_t r0_first; uint64_t r0_last; };

enum {
	TEX_UNUSED,
	TEX_UNINITIALIZED,
	TEX_VALID
};

typedef enum {
	LIGHTS_AMBIENTS_V_UNIF,
	LIGHTS_DIFFUSES_V_UNIF,
	LIGHTS_SPECULARS_V_UNIF,
	LIGHTS_POSITIONS_V_UNIF,
	LIGHTS_ATTENUATIONS_V_UNIF,
	LIGHT_GLOBAL_AMBIENT_V_UNIF,
	SHININESS_V_UNIF,
	CLIP_PLANES_EQUATION_UNIF,
	MODELVIEW_MATRIX_UNIF,
	WVP_MATRIX_UNIF,
	TEX_MATRIX_UNIF,
	NORMAL_MATRIX_UNIF,
	POINT_SIZE_UNIF,
	VERTEX_UNIFORMS_NUM
} vert_uniform_type;
#define flag_dirty_vert_unif(x) dirty_vert_unifs |= (1 << (x));

typedef enum {
	LIGHTS_AMBIENTS_F_UNIF,
	LIGHTS_DIFFUSES_F_UNIF,
	LIGHTS_SPECULARS_F_UNIF,
	LIGHTS_POSITIONS_F_UNIF,
	LIGHTS_ATTENUATIONS_F_UNIF,
	LIGHT_GLOBAL_AMBIENT_F_UNIF,
	SHININESS_F_UNIF,
	FOG_DENSITY_UNIF,
	TEX_ENV_COLOR_UNIF,
	ALPHA_CUT_UNIF,
	FOG_COLOR_UNIF,
	TINT_COLOR_UNIF,
	FOG_RANGE_UNIF,
	FOG_FAR_UNIF,
#ifndef DISABLE_TEXTURE_COMBINER
	SCALE_PASS_0_UNIF,
	SCALE_PASS_1_UNIF,
#ifdef HAVE_HIGH_FFP_TEXUNITS
	SCALE_PASS_2_UNIF,
#endif
#endif
	FRAGMENT_UNIFORMS_NUM
} frag_uniform_type;
#define flag_dirty_frag_unif(x) dirty_frag_unifs |= (1 << (x));

#define flag_dirty_ffp_unif(cnd, x, y) \
	if (cnd) { \
		flag_dirty_vert_unif(x) \
	} else { \
		flag_dirty_frag_unif(y) \
	}

typedef struct texture {
#ifndef TEXTURES_SPEEDHACK
	uint32_t last_frame;
#endif
#ifdef HAVE_TEX_CACHE
	uint32_t upload_frame;
	uint64_t hash;
	struct texture *next;
	struct texture *prev;
#endif
	uint8_t status;
	uint8_t mip_count;
	uint8_t ref_counter;
	uint8_t faces_counter;
	GLboolean use_mips;
	GLboolean dirty;
	GLboolean overridden;
	SceGxmTexture gxm_tex;
	void *data;
	void *palette_data;
	void (*write_cb)(void *, uint32_t);
	SceGxmTextureFormat format;
	SceGxmTextureFilter min_filter;
	SceGxmTextureFilter mag_filter;
	SceGxmTextureAddrMode u_mode;
	SceGxmTextureAddrMode v_mode;
	SceGxmTextureMipFilter mip_filter;
	uint32_t lod_bias;
#ifdef HAVE_UNPURE_TEXTURES
	int8_t mip_start;
#endif
} texture;

#ifdef HAVE_TEX_CACHE
extern char vgl_file_cache_path[256];
extern texture *vgl_uncached_tex_head;
extern texture *vgl_uncached_tex_tail;
extern uint32_t vgl_tex_cache_freq;

#define mark_as_cacheable(tex) \
	tex->upload_frame = vgl_framecount; \
	tex->prev = vgl_uncached_tex_tail; \
	if (tex->prev) \
		tex->prev->next = tex; \
	else \
		vgl_uncached_tex_head = tex; \
	tex->next = NULL; \
	vgl_uncached_tex_tail = tex;

#define restore_tex_cache(tex) \
	if (tex->last_frame == OBJ_CACHED) { \
		char fname[256], hash[24]; \
		sprintf(hash, "%llX", tex->hash); \
		sprintf(fname, "%s/%c%c/%s.raw", vgl_file_cache_path, hash[0], hash[1], hash); \
		SceUID f = sceIoOpen(fname, SCE_O_RDONLY, 0777); \
		size_t sz = sceIoLseek(f, 0, SCE_SEEK_END); \
		sceIoLseek(f, 0, SCE_SEEK_SET); \
		void *texture_data = gpu_alloc_mapped_for_gpu(sz); \
		sceIoRead(f, texture_data, sz); \
		sceIoClose(f); \
		sceIoRemove(fname); \
		sceGxmTextureSetData(&tex->gxm_tex, texture_data); \
		tex->data = texture_data; \
		tex->last_frame = OBJ_NOT_USED; \
		mark_as_cacheable(tex) \
	}
#endif

extern int DISPLAY_WIDTH;
extern int DISPLAY_HEIGHT;
extern int DISPLAY_STRIDE;
extern float DISPLAY_WIDTH_FLOAT;
extern float DISPLAY_HEIGHT_FLOAT;
extern int NEW_DISPLAY_WIDTH;
extern int NEW_DISPLAY_HEIGHT;

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <psp2/appmgr.h>
#include <psp2/common_dialog.h>
#include <psp2/display.h>
#include <psp2/gxm.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/dmac.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/razor_capture.h>
#include <psp2/razor_hud.h>
#include <psp2/rtc.h>
#include <psp2/sharedfb.h>
#include <psp2/sysmodule.h>

#include "utils/atitc_utils.h"
#include "utils/eac_utils.h"
#include "utils/etc1_utils.h"
#include "utils/gpu_utils.h"
#include "utils/gxm_utils.h"
#include "utils/math_utils.h"
#include "utils/mem_utils.h"

#include "texture_callbacks.h"

#define FFP_SHADER_CACHE_MAGIC 31

#ifdef HAVE_SHADER_CACHE
#define SHADER_CACHE_MAGIC 2
extern char vgl_shader_cache_path[256];
#endif

extern GLboolean prim_is_non_native;

#ifndef SKIP_ERROR_HANDLING
#define gl_primitive_to_gxm(x, p, c) \
	if (c <= 0) \
		return; \
	prim_is_non_native = GL_FALSE; \
	switch (x) { \
	case GL_POINTS: \
		p = SCE_GXM_PRIMITIVE_POINTS; \
		sceGxmSetFrontPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_POINT_01UV); \
		sceGxmSetBackPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_POINT_01UV); \
		break; \
	case GL_LINES: \
		if (c < 2) \
			return; \
		c -= c % 2; \
		p = SCE_GXM_PRIMITIVE_LINES; \
		sceGxmSetFrontPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		sceGxmSetBackPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		break; \
	case GL_LINE_STRIP: \
		if (c < 2) \
			return; \
		p = SCE_GXM_PRIMITIVE_LINES; \
		sceGxmSetFrontPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		sceGxmSetBackPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		prim_is_non_native = GL_TRUE; \
		break; \
	case GL_LINE_LOOP: \
		if (c < 2) \
			return; \
		p = SCE_GXM_PRIMITIVE_LINES; \
		sceGxmSetFrontPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		sceGxmSetBackPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		prim_is_non_native = GL_TRUE; \
		break; \
	case GL_TRIANGLES: \
		if (c < 3 || no_polygons_mode) { \
			return; \
		} \
		c -= c % 3; \
		p = SCE_GXM_PRIMITIVE_TRIANGLES; \
		break; \
	case GL_TRIANGLE_STRIP: \
		if (c < 3 || no_polygons_mode) \
			return; \
		p = SCE_GXM_PRIMITIVE_TRIANGLE_STRIP; \
		break; \
	case GL_POLYGON: \
	case GL_TRIANGLE_FAN: \
		if (c < 3 || no_polygons_mode) \
			return; \
		p = SCE_GXM_PRIMITIVE_TRIANGLE_FAN; \
		break; \
	case GL_QUADS: \
		if (c < 4 || no_polygons_mode) \
			return; \
		p = SCE_GXM_PRIMITIVE_TRIANGLES; \
		c -= c % 4; \
		prim_is_non_native = GL_TRUE; \
		break; \
	case GL_QUAD_STRIP: \
		if ((c < 4) || (c % 2) || no_polygons_mode) \
			return; \
		p = SCE_GXM_PRIMITIVE_TRIANGLE_STRIP; \
		break; \
	default: \
		SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, x) \
	}
#else
#define gl_primitive_to_gxm(x, p, c) \
	prim_is_non_native = GL_FALSE; \
	switch (x) { \
	case GL_POINTS: \
		p = SCE_GXM_PRIMITIVE_POINTS; \
		sceGxmSetFrontPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_POINT_01UV); \
		sceGxmSetBackPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_POINT_01UV); \
		break; \
	case GL_LINES: \
		p = SCE_GXM_PRIMITIVE_LINES; \
		sceGxmSetFrontPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		sceGxmSetBackPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		break; \
	case GL_LINE_STRIP: \
		p = SCE_GXM_PRIMITIVE_LINES; \
		sceGxmSetFrontPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		sceGxmSetBackPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		prim_is_non_native = GL_TRUE; \
		break; \
	case GL_LINE_LOOP: \
		p = SCE_GXM_PRIMITIVE_LINES; \
		sceGxmSetFrontPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		sceGxmSetBackPolygonMode(gxm_context, SCE_GXM_POLYGON_MODE_LINE); \
		prim_is_non_native = GL_TRUE; \
		break; \
	case GL_TRIANGLES: \
		p = SCE_GXM_PRIMITIVE_TRIANGLES; \
		break; \
	case GL_TRIANGLE_STRIP: \
		p = SCE_GXM_PRIMITIVE_TRIANGLE_STRIP; \
		break; \
	case GL_POLYGON: \
	case GL_TRIANGLE_FAN: \
		p = SCE_GXM_PRIMITIVE_TRIANGLE_FAN; \
		break; \
	case GL_QUADS: \
		p = SCE_GXM_PRIMITIVE_TRIANGLES; \
		prim_is_non_native = GL_TRUE; \
		break; \
	case GL_QUAD_STRIP: \
		p = SCE_GXM_PRIMITIVE_TRIANGLE_STRIP; \
		break; \
	default: \
		SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, x) \
	}
#endif

#ifdef PRIMITIVES_SPEEDHACK
#define restore_polygon_mode(p)
#else
#define restore_polygon_mode(p) \
	if (p == SCE_GXM_PRIMITIVE_LINES || p == SCE_GXM_PRIMITIVE_POINTS) { \
		sceGxmSetFrontPolygonMode(gxm_context, polygon_mode_front); \
		sceGxmSetBackPolygonMode(gxm_context, polygon_mode_back); \
	}
#endif

#define SET_GL_ERROR(x) \
	vgl_log("%s:%d: %s set %s\n", __FILE__, __LINE__, __func__, #x); \
	vgl_error = x; \
	return;
#define SET_GL_ERROR_WITH_RET(x, y) \
	vgl_log("%s:%d: %s set %s\n", __FILE__, __LINE__, __func__, #x); \
	vgl_error = x; \
	return y;
#define SET_GL_ERROR_WITH_VALUE(x, y) \
	vgl_log("%s:%d: %s set %s (%s: 0x%X)\n", __FILE__, __LINE__, __func__, #x, #y, y); \
	vgl_error = x; \
	return;
#define SET_GL_ERROR_WITH_RET_AND_VALUE(x, y, z) \
	vgl_log("%s:%d: %s set %s (%s: 0x%X)\n", __FILE__, __LINE__, __func__, #x, #z, z); \
	vgl_error = x; \
	return y;

void vgl_r0_patch_fail(int frag, int err, SceGxmShaderPatcherId id);
extern size_t max_vcache_size;
extern size_t max_fcache_size;
static inline __attribute__((always_inline)) void patch_vertex_program(SceGxmShaderPatcherId id, const SceGxmVertexAttribute *attr, uint32_t attr_num, const SceGxmVertexStream *stream, uint32_t stream_num, SceGxmVertexProgram **prog) {
	int r = vglCreateVertexProgram(id, attr, attr_num, stream, stream_num, prog);
	if (r) vgl_r0_patch_fail(0, r, id);
#ifdef LOG_ERRORS
	if (r) {
		vgl_log("Vertex shader patching failed (%s) on shader 0x%X with %d attributes and %d streams.\n", get_gxm_error_literal(r), id, attr_num, stream_num);
		return;
	}
#endif
}
static inline __attribute__((always_inline)) void patch_fragment_program(SceGxmShaderPatcherId id, SceGxmOutputRegisterFormat fmt, SceGxmMultisampleMode msaa_mode, const SceGxmBlendInfo *blend_cfg, const SceGxmProgram *vertex_link, SceGxmFragmentProgram **prog) {
	int r = sceGxmShaderPatcherCreateFragmentProgram(gxm_shader_patcher, id, fmt, msaa_mode, blend_cfg, vertex_link, prog);
	if (r) vgl_r0_patch_fail(1, r, id);
#ifdef LOG_ERRORS
	if (r) {
		vgl_log("Fragment shader patching failed (%s) on shader 0x%X.\n", get_gxm_error_literal(r), id);
		return;
	}
#endif
}

#define recalculate_normal_matrix() \
	matrix3x3 inverted; \
	matrix3x3 top_modelview_matrix; \
	vgl_fast_memcpy(top_modelview_matrix[0], modelview_matrix[0], sizeof(float) * 3); \
	vgl_fast_memcpy(top_modelview_matrix[1], modelview_matrix[1], sizeof(float) * 3); \
	vgl_fast_memcpy(top_modelview_matrix[2], modelview_matrix[2], sizeof(float) * 3); \
	matrix3x3_invert(inverted, top_modelview_matrix); \
	matrix3x3_transpose(normal_matrix, inverted);

#define rebuild_frag_shader(x, y, z, w) patch_fragment_program(x, w, msaa_mode, &blend_info.info, z, y)

#ifdef HAVE_SOFTFP_ABI
extern __attribute__((naked)) void sceGxmSetViewport_sfp(SceGxmContext *context, float xOffset, float xScale, float yOffset, float yScale, float zOffset, float zScale);
#define vglSetViewport sceGxmSetViewport_sfp
#else
#define vglSetViewport sceGxmSetViewport
#endif

typedef struct {
	vector2f uv;
	vector4f clr;
	vector4f amb;
	vector4f diff;
	vector4f spec;
	vector4f emiss;
	vector3f nor;
	vector2f uv2;
} legacy_vtx_attachment;

typedef enum {
	NONE,
	MODEL_CREATION
} gl_phase;

typedef struct {
	int x;
	int y;
	int w;
	int h;
	int gl_x;
	int gl_y;
	int gl_w;
	int gl_h;
} scissor_region;

typedef struct {
	int x;
	int y;
	int w;
	int h;
} viewport;

typedef enum {
	GREATER_EQUAL,
	GREATER,
	NOT_EQUAL,
	EQUAL,
	LESS_EQUAL,
	LESS,
	NEVER,
	ALWAYS
} alpha_op_mode;

typedef enum {
	LINEAR,
	EXP,
	EXP2,
	DISABLED
} fog_type;

typedef union {
	struct {
		uint32_t rgb_func : 3;
		uint32_t a_func : 3;
		uint32_t op_mode_rgb_0 : 2;
		uint32_t op_mode_a_0 : 2;
		uint32_t op_rgb_0 : 2;
		uint32_t op_a_0 : 2;
		uint32_t op_mode_rgb_1 : 2;
		uint32_t op_mode_a_1 : 2;
		uint32_t op_rgb_1 : 2;
		uint32_t op_a_1 : 2;
		uint32_t op_mode_rgb_2 : 2;
		uint32_t op_mode_a_2 : 2;
		uint32_t op_rgb_2 : 2;
		uint32_t op_a_2 : 2;
		uint32_t UNUSED : 2;
	};
	uint32_t raw;
} combiner_state;

typedef struct {
	uint8_t state;
	uint8_t texture_stack_counter;
	uint8_t env_mode;
	matrix4x4 texture_matrix_stack[GENERIC_STACK_DEPTH];
	combiner_state combiner;
	vector4f env_color;
	float rgb_scale;
	float a_scale;
	GLuint tex_id[3];
} texture_unit;

enum {
	DEPTHBUFFER_MISSING,
	DEPTHBUFFER_WANTS_STENCIL,
	DEPTHBUFFER_READY
};

typedef struct {
	GLboolean active;
	GLboolean is_float;
	uint8_t depthbuffer_state;
	uint8_t store_depth;
	uint8_t store_masked, store_set;
	uint8_t r0_nostore;
	uint8_t r0_skipload;
	SceGxmRenderTarget *target;
	SceGxmColorSurface colorbuffer;
	SceGxmDepthStencilSurface depthbuffer;
	SceGxmDepthStencilSurface *depthbuffer_ptr;
	SceGxmTextureFormat format;
	int width;
	int height;
	int stride;
	void *data;
	texture *tex;
} framebuffer;

typedef struct {
	GLenum mode;
	uint32_t sync;
	uint8_t id;
} query;

typedef struct {
	GLboolean active;
	GLboolean wants_stencil;
} renderbuffer;

typedef struct {
	SceGxmTextureFilter min_filter;
	SceGxmTextureFilter mag_filter;
	SceGxmTextureAddrMode u_mode;
	SceGxmTextureAddrMode v_mode;
	SceGxmTextureMipFilter mip_filter;
	GLboolean use_mips;
	uint32_t lod_bias;
} sampler;

typedef enum {
	MODULATE = 0,
	DECAL,
	BLEND,
	ADD,
	REPLACE,
	SUBTRACT,
	COMBINE,
	ADD_SIGNED = 1,
	INTERPOLATE = 2,
	DOT3_RGB = 6,
	DOT3_RGBA = 7
} texenv_mode;

#ifndef DISABLE_TEXTURE_COMBINER
typedef enum {
	TEXTURE,
	CONSTANT,
	PRIMARY_COLOR,
	PREVIOUS
} texenv_op;

typedef enum {
	SRC_COLOR,
	ONE_MINUS_SRC_COLOR,
	SRC_ALPHA,
	ONE_MINUS_SRC_ALPHA
} texenv_op_mode;
#endif

typedef struct {
	void *ptr;
	int32_t size;
	void *(*alloc_func)(size_t);
	uint32_t last_frame;
#if defined(HAVE_SCRATCH_MEMORY) && !defined(DISABLE_CIRCULAR_POOL)
	GLboolean scratch;
#endif
	GLboolean mapped;
} vbo;

typedef struct {
	uint32_t index_array_unit;
#if defined(HAVE_VERTEX_LAYOUT_CACHE) && !defined(STRICT_DRAW_COMPLIANCE) && !defined(DRAW_SPEEDHACK)
	uint32_t vertex_layout_version;
#endif
	uint8_t vertex_attrib_size[VERTEX_ATTRIBS_NUM];
	uint32_t vertex_attrib_offsets[VERTEX_ATTRIBS_NUM];
	uint32_t vertex_attrib_vbo[VERTEX_ATTRIBS_NUM];
	uint32_t vertex_attrib_state;
	uint32_t vertex_attrib_divisor;
	float *vertex_attrib_value[VERTEX_ATTRIBS_NUM];
	SceGxmVertexAttribute vertex_attrib_config[VERTEX_ATTRIBS_NUM];
	SceGxmVertexStream vertex_stream_config[VERTEX_ATTRIBS_NUM];
	float *vertex_attrib_pool;
	float *vertex_attrib_pool_ptr;
	float *vertex_attrib_pool_limit;
} vao;

#if defined(HAVE_VERTEX_LAYOUT_CACHE) && !defined(STRICT_DRAW_COMPLIANCE) && !defined(DRAW_SPEEDHACK)
extern uint32_t vertex_layout_cur_ver;
#endif

typedef struct {
	vector3f position;
	vector4f color;
} rgba_vertex;

typedef struct {
	vector3f position;
	vector3f color;
} rgb_vertex;

typedef struct {
	vector3f position;
	vector2f texcoord;
} texture2d_vertex;

typedef union {
	SceGxmBlendInfo info;
	uint32_t raw;
} blend_config;

typedef enum {
	DLIST_ARG_VOID = 0x00,
	DLIST_ARG_U32 = 0x01,
	DLIST_ARG_I32 = 0x02,
	DLIST_ARG_F32 = 0x04,
	DLIST_ARG_I16 = 0x08,
	DLIST_ARG_U8 = 0x10
} dlist_arg_type;

typedef enum {

	DLIST_FUNC_VOID = DLIST_ARG_VOID,

	DLIST_FUNC_U32 = DLIST_ARG_U32,

	DLIST_FUNC_I32_I32 = DLIST_ARG_I32 | (DLIST_ARG_I32 << 8),
	DLIST_FUNC_U32_U32 = DLIST_ARG_U32 | (DLIST_ARG_U32 << 8),
	DLIST_FUNC_U32_I32 = DLIST_ARG_U32 | (DLIST_ARG_I32 << 8),
	DLIST_FUNC_U32_F32 = DLIST_ARG_U32 | (DLIST_ARG_F32 << 8),
	DLIST_FUNC_F32_F32 = DLIST_ARG_F32 | (DLIST_ARG_F32 << 8),

	DLIST_FUNC_I32_I32_I32 = DLIST_ARG_I32 | (DLIST_ARG_I32 << 8) | (DLIST_ARG_I32 << 16),
	DLIST_FUNC_U32_I32_I32 = DLIST_ARG_U32 | (DLIST_ARG_I32 << 8) | (DLIST_ARG_I32 << 16),
	DLIST_FUNC_U32_U32_I32 = DLIST_ARG_U32 | (DLIST_ARG_U32 << 8) | (DLIST_ARG_I32 << 16),
	DLIST_FUNC_U32_I32_U32 = DLIST_ARG_U32 | (DLIST_ARG_I32 << 8) | (DLIST_ARG_U32 << 16),
	DLIST_FUNC_U32_U32_U32 = DLIST_ARG_U32 | (DLIST_ARG_U32 << 8) | (DLIST_ARG_U32 << 16),
	DLIST_FUNC_U32_F32_F32 = DLIST_ARG_U32 | (DLIST_ARG_F32 << 8) | (DLIST_ARG_F32 << 16),
	DLIST_FUNC_U32_U32_F32 = DLIST_ARG_U32 | (DLIST_ARG_U32 << 8) | (DLIST_ARG_F32 << 16),
	DLIST_FUNC_F32_F32_F32 = DLIST_ARG_F32 | (DLIST_ARG_F32 << 8) | (DLIST_ARG_F32 << 16),
	DLIST_FUNC_I16_I16_I16 = DLIST_ARG_I16 | (DLIST_ARG_I16 << 8) | (DLIST_ARG_I16 << 16),
	DLIST_FUNC_U8_U8_U8    = DLIST_ARG_U8  | (DLIST_ARG_U8 << 8)  | (DLIST_ARG_U8 << 16),

	DLIST_FUNC_U32_U32_U32_U32 = DLIST_ARG_U32 | (DLIST_ARG_U32 << 8) | (DLIST_ARG_U32 << 16) | (DLIST_ARG_U32 << 24),
	DLIST_FUNC_I32_I32_I32_I32 = DLIST_ARG_I32 | (DLIST_ARG_I32 << 8) | (DLIST_ARG_I32 << 16) | (DLIST_ARG_I32 << 24),
	DLIST_FUNC_I32_U32_I32_U32 = DLIST_ARG_I32 | (DLIST_ARG_U32 << 8) | (DLIST_ARG_I32 << 16) | (DLIST_ARG_U32 << 24),
	DLIST_FUNC_U32_I32_U32_U32 = DLIST_ARG_U32 | (DLIST_ARG_I32 << 8) | (DLIST_ARG_U32 << 16) | (DLIST_ARG_U32 << 24),
	DLIST_FUNC_F32_F32_F32_F32 = DLIST_ARG_F32 | (DLIST_ARG_F32 << 8) | (DLIST_ARG_F32 << 16) | (DLIST_ARG_F32 << 24),
	DLIST_FUNC_U8_U8_U8_U8     = DLIST_ARG_U8  | (DLIST_ARG_U8 << 8)  | (DLIST_ARG_U8 << 16)  | (DLIST_ARG_U8 << 24),
} dlist_func_type;

typedef enum {

	SMOOTH,
	PHONG
} shad_mode;

typedef struct {
	void (*func)();
	uint8_t args[16];
	uint32_t type;
	void *next;
} list_chain;

typedef struct {
	GLboolean used;
	list_chain *head;
	list_chain *tail;
} display_list;

typedef struct {
	const SceGxmProgramParameter *ptr;
	void *chain;
} matrix_uniform;

typedef struct {
	char name[128];
	uint8_t idx;
	void *chain;
} block_uniform;

#define MAX_CG_TEXCOORD_ID 10
#define MAX_CG_COLOR_ID 2
typedef struct {
	char texcoord_names[MAX_CG_TEXCOORD_ID][64];
	char color_names[MAX_CG_COLOR_ID][64];
	GLboolean texcoord_used[MAX_CG_TEXCOORD_ID];
	GLboolean color_used[MAX_CG_COLOR_ID];
} binds_map;

#ifdef HAVE_GLSL_TEXTURE_SIZE
typedef struct {
	char name[64];
} glsl_samplers_info;
#endif

typedef struct {
	GLenum type;
	uint16_t slot;
	GLboolean dirty;
	GLboolean is_glsl;
	binds_map semantics;
#ifdef HAVE_GLSL_TEXTURE_SIZE
	glsl_samplers_info sized_samplers[SCE_GXM_MAX_TEXTURE_UNITS];
	uint8_t sized_samplers_num;
#endif
	int16_t ref_counter;
	SceGxmShaderPatcherId id;
	const SceGxmProgram *prog;
	uint32_t size;
	uint32_t unif_buf_size;
	char *source;
	matrix_uniform *mat;
	block_uniform *unif_blk;
#ifdef HAVE_SHARK_LOG
	char *log;
#endif
} shader;

#ifdef HAVE_FFP_SHADER_SUPPORT
enum {
	FFP_MVP_MATRIX,
	FFP_MV_MATRIX,
	FFP_NORMAL_MATRIX,
	FFP_BINDS_NUM
};

extern const char *ffp_bind_names[FFP_BINDS_NUM];
#endif

#include "shaders.h"

extern GLboolean vgl_has_cdlg_support;
extern uint32_t gxm_param_buf_size;
extern GLboolean skip_viewport_override;
extern GLboolean dirty_scissor_state;
extern uint8_t texcoord_idxs[TEXTURE_COORDS_NUM];
extern uint8_t texcoord_fixed_idxs[TEXTURE_COORDS_NUM];
extern uint8_t ffp_vertex_attrib_fixed_mask;
extern uint8_t ffp_vertex_attrib_fixed_pos_mask;
extern legacy_vtx_attachment current_vtx;
extern void *frag_uniforms;
extern void *vert_uniforms;
extern SceGxmMultisampleMode msaa_mode;
extern void *gxm_color_surfaces_addr[DISPLAY_MAX_BUFFER_COUNT];
extern SceGxmColorSurface gxm_color_surfaces[DISPLAY_MAX_BUFFER_COUNT];
extern unsigned int gxm_back_buffer_index;
extern unsigned int gxm_front_buffer_index;
extern GLboolean use_extra_mem;
extern blend_config blend_info;
extern SceGxmVertexAttribute vertex_attrib_config[VERTEX_ATTRIBS_NUM];
extern GLboolean is_rendering_display;
extern uint16_t *default_idx_ptr;
extern uint16_t *default_quads_idx_ptr;
extern uint16_t *default_line_strips_idx_ptr;
#if !defined(HAVE_PTHREAD) && defined(HAVE_SINGLE_THREADED_GC)
extern int garbage_collector(unsigned int args, void *arg);
#endif
extern SceUID gc_mutex[2];
extern GLboolean has_cached_mem;
extern uint8_t gxm_display_buffer_count;

extern int legacy_pool_size;
extern float *legacy_pool;
extern float *legacy_pool_ptr;
#ifndef SKIP_ERROR_HANDLING
extern float *legacy_pool_end;
#endif
extern uint32_t vgl_framecount;
extern SceGxmVertexAttribute ffp_vertex_attrib_config[FFP_VERTEX_ATTRIBS_NUM];
extern SceGxmVertexStream ffp_vertex_stream_config[FFP_VERTEX_ATTRIBS_NUM];

enum {
	FFP_ATTRIB_POSITION,
	FFP_ATTRIB_TEX0,
	FFP_ATTRIB_COLOR,
	FFP_ATTRIB_DIFFUSE,
	FFP_ATTRIB_SPECULAR,
	FFP_ATTRIB_EMISSION,
	FFP_ATTRIB_NORMAL,
	FFP_ATTRIB_TEX1,
	FFP_ATTRIB_TEX2,
	FFP_ATTRIBS_NUM,
	FFP_ATTRIB_MASK_ALL = 0xFFFF
};
enum {
	FFP_AMBIENT_COEFF = 0,
	FFP_DIFFUSE_COEFF,
	FFP_SPECULAR_COEFF,
	FFP_EMISSION_COEFF,
	FFP_COEFF_NUM
};

extern uint8_t ffp_texcoord_binds[3];
#define FFP_ATTRIB_TEX(i) (ffp_texcoord_binds[i])
#define FFP_ATTRIB_IS_TEX(i) (i == FFP_ATTRIB_TEX0 || i == FFP_ATTRIB_TEX1 || i == FFP_ATTRIB_TEX2)
#define FFP_ATTRIB_IS_LIGHT(i) (i >= FFP_ATTRIB_COLOR && i <= FFP_ATTRIB_NORMAL)
#define FFP_ATTRIB_LIGHT_COEFF(i) (i - (FFP_ATTRIB_COLOR - FFP_AMBIENT_COEFF))

#ifdef HAVE_PROFILING
extern uint32_t frame_profiler_cnt;
extern uint32_t ffp_draw_profiler_cnt;
extern uint32_t ffp_reload_profiler_cnt;
extern uint32_t shaders_draw_profiler_cnt;
extern uint32_t ffp_draw_cnt;
extern uint32_t shaders_draw_cnt;
#endif

#if defined(HAVE_SHARK_LOG) || defined(LOG_ERRORS)
void shark_log_cb(const char *msg, shark_log_level msg_level, int line);
#endif

#ifndef max
#define max(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef min
#define min(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifdef HAVE_RAZOR
#define RAZOR_MAX_SCENES_NUM 32

#ifndef HAVE_DEVKIT
extern SceUID razor_modid;
#endif

typedef struct {
	uint32_t vertex_duration;
	uint32_t fragment_duration;
} scene_metrics;

typedef struct {
	uint32_t vertex_job_count;
	uint64_t vertex_job_time;
	uint32_t fragment_job_count;
	uint64_t fragment_job_time;
	uint32_t firmware_job_count;
	uint64_t firmware_job_time;
	float usse_vertex_processing_percent;
	float usse_fragment_processing_percent;
	float usse_dependent_texture_reads_percent;
	float usse_non_dependent_texture_reads_percent;
	uint32_t vdm_primitives_input_num;
	uint32_t mte_primitives_output_num;
	uint32_t vdm_vertices_input_num;
	uint32_t mte_vertices_output_num;
	uint32_t rasterized_pixels_before_hsr_num;
	uint32_t rasterized_output_pixels_num;
	uint32_t rasterized_output_samples_num;
	uint32_t tiling_accelerated_mem_writes;
	uint32_t isp_parameter_fetches_mem_reads;
	uint32_t peak_usage_value;
	uint8_t partial_render;
	uint8_t vertex_job_paused;
	uint64_t frame_start_time;
	uint32_t frame_duration;
	uint32_t frame_number;
	uint32_t gpu_activity_duration_time;
	uint32_t scene_count;
	scene_metrics scenes[RAZOR_MAX_SCENES_NUM];
} razor_results;

extern uint32_t frame_idx;
extern GLboolean has_razor_live;
#endif

extern GLboolean is_shark_online;
extern uint32_t dirty_frag_unifs;
extern uint16_t dirty_vert_unifs;
extern GLboolean dirty_shader_frag_unifs;
extern GLboolean dirty_shader_vert_unifs;

extern GLboolean ffp_dirty_frag;
extern GLboolean ffp_dirty_vert;
extern uint16_t ffp_dirty_vert_attr;
extern uint16_t ffp_vertex_attrib_state;
extern uint8_t ffp_vertex_num_params;

extern int32_t compiler_fastmath;
extern int32_t compiler_fastprecision;
extern int32_t compiler_fastint;
extern shark_opt compiler_opts;
extern void (*vgl_r0_shark_lock)(int on);

extern float x_port;
extern float y_port;
extern float z_port;
extern float x_scale;
extern float y_scale;
extern float z_scale;

extern float fullscreen_x_port;
extern float fullscreen_y_port;
extern float fullscreen_z_port;
extern float fullscreen_x_scale;
extern float fullscreen_y_scale;
extern float fullscreen_z_scale;

extern SceGxmContext *gxm_context;
extern GLenum vgl_error;
extern SceGxmDepthStencilSurface gxm_depth_stencil_surface;
extern GLboolean system_app_mode;

extern sampler *samplers[COMBINED_TEXTURE_IMAGE_UNITS_NUM];

extern GLboolean blend_state;
extern SceGxmBlendFactor blend_sfactor_rgb;
extern SceGxmBlendFactor blend_dfactor_rgb;
extern SceGxmBlendFactor blend_sfactor_a;
extern SceGxmBlendFactor blend_dfactor_a;
extern SceGxmColorMask blend_color_mask;
extern SceGxmBlendFunc blend_func_rgb;
extern SceGxmBlendFunc blend_func_a;

extern GLboolean depth_test_state;
extern SceGxmDepthFunc depth_func;
extern GLenum orig_depth_test;
extern GLdouble depth_value;
extern GLboolean depth_mask_state;

extern scissor_region region;
extern GLboolean scissor_test_state;

extern uint8_t stencil_mask_front;
extern uint8_t stencil_mask_back;
extern uint8_t stencil_mask_front_write;
extern uint8_t stencil_mask_back_write;
extern uint8_t stencil_ref_front;
extern uint8_t stencil_ref_back;
extern SceGxmStencilOp stencil_fail_front;
extern SceGxmStencilOp depth_fail_front;
extern SceGxmStencilOp depth_pass_front;
extern SceGxmStencilOp stencil_fail_back;
extern SceGxmStencilOp depth_fail_back;
extern SceGxmStencilOp depth_pass_back;
extern SceGxmStencilFunc stencil_func_front;
extern SceGxmStencilFunc stencil_func_back;
extern GLboolean stencil_test_state;
extern GLint stencil_value;

extern GLenum alpha_func;
extern GLfloat vgl_alpha_ref;
extern int alpha_op;
extern GLboolean alpha_test_state;

extern GLfloat pol_factor;
extern GLfloat pol_units;

extern texture_unit texture_units[COMBINED_TEXTURE_IMAGE_UNITS_NUM];
extern texture texture_slots[TEXTURES_NUM];
extern int8_t server_texture_unit;
extern int8_t client_texture_unit;
extern void *color_table;
extern int unpack_row_len;

extern matrix4x4 *matrix;
GLint get_gl_matrix_mode();

extern gl_phase phase;
extern vector4f current_color;
extern vector4f clear_rgba_val;
extern viewport gl_viewport;
extern GLboolean is_fbo_float;
extern vao *cur_vao;
extern shad_mode shading_mode;

extern GLboolean no_polygons_mode;
extern GLboolean cull_face_state;
extern GLenum gl_cull_mode;
extern GLenum gl_front_face;

extern GLboolean pol_offset_fill;
extern GLboolean pol_offset_line;
extern GLboolean pol_offset_point;
extern SceGxmPolygonMode polygon_mode_front;
extern SceGxmPolygonMode polygon_mode_back;
extern GLenum gl_polygon_mode_front;
extern GLenum gl_polygon_mode_back;

extern GLboolean point_sprite_state;

extern GLboolean lighting_state;
extern GLboolean lights_aligned;
extern uint8_t light_range[2];
extern uint8_t light_mask;
extern vector4f lights_ambients[MAX_LIGHTS_NUM];
extern vector4f lights_diffuses[MAX_LIGHTS_NUM];
extern vector4f lights_speculars[MAX_LIGHTS_NUM];
extern vector4f lights_positions[MAX_LIGHTS_NUM];
extern vector3f lights_attenuations[MAX_LIGHTS_NUM];
extern GLboolean normalize;
extern GLboolean color_material_state;

extern GLboolean fogging;
extern GLint fog_mode;
extern fog_type internal_fog_mode;
extern GLfloat fog_density;
extern GLfloat fog_near;
extern GLfloat fog_far;
extern GLfloat fog_range;
extern vector4f fog_color;

extern GLboolean clip_planes_aligned;
extern uint8_t clip_plane_range[2];
extern uint8_t clip_planes_mask;
extern vector4f clip_planes_eq[MAX_CLIP_PLANES_NUM];

extern framebuffer *active_read_fb;
extern framebuffer *active_write_fb;
extern renderbuffer *active_rb;
extern GLboolean srgb_mode;

extern display_list *curr_display_list;
extern GLboolean display_list_execute;
extern GLboolean _vgl_enqueue_list_func(void (*func)(), dlist_func_type type, ...);
extern GLboolean _vgl_enqueue_list_func_with_ptr(void (*func)(), dlist_func_type type, uint8_t ptr_arg, const void *data, uint32_t data_size, ...);

extern void *vertex_object;
extern void *color_object;
extern void *texture_object;
extern void *index_object;

extern matrix4x4 vgl_mvp_matrix;
extern matrix4x4 projection_matrix;
extern matrix4x4 modelview_matrix;
extern matrix4x4 texture_matrix[TEXTURE_COORDS_NUM];
extern matrix3x3 normal_matrix;
extern matrix4x4 modelview_matrix_stack[MODELVIEW_STACK_DEPTH];
extern matrix4x4 projection_matrix_stack[GENERIC_STACK_DEPTH];
extern GLboolean mvp_modified;

extern GLuint cur_program;
extern uint32_t vsync_interval;

extern uint32_t vertex_array_unit;
extern uint32_t uniform_array_unit;

extern GLenum orig_depth_test;
extern framebuffer *in_use_framebuffer;
extern uint8_t dirty_framebuffer;

extern SceGxmFragmentProgram *scissor_test_fragment_program;
extern vector4f *scissor_test_vertices;

extern uint16_t *depth_clear_indices;

extern vector4f *clear_vertices;

extern query *active_query;
extern query *last_active_query;
extern uint32_t *queries_buffer;
extern SceGxmNotification query_fence;
extern GLboolean dirty_query;

extern GLboolean fast_texture_compression;
extern GLboolean recompress_non_native;
extern GLboolean fast_perspective_correction_hint;
extern GLfloat point_size;

void init_gxm(void);
void init_gxm_context(SceGxmContext **ctx, uint8_t ctx_slot);
void create_display_render_target(void);
void init_display_color_surfaces(GLboolean is_swap);
void init_depth_stencil_buffer(uint32_t w, uint32_t h, SceGxmDepthStencilSurface *surface, GLboolean has_stencil);
void init_display_depth_stencil_surfaces(void);
void start_shader_patcher(void);
void scene_reset(void);
GLboolean start_shader_compiler(void);

uint32_t get_alpha_channel_size(SceGxmColorFormat type);

void change_depth_write(SceGxmDepthWriteMode mode);
void change_depth_func(void);
void invalidate_depth_test(void);
void validate_depth_test(void);
void refresh_stencil_settings(void);
GLboolean change_stencil_config(SceGxmStencilOp *cfg, GLenum new_cfg);
GLboolean change_stencil_func_config(SceGxmStencilFunc *cfg, GLenum new_cfg);
void update_alpha_test_settings(void);
void update_scissor_test(void);
void reset_scissor_test_region(void);
void invalidate_viewport(void);
void validate_viewport(void);

void change_blend_factor(void);
void change_blend_mask(void);
GLenum gxm_blend_to_gl(SceGxmBlendFactor factor);
GLenum gxm_blend_eq_to_gl(SceGxmBlendFunc factor);

void reset_custom_shaders(void);
float *reserve_attrib_pool(uint8_t count);
void _vglDrawObjects_CustomShadersIMPL();
GLboolean _glDrawElements_CustomShadersIMPL(uint16_t *idx_buf, GLsizei count, uint32_t top_idx, uint32_t base_idx, GLboolean is_short);
GLboolean _glDrawArrays_CustomShadersIMPL(GLint first, GLsizei count, GLboolean instanced);
void _glMultiDrawArrays_CustomShadersIMPL(SceGxmPrimitiveType gxm_p, uint16_t *idx_buf, const GLint *first, const GLsizei *count, GLint lowest, GLsizei highest, GLsizei drawcount);

void _glDrawElements_FixedFunctionIMPL(uint16_t *idx_buf, GLsizei count, uint32_t top_idx, uint32_t base_idx, GLboolean is_short);
void _glDrawArrays_FixedFunctionIMPL(GLint first, GLsizei count);
void _glMultiDrawArrays_FixedFunctionIMPL(SceGxmPrimitiveType gxm_p, uint16_t *idx_buf, const GLint *first, const GLsizei *count, GLint lowest, GLsizei highest, GLsizei drawcount);
uint8_t reload_ffp_shaders(SceGxmVertexAttribute *attrs, SceGxmVertexStream *streams, GLboolean is_short);
void upload_ffp_uniforms();
void update_fogging_state();
void adjust_color_material_state();

void reset_vao(vao *v);
void reset_queries();

void reset_dlists();

void change_cull_mode(void);
void update_polygon_offset();

void invoke_splashscreen(void);
void clear_splashscreen();

static inline __attribute__((always_inline)) void vector4f_convert_to_local_space(vector4f *out, int x, int y, int width, int height) {
	float target_w, target_h;
	if (is_rendering_display) {
		target_w = DISPLAY_WIDTH_FLOAT;
		target_h = DISPLAY_HEIGHT_FLOAT;
	} else {
		target_w = in_use_framebuffer->width;
		target_h = in_use_framebuffer->height;
	}
	out->x = (float)(2 * x) / target_w - 1.0f;
	out->y = (float)(2 * (x + width)) / target_w - 1.0f;
	out->z = 1.0f - (float)(2 * y) / target_h;
	out->w = 1.0f - (float)(2 * (y + height)) / target_h;
}

void vgl_debugger_draw(uint32_t *fb);

uint8_t *vgl_reserve_data_pool(uint32_t size);

static inline __attribute__((always_inline)) uint32_t nearest_po2(uint32_t val) {
	val--;
	val |= val >> 1;
	val |= val >> 2;
	val |= val >> 4;
	val |= val >> 8;
	val |= val >> 16;
	val++;

	return val;
}

static inline __attribute__((always_inline)) uint32_t get_color_from_texture(SceGxmTextureFormat type) {
	switch (type) {
	case SCE_GXM_TEXTURE_FORMAT_U8_R:
		return SCE_GXM_COLOR_FORMAT_U8_R;
	case SCE_GXM_TEXTURE_FORMAT_U8U8_GR:
		return SCE_GXM_COLOR_FORMAT_U8U8_GR;
	case SCE_GXM_TEXTURE_FORMAT_U8U8U8_BGR:
		return SCE_GXM_COLOR_FORMAT_U8U8U8_BGR;
	case SCE_GXM_TEXTURE_FORMAT_U5U6U5_RGB:
		return SCE_GXM_COLOR_FORMAT_U5U6U5_RGB;
	case SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR:
		return SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR;
	case SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ARGB:
		return SCE_GXM_COLOR_FORMAT_U8U8U8U8_ARGB;
	case SCE_GXM_TEXTURE_FORMAT_U4U4U4U4_ABGR:
		return SCE_GXM_COLOR_FORMAT_U4U4U4U4_ABGR;
	case SCE_GXM_TEXTURE_FORMAT_U4U4U4U4_RGBA:
		return SCE_GXM_COLOR_FORMAT_U4U4U4U4_RGBA;
	case SCE_GXM_TEXTURE_FORMAT_U1U5U5U5_ABGR:
		return SCE_GXM_COLOR_FORMAT_U1U5U5U5_ABGR;
	case SCE_GXM_TEXTURE_FORMAT_U5U5U5U1_RGBA:
		return SCE_GXM_COLOR_FORMAT_U5U5U5U1_RGBA;
	case SCE_GXM_TEXTURE_FORMAT_F16F16F16F16_RGBA:
		return SCE_GXM_COLOR_FORMAT_F16F16F16F16_RGBA;
	default:
		SET_GL_ERROR_WITH_RET_AND_VALUE(GL_INVALID_ENUM, 0, type)
	}
}

static inline __attribute__((always_inline)) void _glFramebufferTexture2D(framebuffer *fb, GLenum attachment, texture *tex, GLuint tex_id) {

	int old_w = fb->width, old_h = fb->height;
	SceGxmTextureFormat fmt = vglGetTexFormat(&tex->gxm_tex);

	switch (attachment) {
	case GL_COLOR_ATTACHMENT0:
		vglGetTexSizes(&tex->gxm_tex, &fb->width, &fb->height);
		fb->stride = VGL_ALIGN(fb->width, 8) * tex_format_to_bytespp(fmt);
		fb->data = vglGetTexData(&tex->gxm_tex);
		fb->format = tex->format;

		if (fb->tex) {
			fb->tex->ref_counter--;
			if (fb->tex->dirty && fb->tex->ref_counter == 0) {
				gpu_free_texture(fb->tex);
			}
		}

		if (tex_id == 0) {
			if (fb->target) {
				mark_rt_as_dirty(fb->target);
				fb->target = NULL;
			}
			fb->tex = NULL;
			return;
		} else if (old_w != fb->width || old_h != fb->height) {
			if (fb->target) {
				mark_rt_as_dirty(fb->target);
				fb->target = NULL;
			}
			if (fb->depthbuffer_ptr) {
#ifndef DEPTH_STENCIL_HACK
				mark_as_dirty(fb->depthbuffer_ptr->depthData);
#endif
				fb->depthbuffer_ptr = NULL;
				fb->depthbuffer_state &= ~DEPTHBUFFER_READY;
			}
		}

		fb->tex = tex;
		tex->ref_counter++;

		fb->is_float = tex->format == SCE_GXM_TEXTURE_FORMAT_F16F16F16F16_RGBA;

		sceGxmColorSurfaceInit(&fb->colorbuffer, get_color_from_texture(fmt), SCE_GXM_COLOR_SURFACE_LINEAR,
			msaa_mode == SCE_GXM_MULTISAMPLE_NONE ? SCE_GXM_COLOR_SURFACE_SCALE_NONE : SCE_GXM_COLOR_SURFACE_SCALE_MSAA_DOWNSCALE,
			fb->is_float ? SCE_GXM_OUTPUT_REGISTER_SIZE_64BIT : SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,
			fb->width, fb->height, VGL_ALIGN(fb->width, 8), fb->data);

		if (in_use_framebuffer == active_write_fb) {
			dirty_framebuffer = GL_TRUE;
		}
		break;
	default:
		SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, attachment)
	}
}
#endif
