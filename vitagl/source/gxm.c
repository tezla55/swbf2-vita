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

static int vgl_skip_open_mask = 0;

#define MAX_SCENES_PER_FRAME 8

uint32_t gxm_param_buf_size = SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE;
static uint32_t gxm_vdm_buf_size = SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE;
static uint32_t gxm_vertex_buf_size = SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE;
static uint32_t gxm_fragment_buf_size = SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE;
static uint32_t gxm_usse_buf_size = SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE;

static unsigned int shader_patcher_buffer_size = 1024 * 1024;
static unsigned int shader_patcher_vertex_usse_size = 1024 * 1024;
static unsigned int shader_patcher_fragment_usse_size = 1024 * 1024;

void *context_host_mem[GXM_CONTEXTS_NUM];
void *vdm_ring_buffer_addr[GXM_CONTEXTS_NUM];
void *vertex_ring_buffer_addr[GXM_CONTEXTS_NUM];
void *fragment_ring_buffer_addr[GXM_CONTEXTS_NUM];
void *fragment_usse_ring_buffer_addr[GXM_CONTEXTS_NUM];

SceGxmRenderTarget *gxm_render_target;
SceGxmColorSurface gxm_color_surfaces[DISPLAY_MAX_BUFFER_COUNT];
uint8_t gxm_display_buffer_count = 3;
void *gxm_color_surfaces_addr[DISPLAY_MAX_BUFFER_COUNT];
SceGxmSyncObject *gxm_sync_objects[DISPLAY_MAX_BUFFER_COUNT];
unsigned int gxm_front_buffer_index = 0;
unsigned int gxm_back_buffer_index;
static void (*vgl_display_cb)(void *framebuf) = NULL;

static void *gxm_shader_patcher_buffer_addr;
static void *gxm_shader_patcher_vertex_usse_addr;
static void *gxm_shader_patcher_fragment_usse_addr;

SceGxmDepthStencilSurface gxm_depth_stencil_surface;

static SceUID shared_fb;
static SceSharedFbInfo shared_fb_info;
framebuffer *in_use_framebuffer = NULL;
framebuffer *old_framebuffer = NULL;
GLboolean dirty_framebuffer = GL_FALSE;
void vgl_r0_scene_fail(int err, int display);
extern void (*vgl_r0_log)(const char *, ...);
GLboolean dirty_query = GL_FALSE;
static GLboolean needs_end_scene = GL_FALSE;
static GLboolean needs_scene_reset = GL_TRUE;
static GLboolean scene_not_flushed = GL_FALSE;

SceGxmContext *gxm_context;
GLenum vgl_error = GL_NO_ERROR;
SceGxmShaderPatcher *gxm_shader_patcher;
GLboolean is_fbo_float = GL_FALSE;

#ifdef HAVE_PROFILING
uint32_t frame_profiler_cnt = 0;
uint32_t ffp_draw_profiler_cnt = 0;
uint32_t ffp_reload_profiler_cnt = 0;
uint32_t shaders_draw_profiler_cnt = 0;

extern void vgl_prof_log(const char *fmt, ...);
uint32_t ffp_draw_cnt = 0;
uint32_t shaders_draw_cnt = 0;
static uint32_t gpu_stall_cnt = 0;
#endif

extern void _glFramebufferTexture2D(framebuffer *fb, GLenum attachment, texture *tex, GLuint tex_id);

int DISPLAY_WIDTH;
int DISPLAY_HEIGHT;
int DISPLAY_STRIDE;
int NEW_DISPLAY_WIDTH;
int NEW_DISPLAY_HEIGHT;
float DISPLAY_WIDTH_FLOAT;
float DISPLAY_HEIGHT_FLOAT;

GLboolean system_app_mode = GL_FALSE;
static GLboolean gxm_initialized = GL_FALSE;
GLboolean is_rendering_display = GL_TRUE;

float *legacy_pool = NULL;
float *legacy_pool_ptr = NULL;
#ifndef SKIP_ERROR_HANDLING
float *legacy_pool_end = NULL;
#endif
uint32_t vgl_framecount = 0;

void *frame_purge_list[FRAME_PURGE_FREQ][FRAME_PURGE_LIST_SIZE];
void *frame_rt_purge_list[FRAME_PURGE_FREQ][FRAME_PURGE_RENDERTARGETS_LIST_SIZE];
int frame_purge_idx = 0;
int frame_elem_purge_idx = 0;
int frame_rt_purge_idx = 0;
static int frame_purge_clean_idx = 1;
SceUID gc_mutex[2];
static int gc_thread_priority = 0x10000100;
static int gc_thread_affinity = 0;
static uint8_t gxm_display_rt_size = 1;
static uint8_t gxm_fbo_rt_size = 1;
#ifdef HAVE_PTHREAD
pthread_t gc_thread;
#else
SceUID gc_thread;
#endif

#ifndef SKIP_SPLASHSCREEN
extern SceUID splash_mutex[2];
extern GLboolean is_splashscreen_active;
#endif

#ifdef HAVE_CPU_TRACER
int sceRazorCpuSync();
#endif

#ifdef HAVE_RAZOR
#define RAZOR_BUF_SIZE (1024 * 1024)
#define UPDATE_RATIO 30
#ifndef HAVE_DEVKIT
#define RAZOR_CAPTURE_MOD_PATH "ur0:data/librazorcapture_es4.suprx"
SceUID razor_modid;
#endif

typedef union {
	SceRazorGpuLiveEntryJob *job;
	SceRazorGpuLiveEntryParameterBuffer *pbuf;
	SceRazorGpuLiveEntryFrame *frame;
	uintptr_t ptr;
} SceRazorGpuResult;

uint8_t *razor_buf[DISPLAY_MAX_BUFFER_COUNT];
razor_results razor_metrics;

GLboolean has_razor_live = GL_FALSE;
#endif

static inline __attribute__((always_inline)) int setup_render_target(SceGxmRenderTarget **rt, int w, int h, int refs) {
	SceGxmRenderTargetParams renderTargetParams;
	vgl_memset(&renderTargetParams, 0, sizeof(SceGxmRenderTargetParams));
	renderTargetParams.width = w ? w : 1;
	renderTargetParams.height = h ? h : 1;
	renderTargetParams.scenesPerFrame = refs;
	renderTargetParams.multisampleMode = msaa_mode;
	renderTargetParams.driverMemBlock = -1;
	return sceGxmCreateRenderTarget(&renderTargetParams, rt);
}

#ifdef HAVE_SHARED_RENDERTARGETS
#define MAX_RENDER_TARGETS_NUM 47
#define MAX_SHARED_RT_SIZE 256
render_target rt_list[MAX_RENDER_TARGETS_NUM];

render_target *get_free_render_target(int w, int h) {
	int i;
	for (i = 0; i < MAX_RENDER_TARGETS_NUM; i++) {
		if (rt_list[i].rt != NULL) {
			if (w == rt_list[i].w && h == rt_list[i].h && rt_list[i].ref_count < rt_list[i].max_refs) {
				rt_list[i].ref_count++;
				return &rt_list[i];
			}
		} else {
			rt_list[i].max_refs = w > MAX_SHARED_RT_SIZE ? 1 : MAX_SCENES_PER_FRAME;
			int r = setup_render_target(&rt_list[i].rt, w, h, rt_list[i].max_refs);
#ifdef LOG_ERRORS
			if (r)
				vgl_log("%s:%d Failed to create a shared rendertarget of size %dx%d (%s).\n", __FILE__, __LINE__, w, h, get_gxm_error_literal(r));
#endif
			rt_list[i].w = w;
			rt_list[i].h = h;
			rt_list[i].ref_count = 1;
			return &rt_list[i];
		}
	}
#ifdef RECYCLE_RENDERTARGETS
	vgl_log("%s:%d Out of rendertargets handles: Recycling an old rendertarget.\n", __FILE__, __LINE__);
	uint32_t oldest_framecount = 0xFFFFFFFF;
	render_target *r = NULL;
	for (i = 0; i < MAX_RENDER_TARGETS_NUM; i++) {
		if (rt_list[i].last_frame < oldest_framecount) {
			oldest_framecount = rt_list[i].last_frame;
			r = &rt_list[i];
		}
	}
	sceGxmFinish(gxm_context);
	sceGxmDestroyRenderTarget(r->rt);
	r->max_refs = w > MAX_SHARED_RT_SIZE ? 1 : MAX_SCENES_PER_FRAME;
	int res = setup_render_target(&r->rt, w, h, r->max_refs);
#ifdef LOG_ERRORS
	if (res)
		vgl_log("%s:%d Failed to create a shared rendertarget of size %dx%d (%s).\n", __FILE__, __LINE__, w, h, get_gxm_error_literal(res));
#endif
	r->w = w;
	r->h = h;
	r->ref_count = 1;
	return r;
#else
#ifdef LOG_ERRORS
	vgl_log("%s:%d Failed to create a shared rendertarget of size %dx%d (Out of rendertargets handles).\n", __FILE__, __LINE__, w, h);
#endif
	return NULL;
#endif
}

void __mark_rt_as_dirty(render_target *rt) {
	rt->ref_count--;
	if (!rt->ref_count) {
		_mark_rt_as_dirty(rt->rt);
		rt->rt = NULL;
	}
}
#endif

static void *shader_patcher_host_alloc_cb(void *user_data, unsigned int size) {
	return vglMalloc(size);
}

static void shader_patcher_host_free_cb(void *user_data, void *mem) {
	vgl_free(mem);
}

volatile uint64_t vgl_r0_first_end = 0;
volatile uint32_t vgl_r0_gpu_us_last = 0;
volatile uint32_t vgl_r0_gpu_us_sum = 0, vgl_r0_gpu_n = 0, vgl_r0_gpu_us_max = 0;

volatile uint32_t vgl_r0_gpub_us_last = 0, vgl_r0_gpub_us_sum = 0, vgl_r0_gpub_us_max = 0;
extern uint32_t vgl_r0_skiploads, vgl_r0_nostores;
void (*vgl_r0_scene_hook)(int display, void *fb, int w, int h, int reason) = NULL;
volatile uint32_t vgl_r0_scenes = 0;
static uint64_t r0_cb_exit = 0, r0_cb_prev_entry = 0;
static void display_queue_callback(const void *callbackData) {
	const uint64_t r0_entry = sceKernelGetProcessTimeWide();

	SceDisplayFrameBuf display_fb;
	const struct display_queue_callback_data *cb_data = callbackData;
	vgl_memset(&display_fb, 0, sizeof(SceDisplayFrameBuf));
	display_fb.size = sizeof(SceDisplayFrameBuf);
	display_fb.base = cb_data->addr;
	display_fb.pitch = DISPLAY_STRIDE;
	display_fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	display_fb.width = DISPLAY_WIDTH;
	display_fb.height = DISPLAY_HEIGHT;

#ifdef HAVE_DEBUG_INTERFACE

	vgl_debugger_draw(cb_data->addr);
#endif

	if (vgl_display_cb)
		vgl_display_cb(cb_data->addr);

	sceDisplaySetFrameBuf(&display_fb, SCE_DISPLAY_SETBUF_NEXTFRAME);

	if (vsync_interval)
		sceDisplayWaitVblankStartMulti(vsync_interval);
	if (cb_data->r0_first) {
		uint64_t st = cb_data->r0_first > r0_cb_exit ? cb_data->r0_first : r0_cb_exit;
		uint32_t g = r0_entry > st ? (uint32_t)(r0_entry - st) : 0;
		if (g > 500000) g = 500000;
		vgl_r0_gpu_us_last = g; vgl_r0_gpu_us_sum += g; vgl_r0_gpu_n++;
		if (g > vgl_r0_gpu_us_max) vgl_r0_gpu_us_max = g;

		uint64_t sb = cb_data->r0_last > r0_cb_prev_entry ? cb_data->r0_last : r0_cb_prev_entry;
		uint32_t gb = r0_entry > sb ? (uint32_t)(r0_entry - sb) : 0;
		if (gb > 500000) gb = 500000;
		vgl_r0_gpub_us_last = gb; vgl_r0_gpub_us_sum += gb;
		if (gb > vgl_r0_gpub_us_max) vgl_r0_gpub_us_max = gb;
	}
	r0_cb_exit = sceKernelGetProcessTimeWide();
	r0_cb_prev_entry = r0_entry;
}

#if defined(HAVE_PTHREAD) && !defined(HAVE_SINGLE_THREADED_GC)
void garbage_collector(void *arg) {
#else
int garbage_collector(unsigned int args, void *arg) {
#endif
#ifndef HAVE_SINGLE_THREADED_GC
	for (;;) {

		sceKernelWaitSema(gc_mutex[0], 1, NULL);
#endif

		for (int i = 0; i < FRAME_PURGE_LIST_SIZE; i++) {
			if (frame_purge_list[frame_purge_clean_idx][i]) {
				vgl_free(frame_purge_list[frame_purge_clean_idx][i]);
				frame_purge_list[frame_purge_clean_idx][i] = NULL;
			} else
				break;
		}
		for (int i = 0; i < FRAME_PURGE_RENDERTARGETS_LIST_SIZE; i++) {
			if (frame_rt_purge_list[frame_purge_clean_idx][i]) {
				sceGxmDestroyRenderTarget(frame_rt_purge_list[frame_purge_clean_idx][i]);
				frame_rt_purge_list[frame_purge_clean_idx][i] = NULL;
			} else
				break;
		}
		frame_purge_clean_idx = (frame_purge_clean_idx + 1) % FRAME_PURGE_FREQ;
		frame_purge_idx = (frame_purge_idx + 1) % FRAME_PURGE_FREQ;
		frame_elem_purge_idx = 0;
		frame_rt_purge_idx = 0;
#ifndef HAVE_SINGLE_THREADED_GC
		sceKernelSignalSema(gc_mutex[1], 1);
	}
#ifndef HAVE_PTHREAD
	return sceKernelExitDeleteThread(0);
#endif
#endif
}

GLboolean start_shader_compiler(void) {
	shark_set_allocators(vglMalloc, vglFree);
	is_shark_online = shark_init(NULL) >= 0;

	if (!is_shark_online) {
		is_shark_online = shark_init("ur0:data/external/libshacccg.suprx") >= 0;
#ifdef LOG_ERRORS
		if (!is_shark_online)
			vgl_log("%s:%d Fatal error: SceShaccCg not found.\n", __FILE__, __LINE__);
#endif
	}

	return is_shark_online;
}

void init_gxm(void) {
	if (gxm_initialized)
		return;

#ifdef HAVE_RAZOR

#ifdef HAVE_DEVKIT
	sceSysmoduleLoadModule(SCE_SYSMODULE_RAZOR_HUD);
	sceSysmoduleLoadModule(SCE_SYSMODULE_RAZOR_CAPTURE);
#else
	razor_modid = sceKernelLoadStartModule(RAZOR_CAPTURE_MOD_PATH, 0, NULL, 0, NULL, NULL);
#endif
#ifdef HAVE_DEVKIT
	for (int i = 0; i < DISPLAY_MAX_BUFFER_COUNT; i++) {
		razor_buf[i] = vglMemalign(8, RAZOR_BUF_SIZE);
	}
#endif

	sceRazorGpuCaptureEnableSalvage("ux0:data/vitagl_gpucrash.sgx");
#endif

	if (start_shader_compiler()) {
#if defined(HAVE_SHARK_LOG) || defined(LOG_ERRORS)
		shark_install_log_cb(shark_log_cb);
		shark_set_warnings_level(SHARK_WARN_HIGH);
#endif
	}

#ifndef HAVE_SINGLE_THREADED_GC

	gc_mutex[0] = sceKernelCreateSema("vitaGL GC Sema Push", 0, 0, FRAME_PURGE_FREQ, NULL);
	gc_mutex[1] = sceKernelCreateSema("vitaGL GC Sema Pull", 0, FRAME_PURGE_FREQ, FRAME_PURGE_FREQ, NULL);
#ifdef HAVE_PTRHEAD
	pthread_create(&gc_thread, NULL, garbage_collector, NULL);
	pthread_setaffinity_np(gc_thread, 4, &gc_thread_affinity);
#else
	gc_thread = sceKernelCreateThread("vitaGL Garbage Collector", &garbage_collector, gc_thread_priority, 0x10000, 0, gc_thread_affinity, NULL);
	sceKernelStartThread(gc_thread, 0, NULL);
#endif
#endif

	SceAppMgrBudgetInfo info;
	info.size = sizeof(SceAppMgrBudgetInfo);
	if (!sceAppMgrGetBudgetInfo(&info)) {
		system_app_mode = GL_TRUE;
		gxm_display_buffer_count = 2;
		if (msaa_mode == SCE_GXM_MULTISAMPLE_NONE)
			msaa_mode = SCE_GXM_MULTISAMPLE_2X;
	}

	SceGxmInitializeParams gxm_init_params;
	vgl_memset(&gxm_init_params, 0, sizeof(SceGxmInitializeParams));
	gxm_init_params.flags = SCE_GXM_INITIALIZE_FLAG_EXTENDED_FORMAT;
	if (system_app_mode) {
		gxm_init_params.flags |= (SCE_GXM_INITIALIZE_FLAG_PB_LPDDR | SCE_GXM_INITIALIZE_FLAG_SHARED_SYNC | SCE_GXM_INITIALIZE_FLAG_SHAREDPB_CREATE | SCE_GXM_INITIALIZE_FLAG_SHAREDPB_OPEN);
	}
	gxm_init_params.displayQueueMaxPendingCount = gxm_display_buffer_count - 1;
	gxm_init_params.displayQueueCallback = display_queue_callback;
	gxm_init_params.displayQueueCallbackDataSize = sizeof(struct display_queue_callback_data);
	gxm_init_params.parameterBufferSize = gxm_param_buf_size;

	sceGxmVshInitialize(&gxm_init_params);
	gxm_initialized = GL_TRUE;

#ifdef HAVE_DEVKIT
	sceRazorGpuLiveSetMetricsGroup(SCE_RAZOR_GPU_LIVE_METRICS_GROUP_PBUFFER_USAGE);
	has_razor_live = !sceRazorGpuLiveStart();
#endif
}

void init_gxm_context(SceGxmContext **ctx, uint8_t ctx_slot) {

	vdm_ring_buffer_addr[ctx_slot] = gpu_alloc_mapped_aligned_for_gpu(4096, gxm_vdm_buf_size);

	vertex_ring_buffer_addr[ctx_slot] = gpu_alloc_mapped_aligned_for_gpu(4096, gxm_vertex_buf_size);

	fragment_ring_buffer_addr[ctx_slot] = gpu_alloc_mapped_aligned_for_gpu(4096, gxm_fragment_buf_size);

	unsigned int fragment_usse_offset;
	fragment_usse_ring_buffer_addr[ctx_slot] = gpu_fragment_usse_alloc_mapped(gxm_usse_buf_size, &fragment_usse_offset);

	SceGxmContextParams gxm_context_params;
	vgl_memset(&gxm_context_params, 0, sizeof(SceGxmContextParams));
	gxm_context_params.hostMem = context_host_mem[ctx_slot] = vglMalloc(SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE);
	gxm_context_params.hostMemSize = SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE;
	gxm_context_params.vdmRingBufferMem = vdm_ring_buffer_addr[ctx_slot];
	gxm_context_params.vdmRingBufferMemSize = gxm_vdm_buf_size;
	gxm_context_params.vertexRingBufferMem = vertex_ring_buffer_addr[ctx_slot];
	gxm_context_params.vertexRingBufferMemSize = gxm_vertex_buf_size;
	gxm_context_params.fragmentRingBufferMem = fragment_ring_buffer_addr[ctx_slot];
	gxm_context_params.fragmentRingBufferMemSize = gxm_fragment_buf_size;
	gxm_context_params.fragmentUsseRingBufferMem = fragment_usse_ring_buffer_addr[ctx_slot];
	gxm_context_params.fragmentUsseRingBufferMemSize = gxm_usse_buf_size;
	gxm_context_params.fragmentUsseRingBufferOffset = fragment_usse_offset;

	sceGxmCreateContext(&gxm_context_params, ctx);
#ifdef DISABLE_W_CLAMPING
	sceGxmSetWClampEnable(**ctx, SCE_GXM_WCLAMP_MODE_DISABLED);
#endif

	vglSetupUniformCircularPool();
}

void create_display_render_target(void) {

	setup_render_target(&gxm_render_target, DISPLAY_WIDTH, DISPLAY_HEIGHT, gxm_display_rt_size);
}

void init_display_color_surfaces(GLboolean is_swap) {

	while (system_app_mode) {
		shared_fb = sceSharedFbOpen(1);
		vgl_memset(&shared_fb_info, 0, sizeof(SceSharedFbInfo));
		sceSharedFbGetInfo(shared_fb, &shared_fb_info);
		if (shared_fb_info.index == 1)
			sceSharedFbClose(shared_fb);
		else {
			sceGxmMapMemory(shared_fb_info.fb_base, shared_fb_info.fb_size, SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE);
			gxm_color_surfaces_addr[0] = shared_fb_info.fb_base;
			gxm_color_surfaces_addr[1] = shared_fb_info.fb_base2;
			break;
		}
	}

	for (int i = 0; i < gxm_display_buffer_count; i++) {

		if (!system_app_mode) {
			gxm_color_surfaces_addr[i] = gpu_alloc_mapped_aligned_for_gpu(4096, VGL_ALIGN(4 * DISPLAY_STRIDE * DISPLAY_HEIGHT, 1 * 1024 * 1024));
			vgl_memset(gxm_color_surfaces_addr[i], 0, 4 * DISPLAY_STRIDE * DISPLAY_HEIGHT);
		}

		sceGxmColorSurfaceInit(&gxm_color_surfaces[i],
			SCE_GXM_COLOR_FORMAT_A8B8G8R8,
			SCE_GXM_COLOR_SURFACE_LINEAR,
			msaa_mode == SCE_GXM_MULTISAMPLE_NONE ? SCE_GXM_COLOR_SURFACE_SCALE_NONE : SCE_GXM_COLOR_SURFACE_SCALE_MSAA_DOWNSCALE,
			SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,
			DISPLAY_WIDTH,
			DISPLAY_HEIGHT,
			DISPLAY_STRIDE,
			gxm_color_surfaces_addr[i]);

		if (!is_swap)
			sceGxmSyncObjectCreate(&gxm_sync_objects[i]);
	}
}

void init_depth_stencil_buffer(uint32_t w, uint32_t h, SceGxmDepthStencilSurface *surface, GLboolean has_stencil) {

	unsigned int depth_stencil_width = VGL_ALIGN(w, SCE_GXM_TILE_SIZEX);
#ifndef DEPTH_STENCIL_HACK
	unsigned int depth_stencil_height = VGL_ALIGN(h, SCE_GXM_TILE_SIZEY);
	unsigned int depth_stencil_samples = depth_stencil_width * depth_stencil_height;
	if (msaa_mode == SCE_GXM_MULTISAMPLE_2X)
		depth_stencil_samples *= 2;
	else if (msaa_mode == SCE_GXM_MULTISAMPLE_4X)
		depth_stencil_samples *= 4;

	void *depth_buffer = gpu_alloc_mapped_aligned_for_gpu(SCE_GXM_DEPTHSTENCIL_SURFACE_ALIGNMENT, 4 * depth_stencil_samples);

#ifdef STORE_DEPTH_STENCIL

	vgl_memset(depth_buffer, 0x80, 4 * depth_stencil_samples);
#endif
#endif

#ifndef DEPTH_STENCIL_HACK
	void *stencil_buffer = has_stencil ? gpu_alloc_mapped_aligned_for_gpu(SCE_GXM_DEPTHSTENCIL_SURFACE_ALIGNMENT, depth_stencil_samples) : NULL;
#endif

	vglDepthStencilSurfaceInit(surface,
		has_stencil ? SCE_GXM_DEPTH_STENCIL_FORMAT_DF32M_S8 : SCE_GXM_DEPTH_STENCIL_FORMAT_DF32M,
		SCE_GXM_DEPTH_STENCIL_SURFACE_LINEAR,
		msaa_mode == SCE_GXM_MULTISAMPLE_4X ? depth_stencil_width * 2 : depth_stencil_width,
#ifdef DEPTH_STENCIL_HACK

		NULL, NULL);
#else
		depth_buffer, stencil_buffer);
#endif

#ifdef STORE_DEPTH_STENCIL
	sceGxmDepthStencilSurfaceSetForceLoadMode(surface, SCE_GXM_DEPTH_STENCIL_FORCE_LOAD_ENABLED);
	sceGxmDepthStencilSurfaceSetForceStoreMode(surface, SCE_GXM_DEPTH_STENCIL_FORCE_STORE_ENABLED);
#endif
}

void init_display_depth_stencil_surfaces(void) {
	init_depth_stencil_buffer(DISPLAY_WIDTH, DISPLAY_HEIGHT, &gxm_depth_stencil_surface, GL_TRUE);
}

void start_shader_patcher(void) {

	gxm_shader_patcher_buffer_addr = gpu_alloc_mapped_aligned_for_gpu(4, shader_patcher_buffer_size);

	unsigned int shader_patcher_vertex_usse_offset;
	gxm_shader_patcher_vertex_usse_addr = gpu_vertex_usse_alloc_mapped(shader_patcher_vertex_usse_size, &shader_patcher_vertex_usse_offset);

	unsigned int shader_patcher_fragment_usse_offset;
	gxm_shader_patcher_fragment_usse_addr = gpu_fragment_usse_alloc_mapped(shader_patcher_fragment_usse_size, &shader_patcher_fragment_usse_offset);

	SceGxmShaderPatcherParams shader_patcher_params;
	vgl_memset(&shader_patcher_params, 0, sizeof(SceGxmShaderPatcherParams));
	shader_patcher_params.userData = NULL;
	shader_patcher_params.hostAllocCallback = shader_patcher_host_alloc_cb;
	shader_patcher_params.hostFreeCallback = shader_patcher_host_free_cb;
	shader_patcher_params.bufferAllocCallback = NULL;
	shader_patcher_params.bufferFreeCallback = NULL;
	shader_patcher_params.bufferMem = gxm_shader_patcher_buffer_addr;
	shader_patcher_params.bufferMemSize = shader_patcher_buffer_size;
	shader_patcher_params.vertexUsseAllocCallback = NULL;
	shader_patcher_params.vertexUsseFreeCallback = NULL;
	shader_patcher_params.vertexUsseMem = gxm_shader_patcher_vertex_usse_addr;
	shader_patcher_params.vertexUsseMemSize = shader_patcher_vertex_usse_size;
	shader_patcher_params.vertexUsseOffset = shader_patcher_vertex_usse_offset;
	shader_patcher_params.fragmentUsseAllocCallback = NULL;
	shader_patcher_params.fragmentUsseFreeCallback = NULL;
	shader_patcher_params.fragmentUsseMem = gxm_shader_patcher_fragment_usse_addr;
	shader_patcher_params.fragmentUsseMemSize = shader_patcher_fragment_usse_size;
	shader_patcher_params.fragmentUsseOffset = shader_patcher_fragment_usse_offset;

	sceGxmShaderPatcherCreate(&shader_patcher_params, &gxm_shader_patcher);
	vglVertexProgramCacheReset();
#ifdef HAVE_PROFILING
	sceClibMemset(&vgl_vcache_stats, 0, sizeof(vgl_vertex_program_cache_stats));
#endif
}

static inline __attribute__((always_inline)) void scene_end(void) {

	query_fence.value++;
	sceGxmEndScene(gxm_context, NULL, &query_fence);
	if (!vgl_r0_first_end) vgl_r0_first_end = sceKernelGetProcessTimeWide();
	if (system_app_mode && vsync_interval)
		sceDisplayWaitVblankStartMulti(vsync_interval);
}

void scene_reset(void) {
	if (in_use_framebuffer != active_write_fb || needs_scene_reset || dirty_framebuffer || dirty_query) {
		if (vgl_r0_scene_hook)
			vgl_r0_scene_hook(!active_write_fb, (void *)active_write_fb, active_write_fb ? active_write_fb->width : DISPLAY_WIDTH, active_write_fb ? active_write_fb->height : DISPLAY_HEIGHT,
				(in_use_framebuffer != active_write_fb ? 1 : 0) | (needs_scene_reset ? 2 : 0) | (dirty_framebuffer ? 4 : 0) | (dirty_query ? 8 : 0) | (active_write_fb && active_write_fb->store_depth ? 16 : 0) | (active_write_fb && active_write_fb->r0_nostore ? 32 : 0) | (active_write_fb && active_write_fb->r0_skipload ? 64 : 0));
		scene_not_flushed = GL_TRUE;
		dirty_framebuffer = GL_FALSE;
		dirty_query = GL_FALSE;
		needs_scene_reset = GL_FALSE;
		in_use_framebuffer = active_write_fb;
		is_fbo_float = in_use_framebuffer ? in_use_framebuffer->is_float : GL_FALSE;

		if (needs_end_scene) {
			scene_end();
		} else {
			if (legacy_pool_size) {
				legacy_pool = (float *)gpu_alloc_mapped_temp(legacy_pool_size);
				legacy_pool_ptr = legacy_pool;
#ifndef SKIP_ERROR_HANDLING
				legacy_pool_end = (float *)((uint8_t *)legacy_pool + legacy_pool_size);
#endif
			}
			needs_end_scene = GL_TRUE;
		}

#ifndef SKIP_SPLASHSCREEN

		if (is_splashscreen_active) {
			sceKernelSignalSema(splash_mutex[0], 1);
			sceKernelWaitSema(splash_mutex[1], 1, NULL);
			is_splashscreen_active = GL_FALSE;
			clear_splashscreen();
			sceKernelDeleteSema(splash_mutex[0]);
			sceKernelDeleteSema(splash_mutex[1]);
		}
#endif

		vgl_r0_scenes++;
		is_rendering_display = !active_write_fb;
		if (is_rendering_display) {
			if (system_app_mode) {
				sceSharedFbBegin(shared_fb, &shared_fb_info);
				shared_fb_info.vsync = vsync_interval;
				gxm_back_buffer_index = (shared_fb_info.index + 1) % 2;
			}
			int r = sceGxmBeginScene(gxm_context, 0, gxm_render_target,
				NULL, NULL,
				gxm_sync_objects[gxm_back_buffer_index],
				&gxm_color_surfaces[gxm_back_buffer_index],
				&gxm_depth_stencil_surface);
			if (r) vgl_r0_scene_fail(r, 1);
#ifdef LOG_ERRORS
			if (r) {
				vgl_log("%s:%d Scene reset failed due to sceGxmBeginScene erroring (%s) on display.\n", __FILE__, __LINE__, get_gxm_error_literal(r));
			}
#endif
		} else {

			if (sceGxmColorSurfaceGetData(&active_write_fb->colorbuffer) != active_write_fb->tex->data) {
				_glFramebufferTexture2D(active_write_fb, GL_COLOR_ATTACHMENT0, active_write_fb->tex, 1);
			}

			if (!(active_write_fb->depthbuffer_state & DEPTHBUFFER_READY)) {
				init_depth_stencil_buffer(active_write_fb->width, active_write_fb->height, &active_write_fb->depthbuffer, active_write_fb->depthbuffer_state == DEPTHBUFFER_WANTS_STENCIL);
				active_write_fb->depthbuffer_ptr = &active_write_fb->depthbuffer;
				active_write_fb->depthbuffer_state |= DEPTHBUFFER_READY;
				active_write_fb->store_masked = 0; active_write_fb->store_set = 0;
			}

			if (active_write_fb->depthbuffer_ptr && (active_write_fb->store_depth || active_write_fb->store_set)) {
				const int on = active_write_fb->store_depth;
				const int load = on && !active_write_fb->r0_skipload;
				if (active_write_fb->r0_skipload) { active_write_fb->r0_skipload = 0; vgl_r0_skiploads++; }
				const int store = on && !active_write_fb->r0_nostore;
				if (active_write_fb->r0_nostore) { active_write_fb->r0_nostore = 0; vgl_r0_nostores++; }
				if (on && !active_write_fb->store_masked && active_write_fb->depthbuffer_ptr->depthData) {
					unsigned int sw = VGL_ALIGN(active_write_fb->width, SCE_GXM_TILE_SIZEX), sh = VGL_ALIGN(active_write_fb->height, SCE_GXM_TILE_SIZEY);
					unsigned int n = sw * sh * (msaa_mode == SCE_GXM_MULTISAMPLE_2X ? 2 : msaa_mode == SCE_GXM_MULTISAMPLE_4X ? 4 : 1);
					vgl_memset(active_write_fb->depthbuffer_ptr->depthData, 0x80, 4 * n);
					active_write_fb->store_masked = 1;
				}
				sceGxmDepthStencilSurfaceSetForceLoadMode(active_write_fb->depthbuffer_ptr, load ? SCE_GXM_DEPTH_STENCIL_FORCE_LOAD_ENABLED : SCE_GXM_DEPTH_STENCIL_FORCE_LOAD_DISABLED);
				sceGxmDepthStencilSurfaceSetForceStoreMode(active_write_fb->depthbuffer_ptr, store ? SCE_GXM_DEPTH_STENCIL_FORCE_STORE_ENABLED : SCE_GXM_DEPTH_STENCIL_FORCE_STORE_DISABLED);
				active_write_fb->store_set = on;
			}

			if (!active_write_fb->target) {
#ifdef HAVE_SHARED_RENDERTARGETS
				active_write_fb->target = (SceGxmRenderTarget *)get_free_render_target(active_write_fb->width, active_write_fb->height);
#else
				int r = setup_render_target(&active_write_fb->target, active_write_fb->width, active_write_fb->height, gxm_fbo_rt_size);
				if (r && vgl_r0_log) {
					static uint32_t s_probes = 0;
					uint32_t need = 0; int pu = 0;
					if (s_probes++ < 4) {
						SceGxmRenderTargetParams pp; vgl_memset(&pp, 0, sizeof(pp));
						pp.width = active_write_fb->width ? active_write_fb->width : 1; pp.height = active_write_fb->height ? active_write_fb->height : 1;
						pp.scenesPerFrame = gxm_fbo_rt_size; pp.multisampleMode = msaa_mode; pp.driverMemBlock = -1;
						sceGxmGetRenderTargetMemSize(&pp, &need);
						pu = sceKernelAllocMemBlock("r0rtprobe", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, VGL_ALIGN(need ? need : 4096, 4096), NULL);
						if (pu >= 0) sceKernelFreeMemBlock(pu);
					}
					vgl_r0_log("R0RTFAIL sceGxmCreateRenderTarget err=0x%08X %dx%d refs=%d fb=%p frame=%u | need=%u probeAlloc=0x%08X", (unsigned)r, active_write_fb->width, active_write_fb->height, gxm_fbo_rt_size, (void *)active_write_fb, vgl_framecount, need, (unsigned)pu);
				}
#ifdef LOG_ERRORS
				if (r) {
					vgl_log("%s:%d Failed to create a rendertarget of size %dx%d for framebuffer 0x%08X (%s).\n", __FILE__, __LINE__, active_write_fb->width, active_write_fb->height, active_write_fb, get_gxm_error_literal(r));
				}
#endif
#endif
			}
#ifdef RECYCLE_RENDERTARGETS
			else {
				render_target *fbo_rt = (render_target *)active_write_fb->target;
				if (active_write_fb->width != fbo_rt->w || active_write_fb->height != fbo_rt->h) {
					vgl_log("%s:%d Attempting to use a recycled rendertarget. Re-allocating it.\n", __FILE__, __LINE__);
					active_write_fb->target = (SceGxmRenderTarget *)get_free_render_target(active_write_fb->width, active_write_fb->height);
				}
			}
#endif
#ifdef HAVE_SHARED_RENDERTARGETS
			render_target *fbo_rt = (render_target *)active_write_fb->target;
#ifdef RECYCLE_RENDERTARGETS
			fbo_rt->last_frame = vgl_framecount;
#endif
			int r = sceGxmBeginScene(gxm_context, 0, fbo_rt->rt,
#else
			int r = sceGxmBeginScene(gxm_context, 0, active_write_fb->target,
#endif
					NULL, NULL, NULL,
					&active_write_fb->colorbuffer,
					active_write_fb->depthbuffer_ptr);
			if (r) vgl_r0_scene_fail(r, 0);
#ifdef LOG_ERRORS
			if (r)
				vgl_log("%s:%d Scene reset failed due to sceGxmBeginScene erroring (%s) on framebuffer 0x%08X.\n", __FILE__, __LINE__, get_gxm_error_literal(r), active_write_fb);
#endif
		}

		if (old_framebuffer != in_use_framebuffer) {
			dirty_scissor_state = GL_TRUE;
			old_framebuffer = in_use_framebuffer;
			glViewport(gl_viewport.x, gl_viewport.y, gl_viewport.w, gl_viewport.h);
#ifndef HAVE_UNFLIPPED_FBOS
			change_cull_mode();
#endif
		} else {
			vglSetViewport(gxm_context, x_port, x_scale, y_port, y_scale, z_port, z_scale);
		}

#ifndef DISABLE_TILE_CLIPPER
		if (scissor_test_state)
			sceGxmSetRegionClip(gxm_context, SCE_GXM_REGION_CLIP_OUTSIDE, region.x, region.y, region.x + region.w - 1, region.y + region.h - 1);
#endif
	}

	if (dirty_scissor_state && vgl_skip_open_mask && !scissor_test_state)
		dirty_scissor_state = GL_FALSE;
	if (dirty_scissor_state) {
		update_scissor_test();
	}
}

void vglSetSkipOpenMask(int on) { vgl_skip_open_mask = on; }
uint32_t vgl_r0_skiploads = 0, vgl_r0_nostores = 0;
void vglFramebufferNoStoreOnce(GLuint fb, int on) { if (fb) ((framebuffer *)fb)->r0_nostore = on ? 1 : 0; }
void vglFramebufferSkipDepthLoadOnce(GLuint fb, int on) { if (fb) ((framebuffer *)fb)->r0_skipload = on ? 1 : 0; }

int vglFramebufferSceneActive(GLuint fb) { return fb && in_use_framebuffer == (framebuffer *)fb && active_write_fb == (framebuffer *)fb && !needs_scene_reset && !dirty_framebuffer && !dirty_query && needs_end_scene; }
void vglFramebufferStoreDepth(GLuint fb, int on) { if (fb) ((framebuffer *)fb)->store_depth = on ? 1 : 0; }

void vglSetupGarbageCollector(int priority, int affinity) {
	gc_thread_priority = priority;
	gc_thread_affinity = affinity;
}

void vglSetParamBufferSize(uint32_t size) {
	gxm_param_buf_size = size;
}

void vglSetVDMBufferSize(uint32_t size) {
	gxm_vdm_buf_size = size;
}

void vglSetVertexBufferSize(uint32_t size) {
	gxm_vertex_buf_size = size;
}

void vglSetFragmentBufferSize(uint32_t size) {
	gxm_fragment_buf_size = size;
}

void vglSetUSSEBufferSize(uint32_t size) {
	gxm_usse_buf_size = size;
}

void vglUseTripleBuffering(GLboolean usage) {
	gxm_display_buffer_count = usage ? 3 : 2;
}

void vglSetDisplayBufferCount(int count) {
#ifndef SKIP_ERROR_HANDLING
	if (count < 0) {
		SET_GL_ERROR_WITH_VALUE(GL_INVALID_VALUE, count)
	}
#endif
	gxm_display_buffer_count = count;
}

void vglSwapBuffers(GLboolean has_commondialog) {
	THREAD_SAFE()

#ifndef SKIP_SPLASHSCREEN

	if (is_splashscreen_active)
		return;
#endif

#ifdef HAVE_PROFILING

	uint32_t tick = sceKernelGetProcessTimeLow();
	static uint32_t frame_start_profiler_cnt = 0;
	frame_profiler_cnt += tick - frame_start_profiler_cnt;
	if ((vgl_framecount % 30) == 0) {
		vgl_prof_log("-----------------------------------------\n");
		vgl_prof_log("Last 30 frames took %ums to be processed.\n", frame_profiler_cnt / 1000);
		vgl_prof_log("%ums spent processing %u fixed-function pipeline non-immediate draw calls.\n", ffp_draw_profiler_cnt / 1000, ffp_draw_cnt);
		vgl_prof_log("%ums spent setting up fixed-function pipeline states.\n", ffp_reload_profiler_cnt / 1000);
		vgl_prof_log("%ums spent processing %u shaders pipeline draw calls.\n", shaders_draw_profiler_cnt / 1000, shaders_draw_cnt);
		vgl_prof_log("%ums spent waiting for GPU to process frames.\n", gpu_stall_cnt / 1000);
		vgl_prof_log("-----------------------------------------\n");
#if defined(HAVE_VERTEX_LAYOUT_CACHE) && !defined(STRICT_DRAW_COMPLIANCE) && !defined(DRAW_SPEEDHACK)
		vgl_prof_log("Vertex layout cache stats: %u hits, %u misses.\n", vgl_vcache_stats.layout_hits, vgl_vcache_stats.layout_misses);
#endif
		{ extern uint32_t vgl_r0_frag_rebuilds, vgl_r0_frag_hits; vgl_prof_log("Fragment variants: %u rebuilds, %u cache hits.\n", vgl_r0_frag_rebuilds, vgl_r0_frag_hits); vgl_r0_frag_rebuilds = vgl_r0_frag_hits = 0; }
		vgl_prof_log("Vertex shaders cache stats: %u calls, %u cache hits (%u MRU, %u table), %u cache misses, %u cache evictions.\n", vgl_vcache_stats.calls_num, vgl_vcache_stats.hits, vgl_vcache_stats.mru_hits, vgl_vcache_stats.table_hits, vgl_vcache_stats.gen_calls, vgl_vcache_stats.evictions);
		vgl_prof_log("%uus spent inside vertex shaders patching (%uus MRU, %uus table, %uus cache gens).\n", vgl_vcache_stats.total_us, vgl_vcache_stats.mru_us, vgl_vcache_stats.table_us, vgl_vcache_stats.gen_us);
		vgl_prof_log("-----------------------------------------\n");
		frame_profiler_cnt = 0;
		ffp_draw_profiler_cnt = 0;
		ffp_reload_profiler_cnt = 0;
		shaders_draw_profiler_cnt = 0;
		shaders_draw_cnt = 0;
		ffp_draw_cnt = 0;
		gpu_stall_cnt = 0;
		sceClibMemset(&vgl_vcache_stats, 0, sizeof(vgl_vertex_program_cache_stats));
	}
	frame_start_profiler_cnt = tick;
#endif

	vgl_framecount++;
	{ extern void vgl_r0_memcheck(void); if ((vgl_framecount % 30u) == 0u) vgl_r0_memcheck(); }
	{ extern void vgl_r0_patch_stat(void); if ((vgl_framecount % 600u) == 0u) vgl_r0_patch_stat(); }
#if !defined(DISABLE_CIRCULAR_POOL) && !defined(CIRCULAR_POOL_SPEEDHACK)
#ifdef HAVE_DEBUG_INTERFACE
	vgl_circular_pool_frame_peak = (uint32_t)circular_data_pool_ptr[vgl_circular_idx] - (uint32_t)circular_data_pool[vgl_circular_idx];
	if (vgl_circular_pool_frame_peak > vgl_circular_pool_global_peak) {
		vgl_circular_pool_global_peak = vgl_circular_pool_frame_peak;
	}
#endif
#ifdef LOG_ERRORS
	if (circular_data_pool_ptr[vgl_circular_idx] > circular_data_pool_limit[vgl_circular_idx]) {
		vgl_log("%s:%d Circular pool overrun on frame %u (Total of %u bytes). This can cause performance issues. Consider increasing its size with vglSetCircularPoolSize.\n", __FILE__, __LINE__, vgl_framecount - 1, circular_data_pool_ptr[vgl_circular_idx] - circular_data_pool_limit[vgl_circular_idx]);
	}
#endif
	vgl_circular_idx = vgl_framecount % gxm_display_buffer_count;
	circular_data_pool_ptr[vgl_circular_idx] = circular_data_pool[vgl_circular_idx];
#endif

	dirty_frag_unifs = 0xFFFFFFFF;
	dirty_vert_unifs = 0xFFFF;
	dirty_shader_frag_unifs = GL_TRUE;
	dirty_shader_vert_unifs = GL_TRUE;
	needs_end_scene = GL_FALSE;

	if (!needs_scene_reset)
		scene_end();

	if (vgl_has_cdlg_support && has_commondialog) {

		SceCommonDialogUpdateParam updateParam;
		vgl_memset(&updateParam, 0, sizeof(updateParam));
		updateParam.renderTarget.colorFormat = SCE_GXM_COLOR_FORMAT_A8B8G8R8;
		updateParam.renderTarget.surfaceType = SCE_GXM_COLOR_SURFACE_LINEAR;
		updateParam.renderTarget.width = DISPLAY_WIDTH;
		updateParam.renderTarget.height = DISPLAY_HEIGHT;
		updateParam.renderTarget.strideInPixels = DISPLAY_STRIDE;
		updateParam.renderTarget.colorSurfaceData = gxm_color_surfaces_addr[gxm_back_buffer_index];
		updateParam.renderTarget.depthSurfaceData = gxm_depth_stencil_surface.depthData;
		updateParam.displaySyncObject = gxm_sync_objects[gxm_back_buffer_index];
		sceCommonDialogUpdate(&updateParam);
	}

	if (system_app_mode)
		sceSharedFbEnd(shared_fb);
	else {
#ifdef HAVE_RAZOR
		sceGxmPadHeartbeat(&gxm_color_surfaces[gxm_back_buffer_index], gxm_sync_objects[gxm_back_buffer_index]);
#ifdef HAVE_DEVKIT
		if (has_razor_live) {
			SceRazorGpuLiveResultInfo razor_res;
			sceRazorGpuLiveSetBuffer(razor_buf[gxm_back_buffer_index], RAZOR_BUF_SIZE, &razor_res);

			if (razor_res.result_data) {
				if (!razor_res.overflow_count) {
					vgl_memset(&razor_metrics, 0, sizeof(razor_results));
					SceUID pid = sceKernelGetProcessId();
					SceRazorGpuResult r;
					r.ptr = (uintptr_t)razor_res.result_data;

					for (uint32_t i = 0; i < razor_res.entry_count; i++) {
						switch (r.job->header.entry_type) {
						case SCE_RAZOR_LIVE_TRACE_METRIC_ENTRY_TYPE_JOB:
							if ((pid == r.job->process_id) && (r.job->type != SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_FIRMWARE)) {
								if (razor_metrics.scene_count < r.job->scene_index + 1)
									razor_metrics.scene_count = r.job->scene_index + 1;
								switch (r.job->type) {
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_VERTEX0:
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_VERTEX1:
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_VERTEX2:
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_VERTEX3:
									razor_metrics.vertex_job_count++;
									razor_metrics.vertex_job_time += r.job->end_time - r.job->start_time;
									if (r.job->scene_index < RAZOR_MAX_SCENES_NUM) {
										razor_metrics.scenes[r.job->scene_index].vertex_duration += r.job->end_time - r.job->start_time;
									}
									break;
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_FRAGMENT0:
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_FRAGMENT1:
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_FRAGMENT2:
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_FRAGMENT3:
									razor_metrics.fragment_job_count++;
									razor_metrics.fragment_job_time += r.job->end_time - r.job->start_time;
									if (r.job->scene_index < RAZOR_MAX_SCENES_NUM) {
										razor_metrics.scenes[r.job->scene_index].fragment_duration += r.job->end_time - r.job->start_time;
									}
									break;
								}
								switch (r.job->type) {
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_VERTEX1:
									razor_metrics.usse_vertex_processing_percent += r.job->job_values.vertex_values_type1.usse_vertex_processing_percent;
									break;
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_VERTEX2:
									razor_metrics.vdm_primitives_input_num += r.job->job_values.vertex_values_type2.vdm_primitives_input_num;
									razor_metrics.mte_primitives_output_num += r.job->job_values.vertex_values_type2.mte_primitives_output_num;
									razor_metrics.vdm_vertices_input_num += r.job->job_values.vertex_values_type2.vdm_vertices_input_num;
									razor_metrics.mte_vertices_output_num += r.job->job_values.vertex_values_type2.mte_vertices_output_num;
									break;
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_VERTEX3:
									razor_metrics.tiling_accelerated_mem_writes += r.job->job_values.vertex_values_type3.tiling_accelerated_mem_writes;
									break;
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_FRAGMENT1:
									razor_metrics.usse_fragment_processing_percent += r.job->job_values.fragment_values_type1.usse_fragment_processing_percent;
									razor_metrics.usse_dependent_texture_reads_percent += r.job->job_values.fragment_values_type1.usse_dependent_texture_reads_percent;
									razor_metrics.usse_non_dependent_texture_reads_percent += r.job->job_values.fragment_values_type1.usse_non_dependent_texture_reads_percent;
									break;
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_FRAGMENT2:
									razor_metrics.rasterized_pixels_before_hsr_num += r.job->job_values.fragment_values_type2.rasterized_pixels_before_hsr_num;
									razor_metrics.rasterized_output_pixels_num += r.job->job_values.fragment_values_type2.rasterized_output_pixels_num;
									razor_metrics.rasterized_output_samples_num += r.job->job_values.fragment_values_type2.rasterized_output_samples_num;
									break;
								case SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_FRAGMENT3:
									razor_metrics.isp_parameter_fetches_mem_reads += r.job->job_values.fragment_values_type3.isp_parameter_fetches_mem_reads;
									break;
								}
							} else if (r.job->type == SCE_RAZOR_LIVE_TRACE_METRIC_JOB_TYPE_FIRMWARE) {
								razor_metrics.firmware_job_count++;
								razor_metrics.firmware_job_time += r.job->end_time - r.job->start_time;
							}
							break;
						case SCE_RAZOR_LIVE_TRACE_METRIC_ENTRY_TYPE_PARAMETER_BUFFER:
							vgl_fast_memcpy(&razor_metrics.peak_usage_value, &r.pbuf->peak_usage_value, 6);
							break;
						case SCE_RAZOR_LIVE_TRACE_METRIC_ENTRY_TYPE_FRAME:
							vgl_fast_memcpy(&razor_metrics.frame_start_time, &r.frame->start_time, 20);
							break;
						default:
							break;
						}
						r.ptr += r.job->header.entry_size;
					}
				} else {
					vgl_log("%s:%d Razor Live Metrics overflow detected (%d entries). Consider increasing RAZOR_BUF_SIZE.\n", __FILE__, __LINE__, razor_res.overflow_count);
				}
			}
		}
#endif
#endif
		struct display_queue_callback_data queue_cb_data;
		queue_cb_data.addr = gxm_color_surfaces_addr[gxm_back_buffer_index];
		queue_cb_data.r0_first = vgl_r0_first_end; vgl_r0_first_end = 0;
		queue_cb_data.r0_last = sceKernelGetProcessTimeWide();
#ifdef HAVE_PROFILING
		tick = sceKernelGetProcessTimeLow();
#endif
		sceGxmDisplayQueueAddEntry(gxm_sync_objects[gxm_front_buffer_index], gxm_sync_objects[gxm_back_buffer_index], &queue_cb_data);
#ifdef HAVE_PROFILING
		gpu_stall_cnt += sceKernelGetProcessTimeLow() - tick;
#endif
#ifdef HAVE_CPU_TRACER
		sceRazorCpuSync();
#endif
		gxm_front_buffer_index = gxm_back_buffer_index;
		gxm_back_buffer_index = (gxm_back_buffer_index + 1) % gxm_display_buffer_count;
	}
	needs_scene_reset = GL_TRUE;

	if (NEW_DISPLAY_WIDTH) {
		sceGxmFinish(gxm_context);
		sceGxmDestroyRenderTarget(gxm_render_target);
		if (!system_app_mode) {
			for (int i = 0; i < gxm_display_buffer_count; i++) {
				vgl_free(gxm_color_surfaces_addr[i]);
			}
		}
		DISPLAY_WIDTH = NEW_DISPLAY_WIDTH;
		DISPLAY_HEIGHT = NEW_DISPLAY_HEIGHT;
		DISPLAY_WIDTH_FLOAT = DISPLAY_WIDTH * 1.0f;
		DISPLAY_HEIGHT_FLOAT = DISPLAY_HEIGHT * 1.0f;
		DISPLAY_STRIDE = VGL_ALIGN(DISPLAY_WIDTH, 64);
		vector4f_convert_to_local_space(clear_vertices, 0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT);
		create_display_render_target();
		init_display_color_surfaces(GL_TRUE);
		NEW_DISPLAY_WIDTH = 0;
	}

#ifdef HAVE_SINGLE_THREADED_GC
	garbage_collector(0, NULL);
#else
	sceKernelWaitSema(gc_mutex[1], 1, NULL);
	sceKernelSignalSema(gc_mutex[0], 1);
#endif
}

void glFinish(void) {
	THREAD_SAFE()

	if (scene_not_flushed) {
		dirty_framebuffer = GL_TRUE;
		scene_reset();
		sceGxmFinish(gxm_context);
		scene_not_flushed = GL_FALSE;
	}
}

void glReleaseShaderCompiler(void) {
	THREAD_SAFE()

	if (is_shark_online) {
		shark_end();
		is_shark_online = GL_FALSE;
	}
}

void glFlush(void) {
	THREAD_SAFE()

	if (scene_not_flushed) {
		dirty_framebuffer = GL_TRUE;
		scene_reset();
		scene_not_flushed = GL_FALSE;
	}
}

void vglSetDisplayCallback(void (*cb)(void *framebuf)) {
	vgl_display_cb = cb;
}

extern void (*vgl_r0_log)(const char *, ...);
uint32_t vgl_r0_vfail = 0, vgl_r0_ffail = 0;

uint32_t vgl_r0_resfail = 0, vgl_r0_scenefail = 0;
void vgl_r0_scene_fail(int err, int display) {
	uint32_t n = ++vgl_r0_scenefail;
	if (vgl_r0_log && (n <= 20 || (n & 1023) == 0))
		vgl_r0_log("R0SCENEFAIL #%u err=0x%08X frame=%u display=%d fb=%p %ux%u target=%p color=%p depth=%p", n, (unsigned)err, vgl_framecount, display, (void *)active_write_fb,
			active_write_fb ? active_write_fb->width : 0, active_write_fb ? active_write_fb->height : 0, active_write_fb ? (void *)active_write_fb->target : NULL,
			active_write_fb ? sceGxmColorSurfaceGetData(&active_write_fb->colorbuffer) : NULL, active_write_fb ? (void *)active_write_fb->depthbuffer_ptr : NULL);
}
void vgl_r0_reserve_fail(const char *where, int err) {
	uint32_t n = ++vgl_r0_resfail;
	if (vgl_r0_log && (n <= 20 || (n & 1023) == 0))
		vgl_r0_log("R0RESFAIL %s #%u err=0x%08X frame=%u fb=%p display=%d", where, n, (unsigned)err, vgl_framecount, (void *)in_use_framebuffer, (int)is_rendering_display);
}
void vgl_r0_patch_fail(int frag, int err, SceGxmShaderPatcherId id) {
	uint32_t n = frag ? ++vgl_r0_ffail : ++vgl_r0_vfail;
	if (vgl_r0_log && (n <= 20 || (n & 1023) == 0))
		vgl_r0_log("R0PATCHFAIL %s #%u err=0x%08X id=%p frame=%u buf=%u/%u vusse=%u/%u fusse=%u/%u", frag ? "frag" : "vert", n, (unsigned)err, (void *)id, vgl_framecount,
			(unsigned)sceGxmShaderPatcherGetBufferMemAllocated(gxm_shader_patcher), shader_patcher_buffer_size,
			(unsigned)sceGxmShaderPatcherGetVertexUsseMemAllocated(gxm_shader_patcher), shader_patcher_vertex_usse_size,
			(unsigned)sceGxmShaderPatcherGetFragmentUsseMemAllocated(gxm_shader_patcher), shader_patcher_fragment_usse_size);
}
extern uint32_t vgl_r0_rebase_n, vgl_r0_lc_hit, vgl_r0_lc_miss, vgl_r0_lc_rej, vgl_r0_lcb[4];
void vgl_r0_patch_stat(void) {
	if (vgl_r0_log && gxm_shader_patcher)
		vgl_r0_log("R0PATCHSTAT frame=%u lc=%u/%u/%u bump=%u/%u/%u rebase=%u vfail=%u ffail=%u buf=%u/%u vusse=%u/%u fusse=%u/%u", vgl_framecount, vgl_r0_lc_hit, vgl_r0_lc_miss, vgl_r0_lc_rej, vgl_r0_lcb[0], vgl_r0_lcb[1], vgl_r0_lcb[2], vgl_r0_rebase_n, vgl_r0_vfail, vgl_r0_ffail,
			(unsigned)sceGxmShaderPatcherGetBufferMemAllocated(gxm_shader_patcher), shader_patcher_buffer_size,
			(unsigned)sceGxmShaderPatcherGetVertexUsseMemAllocated(gxm_shader_patcher), shader_patcher_vertex_usse_size,
			(unsigned)sceGxmShaderPatcherGetFragmentUsseMemAllocated(gxm_shader_patcher), shader_patcher_fragment_usse_size);
}

void vglSetupShaderPatcher(uint32_t buffer_mem_size, uint32_t vertex_usse_mem_size, uint32_t fragment_usse_mem_size) {
	shader_patcher_buffer_size = buffer_mem_size;
	shader_patcher_vertex_usse_size = vertex_usse_mem_size;
	shader_patcher_fragment_usse_size = fragment_usse_mem_size;
}

void vglSetupRenderTargetScenesNum(uint8_t size_main, uint8_t size_fbos) {
#ifndef SKIP_ERROR_HANDLING
	if (size_main > MAX_SCENES_PER_FRAME) {
		SET_GL_ERROR_WITH_VALUE(GL_INVALID_VALUE, size_main)
	} else if (size_fbos > MAX_SCENES_PER_FRAME) {
		SET_GL_ERROR_WITH_VALUE(GL_INVALID_VALUE, size_fbos)
	}
#endif
	gxm_display_rt_size = size_main;
	gxm_fbo_rt_size = size_fbos;
}
