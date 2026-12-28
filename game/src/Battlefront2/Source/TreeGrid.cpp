#include "PebbleFL/Common/PblMath.h"
#include <new>
#include <d3dx9math.h>
#include <math.h>
#include <string.h>

#include "TreeGrid.h"
#include "TreeGridCache.h"
#include "CollisionObject.h"
#include "CollisionUtil.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "RedEngineFL/Util/RedStack.h"
#include "r0_jobs.h"

const int MAX_TREEGRID_STACKS = 15;

static const float EPSILON = 0.0001f;

MemoryPool TreeGridStack::sMemoryPool("TreeGridStack", sizeof(TreeGridStack));

inline void* TreeGridStack::operator new(unsigned int uiSize)
{
    return sMemoryPool.Allocate(uiSize);
}

inline void TreeGridStack::operator delete(void* pBlock)
{
    sMemoryPool.Free(pBlock);
}

TreeGrid::TreeGrid(const PblVector3& rMin, const PblVector3& rMax, float fMinSize)
{
    float fSizeX = rMax.x - rMin.x;
    float fSizeZ = rMax.z - rMin.z;
    mMaxSize = fSizeX > fSizeZ ? fSizeX : fSizeZ;
    mMinSize = fMinSize;
    mOffset = rMin.z > rMin.x ? rMin.x : rMin.z;
    mDepth = 1;
    mNumCells = 1;
    mMaxGridSize = 1;
    mSizePerMeter = 1.0f / mMaxSize;

    for (float fSize = mMaxSize * 0.5f; fSize > mMinSize; fSize *= 0.5f)
    {
        mMaxGridSize *= 2;
        ++mDepth;
        mNumCells += mMaxGridSize * mMaxGridSize;
    }

    mGrid = new TreeGridStack*[mNumCells];
    memset(mGrid, 0, mNumCells * sizeof(TreeGridStack*));

    mLayerData = new TreeGridLayerData[mDepth];
    mLayerData[0].mSize = mMaxSize;
    mLayerData[0].mGridSize = 1;
    mLayerData[0].mSizePerMeter = 1.0f / mMaxSize;
    mLayerData[0].mStartIndex = 0;
    for (int i = 1; i < mDepth; ++i)
    {
        mLayerData[i].mSize = mLayerData[i - 1].mSize * 0.5f;
        mLayerData[i].mSizePerMeter = 1.0f / mLayerData[i].mSize;
        const int iPrevGridSize = mLayerData[i - 1].mGridSize;
        mLayerData[i].mGridSize = iPrevGridSize * 2;
        mLayerData[i].mStartIndex = mLayerData[i - 1].mStartIndex + iPrevGridSize * iPrevGridSize;
    }
}

TreeGrid::~TreeGrid()
{
    delete[] mGrid;
    delete[] mLayerData;
}

void TreeGrid::Add(TreeGridObject* pObj, const PblVector3& rPos, float fSize)
{
    Add(pObj, rPos, fSize, fSize);
}

void TreeGrid::Add(TreeGridObject* pObj, const PblVector3& rPos, float fSize, float f2dSize)
{
    int iCell = 0;
    int iLevel = 0;
    float fX = (rPos.x - f2dSize * 0.5f - mOffset) * mSizePerMeter;
    float fZ = (rPos.z - f2dSize * 0.5f - mOffset) * mSizePerMeter;
    if (fX > 0.0f && fX < 1.0f && fZ > 0.0f && fZ < 1.0f)
    {
        for (float fCellSize = mMaxSize * 0.5f; fCellSize > f2dSize && fCellSize > mMinSize;
             fCellSize *= 0.5f)
        {
            ++iLevel;
        }

        iCell = mLayerData[iLevel].mStartIndex + (int)(mLayerData[iLevel].mGridSize * fX)
              + mLayerData[iLevel].mGridSize * (int)(mLayerData[iLevel].mGridSize * fZ);
    }

    if (!mGrid[iCell])
    {
        mGrid[iCell] = new TreeGridStack;
    }
    mGrid[iCell] = mGrid[iCell]->AddObject(pObj, rPos, fSize);
    pObj->mTreeGridCellIndex = iCell;
}

void TreeGrid::Remove(TreeGridObject* pObj)
{
    int iCell = pObj->mTreeGridCellIndex;
    mGrid[iCell] = mGrid[iCell]->RemoveObject(pObj);
    pObj->mTreeGridCellIndex = -1;
}

void TreeGrid::Update(TreeGridObject* pObj, const PblVector3& rPos, float fSize)
{
    Update(pObj, rPos, fSize, fSize);
}

void TreeGrid::Update(TreeGridObject* pObj, const PblVector3& rPos, float fSize, float f2dSize)
{
    PblVector3 vPos = rPos;
    Remove(pObj);
    Add(pObj, vPos, fSize, f2dSize);
}

bool TreeGrid::ProcessCell(int iCell, TreeGridCallback pCallback, TreeGridCallbackData* pData,
                           float& fDist)
{
    for (TreeGridStack* pStack = mGrid[iCell]; pStack; pStack = pStack->mNext)
    {
        for (int i = 0; i < pStack->mStackSize; ++i)
        {
            if (!pCallback(pStack->mObject[i], pData, fDist))
            {
                return false;
            }
        }
    }
    return true;
}

bool TreeGrid::ProcessCellRect(int iCell, TreeGridCallback pCallback, TreeGridCallbackData* pData,
                               float& fDist, const PblVector3& rMin, const PblVector3& rMax)
{
    RedStack stack;
    TreeGridObject** ppHits = (TreeGridObject**)stack.Alloc(16 * sizeof(TreeGridObject*));

    int iNumHits = 0;
    for (TreeGridStack* pStack = mGrid[iCell]; pStack; pStack = pStack->mNext)
    {
        for (int i = 0; i < pStack->mStackSize; ++i)
        {
            if ((pStack->mData[0][i] & pData->mData[0])
                && CollisionUtil::CollideSphereAABB(pStack->mSphere[i].GetCenter(),
                                                    pStack->mSphere[i].GetRadius(), rMin, rMax))
            {
                ppHits[iNumHits++] = pStack->mObject[i];
            }
        }
        for (int i = 0; i < iNumHits; ++i)
        {
            R0WarmPut(ppHits[i], 8);
            if (!pCallback(ppHits[i], pData, fDist))
            {
                return false;
            }
        }
        iNumHits = 0;
    }
    return true;
}

bool TreeGrid::ProcessCellRay(int iCell, TreeGridCallback pCallback, TreeGridCallbackData* pData,
                              float& fDist, const PblVector3& rFrom, const PblVector3& rDir,
                              float fLength)
{
    for (TreeGridStack* pStack = mGrid[iCell]; pStack; pStack = pStack->mNext)
    {
        for (int i = 0; i < pStack->mStackSize; ++i)
        {
            if ((pStack->mData[0][i] & pData->mData[0])
                && CollisionUtil::CollideSphereRay(pStack->mSphere[i].GetCenter(),
                                                   pStack->mSphere[i].GetRadius(),
                                                   rFrom, rDir, fLength)
                && !pCallback(pStack->mObject[i], pData, fDist))
            {
                return false;
            }
        }
    }
    return true;
}

bool TreeGrid::ProcessCellSphere(int iCell, TreeGridCallback pCallback, TreeGridCallbackData* pData,
                                 float& fDist, const PblVector3& rCenter, float fRadius)
{
    RedStack stack;
    TreeGridObject** ppHits = (TreeGridObject**)stack.Alloc(16 * sizeof(TreeGridObject*));

    int iNumHits = 0;
    for (TreeGridStack* pStack = mGrid[iCell]; pStack; pStack = pStack->mNext)
    {
        for (int i = 0; i < pStack->mStackSize; ++i)
        {
            if ((pStack->mData[0][i] & pData->mData[0])
                && CollisionUtil::CollideSpheres2(pStack->mSphere[i].GetCenter(),
                                                  pStack->mSphere[i].GetRadius(), rCenter, fRadius))
            {
                ppHits[iNumHits++] = pStack->mObject[i];
            }
        }
        for (int i = 0; i < iNumHits; ++i)
        {
            R0WarmPut(ppHits[i], 8);
            if (!pCallback(ppHits[i], pData, fDist))
            {
                return false;
            }
        }
        iNumHits = 0;
    }
    return true;
}

extern "C" { int g_r0SimFast = 0;   extern int g_r0CpuVerify; unsigned g_r0VfGrid = 0, g_r0VfGridBad = 0; }
#ifdef __ARM_NEON
#include <arm_neon.h>
static inline void R0PldStack(const TreeGridStack* pStack)
{
    const char* p = (const char*)pStack;
    __builtin_prefetch(p);
    __builtin_prefetch(p + 32);
    __builtin_prefetch(p + 64);
    __builtin_prefetch(p + 96);
}

struct R0RectTest
{
    float32x4_t x0, x1, y0, y1, z0, z1;
    R0RectTest(const PblVector3& a, const PblVector3& b)
        : x0(vdupq_n_f32(a.x)), x1(vdupq_n_f32(b.x)), y0(vdupq_n_f32(a.y)), y1(vdupq_n_f32(b.y)),
          z0(vdupq_n_f32(a.z)), z1(vdupq_n_f32(b.z)) {}
    uint32x4_t Outside(const float32x4x4_t& s) const
    {
        const float32x4_t zero = vdupq_n_f32(0.0f);
        float32x4_t dx = vmaxq_f32(vmaxq_f32(vsubq_f32(x0, s.val[0]), vsubq_f32(s.val[0], x1)), zero);
        float32x4_t dy = vmaxq_f32(vmaxq_f32(vsubq_f32(y0, s.val[1]), vsubq_f32(s.val[1], y1)), zero);
        float32x4_t dz = vmaxq_f32(vmaxq_f32(vsubq_f32(z0, s.val[2]), vsubq_f32(s.val[2], z1)), zero);
        float32x4_t d2 = vmlaq_f32(vmlaq_f32(vmulq_f32(dx, dx), dy, dy), dz, dz);
        float32x4_t r2 = vmlaq_n_f32(vdupq_n_f32(0.00001f), vmulq_f32(s.val[3], s.val[3]), 1.001f);
        return vcgtq_f32(d2, r2);
    }
};

struct R0SphereTest
{
    float32x4_t x, y, z, r;
    R0SphereTest(const PblVector3& c, float f)
        : x(vdupq_n_f32(c.x)), y(vdupq_n_f32(c.y)), z(vdupq_n_f32(c.z)), r(vdupq_n_f32(f)) {}
    uint32x4_t Outside(const float32x4x4_t& s) const
    {
        float32x4_t dx = vsubq_f32(x, s.val[0]), dy = vsubq_f32(y, s.val[1]), dz = vsubq_f32(z, s.val[2]);
        float32x4_t d2 = vmlaq_f32(vmlaq_f32(vmulq_f32(dx, dx), dy, dy), dz, dz);
        float32x4_t rr = vaddq_f32(r, s.val[3]);
        return vcgtq_f32(d2, vmlaq_n_f32(vdupq_n_f32(0.00001f), vmulq_f32(rr, rr), 1.001f));
    }
};

struct R0RayTest
{
    float32x4_t x, y, z, dx, dy, dz, len;
    R0RayTest(const PblVector3& a, const PblVector3& d, float f)
        : x(vdupq_n_f32(a.x)), y(vdupq_n_f32(a.y)), z(vdupq_n_f32(a.z)), dx(vdupq_n_f32(d.x)), dy(vdupq_n_f32(d.y)),
          dz(vdupq_n_f32(d.z)), len(vdupq_n_f32(f * 1.0001f + 0.01f)) {}
    uint32x4_t Outside(const float32x4x4_t& s) const
    {
        float32x4_t ox = vsubq_f32(s.val[0], x), oy = vsubq_f32(s.val[1], y), oz = vsubq_f32(s.val[2], z);
        float32x4_t d2 = vmlaq_f32(vmlaq_f32(vmulq_f32(ox, ox), oy, oy), oz, oz);
        float32x4_t pr = vmlaq_f32(vmlaq_f32(vmulq_f32(ox, dx), oy, dy), oz, dz);
        float32x4_t p2 = vmulq_f32(pr, pr);
        float32x4_t tiny = vdupq_n_f32(0.0001f);

        float32x4_t r2 = vmlaq_n_f32(vmlaq_n_f32(tiny, vmulq_f32(s.val[3], s.val[3]), 1.001f), vaddq_f32(d2, p2), 0.00001f);
        uint32x4_t side = vcgtq_f32(vsubq_f32(d2, p2), r2);
        uint32x4_t out = vcgtq_f32(d2, r2);
        uint32x4_t back = vandq_u32(vcltq_f32(pr, vdupq_n_f32(0.0f)), vcgtq_f32(p2, vmlaq_n_f32(tiny, d2, 0.000001f)));
        uint32x4_t far_ = vcgtq_f32(vsubq_f32(pr, vabsq_f32(s.val[3])), vmlaq_n_f32(len, vabsq_f32(pr), 0.003f));
        return vorrq_u32(side, vandq_u32(out, vorrq_u32(back, far_)));
    }
};

template <class T>
static inline unsigned R0StackMask(const TreeGridStack* pStack, int iFilter, const T& rTest)
{
    const int n = pStack->mStackSize;
    const int32x4_t filter = vdupq_n_s32(iFilter);
    static const uint16_t aBits[4] = { 1, 2, 4, 8 };
    const uint16x4_t bits = vld1_u16(aBits);
    uint16x4_t acc = vdup_n_u16(0);

    for (int i = 0; i < n; i += 4)
    {
        const float* pS = (const float*)&pStack->mSphere[i];
        if (i + 4 < n) __builtin_prefetch(pS + 24);
        uint32x4_t want = vtstq_s32(vld1q_s32(&pStack->mData[0][i]), filter);
        uint16x4_t in = vmovn_u32(vbicq_u32(want, rTest.Outside(vld4q_f32(pS))));
        acc = vorr_u16(acc, vshl_u16(vand_u16(in, bits), vdup_n_s16((short)i)));
    }
    acc = vpadd_u16(acc, acc);
    acc = vpadd_u16(acc, acc);
    return vget_lane_u16(acc, 0) & ((1u << n) - 1u);
}

static inline bool R0Exact(const R0RectTest&, const PblSphere& s, const PblVector3& a, const PblVector3& b, float)
{
    return CollisionUtil::CollideSphereAABB(s.GetCenter(), s.GetRadius(), a, b);
}
static inline bool R0Exact(const R0SphereTest&, const PblSphere& s, const PblVector3& a, const PblVector3&, float f)
{
    return CollisionUtil::CollideSpheres2(s.GetCenter(), s.GetRadius(), a, f);
}
static inline bool R0Exact(const R0RayTest&, const PblSphere& s, const PblVector3& a, const PblVector3& b, float f)
{
    return CollisionUtil::CollideSphereRay(s.GetCenter(), s.GetRadius(), a, b, f);
}

template <class T>
static bool R0Cell(TreeGridStack* pStack, TreeGridCallback pCallback, TreeGridCallbackData* pData, float& fDist,
                   const T& rTest, const PblVector3& a, const PblVector3& b, float f)
{
    for (; pStack; pStack = pStack->mNext)
    {
        if (pStack->mNext) R0PldStack(pStack->mNext);
        unsigned uMask = R0StackMask(pStack, pData->mData[0], rTest);
        if (__builtin_expect(g_r0CpuVerify, 0))
        {
            for (int i = 0; i < pStack->mStackSize; ++i)
            {
                ++g_r0VfGrid;
                if (!(uMask & (1u << i)) && (pStack->mData[0][i] & pData->mData[0]) && R0Exact(rTest, pStack->mSphere[i], a, b, f)) ++g_r0VfGridBad;
            }
        }
        TreeGridObject* apHits[16];
        int iNumHits = 0;
        while (uMask)
        {
            const int i = __builtin_ctz(uMask);
            __builtin_prefetch(pStack->mObject[i]);
            __builtin_prefetch(&((const CollisionObject*)pStack->mObject[i])->mAABB);
            uMask &= uMask - 1;
            if (R0Exact(rTest, pStack->mSphere[i], a, b, f)) apHits[iNumHits++] = pStack->mObject[i];
        }
        for (int i = 0; i < iNumHits; ++i)
        {
            if (!pCallback(apHits[i], pData, fDist)) return false;
        }
    }
    return true;
}

template <class T>
static void R0Walk(TreeGrid* g, const T& rTest, TreeGridCallback pCallback, TreeGridCallbackData* pData,
                   const PblVector3& a, const PblVector3& b, float f, float fMinX, float fMinZ, float fMaxX, float fMaxZ)
{
    float fDist = 1e11f;
    TreeGridStack** const ppGrid = g->mGrid;
    for (int i = 0; i < 5; ++i) if (ppGrid[i]) R0PldStack(ppGrid[i]);
    for (int i = 0; i < 5; ++i)
    {
        if (ppGrid[i] && !R0Cell(ppGrid[i], pCallback, pData, fDist, rTest, a, b, f)) return;
    }
    fMaxX = (fMaxX - g->mOffset) * g->mSizePerMeter;
    if (fMaxX < 0.0f) return;
    fMaxZ = (fMaxZ - g->mOffset) * g->mSizePerMeter;
    if (fMaxZ < 0.0f) return;
    fMinX = (fMinX - g->mOffset) * g->mSizePerMeter;
    if (fMinX >= 1.0f) return;
    fMinZ = (fMinZ - g->mOffset) * g->mSizePerMeter;
    if (fMinZ >= 1.0f) return;

    int iGridSize = g->mMaxGridSize;
    int iMinX = fMinX > 0.0f ? (int)(iGridSize * fMinX) : 0;
    int iMinZ = fMinZ > 0.0f ? (int)(iGridSize * fMinZ) : 0;
    int iMaxX = fMaxX < 1.0f ? (int)(iGridSize * fMaxX) : iGridSize - 1;
    int iMaxZ = fMaxZ < 1.0f ? (int)(iGridSize * fMaxZ) : iGridSize - 1;
    int iStartIndex = g->mNumCells - iGridSize * iGridSize;
    while (iGridSize > 2)
    {
        const int iX0 = iMinX - 1 > 0 ? iMinX - 1 : 0;
        const int iZ0 = iMinZ - 1 > 0 ? iMinZ - 1 : 0;
        for (int z = iZ0; z <= iMaxZ; ++z)
        {
            TreeGridStack** const ppRow = ppGrid + iStartIndex + iGridSize * z;
            for (int x = iX0; x <= iMaxX; ++x) if (ppRow[x]) R0PldStack(ppRow[x]);
            for (int x = iX0; x <= iMaxX; ++x)
            {
                if (ppRow[x] && !R0Cell(ppRow[x], pCallback, pData, fDist, rTest, a, b, f)) return;
            }
        }
        iMinX >>= 1;
        iMinZ >>= 1;
        iMaxX >>= 1;
        iMaxZ >>= 1;
        iGridSize >>= 1;
        iStartIndex -= iGridSize * iGridSize;
    }
}
#endif

void TreeGrid::CallbackOnRect(const PblVector3& rMin, const PblVector3& rMax,
                              TreeGridCallback pCallback, TreeGridCallbackData* pData)
{
#ifdef __ARM_NEON
    if (g_r0SimFast)
    {
        R0Walk(this, R0RectTest(rMin, rMax), pCallback, pData, rMin, rMax, 0.0f, rMin.x, rMin.z, rMax.x, rMax.z);
        return;
    }
#endif
    float fDist = 1e11f;
    for (int i = 0; i < 5; ++i)
    {
        if (!ProcessCellRect(i, pCallback, pData, fDist, rMin, rMax))
        {
            return;
        }
    }

    float fMaxX = (rMax.x - mOffset) * mSizePerMeter;
    if (fMaxX < 0.0f)
    {
        return;
    }
    float fMaxZ = (rMax.z - mOffset) * mSizePerMeter;
    if (fMaxZ < 0.0f)
    {
        return;
    }
    float fMinX = (rMin.x - mOffset) * mSizePerMeter;
    if (fMinX >= 1.0f)
    {
        return;
    }
    float fMinZ = (rMin.z - mOffset) * mSizePerMeter;
    if (fMinZ >= 1.0f)
    {
        return;
    }

    int iMinX = fMinX > 0.0f ? (int)(mMaxGridSize * fMinX) : 0;
    int iMinZ = fMinZ > 0.0f ? (int)(mMaxGridSize * fMinZ) : 0;
    int iGridSize = mMaxGridSize;
    int iMaxX = fMaxX < 1.0f ? (int)(iGridSize * fMaxX) : iGridSize - 1;
    int iMaxZ = fMaxZ < 1.0f ? (int)(iGridSize * fMaxZ) : iGridSize - 1;
    int iStartIndex = mNumCells - iGridSize * iGridSize;

    while (iGridSize > 2)
    {
        int iX0 = iMinX - 1 > 0 ? iMinX - 1 : 0;
        int iZ0 = iMinZ - 1 > 0 ? iMinZ - 1 : 0;
        int iCell = iStartIndex + iX0 + iGridSize * iZ0;
        for (int z = iZ0; z <= iMaxZ; ++z)
        {
            for (int x = iX0; x <= iMaxX; ++x, ++iCell)
            {
                if (mGrid[iCell] && !ProcessCellRect(iCell, pCallback, pData, fDist, rMin, rMax))
                {
                    return;
                }
            }
            iCell += iGridSize - (iMaxX - iX0 + 1);
        }

        iMinX >>= 1;
        iMinZ >>= 1;
        iMaxX >>= 1;
        iMaxZ >>= 1;
        iGridSize >>= 1;
        iStartIndex -= iGridSize * iGridSize;
    }
}

void TreeGrid::CallbackOnLazyRay(const PblVector3& rFrom, const PblVector3& rTo,
                                 TreeGridCallback pCallback, TreeGridCallbackData* pData)
{
    float fMinX, fMaxX, fMinZ, fMaxZ;
    if (rTo.x > rFrom.x)
    {
        fMinX = rFrom.x;
        fMaxX = rTo.x;
    }
    else
    {
        fMinX = rTo.x;
        fMaxX = rFrom.x;
    }
    if (rTo.z > rFrom.z)
    {
        fMinZ = rFrom.z;
        fMaxZ = rTo.z;
    }
    else
    {
        fMinZ = rTo.z;
        fMaxZ = rFrom.z;
    }

    PblVector3 vDir = rTo - rFrom;
    float fLength = Length(vDir);
    vDir = Normalize(vDir);

#ifdef __ARM_NEON
    if (g_r0SimFast)
    {
        R0Walk(this, R0RayTest(rFrom, vDir, fLength), pCallback, pData, rFrom, vDir, fLength, fMinX, fMinZ, fMaxX, fMaxZ);
        return;
    }
#endif
    float fDist = 1e11f;
    for (int i = 0; i < 5; ++i)
    {
        if (!ProcessCellRay(i, pCallback, pData, fDist, rFrom, vDir, fLength))
        {
            return;
        }
    }

    fMaxX = (fMaxX - mOffset) * mSizePerMeter;
    if (fMaxX < 0.0f)
    {
        return;
    }
    fMaxZ = (fMaxZ - mOffset) * mSizePerMeter;
    if (fMaxZ < 0.0f)
    {
        return;
    }
    fMinX = (fMinX - mOffset) * mSizePerMeter;
    if (fMinX >= 1.0f)
    {
        return;
    }
    fMinZ = (fMinZ - mOffset) * mSizePerMeter;
    if (fMinZ >= 1.0f)
    {
        return;
    }

    int iMinX = fMinX > 0.0f ? (int)(mMaxGridSize * fMinX) : 0;
    int iMinZ = fMinZ > 0.0f ? (int)(mMaxGridSize * fMinZ) : 0;
    int iGridSize = mMaxGridSize;
    int iMaxX = fMaxX < 1.0f ? (int)(iGridSize * fMaxX) : iGridSize - 1;
    int iMaxZ = fMaxZ < 1.0f ? (int)(iGridSize * fMaxZ) : iGridSize - 1;
    int iStartIndex = mNumCells - iGridSize * iGridSize;

    while (iGridSize > 2)
    {
        int iX0 = Max(iMinX - 1, 0);
        int iZ0 = Max(iMinZ - 1, 0);
        int iCell = iStartIndex + iX0 + iGridSize * iZ0;
        for (int z = iZ0; z <= iMaxZ; ++z)
        {
            for (int x = iX0; x <= iMaxX; ++x, ++iCell)
            {
                if (mGrid[iCell] && !ProcessCellRay(iCell, pCallback, pData, fDist, rFrom, vDir, fLength))
                {
                    return;
                }
            }
            iCell += iGridSize - (iMaxX - iX0 + 1);
        }

        iMinX >>= 1;
        iMinZ >>= 1;
        iMaxX >>= 1;
        iMaxZ >>= 1;
        iGridSize >>= 1;
        iStartIndex -= iGridSize * iGridSize;
    }
}

void TreeGrid::CallbackOnSphere(const PblVector3& rCenter, float fRadius,
                                TreeGridCallback pCallback, TreeGridCallbackData* pData)
{
#ifdef __ARM_NEON
    if (g_r0SimFast)
    {
        const PblVector3 vR(fRadius, fRadius, fRadius);
        const PblVector3 vHi = rCenter + vR;
        const PblVector3 vLo = rCenter - vR;
        R0Walk(this, R0SphereTest(rCenter, fRadius), pCallback, pData, rCenter, rCenter, fRadius, vLo.x, vLo.z, vHi.x, vHi.z);
        return;
    }
#endif
    float fDist = 1e11f;
    for (int i = 0; i < 5; ++i)
    {
        if (!ProcessCellSphere(i, pCallback, pData, fDist, rCenter, fRadius))
        {
            return;
        }
    }

    PblVector3 vRadius(fRadius, fRadius, fRadius);
    PblVector3 aMaxPos = rCenter + vRadius;
    PblVector3 aMinPos = rCenter - vRadius;
    float fMaxX = (aMaxPos.x - mOffset) * mSizePerMeter;
    if (fMaxX < 0.0f)
    {
        return;
    }
    float fMaxZ = (aMaxPos.z - mOffset) * mSizePerMeter;
    if (fMaxZ < 0.0f)
    {
        return;
    }
    float fMinX = (aMinPos.x - mOffset) * mSizePerMeter;
    if (fMinX >= 1.0f)
    {
        return;
    }
    float fMinZ = (aMinPos.z - mOffset) * mSizePerMeter;
    if (fMinZ >= 1.0f)
    {
        return;
    }

    int iMinX = fMinX > 0.0f ? (int)(mMaxGridSize * fMinX) : 0;
    int iMinZ = fMinZ > 0.0f ? (int)(mMaxGridSize * fMinZ) : 0;
    int iGridSize = mMaxGridSize;
    int iMaxX = fMaxX < 1.0f ? (int)(iGridSize * fMaxX) : iGridSize - 1;
    int iMaxZ = fMaxZ < 1.0f ? (int)(iGridSize * fMaxZ) : iGridSize - 1;
    int iStartIndex = mNumCells - iGridSize * iGridSize;

    while (iGridSize > 2)
    {
        int iX0 = Max(iMinX - 1, 0);
        int iZ0 = Max(iMinZ - 1, 0);
        int iCell = iStartIndex + iX0 + iGridSize * iZ0;
        for (int z = iZ0; z <= iMaxZ; ++z)
        {
            for (int x = iX0; x <= iMaxX; ++x, ++iCell)
            {
                if (mGrid[iCell] && !ProcessCellSphere(iCell, pCallback, pData, fDist, rCenter, fRadius))
                {
                    return;
                }
            }
            iCell += iGridSize - (iMaxX - iX0 + 1);
        }

        iMinX >>= 1;
        iMinZ >>= 1;
        iMaxX >>= 1;
        iMaxZ >>= 1;
        iGridSize >>= 1;
        iStartIndex -= iGridSize * iGridSize;
    }
}

bool TreeGrid::ProcessNeighborhood(int iX, int iZ, int iGridSize, int iStartIndex, int* piExtents,
                                   TreeGridCallback pCallback, TreeGridCallbackData* pData,
                                   float& fDist, bool bFull)
{

    static int sLastX;

    static int sLastZ;

    if (bFull)
    {
        int iMinX = iX + piExtents[0] - 1 > 0 ? iX + piExtents[0] - 1 : 0;
        int iMinZ = iZ - 1 + piExtents[2] > 0 ? iZ - 1 + piExtents[2] : 0;
        int iMaxX = iX + piExtents[1] < iGridSize - 1 ? iX + piExtents[1] : iGridSize - 1;
        int iMaxZ = iZ + piExtents[3] < iGridSize - 1 ? iZ + piExtents[3] : iGridSize - 1;
        int iCell = iStartIndex + iMinX + iGridSize * iMinZ;
        for (int z = iMinZ; z <= iMaxZ; ++z)
        {
            for (int x = iMinX; x <= iMaxX; ++x, ++iCell)
            {
                if (!ProcessCell(iCell, pCallback, pData, fDist))
                {
                    return false;
                }
            }
            iCell += iGridSize - (iMaxX - iMinX + 1);
        }
    }
    else if (sLastX != iX)
    {

        int x = iX + piExtents[iX >= sLastX ? 1 : 0];
        if (iX < sLastX)
        {
            --x;
        }
        if (x >= 0 && x <= iGridSize - 1)
        {
            int iMinZ = iZ - 1 + piExtents[2] > 0 ? iZ - 1 + piExtents[2] : 0;
            int iMaxZ = iZ + piExtents[3] < iGridSize - 1 ? iZ + piExtents[3] : iGridSize - 1;
            int iCell = iStartIndex + x + iGridSize * iMinZ;
            for (int z = iMinZ; z <= iMaxZ; ++z, iCell += iGridSize)
            {
                if (!ProcessCell(iCell, pCallback, pData, fDist))
                {
                    return false;
                }
            }
        }
    }
    else
    {

        int z = iZ + piExtents[iZ >= sLastZ ? 3 : 2];
        if (iZ < sLastZ)
        {
            --z;
        }
        if (z >= 0 && z <= iGridSize - 1)
        {
            int iMinX = iX - 1 + piExtents[0] > 0 ? iX - 1 + piExtents[0] : 0;
            int iMaxX = iX + piExtents[1] < iGridSize - 1 ? iX + piExtents[1] : iGridSize - 1;
            int iCell = iStartIndex + iMinX + iGridSize * z;
            for (int x = iMinX; x <= iMaxX; ++x, ++iCell)
            {
                if (!ProcessCell(iCell, pCallback, pData, fDist))
                {
                    return false;
                }
            }
        }
    }

    sLastX = iX;
    sLastZ = iZ;
    return true;
}

void TreeGrid::_CallbackOnRay(const PblVector3& rFrom, const PblVector3& rTo, int* piExtents,
                              TreeGridCallback pCallback, TreeGridCallbackData* pData)
{
    float fDist = 1e11f;
    if (!ProcessCell(0, pCallback, pData, fDist))
    {
        return;
    }

    float fStartX = rFrom.x;
    float fStartZ = rFrom.z;
    float fEndX = rTo.x;
    float fEndZ = rTo.z;
    if (floorf(fStartX) == fStartX)
    {
        fStartX += EPSILON;
    }
    if (floorf(fStartZ) == fStartZ)
    {
        fStartZ += EPSILON;
    }
    if (floorf(fEndX) == fEndX)
    {
        fEndX += EPSILON;
    }
    if (floorf(fEndZ) == fEndZ)
    {
        fEndZ += EPSILON;
    }

    int iGridSize = mMaxGridSize;
    fStartZ = (fStartZ - mOffset) * mSizePerMeter * iGridSize;
    fStartX = (fStartX - mOffset) * mSizePerMeter * iGridSize;
    fEndX = (fEndX - mOffset) * mSizePerMeter * iGridSize;
    fEndZ = (fEndZ - mOffset) * mSizePerMeter * iGridSize;

    int iX = (int)floorf(fStartX);
    int iZ = (int)floorf(fStartZ);
    int iEndX = (int)floorf(fEndX);
    int iEndZ = (int)floorf(fEndZ);
    int iStepX = 1;
    int iStepZ = 1;
    float fDeltaX = 0.0f;
    float fDeltaZ = 0.0f;
    float fCellSize = 1.0f;
    if (iX != iEndX || iZ != iEndZ)
    {
        fCellSize = mMaxSize / iGridSize;
        iStepX = 2 * (fEndX > fStartX) - 1;
        iStepZ = 2 * (fEndZ > fStartZ) - 1;
        float fDX = fEndX - fStartX;
        float fDZ = fEndZ - fStartZ;
        float fLength = sqrtf(fDX * fDX + fDZ * fDZ);
        if (fDist > fCellSize * fLength)
        {
            fDist = fCellSize * fLength;
        }
        fDeltaX = fLength / fabsf(fDX);
        fDeltaZ = fLength / fabsf(fDZ);
    }

    int iStartIndex = mNumCells - iGridSize * iGridSize;
    if (iGridSize <= 1)
    {
        return;
    }

    do
    {
        int x = iX;
        int z = iZ;
        if (iX == iEndX)
        {
            if (!ProcessNeighborhood(iX, iZ, iGridSize, iStartIndex, piExtents, pCallback, pData,
                                     fDist, true))
            {
                return;
            }
            while (z != iEndZ)
            {
                z += iStepZ;
                if (!ProcessNeighborhood(iX, z, iGridSize, iStartIndex, piExtents, pCallback, pData,
                                         fDist, false))
                {
                    return;
                }
            }
        }
        else if (iZ == iEndZ)
        {
            if (!ProcessNeighborhood(iX, iZ, iGridSize, iStartIndex, piExtents, pCallback, pData,
                                     fDist, true))
            {
                return;
            }
            while (x != iEndX)
            {
                x += iStepX;
                if (!ProcessNeighborhood(x, iZ, iGridSize, iStartIndex, piExtents, pCallback, pData,
                                         fDist, false))
                {
                    return;
                }
            }
        }
        else
        {
            float fNextX = fabsf((fEndX > fStartX ? ceilf(fStartX) : floorf(fStartX)) - fStartX)
                         * fDeltaX;
            float fNextZ = fabsf((fEndZ > fStartZ ? ceilf(fStartZ) : floorf(fStartZ)) - fStartZ)
                         * fDeltaZ;
            if (!ProcessNeighborhood(iX, iZ, iGridSize, iStartIndex, piExtents, pCallback, pData,
                                     fDist, true))
            {
                return;
            }
            while (x != iEndX || z != iEndZ)
            {
                if (!(fDist > (fNextX - fDeltaX) * fCellSize || fDist > (fNextZ - fDeltaZ) * fCellSize))
                {
                    break;
                }
                if (fNextZ > fNextX)
                {
                    x += iStepX;
                    fNextX += fDeltaX;
                }
                else
                {
                    z += iStepZ;
                    fNextZ += fDeltaZ;
                }
                if (!ProcessNeighborhood(x, z, iGridSize, iStartIndex, piExtents, pCallback, pData,
                                         fDist, false))
                {
                    return;
                }
            }
        }

        fCellSize *= 2.0f;
        iX >>= 1;
        iZ >>= 1;
        iEndX >>= 1;
        iEndZ >>= 1;
        iGridSize >>= 1;
        fStartZ *= 0.5f;
        fStartX *= 0.5f;
        fEndX *= 0.5f;
        fEndZ *= 0.5f;
        iStartIndex -= iGridSize * iGridSize;
        if (piExtents[1])
        {
            piExtents[1] = (piExtents[1] + 1) / 2;
        }
        if (piExtents[3])
        {
            piExtents[3] = (piExtents[3] + 1) / 2;
        }
        if (piExtents[0])
        {
            piExtents[0] = (piExtents[0] - 1) / 2;
        }
        if (piExtents[2])
        {
            piExtents[2] = (piExtents[2] - 1) / 2;
        }
    } while (iGridSize > 1);
}

void TreeGrid::CallbackOnRay(const PblVector3& rFrom, const PblVector3& rTo,
                             TreeGridCallback pCallback, TreeGridCallbackData* pData)
{
    int aiExtents[4] = { 0, 0, 0, 0 };
    _CallbackOnRay(rFrom, rTo, aiExtents, pCallback, pData);
}

void TreeGrid::CallbackOnFatRay(const PblVector3& rFrom, const PblVector3& rTo, float fRadius,
                                TreeGridCallback pCallback, TreeGridCallbackData* pData)
{
    int aiExtents[4] = { 0, 0, 0, 0 };
    PblVector3 vHalf;
    {
        PblVector3 vDir = rTo - rFrom;
        PblVector3 vNormal;
        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vNormal), reinterpret_cast<const D3DXVECTOR3*>(&vDir));
        vHalf = vNormal * fRadius * 0.5f;
    }
    PblVector3 vSide(vHalf.z, 0.0f, -vHalf.x);
    PblVector3 vFrom = rFrom + (-vHalf - vSide);
    PblVector3 vTo = rTo + (vHalf - vSide);

    float fCellSize = mMaxSize / mMaxGridSize;
    int iSideX = (int)(vSide.x * 2.0f / fCellSize);
    if (iSideX < 0)
    {
        aiExtents[0] = iSideX;
    }
    else
    {
        aiExtents[1] = iSideX;
    }
    int iSideZ = (int)(vSide.z * 2.0f / fCellSize);
    if (iSideZ < 0)
    {
        aiExtents[2] = iSideZ;
    }
    else
    {
        aiExtents[3] = iSideZ;
    }

    _CallbackOnRay(vFrom, vTo, aiExtents, pCallback, pData);
}

TreeGridStack* TreeGridStack::AddObject(TreeGridObject* pObj, const PblVector3& rPos, float fSize)
{
    TreeGridStack* pStack = this;
    if (mStackSize == MAX_TREEGRID_STACKS)
    {
        pStack = new TreeGridStack;
        pStack->mNext = this;
    }

    pObj->mStackPtr = pStack;
    pObj->mStackIdx = pStack->mStackSize;
    pStack->mObject[pStack->mStackSize] = pObj;
    pStack->mSphere[pStack->mStackSize].SetCenter(rPos);
    pStack->mSphere[pStack->mStackSize].SetRadius(fSize * 0.5f);
    pStack->mData[0][pStack->mStackSize] = pObj->mData[0];
    ++pStack->mStackSize;
    return pStack;
}

TreeGridStack* TreeGridStack::RemoveObject(TreeGridObject* pObj)
{
    TreeGridStack* pStack = pObj->mStackPtr;
    int iIdx = pObj->mStackIdx;
    pObj->mCollisionSphere = pStack->mSphere[iIdx];
    pObj->mData[0] = pStack->mData[0][iIdx];
    pObj->mStackPtr = 0;
    pObj->mStackIdx = -1;

    TreeGridObject* pLast = mObject[mStackSize - 1];
    if (pStack->mObject[iIdx] != pLast)
    {
        pStack->mObject[iIdx] = pLast;
        pStack->mSphere[iIdx] = mSphere[mStackSize - 1];
        pStack->mData[0][iIdx] = mData[0][mStackSize - 1];
        pStack->mObject[iIdx]->mStackPtr = pStack;
        pStack->mObject[iIdx]->mStackIdx = iIdx;
    }

    if (--mStackSize == 0)
    {
        TreeGridStack* pNext = mNext;
        delete this;
        return pNext;
    }
    return this;
}

void TreeGridCache::CallbackOnRect(TreeGrid* pTreeGrid, const PblVector3& rMin, const PblVector3& rMax, TreeGridCallback pCallback, TreeGridCallbackData* pData)
{
    pTreeGrid->CallbackOnRect(rMin, rMax, pCallback, pData);
}

void TreeGridCache::CallbackOnLazyRay(TreeGrid* pTreeGrid, const PblVector3& rFrom, const PblVector3& rTo, TreeGridCallback pCallback, TreeGridCallbackData* pData)
{
    pTreeGrid->CallbackOnLazyRay(rFrom, rTo, pCallback, pData);
}

void TreeGridCache::CallbackOnSphere(TreeGrid* pTreeGrid, const PblVector3& rCenter, float fRadius, TreeGridCallback pCallback, TreeGridCallbackData* pData)
{
    pTreeGrid->CallbackOnSphere(rCenter, fRadius, pCallback, pData);
}
