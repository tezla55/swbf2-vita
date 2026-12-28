
extern "C" {
void Stage2Log(const char* fmt, ...);
double Stage2NowMs();
void Stage2AddSimMs(double ms);
void Stage2AddHarnMs(double ms);
void Stage2Frame(float deltaTime, float missionTime);
void Stage2CountSoldierSpawn();
void Stage2CountSoldierDeath();
void Stage2CountDamage();
void Stage2FreeFallback(void* block, void* ra0, void* ra1);
void Stage4StatusSetMission(const char* mission);
void Stage4StatusEvent(const char* what);
}
extern bool g_bNoRender;
#include <stdlib.h>
#include "PebbleFL/Common/PblMath.h"
#include <string.h>

#include "RedMemory.h"

extern "C" void Stage2Log(const char* fmt, ...);
#include "RedEngineFL/Memory/engineAlloc.h"

extern "C" void R0HeapEnter(const void* caller, int what, int heap, unsigned size);
extern "C" void R0HeapLeave();
extern "C" void R0HeapBadLink(const void* caller, const void* tag, const void* prev, const void* next);
extern "C" { unsigned g_r0HpOps = 0, g_r0HpWalk = 0, g_r0HpMax = 0; }
static inline void R0HpWalked(unsigned n) { ++g_r0HpOps; g_r0HpWalk += n; if (n > g_r0HpMax) g_r0HpMax = n; }
struct R0HeapGuard
{
    R0HeapGuard(const void* caller, int what, int heap, unsigned size) { R0HeapEnter(caller, what, heap, size); }
    ~R0HeapGuard() { R0HeapLeave(); }
};

struct Tag
{
    Tag* prev_;
    Tag* next_;
    unsigned int size;

    void New() { prev_ = next_ = 0; }
};

struct TagList
{
    Tag* first;
    Tag* last;
};

struct HeapObj
{
    void* start;
    TagList free;
    TagList used;
    unsigned int size;
    const char* name;
    unsigned int align;
    bool frozen;
    bool permanent;
};

extern "C"
{

    bool isHeapObjInitialized;

    HeapObj* heapobj;

    int maxheaps;

    int __RedCurrHeap;

    int __RedDebugHeap = -1;

    int __RedTempHeap = -1;

    void (*OnFailure)();

    int sRecursionDepth;
}

extern "C" unsigned int RedGetHeapFree(int heap)
{
    unsigned int total = 0;
    R0HeapGuard guard(__builtin_return_address(0), 3, heap, 0);
    for (Tag* tag = heapobj[heap].free.first; tag; tag = tag->next_)
    {
        total += tag->size;
    }
    return total;
}

namespace RedMemory
{

    int failHeap;

    unsigned int failSize;
}

extern "C" void Startup_RedInitHeap(int, int);

void TagAddList(TagList* list, Tag* tag);
void TagMergeIntoList(TagList* list, Tag* tag);
void TagRemoveList(TagList* list, Tag* tag);

void* __cdecl operator new(unsigned int size)
{
    return RedAllocFromHeap(__RedCurrHeap, size, 0);
}

void __cdecl operator delete(void* block) noexcept
{
    if (block)
    {
        RedFreeToHeap(__RedCurrHeap, block, 0);
    }
}

void* __cdecl operator new[](unsigned int size)
{
    return RedAllocFromHeap(__RedCurrHeap, size, 0);
}

void __cdecl operator delete[](void* block) noexcept
{
    if (block)
    {
        RedFreeToHeap(__RedCurrHeap, block, 0);
    }
}

void* RedAllocFromHeapInternal(int heap, unsigned int size, bool bTop)
{
    if (!isHeapObjInitialized)
    {
        Startup_RedInitHeap(0x80, 0x80);
    }
    if (heap < 0 || heap >= maxheaps)
    {
        return 0;
    }

    HeapObj& h = heapobj[heap];
    unsigned int align = h.align;
    unsigned int mask = ~(align - 1);
    unsigned int hdr = (align + sizeof(Tag) - 1) & mask;
    if (size == 0)
    {
        size = 1;
    }
    unsigned int need = (size + align - 1 + hdr) & mask;

    R0HeapGuard guard(__builtin_return_address(0), 1, heap, size);
    Tag* tag;
    unsigned steps = 0;
    if (bTop)
    {
        for (tag = h.free.last; tag; tag = tag->prev_)
        {
            ++steps;
            if (need <= tag->size)
            {
                break;
            }
        }
    }
    else
    {
        for (tag = h.free.first; tag; tag = tag->next_)
        {
            ++steps;
            if (need <= tag->size)
            {
                break;
            }
        }
    }
    R0HpWalked(steps);
    if (!tag)
    {
        if ((unsigned int)h.start < 0x70000000 && sRecursionDepth <= 0)
        {
            RedMemory::failHeap = heap;
            RedMemory::failSize = need;
        }
        return 0;
    }

    unsigned int rest = tag->size - need;
    if (rest < h.align + hdr)
    {
        TagRemoveList(&h.free, tag);
    }
    else if (bTop)
    {
        tag->size = rest;
        tag = (Tag*)((char*)tag + rest);
        tag->next_ = 0;
        tag->prev_ = 0;
        tag->size = need;
    }
    else
    {
        Tag* split = (Tag*)((char*)tag + need);
        split->next_ = 0;
        split->prev_ = 0;
        split->size = 0;
        split->size = tag->size - need;
        split->prev_ = tag->prev_;
        split->next_ = tag->next_;
        tag->size = need;
        if (split->next_)
        {
            split->next_->prev_ = split;
        }
        else
        {
            h.free.last = split;
        }
        if (split->prev_)
        {
            split->prev_->next_ = split;
        }
        else
        {
            h.free.first = split;
        }
    }
    TagAddList(&h.used, tag);
    {
        static int s4ha = 0;
        void* const s4ret = (char*)tag + hdr;
        if (s4ha < 24 && size >= 512)
        {
            Stage2Log("REDALLOC #%d heap=%d align=%u size=%u tag=%p ret=%p mod8=%u mod16=%u",
                      s4ha, heap, align, size, (void*)tag, s4ret,
                      ((unsigned)s4ret) & 7u, ((unsigned)s4ret) & 15u);
            ++s4ha;
        }
    }
    return (char*)tag + hdr;
}

bool RedFreeToHeapInternal(int heap, void* block, unsigned int flags)
{
    (void)flags;
    if (!isHeapObjInitialized)
    {
        return true;
    }
    if (heap < 0 || heap >= maxheaps)
    {
        return false;
    }

    HeapObj& h = heapobj[heap];
    if (block < h.start || block > (char*)h.start + h.size)
    {
        return false;
    }
    unsigned int hdr = (h.align + sizeof(Tag) - 1) & ~(h.align - 1);
    Tag* tag = (Tag*)((char*)block - hdr);
    R0HeapGuard guard(__builtin_return_address(0), 2, heap, tag->size);

    const unsigned int lo = (unsigned int)h.start, span = h.size - sizeof(Tag);
    const unsigned int pv = (unsigned int)tag->prev_, nx = (unsigned int)tag->next_;
    const bool badPrev = pv ? ((pv & 3) || pv - lo > span || tag->prev_->next_ != tag) : h.used.first != tag;
    const bool badNext = nx ? ((nx & 3) || nx - lo > span || tag->next_->prev_ != tag) : h.used.last != tag;
    if (badPrev || badNext)
    {
        R0HeapBadLink(__builtin_return_address(0), tag, tag->prev_, tag->next_);
        return true;
    }
    TagRemoveList(&h.used, tag);
    TagMergeIntoList(&h.free, tag);
    return true;
}

void TagAddList(TagList* list, Tag* tag)
{
    if (list->first)
    {
        list->first->prev_ = tag;
    }
    else
    {
        list->last = tag;
    }
    tag->prev_ = 0;
    tag->next_ = list->first;
    list->first = tag;
}

void TagMergeIntoList(TagList* list, Tag* tag)
{
    Tag* prev = 0;
    Tag* next = list->first;
    unsigned steps = 0;
    while (next && tag > next)
    {
        prev = next;
        next = next->next_;
        ++steps;
    }
    R0HpWalked(steps);
    tag->next_ = next;
    tag->prev_ = prev;

    if (next)
    {
        next->prev_ = tag;
        if ((char*)tag + tag->size == (char*)next)
        {
            tag->size += next->size;
            next = next->next_;
            tag->next_ = next;
            if (next)
            {
                next->prev_ = tag;
            }
            else
            {
                list->last = tag;
            }
        }
    }
    else
    {
        list->last = tag;
    }

    if (prev)
    {
        prev->next_ = tag;
        if ((char*)prev + prev->size == (char*)tag)
        {
            prev->size += tag->size;
            prev->next_ = next;
            if (next)
            {
                next->prev_ = prev;
            }
            else
            {
                list->last = prev;
            }
        }
    }
    else
    {
        list->first = tag;
    }
}

void TagRemoveList(TagList* list, Tag* tag)
{
    if (tag->next_)
    {
        tag->next_->prev_ = tag->prev_;
    }
    else
    {
        list->last = tag->prev_;
    }
    if (tag->prev_)
    {
        tag->prev_->next_ = tag->next_;
    }
    else
    {
        list->first = tag->next_;
    }
    tag->prev_ = 0;
    tag->next_ = 0;
}

void* RedAllocFromHeap(int heap, unsigned int size, bool bTop)
{
    void* p = RedAllocFromHeapInternal(heap, size, bTop);
    if (!p)
    {
        if (OnFailure)
        {
            OnFailure();
        }
        return 0;
    }
    return p;
}

int RedCreateHeap(void* start, void* end, unsigned int align, char const* name)
{
    R0HeapGuard guard(__builtin_return_address(0), 4, -1, 0);
    unsigned int mask = ~(align - 1);
    char* s = (char*)(((unsigned int)start + align - 1) & mask);
    char* e = (char*)((unsigned int)end & mask);
    unsigned int size = e - s;
    if (size)
    {
        memset(s, 0, size);
    }

    for (int i = 0; i < maxheaps; ++i)
    {
        if (heapobj[i].size == 0)
        {
            Tag* tag = (Tag*)s;
            tag->size = size;
            tag->New();

            HeapObj& heap = heapobj[i];
            heap.start = s;
            heap.free.first = tag;
            heap.free.last = tag;
            heap.size = size;
            heap.used.first = 0;
            heap.used.last = 0;
            heap.align = align;
            heap.name = name;
            heap.frozen = false;
            return i;
        }
    }
    return -1;
}

void RedDestroyHeap(int heap)
{
    R0HeapGuard guard(__builtin_return_address(0), 4, -1, 0);
    HeapObj& h = heapobj[heap];
    h.free.first = 0;
    h.free.last = 0;
    h.used.first = 0;
    h.used.last = 0;
    h.size = 0;
    h.name = 0;
    h.align = 4;
    h.frozen = false;
}

void RedFreeToHeap(int heap, void* block, unsigned int flags)
{
    if (RedFreeToHeapInternal(heap, block, flags))
    {
        return;
    }
    int numHeaps = maxheaps;
    for (int i = 0; i < numHeaps; ++i)
    {
        if (RedFreeToHeapInternal(i, block, flags))
        {
            return;
        }
    }
    Stage2FreeFallback(block, __builtin_return_address(0), __builtin_return_address(1));
    free(block);
}

void* RedInitHeap(void* start, void* end, int maxheaps)
{
    (void)end;
    ::maxheaps = maxheaps;
    HeapObj* heaps = (HeapObj*)(((unsigned int)start + 3) & ~3);
    heapobj = heaps;
    char* pNext = (char*)(((unsigned int)heaps + maxheaps * sizeof(HeapObj) + 3) & ~3);
    for (int i = 0; i < maxheaps; ++i)
    {
        HeapObj& h = heaps[i];
        h.start = 0;
        h.free.first = 0;
        h.free.last = 0;
        h.used.first = 0;
        h.used.last = 0;
        h.size = 0;
        h.align = 4;
        h.frozen = false;
        h.name = 0;
    }
    isHeapObjInitialized = true;
    return pNext;
}

void RedMarkHeapPermanent(int heap, bool permanent)
{
    heapobj[heap].permanent = permanent;
}

int RedSetCurrentHeap(int heap)
{
    if (heap >= 0 && heap < maxheaps)
    {
        int old = __RedCurrHeap;
        __RedCurrHeap = heap;
        return old;
    }
    return __RedCurrHeap;
}

void RedSetDebugHeap(int heap)
{
    __RedDebugHeap = heap;
}

void RedSetTempHeap(int heap)
{
    __RedTempHeap = heap;
}

unsigned int RedGetHeapSize(int heap)
{
    return heapobj[heap].size;
}

void RedMoveHeapEnd(int iHeap, int iDelta)
{
    R0HeapGuard guard(__builtin_return_address(0), 4, -1, 0);
    int iSource = iHeap;
    int iTarget = iHeap + 1;
    unsigned int uAmount = iDelta;
    if (iDelta < 0)
    {
        iSource = iHeap + 1;
        iTarget = iHeap;
        uAmount = -iDelta;
    }
    int sourceAlign = heapobj[iSource].align;
    int targetAlign = heapobj[iTarget].align;
    unsigned int uTagSize = (targetAlign + sizeof(Tag) - 1) & ~(targetAlign - 1);
    int align = Max(sourceAlign, targetAlign);
    unsigned int uAllocation = (uAmount & ~(align - 1)) - uTagSize;
    void* pBlock = RedAllocFromHeapInternal(iTarget, uAllocation, iDelta < 0);
    HeapObj* heaps = heapobj;
    Tag* pTag = (Tag*)((char*)pBlock - uTagSize);
    heaps[iHeap].size += iDelta;
    heaps[iHeap + 1].start = (char*)heaps[iHeap + 1].start + iDelta;
    heaps[iHeap + 1].size -= iDelta;
    TagRemoveList(&heaps[iTarget].used, pTag);
    TagAddList(&heaps[iSource].used, pTag);
    RedFreeToHeapInternal(iSource, pBlock, 0);
}

extern char* gArenaStart;
extern char* gArenaEnd;
extern "C" void Stage2FreeFallback(void* block, void* ra0, void* ra1)
{
    static int s_n = 0;
    if (s_n >= 300)
    {
        return;
    }
    ++s_n;
    unsigned int b = (unsigned int)block;
    unsigned int a0 = (unsigned int)gArenaStart;
    unsigned int a1 = (unsigned int)gArenaEnd;
    int inArena = (b >= a0 && b < a1);
    int inHeap = -1;
    for (int i = 0; i < maxheaps; ++i)
    {
        HeapObj& h = heapobj[i];
        if (h.size && b >= (unsigned int)h.start && b < (unsigned int)h.start + h.size)
        {
            inHeap = i;
            break;
        }
    }
    Stage2Log("FREEFALLBACK #%d block=%p inArena=%d off=%d inHeap=%d arena=%p..%p ra0=%p ra1=%p",
              s_n, block, inArena, inArena ? (int)(b - a0) : -1, inHeap,
              gArenaStart, gArenaEnd, ra0, ra1);
}
