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

#include "shared.h"

GLboolean depth_test_state = GL_FALSE;
SceGxmDepthFunc depth_func = SCE_GXM_DEPTH_FUNC_LESS;
GLenum orig_depth_test;
GLdouble depth_value = 1.0f;
GLboolean depth_mask_state = GL_TRUE;
GLboolean dirty_scissor_state = GL_FALSE;

scissor_region region;
GLboolean scissor_test_state = GL_FALSE;
SceGxmFragmentProgram *scissor_test_fragment_program;
vector4f *scissor_test_vertices = NULL;

uint8_t stencil_mask_front = 0xFF;
uint8_t stencil_mask_back = 0xFF;
uint8_t stencil_mask_front_write = 0xFF;
uint8_t stencil_mask_back_write = 0xFF;
uint8_t stencil_ref_front = 0;
uint8_t stencil_ref_back = 0;
SceGxmStencilOp stencil_fail_front = SCE_GXM_STENCIL_OP_KEEP;
SceGxmStencilOp depth_fail_front = SCE_GXM_STENCIL_OP_KEEP;
SceGxmStencilOp depth_pass_front = SCE_GXM_STENCIL_OP_KEEP;
SceGxmStencilOp stencil_fail_back = SCE_GXM_STENCIL_OP_KEEP;
SceGxmStencilOp depth_fail_back = SCE_GXM_STENCIL_OP_KEEP;
SceGxmStencilOp depth_pass_back = SCE_GXM_STENCIL_OP_KEEP;
SceGxmStencilFunc stencil_func_front = SCE_GXM_STENCIL_FUNC_ALWAYS;
SceGxmStencilFunc stencil_func_back = SCE_GXM_STENCIL_FUNC_ALWAYS;
GLboolean stencil_test_state = GL_FALSE;
GLint stencil_value = 0;

GLenum alpha_func = GL_ALWAYS;
GLfloat vgl_alpha_ref = 0.0f;
int alpha_op = ALWAYS;
GLboolean alpha_test_state = GL_FALSE;

inline __attribute__((always_inline)) void change_depth_write(SceGxmDepthWriteMode mode) {

	sceGxmSetFrontDepthWriteEnable(gxm_context, mode);
	sceGxmSetBackDepthWriteEnable(gxm_context, mode);
}

inline __attribute__((always_inline)) void change_depth_func() {

	sceGxmSetFrontDepthFunc(gxm_context, depth_test_state ? depth_func : SCE_GXM_DEPTH_FUNC_ALWAYS);
	sceGxmSetBackDepthFunc(gxm_context, depth_test_state ? depth_func : SCE_GXM_DEPTH_FUNC_ALWAYS);

	change_depth_write((depth_mask_state && depth_test_state) ? SCE_GXM_DEPTH_WRITE_ENABLED : SCE_GXM_DEPTH_WRITE_DISABLED);
}

inline __attribute__((always_inline)) void invalidate_depth_test() {

	orig_depth_test = depth_test_state;
	depth_test_state = GL_FALSE;

	change_depth_func();
}

inline __attribute__((always_inline)) void validate_depth_test() {

	depth_test_state = orig_depth_test;

	change_depth_func();
}

inline __attribute__((always_inline)) void invalidate_viewport() {

	if (is_rendering_display) {
		vglSetViewport(gxm_context, fullscreen_x_port, fullscreen_x_scale, fullscreen_y_port, fullscreen_y_scale, fullscreen_z_port, fullscreen_z_scale);
	} else {
		skip_viewport_override = GL_TRUE;
		glViewport(0, 0, in_use_framebuffer->width, in_use_framebuffer->height);
	}
}

inline __attribute__((always_inline)) void validate_viewport() {

	if (is_rendering_display) {
		vglSetViewport(gxm_context, x_port, x_scale, y_port, y_scale, z_port, z_scale);
	} else {
		skip_viewport_override = GL_TRUE;
		glViewport(gl_viewport.x, gl_viewport.y, gl_viewport.w, gl_viewport.h);
	}
}

inline __attribute__((always_inline)) void refresh_stencil_settings() {
	if (stencil_test_state) {

		sceGxmSetFrontStencilFunc(gxm_context,
			stencil_func_front,
			stencil_fail_front,
			depth_fail_front,
			depth_pass_front,
			stencil_mask_front, stencil_mask_front_write);
		sceGxmSetBackStencilFunc(gxm_context,
			stencil_func_back,
			stencil_fail_back,
			depth_fail_back,
			depth_pass_back,
			stencil_mask_back, stencil_mask_back_write);

		sceGxmSetFrontStencilRef(gxm_context, stencil_ref_front);
		sceGxmSetBackStencilRef(gxm_context, stencil_ref_back);
	} else {
		sceGxmSetFrontStencilFunc(gxm_context,
			SCE_GXM_STENCIL_FUNC_ALWAYS,
			SCE_GXM_STENCIL_OP_KEEP,
			SCE_GXM_STENCIL_OP_KEEP,
			SCE_GXM_STENCIL_OP_KEEP,
			0, 0);
		sceGxmSetBackStencilFunc(gxm_context,
			SCE_GXM_STENCIL_FUNC_ALWAYS,
			SCE_GXM_STENCIL_OP_KEEP,
			SCE_GXM_STENCIL_OP_KEEP,
			SCE_GXM_STENCIL_OP_KEEP,
			0, 0);
	}
}

inline __attribute__((always_inline)) GLboolean change_stencil_config(SceGxmStencilOp *cfg, GLenum new) {

	switch (new) {
	case GL_KEEP:
		*cfg = SCE_GXM_STENCIL_OP_KEEP;
		break;
	case GL_ZERO:
		*cfg = SCE_GXM_STENCIL_OP_ZERO;
		break;
	case GL_REPLACE:
		*cfg = SCE_GXM_STENCIL_OP_REPLACE;
		break;
	case GL_INCR:
		*cfg = SCE_GXM_STENCIL_OP_INCR;
		break;
	case GL_INCR_WRAP:
		*cfg = SCE_GXM_STENCIL_OP_INCR_WRAP;
		break;
	case GL_DECR:
		*cfg = SCE_GXM_STENCIL_OP_DECR;
		break;
	case GL_DECR_WRAP:
		*cfg = SCE_GXM_STENCIL_OP_DECR_WRAP;
		break;
	case GL_INVERT:
		*cfg = SCE_GXM_STENCIL_OP_INVERT;
		break;
	default:
		return GL_FALSE;
	}
	return GL_TRUE;
}

inline __attribute__((always_inline)) GLboolean change_stencil_func_config(SceGxmStencilFunc *cfg, GLenum new) {

	switch (new) {
	case GL_NEVER:
		*cfg = SCE_GXM_STENCIL_FUNC_NEVER;
		break;
	case GL_LESS:
		*cfg = SCE_GXM_STENCIL_FUNC_LESS;
		break;
	case GL_LEQUAL:
		*cfg = SCE_GXM_STENCIL_FUNC_LESS_EQUAL;
		break;
	case GL_GREATER:
		*cfg = SCE_GXM_STENCIL_FUNC_GREATER;
		break;
	case GL_GEQUAL:
		*cfg = SCE_GXM_STENCIL_FUNC_GREATER_EQUAL;
		break;
	case GL_EQUAL:
		*cfg = SCE_GXM_STENCIL_FUNC_EQUAL;
		break;
	case GL_NOTEQUAL:
		*cfg = SCE_GXM_STENCIL_FUNC_NOT_EQUAL;
		break;
	case GL_ALWAYS:
		*cfg = SCE_GXM_STENCIL_FUNC_ALWAYS;
		break;
	default:
		return GL_FALSE;
	}
	return GL_TRUE;
}

inline __attribute__((always_inline)) void update_alpha_test_settings() {
	ffp_dirty_frag = GL_TRUE;

	if (alpha_test_state) {
		switch (alpha_func) {
		case GL_EQUAL:
			alpha_op = EQUAL;
			break;
		case GL_LEQUAL:
			alpha_op = LESS_EQUAL;
			break;
		case GL_GEQUAL:
			alpha_op = GREATER_EQUAL;
			break;
		case GL_LESS:
			alpha_op = LESS;
			break;
		case GL_GREATER:
			alpha_op = GREATER;
			break;
		case GL_NOTEQUAL:
			alpha_op = NOT_EQUAL;
			break;
		case GL_NEVER:
			alpha_op = NEVER;
			break;
		default:
			alpha_op = ALWAYS;
			break;
		}
	} else {
		alpha_op = ALWAYS;
	}
}

void vgl_r0_reserve_fail(const char *where, int err);
void update_scissor_test() {
	const float scissor_depth = 1.0f;

	sceGxmSetVertexProgram(gxm_context, clear_vertex_program_patched);
	sceGxmSetFragmentProgram(gxm_context, scissor_test_fragment_program);

	invalidate_viewport();
	sceGxmSetCullMode(gxm_context, SCE_GXM_CULL_NONE);

	uint32_t active_w, active_h;
	if (is_rendering_display) {
		active_w = DISPLAY_WIDTH;
		active_h = DISPLAY_HEIGHT;
	} else {
		active_w = in_use_framebuffer->width;
		active_h = in_use_framebuffer->height;
	}

	region.x = region.gl_x < 0 ? 0 : region.gl_x;
	region.w = region.gl_w;
	region.h = region.gl_h;
	region.y = active_h - region.gl_y - region.gl_h;

	if (region.y < 0)
		region.y = 0;
	if (region.x + region.w > active_w)
		region.w = active_w - region.x;
	if (region.y + region.h > active_h)
		region.h = active_h - region.y;

#ifndef DISABLE_TILE_CLIPPER

	sceGxmSetRegionClip(gxm_context, SCE_GXM_REGION_CLIP_OUTSIDE, 0, 0, active_w - 1, active_h - 1);
#endif

	if (scissor_test_state) {

		vector4f_convert_to_local_space(scissor_test_vertices, region.x, region.y, region.w, region.h);

		void *vertex_buffer = NULL;
		int rr = sceGxmReserveVertexDefaultUniformBuffer(gxm_context, &vertex_buffer);
		if (rr || !vertex_buffer) { vgl_r0_reserve_fail("scissor_clear", rr); goto r0_skip_clear; }
		sceGxmSetUniformDataF(vertex_buffer, clear_position, 0, 4, &clear_vertices->x);
		sceGxmSetUniformDataF(vertex_buffer, clear_depth, 0, 1, &scissor_depth);

		sceGxmSetFrontStencilFunc(gxm_context,
			SCE_GXM_STENCIL_FUNC_NEVER,
			SCE_GXM_STENCIL_OP_KEEP,
			SCE_GXM_STENCIL_OP_KEEP,
			SCE_GXM_STENCIL_OP_KEEP,
			0, 0);
		sceGxmSetBackStencilFunc(gxm_context,
			SCE_GXM_STENCIL_FUNC_NEVER,
			SCE_GXM_STENCIL_OP_KEEP,
			SCE_GXM_STENCIL_OP_KEEP,
			SCE_GXM_STENCIL_OP_KEEP,
			0, 0);
		sceGxmDraw(gxm_context, SCE_GXM_PRIMITIVE_TRIANGLE_FAN, SCE_GXM_INDEX_FORMAT_U16, depth_clear_indices, 4);
r0_skip_clear:;
	}

	sceGxmSetFrontStencilFunc(gxm_context,
		SCE_GXM_STENCIL_FUNC_ALWAYS,
		SCE_GXM_STENCIL_OP_KEEP,
		SCE_GXM_STENCIL_OP_KEEP,
		SCE_GXM_STENCIL_OP_KEEP,
		0, 0);
	sceGxmSetBackStencilFunc(gxm_context,
		SCE_GXM_STENCIL_FUNC_ALWAYS,
		SCE_GXM_STENCIL_OP_KEEP,
		SCE_GXM_STENCIL_OP_KEEP,
		SCE_GXM_STENCIL_OP_KEEP,
		0, 0);

	void *vertex_buffer = NULL;
	int rr2 = sceGxmReserveVertexDefaultUniformBuffer(gxm_context, &vertex_buffer);
	if (rr2 || !vertex_buffer) vgl_r0_reserve_fail("scissor_mask", rr2);
	else {
		sceGxmSetUniformDataF(vertex_buffer, clear_position, 0, 4, scissor_test_state ? &scissor_test_vertices->x : &clear_vertices->x);
		sceGxmSetUniformDataF(vertex_buffer, clear_depth, 0, 1, &scissor_depth);
		sceGxmDraw(gxm_context, SCE_GXM_PRIMITIVE_TRIANGLE_FAN, SCE_GXM_INDEX_FORMAT_U16, depth_clear_indices, 4);
	}

	validate_viewport();
	change_cull_mode();

#ifndef DISABLE_TILE_CLIPPER

	if (scissor_test_state) {
#ifndef HAVE_UNFLIPPED_FBOS
		if (!is_rendering_display) {
			uint32_t y = region.gl_y > 0 ? region.gl_y : 0;
			sceGxmSetRegionClip(gxm_context, SCE_GXM_REGION_CLIP_OUTSIDE, region.x, y, region.x + region.w - 1, y + region.h - 1);
		} else
#endif
			sceGxmSetRegionClip(gxm_context, SCE_GXM_REGION_CLIP_OUTSIDE, region.x, region.y, region.x + region.w - 1, region.y + region.h - 1);
	}
#endif

	refresh_stencil_settings();

	vglRestoreVertexUniformBuffer();
	dirty_scissor_state = GL_FALSE;
}

void reset_scissor_test_region(void) {

	region.x = region.y = region.gl_x = region.gl_y = 0;
	region.w = region.gl_w = DISPLAY_WIDTH;
	region.h = region.gl_h = DISPLAY_HEIGHT;
}

void glScissor(GLint x, GLint y, GLsizei width, GLsizei height) {
	THREAD_SAFE()

#ifndef SKIP_ERROR_HANDLING

	if ((width < 0) || (height < 0)) {
		SET_GL_ERROR(GL_INVALID_VALUE)
	}
#endif

	region.gl_x = x;
	region.gl_y = y;
	region.gl_w = width;
	region.gl_h = height;

	if (scissor_test_state)
		dirty_scissor_state = GL_TRUE;
}

void glDepthFunc(GLenum func) {
	THREAD_SAFE()

	switch (func) {
	case GL_NEVER:
		depth_func = SCE_GXM_DEPTH_FUNC_NEVER;
		break;
	case GL_LESS:
		depth_func = SCE_GXM_DEPTH_FUNC_LESS;
		break;
	case GL_EQUAL:
		depth_func = SCE_GXM_DEPTH_FUNC_EQUAL;
		break;
	case GL_LEQUAL:
		depth_func = SCE_GXM_DEPTH_FUNC_LESS_EQUAL;
		break;
	case GL_GREATER:
		depth_func = SCE_GXM_DEPTH_FUNC_GREATER;
		break;
	case GL_NOTEQUAL:
		depth_func = SCE_GXM_DEPTH_FUNC_NOT_EQUAL;
		break;
	case GL_GEQUAL:
		depth_func = SCE_GXM_DEPTH_FUNC_GREATER_EQUAL;
		break;
	case GL_ALWAYS:
		depth_func = SCE_GXM_DEPTH_FUNC_ALWAYS;
		break;
	default:
		SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, func);
	}

	change_depth_func();
}

void glClearDepth(GLdouble depth) {
	THREAD_SAFE()

	depth_value = depth;
}

void glClearDepthf(GLclampf depth) {
	THREAD_SAFE()

	depth_value = depth;
}

void glClearDepthx(GLclampx depth) {
	THREAD_SAFE()

	depth_value = (float)depth / 65536.0f;
}

void glDepthMask(GLboolean flag) {
	THREAD_SAFE()

#ifndef SKIP_ERROR_HANDLING

	if (phase == MODEL_CREATION) {
		SET_GL_ERROR(GL_INVALID_OPERATION)
	}
#endif

	depth_mask_state = flag;
	change_depth_write((depth_mask_state && depth_test_state) ? SCE_GXM_DEPTH_WRITE_ENABLED : SCE_GXM_DEPTH_WRITE_DISABLED);
}

void glAlphaFunc(GLenum func, GLfloat ref) {
	THREAD_SAFE()

	alpha_func = func;
	vgl_alpha_ref = ref;
	update_alpha_test_settings();
}

void glAlphaFuncx(GLenum func, GLfixed ref) {
	THREAD_SAFE()

	alpha_func = func;
	vgl_alpha_ref = (float)ref / 65536.0f;
	update_alpha_test_settings();
}

void glStencilOpSeparate(GLenum face, GLenum sfail, GLenum dpfail, GLenum dppass) {
	THREAD_SAFE()

	switch (face) {
	case GL_FRONT:
		if (!change_stencil_config(&stencil_fail_front, sfail)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, sfail)
		}
		if (!change_stencil_config(&depth_fail_front, dpfail)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, dpfail)
		}
		if (!change_stencil_config(&depth_pass_front, dppass)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, dppass)
		}
		break;
	case GL_BACK:
		if (!change_stencil_config(&stencil_fail_back, sfail)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, sfail)
		}
		if (!change_stencil_config(&depth_fail_back, dpfail)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, dpfail)
		}
		if (!change_stencil_config(&depth_pass_back, dppass)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, dppass)
		}
		break;
	case GL_FRONT_AND_BACK:
		if (!change_stencil_config(&stencil_fail_front, sfail)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, sfail)
		}
		if (!change_stencil_config(&stencil_fail_back, sfail)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, sfail)
		}
		if (!change_stencil_config(&depth_fail_front, dpfail)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, dpfail)
		}
		if (!change_stencil_config(&depth_fail_back, dpfail)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, dpfail)
		}
		if (!change_stencil_config(&depth_pass_front, dppass)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, dppass)
		}
		if (!change_stencil_config(&depth_pass_back, dppass)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, dppass)
		}
		break;
	default:
		SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, face)
	}
	refresh_stencil_settings();
}

void glStencilOp(GLenum sfail, GLenum dpfail, GLenum dppass) {
	THREAD_SAFE()

	glStencilOpSeparate(GL_FRONT_AND_BACK, sfail, dpfail, dppass);
}

void glStencilFuncSeparate(GLenum face, GLenum func, GLint ref, GLuint mask) {
	THREAD_SAFE()

	switch (face) {
	case GL_FRONT:
		if (!change_stencil_func_config(&stencil_func_front, func)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, func)
		}
		stencil_mask_front = mask;
		stencil_ref_front = ref;
		break;
	case GL_BACK:
		if (!change_stencil_func_config(&stencil_func_back, func)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, func)
		}
		stencil_mask_back = mask;
		stencil_ref_back = ref;
		break;
	case GL_FRONT_AND_BACK:
		if (!change_stencil_func_config(&stencil_func_front, func)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, func)
		}
		if (!change_stencil_func_config(&stencil_func_back, func)) {
			SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, func)
		}
		stencil_mask_front = stencil_mask_back = mask;
		stencil_ref_front = stencil_ref_back = ref;
		break;
	default:
		SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, face)
	}
	refresh_stencil_settings();
}

void glStencilFunc(GLenum func, GLint ref, GLuint mask) {
	THREAD_SAFE()

	glStencilFuncSeparate(GL_FRONT_AND_BACK, func, ref, mask);
}

void glStencilMaskSeparate(GLenum face, GLuint mask) {
	THREAD_SAFE()

	switch (face) {
	case GL_FRONT:
		stencil_mask_front_write = mask;
		break;
	case GL_BACK:
		stencil_mask_back_write = mask;
		break;
	case GL_FRONT_AND_BACK:
		stencil_mask_front_write = stencil_mask_back_write = mask;
		break;
	default:
		SET_GL_ERROR_WITH_VALUE(GL_INVALID_ENUM, face)
	}
	refresh_stencil_settings();
}

void glStencilMask(GLuint mask) {
	THREAD_SAFE()

	glStencilMaskSeparate(GL_FRONT_AND_BACK, mask);
}

void glClearStencil(GLint s) {
	THREAD_SAFE()

	stencil_value = s;
}
