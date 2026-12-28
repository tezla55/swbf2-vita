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

#include "../shared.h"

GLboolean has_cached_mem = GL_FALSE;

#ifndef HAVE_CUSTOM_HEAP
static void *mempool_mspace[VGL_MEM_ALL - 1] = {};

int vgl_r0_mspace_lock = 1;
uint32_t vgl_r0_mspace_waits = 0;
static SceKernelLwMutexWork mspace_mutex;
static inline int ms_lock(void) {
	if (!vgl_r0_mspace_lock) return 0;
	if (sceKernelTryLockLwMutex(&mspace_mutex, 1) < 0) {
		__sync_fetch_and_add(&vgl_r0_mspace_waits, 1);
		sceKernelLockLwMutex(&mspace_mutex, 1, NULL);
	}
	return 1;
}
static inline void ms_unlock(int l) { if (l) sceKernelUnlockLwMutex(&mspace_mutex, 1); }
#endif
static void *mempool_addr[VGL_MEM_ALL] = {};
static void *mempool_end[VGL_MEM_ALL] = {};
static size_t mempool_size[VGL_MEM_ALL] = {};

GLboolean vgl_has_cdlg_support = GL_TRUE;

#ifdef HAVE_WRAPPED_ALLOCATORS
void *__real_calloc(uint32_t nmember, uint32_t size);
void __real_free(void *addr);
void *__real_malloc(uint32_t size);
void *__real_memalign(uint32_t alignment, uint32_t size);
void *__real_realloc(void *ptr, uint32_t size);
#endif

#ifdef HAVE_CUSTOM_HEAP

#ifndef HAVE_SINGLE_THREADED_GC
static SceKernelLwMutexWork tm_mutexes[VGL_MEM_ALL - 1] = {};
static SceKernelLwMutexWork header_mutex;
#define tm_lock_mutex(mtx) sceKernelLockLwMutex(mtx, 1, NULL);
#define tm_unlock_mutex(mtx) sceKernelUnlockLwMutex(mtx, 1);
#else
#define tm_lock_mutex(mtx)
#define tm_unlock_mutex(mtx)
#endif

#define MIN_FREE_BLOCK_SIZE (8)

typedef struct tm_block_s {
	struct tm_block_s *next;
	struct tm_block_s *prev;
	uintptr_t base;
	uint32_t size;
	vglMemType type;
	GLboolean used;
} tm_block_t;

static tm_block_t *tm_alloclist[VGL_MEM_ALL - 1] = {};
static tm_block_t *tm_freelist[VGL_MEM_ALL - 1] = {};
static uint32_t tm_free[VGL_MEM_ALL - 1] = {};
static uint32_t tm_max_failed_alloc[VGL_MEM_ALL - 1] = {};

#define HEADERS_PER_CHUNK (8192)
static tm_block_t *tm_free_headers = NULL;

static tm_block_t *heap_blk_new(void) {
	tm_lock_mutex(&header_mutex)
	if (!tm_free_headers) {
		vgl_log("Extending heap headers list with an extra chunk.\n");
#ifdef HAVE_WRAPPED_ALLOCATORS
		tm_block_t *chunk = __real_malloc(sizeof(tm_block_t) * HEADERS_PER_CHUNK);
#else
		tm_block_t *chunk = malloc(sizeof(tm_block_t) * HEADERS_PER_CHUNK);
#endif

#ifndef SKIP_ERROR_HANDLING
		if (!chunk) {
			vgl_log("%s:%d Out of memory: cannot allocate new headers for memory blocks!\n", __FILE__, __LINE__);
			tm_unlock_mutex(&header_mutex)
			return NULL;
		}
#endif
		for (int i = 0; i < HEADERS_PER_CHUNK - 1; i++) {
			chunk[i].next = &chunk[i + 1];
		}
		chunk[HEADERS_PER_CHUNK - 1].next = NULL;
		tm_free_headers = &chunk[0];
	}
	tm_block_t *h = tm_free_headers;
	tm_free_headers = h->next;
	tm_unlock_mutex(&header_mutex)

	vgl_memset(h, 0, sizeof(tm_block_t));
	return h;
}

static inline __attribute__((always_inline)) void heap_blk_release(tm_block_t *block) {
	tm_lock_mutex(&header_mutex)
	block->next = tm_free_headers;
	tm_free_headers = block;
	tm_unlock_mutex(&header_mutex)
}

static void heap_blk_insert_free(tm_block_t *block) {
	block->used = GL_FALSE;
	uint32_t incoming_size = block->size;

	*(tm_block_t **)block->base = block;
	*(tm_block_t **)(block->base + block->size - 4) = block;

	uintptr_t right_addr = block->base + block->size;
	if (right_addr < (uintptr_t)mempool_end[block->type]) {
		tm_block_t *right = *(tm_block_t **)right_addr;
		if (right->used == GL_FALSE) {
			if (right->prev)
				right->prev->next = right->next;
			else
				tm_freelist[block->type] = right->next;
			if (right->next)
				right->next->prev = right->prev;

			block->size += right->size;
			*(tm_block_t **)(block->base + block->size - 4) = block;
			heap_blk_release(right);
		}
	}

	uintptr_t left_footer_addr = block->base - 4;
	if (left_footer_addr >= (uintptr_t)mempool_addr[block->type]) {
		tm_block_t *left = *(tm_block_t **)left_footer_addr;
		if (left->used == GL_FALSE) {
			if (left->prev)
				left->prev->next = left->next;
			else
				tm_freelist[block->type] = left->next;
			if (left->next)
				left->next->prev = left->prev;

			left->size += block->size;
			*(tm_block_t **)(left->base + left->size - 4) = left;
			heap_blk_release(block);
			block = left;
		}
	}

	tm_free[block->type] += incoming_size;

	block->prev = NULL;
	block->next = tm_freelist[block->type];
	if (tm_freelist[block->type])
		tm_freelist[block->type]->prev = block;
	tm_freelist[block->type] = block;
}

static tm_block_t *heap_blk_alloc(int32_t type, uint32_t size, uint32_t alignment) {
	tm_block_t *curblk = tm_freelist[type];
	tm_block_t *prevblk = NULL;

	while (curblk) {
		uint32_t skip = VGL_ALIGN(curblk->base + 4, alignment) - 4 - curblk->base;
		if (skip != 0) {
			while (skip < MIN_FREE_BLOCK_SIZE) {
				skip += alignment;
			}
		}

		if (skip + size <= curblk->size) {
			tm_block_t *skipblk = NULL;
			tm_block_t *unusedblk = NULL;

			uint32_t remaining = curblk->size - skip - size;
			GLboolean has_extra_block = remaining >= MIN_FREE_BLOCK_SIZE;

			if (skip != 0) {
				skipblk = heap_blk_new();
				if (!skipblk)
					return NULL;
			}

			if (has_extra_block) {
				unusedblk = heap_blk_new();
				if (!unusedblk) {
					if (skipblk)
						heap_blk_release(skipblk);
					return NULL;
				}
			}

			if (prevblk)
				prevblk->next = curblk->next;
			else
				tm_freelist[type] = curblk->next;
			if (curblk->next)
				curblk->next->prev = prevblk;
			tm_free[type] -= curblk->size;

			if (skip != 0) {
				skipblk->type = curblk->type;
				skipblk->base = curblk->base;
				skipblk->size = skip;

				curblk->base += skip;
				curblk->size -= skip;
			}

			if (has_extra_block) {
				unusedblk->type = curblk->type;
				unusedblk->base = curblk->base + size;
				unusedblk->size = remaining;
				curblk->size = size;
			}

			curblk->used = GL_TRUE;
			*(tm_block_t **)curblk->base = curblk;
			*(tm_block_t **)(curblk->base + curblk->size - 4) = curblk;
			curblk->prev = NULL;
			curblk->next = tm_alloclist[type];
			if (tm_alloclist[type])
				tm_alloclist[type]->prev = curblk;
			tm_alloclist[type] = curblk;

			if (skip != 0)
				heap_blk_insert_free(skipblk);

			if (has_extra_block)
				heap_blk_insert_free(unusedblk);

			return curblk;
		}

		prevblk = curblk;
		curblk = curblk->next;
	}

	return NULL;
}

static void heap_blk_free(uintptr_t base, vglMemType type) {
	tm_block_t **slot = (tm_block_t **)(base - 4);
	tm_block_t *block = *slot;

	tm_lock_mutex(&tm_mutexes[type])

#ifndef SKIP_ERROR_HANDLING
	if (!block || block->base + 4 != base) {
		tm_unlock_mutex(&tm_mutexes[type])
		vgl_log("%s:%d A heap overflow or double free was detected on pointer: 0x%08X!\n", __FILE__, __LINE__, base);
		return;
	}
#endif
	*slot = NULL;

	if (block->prev)
		block->prev->next = block->next;
	else
		tm_alloclist[type] = block->next;
	if (block->next)
		block->next->prev = block->prev;

	block->next = NULL;
	block->prev = NULL;

	heap_blk_insert_free(block);
	tm_unlock_mutex(&tm_mutexes[type])
}

static void heap_init(void) {
	for (int i = 0; i < VGL_MEM_ALL - 1; i++) {
		tm_alloclist[i] = NULL;
		tm_freelist[i] = NULL;
		tm_free[i] = 0;
	}
}

static void heap_extend(int32_t type, void *base, uint32_t size) {
	tm_max_failed_alloc[type] = size + 1;
	tm_block_t *block = heap_blk_new();
	block->next = NULL;
	block->type = type;
	block->base = (uintptr_t)base;
	block->size = size;
	heap_blk_insert_free(block);
}

static void *heap_alloc(int32_t type, uint32_t size, uint32_t alignment) {
	tm_lock_mutex(&tm_mutexes[type])
	tm_block_t *block = heap_blk_alloc(type, size + MIN_FREE_BLOCK_SIZE, alignment);
	tm_unlock_mutex(&tm_mutexes[type])
	if (!block) {
		tm_max_failed_alloc[type] = size;
		return NULL;
	}

	return (void *)(block->base + 4);
}

static GLboolean heap_blk_try_extend(vglMemType type, tm_block_t *block, uint32_t new_size) {
	uintptr_t target_base = block->base + block->size;
	if (target_base >= (uintptr_t)mempool_end[type])
		return GL_FALSE;

	tm_block_t *curblk = *(tm_block_t **)target_base;
	if (curblk->used == GL_TRUE)
		return GL_FALSE;

	uint32_t available = block->size + curblk->size;
	if (available < new_size)
		return GL_FALSE;

	uint32_t needed_from_free = new_size - block->size;
	if (curblk->prev)
		curblk->prev->next = curblk->next;
	else
		tm_freelist[type] = curblk->next;
	if (curblk->next)
		curblk->next->prev = curblk->prev;

	if (needed_from_free == curblk->size) {
		tm_free[type] -= curblk->size;
		heap_blk_release(curblk);
	} else {
		curblk->base += needed_from_free;
		curblk->size -= needed_from_free;
		tm_free[type] -= needed_from_free;
		*(tm_block_t **)curblk->base = curblk;
		curblk->prev = NULL;
		curblk->next = tm_freelist[type];
		if (tm_freelist[type])
			tm_freelist[type]->prev = curblk;
		tm_freelist[type] = curblk;
	}

	block->size = new_size;
	*(tm_block_t **)(block->base + block->size - 4) = block;

	return GL_TRUE;
}

static void *heap_realloc(vglMemType type, void *ptr, uint32_t size) {

	uint32_t real_size = size + MIN_FREE_BLOCK_SIZE;
	tm_block_t **slot = (tm_block_t **)((uintptr_t)ptr - 4);
	tm_block_t *block = *slot;
#ifndef SKIP_ERROR_HANDLING
	if (!block || block->base + 4 != (uintptr_t)ptr) {
		vgl_log("%s:%d Corrupted block during realloc: 0x%08X!\n", __FILE__, __LINE__, (uintptr_t)ptr);
		return NULL;
	}
#endif

	if (real_size <= block->size) {
		return ptr;
	}

	tm_lock_mutex(&tm_mutexes[type]);
	int extended = heap_blk_try_extend(type, block, real_size);
	tm_unlock_mutex(&tm_mutexes[type]);
	if (extended) {
		return ptr;
	}

	void *newptr = heap_alloc(type, size, MEM_ALIGNMENT);
	if (newptr) {
		vgl_fast_memcpy(newptr, ptr, block->size - 4);
		heap_blk_free((uintptr_t)ptr, type);
	}
	return newptr;
}
#endif

#ifdef PHYCONT_ON_DEMAND
void *vgl_alloc_phycont_block(uint32_t size) {
	size = VGL_ALIGN(size, 1024 * 1024);
	SceUID blk = sceKernelAllocMemBlock("phycont_blk", has_cached_mem ? SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_RW : SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW, size, NULL);

	if (blk < 0)
		return NULL;

	void *res;
	sceKernelGetMemBlockBase(blk, &res);
	sceGxmMapMemory(res, size, SCE_GXM_MEMORY_ATTRIB_RW);

	return res;
}
#endif

void vgl_mem_init(size_t size_ram, size_t size_cdram, size_t size_phycont, size_t size_cdlg) {
	vgl_has_cdlg_support = GL_TRUE;
#ifndef HAVE_CUSTOM_HEAP
	sceKernelCreateLwMutex(&mspace_mutex, "mspace mutex", 0, 0, NULL);
#endif

	if (!has_cached_mem && size_ram > 0xC800000)
		size_ram = 0xC800000;

	mempool_size[VGL_MEM_VRAM] = VGL_ALIGN(size_cdram, 256 * 1024);
	mempool_size[VGL_MEM_RAM] = VGL_ALIGN(size_ram, 4 * 1024);
#ifdef PHYCONT_ON_DEMAND
	mempool_size[VGL_MEM_PHYCONT] = 0;
#else
	mempool_size[VGL_MEM_PHYCONT] = VGL_ALIGN(size_phycont, 1024 * 1024);
#endif
	mempool_size[VGL_MEM_BUDGET] = VGL_ALIGN(size_cdlg, 4 * 1024);

#ifdef HAVE_CUSTOM_HEAP

#ifndef HAVE_SINGLE_THREADED_GC
	sceKernelCreateLwMutex(&header_mutex, "header mutex alloc", 0, 0, NULL);
#endif
	heap_init();
#endif

	SceUID mempool_id[VGL_MEM_ALL - 1] = {};
	if (mempool_size[VGL_MEM_VRAM]) {
		mempool_id[VGL_MEM_VRAM] = sceKernelAllocMemBlock("cdram_mempool", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, mempool_size[VGL_MEM_VRAM], NULL);
#if defined(HAVE_CUSTOM_HEAP) && !defined(HAVE_SINGLE_THREADED_GC)
		sceKernelCreateLwMutex(&tm_mutexes[VGL_MEM_VRAM], "cdram heap mutex", 0, 0, NULL);
#endif
	}
	if (has_cached_mem) {
		if (mempool_size[VGL_MEM_RAM]) {
			mempool_id[VGL_MEM_RAM] = sceKernelAllocMemBlock("ram_mempool", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, mempool_size[VGL_MEM_RAM], NULL);
#if defined(HAVE_CUSTOM_HEAP) && !defined(HAVE_SINGLE_THREADED_GC)
			sceKernelCreateLwMutex(&tm_mutexes[VGL_MEM_RAM], "ram heap mutex", 0, 0, NULL);
#endif
		}
		if (mempool_size[VGL_MEM_PHYCONT]) {
			mempool_id[VGL_MEM_PHYCONT] = sceKernelAllocMemBlock("phycont_mempool", SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_RW, mempool_size[VGL_MEM_PHYCONT], NULL);
#if defined(HAVE_CUSTOM_HEAP) && !defined(HAVE_SINGLE_THREADED_GC)
			sceKernelCreateLwMutex(&tm_mutexes[VGL_MEM_PHYCONT], "phycont heap mutex", 0, 0, NULL);
#endif
		}
		if (mempool_size[VGL_MEM_BUDGET]) {
			mempool_id[VGL_MEM_BUDGET] = sceKernelAllocMemBlock("cdlg_mempool", SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_CDIALOG_RW, mempool_size[VGL_MEM_BUDGET], NULL);
			vgl_has_cdlg_support = GL_FALSE;
#if defined(HAVE_CUSTOM_HEAP) && !defined(HAVE_SINGLE_THREADED_GC)
			sceKernelCreateLwMutex(&tm_mutexes[VGL_MEM_BUDGET], "cdlg heap mutex", 0, 0, NULL);
#endif
		}
	} else {
		if (mempool_size[VGL_MEM_RAM]) {
			mempool_id[VGL_MEM_RAM] = sceKernelAllocMemBlock("ram_mempool", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, mempool_size[VGL_MEM_RAM], NULL);
#if defined(HAVE_CUSTOM_HEAP) && !defined(HAVE_SINGLE_THREADED_GC)
			sceKernelCreateLwMutex(&tm_mutexes[VGL_MEM_RAM], "ram heap mutex", 0, 0, NULL);
#endif
		}
		if (mempool_size[VGL_MEM_PHYCONT]) {
			mempool_id[VGL_MEM_PHYCONT] = sceKernelAllocMemBlock("phycont_mempool", SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW, mempool_size[VGL_MEM_PHYCONT], NULL);
#if defined(HAVE_CUSTOM_HEAP) && !defined(HAVE_SINGLE_THREADED_GC)
			sceKernelCreateLwMutex(&tm_mutexes[VGL_MEM_PHYCONT], "phycont heap mutex", 0, 0, NULL);
#endif
		}
		if (mempool_size[VGL_MEM_BUDGET]) {
			mempool_id[VGL_MEM_BUDGET] = sceKernelAllocMemBlock("cdlg_mempool", SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_CDIALOG_NC_RW, mempool_size[VGL_MEM_BUDGET], NULL);
			vgl_has_cdlg_support = GL_FALSE;
#if defined(HAVE_CUSTOM_HEAP) && !defined(HAVE_SINGLE_THREADED_GC)
			sceKernelCreateLwMutex(&tm_mutexes[VGL_MEM_BUDGET], "cdlg heap mutex", 0, 0, NULL);
#endif
		}
	}
	for (int i = 0; i < VGL_MEM_EXTERNAL; i++) {
		if (mempool_size[i]) {
			mempool_addr[i] = NULL;
			sceKernelGetMemBlockBase(mempool_id[i], &mempool_addr[i]);

			if (mempool_addr[i]) {
				mempool_end[i] = (void *)((uintptr_t)mempool_addr[i] + mempool_size[i]);
				sceGxmMapMemory(mempool_addr[i], mempool_size[i], SCE_GXM_MEMORY_ATTRIB_RW);
#ifndef HAVE_CUSTOM_HEAP
				mempool_mspace[i] = sceClibMspaceCreate(mempool_addr[i], mempool_size[i]);
#else
				heap_extend(i, mempool_addr[i], mempool_size[i]);
#endif
			}
		}
	}

#ifdef PHYCONT_ON_DEMAND

	uint32_t phycont_size;
	if (system_app_mode) {
		SceAppMgrBudgetInfo info;
		info.size = sizeof(SceAppMgrBudgetInfo);
		sceAppMgrGetBudgetInfo(&info);
		phycont_size = info.total_phycont_mem;
	} else {
		SceKernelFreeMemorySizeInfo info;
		info.size = sizeof(SceKernelFreeMemorySizeInfo);
		sceKernelGetFreeMemorySize(&info);
		phycont_size = info.size_phycont;
	}
	mempool_size[VGL_MEM_PHYCONT] = phycont_size;
#endif

#ifdef HAVE_WRAPPED_ALLOCATORS
	void *dummy = __real_malloc(1);
	__real_free(dummy);
#else
	void *dummy = malloc(1);
	free(dummy);
#endif

	SceKernelMemBlockInfo info;
	info.size = sizeof(SceKernelMemBlockInfo);
	sceKernelGetMemBlockInfoByAddr(dummy, &info);
	sceGxmMapMemory(info.mappedBase, info.mappedSize, SCE_GXM_MEMORY_ATTRIB_RW);

	mempool_size[VGL_MEM_EXTERNAL] = info.mappedSize;
	mempool_addr[VGL_MEM_EXTERNAL] = info.mappedBase;
	mempool_end[VGL_MEM_EXTERNAL] = (void *)((uintptr_t)mempool_addr[VGL_MEM_EXTERNAL] + mempool_size[VGL_MEM_EXTERNAL]);
}

#ifndef PHYCONT_ON_DEMAND
void vgl_mem_provide_phycont(size_t size_phycont) {
	if (mempool_size[VGL_MEM_PHYCONT])
		return;

	SceUID mempool_id;
	mempool_size[VGL_MEM_PHYCONT] = VGL_ALIGN(size_phycont, 1024 * 1024);
	if (has_cached_mem) {
		if (mempool_size[VGL_MEM_PHYCONT]) {
			mempool_id = sceKernelAllocMemBlock("phycont_mempool", SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_RW, mempool_size[VGL_MEM_PHYCONT], NULL);
#if defined(HAVE_CUSTOM_HEAP) && !defined(HAVE_SINGLE_THREADED_GC)
			sceKernelCreateLwMutex(&tm_mutexes[VGL_MEM_PHYCONT], "phycont heap mutex", 0, 0, NULL);
#endif
		}
	} else {
		if (mempool_size[VGL_MEM_PHYCONT]) {
			mempool_id = sceKernelAllocMemBlock("phycont_mempool", SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW, mempool_size[VGL_MEM_PHYCONT], NULL);
#if defined(HAVE_CUSTOM_HEAP) && !defined(HAVE_SINGLE_THREADED_GC)
			sceKernelCreateLwMutex(&tm_mutexes[VGL_MEM_PHYCONT], "phycont heap mutex", 0, 0, NULL);
#endif
		}
	}

	mempool_addr[VGL_MEM_PHYCONT] = NULL;
	sceKernelGetMemBlockBase(mempool_id, &mempool_addr[VGL_MEM_PHYCONT]);
	if (mempool_addr[VGL_MEM_PHYCONT]) {
		mempool_end[VGL_MEM_PHYCONT] = (void *)((uintptr_t)mempool_addr[VGL_MEM_PHYCONT] + mempool_size[VGL_MEM_PHYCONT]);
		sceGxmMapMemory(mempool_addr[VGL_MEM_PHYCONT], mempool_size[VGL_MEM_PHYCONT], SCE_GXM_MEMORY_ATTRIB_RW);
#ifndef HAVE_CUSTOM_HEAP
		mempool_mspace[VGL_MEM_PHYCONT] = sceClibMspaceCreate(mempool_addr[VGL_MEM_PHYCONT], mempool_size[VGL_MEM_PHYCONT]);
#else
		heap_extend(VGL_MEM_PHYCONT, mempool_addr[VGL_MEM_PHYCONT], mempool_size[VGL_MEM_PHYCONT]);
#endif
	}
}
#endif

vglMemType vgl_mem_get_type_by_addr(void *addr) {
	if (addr >= mempool_addr[VGL_MEM_VRAM] && addr < mempool_end[VGL_MEM_VRAM])
		return VGL_MEM_VRAM;
	else if (addr >= mempool_addr[VGL_MEM_RAM] && addr < mempool_end[VGL_MEM_RAM])
		return VGL_MEM_RAM;
#ifndef PHYCONT_ON_DEMAND
	else if (addr >= mempool_addr[VGL_MEM_PHYCONT] && addr < mempool_end[VGL_MEM_PHYCONT])
		return VGL_MEM_PHYCONT;
#endif
	else if (addr >= mempool_addr[VGL_MEM_BUDGET] && addr < mempool_end[VGL_MEM_BUDGET])
		return VGL_MEM_BUDGET;
	else if (addr >= mempool_addr[VGL_MEM_EXTERNAL] && addr < mempool_end[VGL_MEM_EXTERNAL])
		return VGL_MEM_EXTERNAL;
#ifdef PHYCONT_ON_DEMAND
	return VGL_MEM_PHYCONT;
#else
	return -1;
#endif
}

size_t vgl_mem_get_free_space(vglMemType type) {
	if (type == VGL_MEM_EXTERNAL) {
		return 0;
#ifdef PHYCONT_ON_DEMAND
	} else if (type == VGL_MEM_PHYCONT) {
		if (system_app_mode) {
			SceAppMgrBudgetInfo info;
			info.size = sizeof(SceAppMgrBudgetInfo);
			sceAppMgrGetBudgetInfo(&info);
			return info.free_phycont_mem;
		} else {
			SceKernelFreeMemorySizeInfo info;
			info.size = sizeof(SceKernelFreeMemorySizeInfo);
			sceKernelGetFreeMemorySize(&info);
			return info.size_phycont;
		}
#endif
	} else if (type == VGL_MEM_ALL) {
		size_t size = 0;
		for (int i = 0; i < VGL_MEM_EXTERNAL; i++) {
			size += vgl_mem_get_free_space(i);
		}
		return size;
#ifdef HAVE_CUSTOM_HEAP
	} else {
		return tm_free[type];
	}
#else
	} else if (mempool_size[type]) {
		SceClibMspaceStats stats;
		int l = ms_lock();
		sceClibMspaceMallocStats(mempool_mspace[type], &stats);
		ms_unlock(l);
		return stats.capacity - stats.current_in_use;
	} else
		return 0;
#endif
}

size_t vgl_mem_get_total_space(vglMemType type) {
	if (type == VGL_MEM_ALL) {
		size_t size = 0;
		for (int i = 0; i < VGL_MEM_EXTERNAL; i++) {
			size += vgl_mem_get_total_space(i);
		}
		return size;
	} else {
		return mempool_size[type];
	}
}

void (*vgl_r0_log)(const char *fmt, ...) = 0;
int vgl_r0_memguard = 0;
#define R0G_PAD 64
#define R0G_TAB 65536
typedef struct { void *p; uint32_t sz; void *ra; uint32_t fr; uint8_t type, bad; } r0g_ent;
static r0g_ent r0g_tab[R0G_TAB];
static volatile int r0g_lock = 0;
static uint32_t r0g_live = 0, r0g_over = 0, r0g_dfree = 0, r0g_full = 0, r0g_allocs = 0;
extern uint32_t vgl_framecount;
static void r0g_l(void) { while (__sync_lock_test_and_set(&r0g_lock, 1)) {} }
static void r0g_u(void) { __sync_lock_release(&r0g_lock); }
static uint32_t r0g_h(void *p) { return (((uint32_t)p >> 4) * 2654435761u) & (R0G_TAB - 1); }
static int r0g_canary_ok(const r0g_ent *e) {
	const uint8_t *c = (const uint8_t *)e->p + e->sz;
	for (int i = 0; i < R0G_PAD; ++i) if (c[i] != (uint8_t)(0xA5 ^ i)) return 0;
	return 1;
}
static void r0g_add(void *p, size_t sz, vglMemType type, void *ra) {
	if (!p) return;
	uint8_t *c = (uint8_t *)p + sz;
	for (int i = 0; i < R0G_PAD; ++i) c[i] = (uint8_t)(0xA5 ^ i);
	r0g_l();
	++r0g_allocs;
	for (int i = 0; i < R0G_TAB; ++i) {
		const r0g_ent *e = &r0g_tab[i];
		if (!e->p || e->p == (void *)1 || e->p == p) continue;
		if ((uint8_t *)e->p < (uint8_t *)p + sz + R0G_PAD && (uint8_t *)p < (uint8_t *)e->p + e->sz + R0G_PAD) {
			static uint32_t s_n = 0;
			if (++s_n <= 40 && vgl_r0_log) vgl_r0_log("R0MEMG OVERLAP new p=%p sz=%u ra=%p type=%d with live p=%p sz=%u ra=%p type=%d allocframe=%u frame=%u", p, (unsigned)sz, ra, (int)type, e->p, e->sz, e->ra, (int)e->type, e->fr, vgl_framecount);
		}
	}
	uint32_t h = r0g_h(p);
	for (int n = 0; n < R0G_TAB; ++n, h = (h + 1) & (R0G_TAB - 1)) {
		if (r0g_tab[h].p == p) {
			if (vgl_r0_log) vgl_r0_log("R0MEMG DUPALLOC p=%p sz=%u oldsz=%u ra=%p oldra=%p type=%d frame=%u", p, (unsigned)sz, r0g_tab[h].sz, ra, r0g_tab[h].ra, (int)type, vgl_framecount);
			r0g_tab[h].sz = (uint32_t)sz; r0g_tab[h].ra = ra; r0g_tab[h].fr = vgl_framecount; r0g_tab[h].type = (uint8_t)type; r0g_tab[h].bad = 0;
			r0g_u(); return;
		}
		if (!r0g_tab[h].p || r0g_tab[h].p == (void *)1) {
			r0g_tab[h].p = p; r0g_tab[h].sz = (uint32_t)sz; r0g_tab[h].ra = ra; r0g_tab[h].fr = vgl_framecount; r0g_tab[h].type = (uint8_t)type; r0g_tab[h].bad = 0;
			++r0g_live; r0g_u(); return;
		}
	}
	++r0g_full; r0g_u();
}

#define R0Q_N 4096
#define R0Q_MAX (24u << 20)
typedef struct { r0g_ent e; void *fra; uint32_t ffr; } r0q_ent;
static r0q_ent r0q[R0Q_N];
static uint32_t r0q_head = 0, r0q_cnt = 0, r0q_bytes = 0, r0q_uaf = 0;
static volatile int r0q_lk = 0;
static void r0q_check(const r0q_ent *q, const char *when) {
	const uint32_t *w = (const uint32_t *)q->e.p; const uint32_t n = q->e.sz >> 2;
	uint32_t first = ~0u, last = 0, cnt = 0;
	for (uint32_t i = 0; i < n; ++i) if (w[i] != 0xDDDDDDDDu) { if (first == ~0u) first = i; last = i; ++cnt; }
	if (!cnt) return;
	if (++r0q_uaf <= 300 && vgl_r0_log)
		vgl_r0_log("R0MEMG WRITE-AFTER-FREE (%s) p=%p sz=%u type=%d allocra=%p allocframe=%u freera=%p freeframe=%u frame=%u words=%u first=+%u last=+%u data=%08x %08x %08x %08x", when,
			q->e.p, q->e.sz, (int)q->e.type, q->e.ra, q->e.fr, q->fra, q->ffr, vgl_framecount, cnt, first * 4, last * 4, w[first], first + 1 < n ? w[first + 1] : 0, first + 2 < n ? w[first + 2] : 0, first + 3 < n ? w[first + 3] : 0);
}
static void vgl_raw_free(void *p, vglMemType type);
static void r0q_push(const r0g_ent *ent, void *p, void *ra) {
	while (__sync_lock_test_and_set(&r0q_lk, 1)) {}
	r0q_ent q; q.e = *ent; q.e.p = p; q.fra = ra; q.ffr = vgl_framecount;
	uint32_t *w = (uint32_t *)p; for (uint32_t i = 0, n = q.e.sz >> 2; i < n; ++i) w[i] = 0xDDDDDDDDu;
	while (r0q_cnt && (r0q_cnt == R0Q_N || r0q_bytes + q.e.sz > R0Q_MAX)) {
		r0q_ent o = r0q[r0q_head]; r0q_head = (r0q_head + 1) % R0Q_N; --r0q_cnt; r0q_bytes -= o.e.sz;
		r0q_check(&o, "leaving"); vgl_raw_free(o.e.p, (vglMemType)o.e.type);
	}
	r0q[(r0q_head + r0q_cnt) % R0Q_N] = q; ++r0q_cnt; r0q_bytes += q.e.sz;
	__sync_lock_release(&r0q_lk);
}

static int r0g_del(void *p, void *ra, r0g_ent *out) {
	r0g_l();
	uint32_t h = r0g_h(p);
	for (int n = 0; n < R0G_TAB; ++n, h = (h + 1) & (R0G_TAB - 1)) {
		if (!r0g_tab[h].p) break;
		if (r0g_tab[h].p == p) {
			r0g_ent e = r0g_tab[h];
			r0g_tab[h].p = (void *)1; --r0g_live; if (out) *out = e;
			r0g_u();
			if (!e.bad && !r0g_canary_ok(&e)) {
				++r0g_over;
				if (vgl_r0_log) vgl_r0_log("R0MEMG OVERRUN@free p=%p sz=%u allocra=%p freera=%p type=%d allocframe=%u frame=%u", e.p, e.sz, e.ra, ra, (int)e.type, e.fr, vgl_framecount);
			}
			return 1;
		}
	}
	r0g_u();
	++r0g_dfree;
	if (vgl_r0_log && r0g_dfree <= 200) vgl_r0_log("R0MEMG BADFREE p=%p (not live: double free or foreign) ra=%p frame=%u", p, ra, vgl_framecount);
	return 0;
}
void vgl_r0_memcheck(void) {
	if (!vgl_r0_memguard) return;
	unsigned newbad = 0;
	r0g_l();
	for (int i = 0; i < R0G_TAB; ++i) {
		r0g_ent *e = &r0g_tab[i];
		if (!e->p || e->p == (void *)1 || e->bad) continue;
		if (!r0g_canary_ok(e)) {
			e->bad = 1; ++r0g_over; ++newbad;
			if (vgl_r0_log) {
				const uint8_t *c = (const uint8_t *)e->p + e->sz;
				vgl_r0_log("R0MEMG OVERRUN p=%p sz=%u allocra=%p type=%d allocframe=%u frame=%u after=%02x%02x%02x%02x%02x%02x%02x%02x", e->p, e->sz, e->ra, (int)e->type, e->fr, vgl_framecount, c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7]);
			}
		}
	}
	r0g_u();
	if ((vgl_framecount % 60u) == 0u) {
		while (__sync_lock_test_and_set(&r0q_lk, 1)) {}
		for (uint32_t i = 0; i < r0q_cnt; ++i) {
			r0q_ent *q = &r0q[(r0q_head + i) % R0Q_N]; const uint32_t b = r0q_uaf; r0q_check(q, "queued");
			if (r0q_uaf != b) { uint32_t *w = (uint32_t *)q->e.p; for (uint32_t k = 0, n = q->e.sz >> 2; k < n; ++k) w[k] = 0xDDDDDDDDu; }
		}
		__sync_lock_release(&r0q_lk);
	}
	if (vgl_r0_log && (vgl_framecount % 300u) == 0u)
		vgl_r0_log("R0MEMGSTAT frame=%u live=%u allocs=%u overruns=%u badfrees=%u tablefull=%u queued=%u/%uKB uaf=%u", vgl_framecount, r0g_live, r0g_allocs, r0g_over, r0g_dfree, r0g_full, r0q_cnt, r0q_bytes >> 10, r0q_uaf);
}

size_t vgl_malloc_usable_size(void *ptr) {
	vglMemType type = vgl_mem_get_type_by_addr(ptr);
	if (type == VGL_MEM_EXTERNAL)
		return malloc_usable_size(ptr);
#ifdef PHYCONT_ON_DEMAND
	else if (type == VGL_MEM_PHYCONT) {
		SceKernelMemBlockInfo info;
		info.size = sizeof(SceKernelMemBlockInfo);
		sceKernelGetMemBlockInfoByAddr(ptr, &info);
		return info.mappedSize;
	}
#endif
#ifdef HAVE_CUSTOM_HEAP
	tm_block_t **hdr = (tm_block_t **)((uintptr_t)ptr - 4);
	tm_block_t *block = *hdr;
	return block->size - MIN_FREE_BLOCK_SIZE;
#else
	return sceClibMspaceMallocUsableSize(ptr);
#endif
}

static void vgl_raw_free(void *p, vglMemType type) {
#ifndef HAVE_CUSTOM_HEAP
	if (mempool_mspace[type]) { int l = ms_lock(); sceClibMspaceFree(mempool_mspace[type], p); ms_unlock(l); }
#endif
}

void vgl_free(void *ptr) {
	if (!ptr)
		return;

	vglMemType type = vgl_mem_get_type_by_addr(ptr);
	if (vgl_r0_memguard && type != VGL_MEM_EXTERNAL) {
		r0g_ent ent;
		if (!r0g_del(ptr, __builtin_return_address(0), &ent))
			return;
		r0q_push(&ent, ptr, __builtin_return_address(0));
		return;
	}
	if (type == VGL_MEM_EXTERNAL)
#ifdef HAVE_WRAPPED_ALLOCATORS
		__real_free(ptr);
#else
		free(ptr);
#endif
#ifdef PHYCONT_ON_DEMAND
	else if (type == VGL_MEM_PHYCONT) {
		sceGxmUnmapMemory(ptr);
		sceKernelFreeMemBlock(sceKernelFindMemBlockByAddr(ptr, 0));
	}
#endif
#ifdef HAVE_CUSTOM_HEAP
	else {
		heap_blk_free((uintptr_t)ptr, type);
		tm_max_failed_alloc[type] = tm_free[type] + 1;
	}
#else
	else if (mempool_mspace[type]) {
		int l = ms_lock();
		sceClibMspaceFree(mempool_mspace[type], ptr);
		ms_unlock(l);
	}
#endif
}

static void *vgl_malloc_raw(size_t size, vglMemType type) {
	if (type == VGL_MEM_EXTERNAL)
#ifdef HAVE_WRAPPED_ALLOCATORS
		return __real_malloc(size);
#else
		return malloc(size);
#endif
#ifdef PHYCONT_ON_DEMAND
	else if (type == VGL_MEM_PHYCONT)
		return vgl_alloc_phycont_block(size);
#endif
#ifdef HAVE_CUSTOM_HEAP
	else if (size <= tm_max_failed_alloc[type])
		return heap_alloc(type, size, MEM_ALIGNMENT);
#else
	else if (mempool_mspace[type]) {
		int l = ms_lock();
		void *res = sceClibMspaceMalloc(mempool_mspace[type], size);
		ms_unlock(l);
		return res;
	}
#endif
	return NULL;
}

static void *vgl_calloc_raw(size_t num, size_t size, vglMemType type) {
	if (type == VGL_MEM_EXTERNAL)
#ifdef HAVE_WRAPPED_ALLOCATORS
		return __real_calloc(num, size);
#else
		return calloc(num, size);
#endif
#ifdef PHYCONT_ON_DEMAND
	else if (type == VGL_MEM_PHYCONT) {
		void *ret = vgl_alloc_phycont_block(num * size);
		if (ret) {
			sceClibMemset(ret, 0, num * size);
		}
		return ret;
	}
#endif
#ifdef HAVE_CUSTOM_HEAP
	else if (num * size <= tm_max_failed_alloc[type]) {
		void *ret = heap_alloc(type, num * size, MEM_ALIGNMENT);
		if (ret) {
			sceClibMemset(ret, 0, num * size);
		}
		return ret;
	}
#else
	else if (mempool_mspace[type]) {
		int l = ms_lock();
		void *res = sceClibMspaceCalloc(mempool_mspace[type], num, size);
		ms_unlock(l);
		return res;
	}
#endif
	return NULL;
}

static void *vgl_memalign_raw(size_t alignment, size_t size, vglMemType type) {
	if (type == VGL_MEM_EXTERNAL)
#ifdef HAVE_WRAPPED_ALLOCATORS
		return __real_memalign(alignment, size);
#else
		return memalign(alignment, size);
#endif
#ifdef PHYCONT_ON_DEMAND
	else if (type == VGL_MEM_PHYCONT)
		return vgl_alloc_phycont_block(size);
#endif
#ifdef HAVE_CUSTOM_HEAP
	else if (size <= tm_max_failed_alloc[type])
		return heap_alloc(type, size, alignment);
#else
	else if (mempool_mspace[type]) {
		int l = ms_lock();
		void *res = sceClibMspaceMemalign(mempool_mspace[type], alignment, size);
		ms_unlock(l);
		return res;
	}
#endif
	return NULL;
}

void *vgl_malloc(size_t size, vglMemType type) {
	if (!vgl_r0_memguard || type == VGL_MEM_EXTERNAL) return vgl_malloc_raw(size, type);
	void *p = vgl_malloc_raw(size + R0G_PAD, type);
	r0g_add(p, size, type, __builtin_return_address(0));
	return p;
}
void *vgl_calloc(size_t num, size_t size, vglMemType type) {
	if (!vgl_r0_memguard || type == VGL_MEM_EXTERNAL) return vgl_calloc_raw(num, size, type);
	void *p = vgl_calloc_raw(1, num * size + R0G_PAD, type);
	r0g_add(p, num * size, type, __builtin_return_address(0));
	return p;
}
void *vgl_memalign(size_t alignment, size_t size, vglMemType type) {
	if (!vgl_r0_memguard || type == VGL_MEM_EXTERNAL) return vgl_memalign_raw(alignment, size, type);
	void *p = vgl_memalign_raw(alignment, size + R0G_PAD, type);
	r0g_add(p, size, type, __builtin_return_address(0));
	return p;
}

void *vgl_realloc(void *ptr, size_t size) {
	if (!ptr) {
#ifdef HAVE_WRAPPED_ALLOCATORS
		return __real_malloc(size);
#else
		return malloc(size);
#endif
	}
	vglMemType type = vgl_mem_get_type_by_addr(ptr);
	if (type == VGL_MEM_EXTERNAL) {
#ifdef HAVE_WRAPPED_ALLOCATORS
		return __real_realloc(ptr, size);
#else
		return realloc(ptr, size);
#endif
	}
#ifdef PHYCONT_ON_DEMAND
	if (type == VGL_MEM_PHYCONT) {
		size_t old_size = vgl_malloc_usable_size(ptr);
		if (old_size >= size) {
			return ptr;
		}
		void *res = vgl_alloc_phycont_block(size);
		if (res) {
			vgl_fast_memcpy(res, ptr, old_size);
			vgl_free(ptr);
			return res;
		}
	}
#endif
#ifndef HAVE_CUSTOM_HEAP
	if (vgl_r0_memguard) {
		r0g_del(ptr, __builtin_return_address(0), 0);
		int l = ms_lock();
		void *np = sceClibMspaceRealloc(mempool_mspace[type], ptr, size + R0G_PAD);
		ms_unlock(l);
		r0g_add(np, size, type, __builtin_return_address(0));
		return np;
	}
	int l = ms_lock();
	void *res = sceClibMspaceRealloc(mempool_mspace[type], ptr, size);
	ms_unlock(l);
	return res;
#else
	return heap_realloc(type, ptr, size);
#endif
}
