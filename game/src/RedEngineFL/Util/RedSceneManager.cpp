extern "C" { void R0PopRec(const void*, float, float, float, float, int, int, float); void R0PopFrame(float, float, float, float, float, float); }
extern "C" { extern int g_r0PopLog; extern unsigned g_popFarPass, g_popFarPush, g_popFarNoLow, g_popFarFull, g_popNearToFar, g_popFarDrawn, g_popFarCand, g_popLodSkip[8], g_popLodDraw[8]; }
#include "stage4_prof.h"
#ifdef STAGE4_PROF
extern "C" { unsigned R0ThreadProfNow(void); void R0ThreadProfAdd(const void* pTable, unsigned uUs); }
#endif
extern "C" void R0SetWhere(const char* s);
extern "C" int R0TraceOn();
static int s_s5ObjThisCall = 0;
extern "C" void Stage2Log(const char* fmt, ...);
#include <d3dx9math.h>
#include <float.h>
#include <math.h>

#include "RedSceneManager.h"
#include "RedSceneObject.h"
#include "RedLodManager.h"

#include "RedEngineFL/Portals/Portal.h"
#include "ext/Allocator.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Application/pc/pcRedDebug.h"
#include "Battlefront2/Source/Battlefront2Lod.h"
#include "PebbleFL/Common/PblMath.h"

#include "ext/Globals.h"

namespace FLRenderer
{
bool GetFadeAdjustWithZoom();
float GetNearSceneFadeStart();
float GetFarSceneRange();
float GetNearSceneFadeEnd();
}

RedSceneManager* RedSceneManager::sInstance;

void RedSceneManager::_Init()
{
    geo::UnitTest();
    util::Globals::GetInstance();
    pvs::IManager::GetInstance();
}

template bool util::BaseArray<int*,
    util::TypedArrayAllocator<int*, util::SingletonAllocator<util::DefaultStaticAllocator> > >::Reserve_(int, bool);

template bool util::BaseArray<unsigned int,
    util::TypedArrayAllocator<unsigned int, util::SingletonAllocator<util::DefaultStaticAllocator> > >::Reserve_(int, bool);

template bool util::BaseArray<char const*,
    util::TypedArrayAllocator<char const*, util::SingletonAllocator<util::DefaultStaticAllocator> > >::Reserve_(int, bool);

template bool util::Vector<int*, util::BaseArray<int*,
    util::TypedArrayAllocator<int*, util::SingletonAllocator<util::DefaultStaticAllocator> > > >::SetSize_(int, bool);

template bool util::Vector<unsigned int, util::BaseArray<unsigned int,
    util::TypedArrayAllocator<unsigned int, util::SingletonAllocator<util::DefaultStaticAllocator> > > >::SetSize_(int, bool);

template bool util::Vector<char const*, util::BaseArray<char const*,
    util::TypedArrayAllocator<char const*, util::SingletonAllocator<util::DefaultStaticAllocator> > > >::SetSize_(int, bool);

template unsigned int util::HashTable_<int*, char const*, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::FindIndex_(unsigned int) const;

template util::BaseArray<unsigned int,
    util::TypedArrayAllocator<unsigned int, util::SingletonAllocator<util::DefaultStaticAllocator> > >::~BaseArray();

template util::BaseArray<int*,
    util::TypedArrayAllocator<int*, util::SingletonAllocator<util::DefaultStaticAllocator> > >::~BaseArray();

template util::BaseArray<char const*,
    util::TypedArrayAllocator<char const*, util::SingletonAllocator<util::DefaultStaticAllocator> > >::~BaseArray();

template int*& util::HashTable_<int*, char const*, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::Get(char const* const&);

template int& util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >::GetInt(char const*);

template void util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::Reallocate(int);

int gRenderCount;

int gClippedCount;

int gCullingCount;

int gObjCullingCount;

PblHeap<RedSceneObject*, float>* sFarSceneObjects;

void RedSceneManager::_Cleanup()
{
    sFarSceneObjects = 0;
    mScene.Cleanup();
    mDoScene = true;
    pvs::IManager::ClearInstance();
    util::ResetMemory_();
}

float g_fCameraNear;

float g_fCameraFar;

float g_fCameraTanHalfFOVX;

float g_fCameraTanHalfFOVY;

float g_fCameraCosHalfFOVX;

float g_fCameraCosHalfFOVY;

static RedSceneCamera sRedSceneCamera;

static int sMaxNumFarObjects = 256;

static bool sDrawFullyVisibleBoxes;

static bool sQueueTransparentLodSegments = true;

void SetupMinMaxIndex(const PblVector3& v, int& iMin, int& iMax);
void SetupPlanes(const PblMatrix& m, float fNear, float fWidth, float fHeight,
                 PblVector3* pPlanes, int* pMinIndex, int* pMaxIndex);

bool RenderObject(RedSceneObject* pObject, unsigned int uiFlags, int iClip);

PblVector3 GetCornerFromIndex(const PblVector3& v, int i);

RedScene::RedScene()
{
    mObject = 0;
}

RedSceneManager::RedSceneManager()
{
    sInstance = this;
    mDoScene = true;
    mTransparentObjects = new PblHeap<RedSceneObject*, float>(1024, FLT_MAX, 0);
    mTransparentPhase = false;
    mState = 0;
}

RedScene::~RedScene()
{
}

void RedScene::Add(RedSceneObject* pObject)
{
    mStaticWorldBox.Add(pObject);
}

void RedSceneAABox::Add(RedSceneObject* pObject)
{
    if (mChild && mChild->IsInside(pObject))
    {
        mChild->Add(pObject);
        return;
    }
    if (mSibling && mSibling->IsInside(pObject))
    {
        mSibling->Add(pObject);
        return;
    }
    if (pObject->mSceneAABox != this)
    {
        if (pObject->mSceneAABox)
        {
            pObject->mSceneAABox->Remove(pObject);
        }
        pObject->mNextSceneObject = mObjects;
        if (mObjects)
        {
            mObjects->mPrevSceneObject = pObject;
        }
        pObject->mPrevSceneObject = 0;
        mObjects = pObject;
        pObject->mSceneAABox = this;
    }
}

void RedSceneAABox::AddSibling(RedSceneAABox* pBox)
{
    if (mSibling)
    {
        mSibling->AddSibling(pBox);
    }
    else
    {
        mSibling = pBox;
    }
    pBox->mParent = mParent;
}

void RedSceneManager::AddTransparentObject(RedSceneObject* pObject)
{
    const PblMatrix& m = RedRenderer::GetCamera()->GetMatrix();
    float fDist = DotProduct(m.GetZAxis(), m.GetTranslation() - pObject->GetRenderPos()) - pObject->_Sphere.w;
    sInstance->_AddTransparentObject(pObject, fDist);
}

static inline __attribute__((always_inline)) PblVector3 R0Corner(const PblVector3& v, int i)
{
    return PblVector3((i & 1) ? v.x : -v.x, (i >= 4) ? -v.y : v.y, (i & 2) ? -v.z : v.z);
}

int RedSceneCamera::ClassifyAABB(unsigned int uiFlags, const PblVector3& vPos,
                                 const PblVector3& vSize, int iMask)
{

    static int sPlaneBit[4] = { 4, 8, 16, 32 };

    float dx = vPos.x - mPosition.x;
    float dy = vPos.y - mPosition.y;
    float dz = vPos.z - mPosition.z;
    const PblVector3 vDelta(dx, dy, dz);
    float fNear, fFar, fWidth, fHeight;
    RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);

    if (!(iMask & 1) || !(iMask & 2))
    {
        PblVector3 c = R0Corner(vSize, mFrontMaxIndex) + vDelta;
        float fMax = mFront.y * c.y + mFront.x * c.x + mFront.z * c.z;
        if (mNearPlane > fMax)
        {
            return -1;
        }
        c = R0Corner(vSize, mFrontMinIndex) + vDelta;
        float fMin = mFront.y * c.y + c.x * mFront.x + mFront.z * c.z;
        if (fMin > mFarPlane)
        {
            return -1;
        }
        if (fMin > mNearPlane)
        {
            if (!(uiFlags & 0x40000))
            {
                iMask |= 1;
            }
            else if (fNear > fMin)
            {
                iMask |= 1;
            }
            else
            {
                fFar = 0;
            }
        }
        if (mFarPlane > fMax)
        {
            iMask |= 2;
        }
    }

    for (int i = 0; i < 4; ++i)
    {
        if (!(iMask & sPlaneBit[i]))
        {
            const PblVector3& plane = mPlane[i];
            PblVector3 c = R0Corner(vSize, mMaxIndex[i]) + vDelta;
            if (plane.y * c.y + plane.x * c.x + plane.z * c.z < 0.0f)
            {
                return -1;
            }
        }
    }
    for (int i = 0; i < 4; ++i)
    {
        if (!(iMask & sPlaneBit[i]))
        {
            const PblVector3& plane = mPlane[i];
            PblVector3 c = R0Corner(vSize, mMinIndex[i]) + vDelta;
            if (plane.y * c.y + plane.x * c.x + plane.z * c.z > 0.0f)
            {
                iMask |= sPlaneBit[i];
            }
        }
    }
    return iMask;
}

int RedSceneCamera::ClassifySphere(const PblVector3& vPos, float fRadius, int iMask)
{

    static int sPlaneBit[4] = { 4, 8, 16, 32 };

    float dx = vPos.x - mPosition.x;
    float dy = vPos.y - mPosition.y;
    float dz = vPos.z - mPosition.z;

    if (!(iMask & 1) || !(iMask & 2))
    {
        float fDist = mFront.y * dy + mFront.x * dx + mFront.z * dz;
        if (mNearPlane - fRadius > fDist)
        {
            return -1;
        }
        if (fDist > mFarPlane + fRadius)
        {
            return -1;
        }
        if (fDist > mNearPlane + fRadius)
        {
            iMask |= 1;
        }
        if (mFarPlane - fRadius > fDist)
        {
            iMask |= 2;
        }
    }

    for (int i = 0; i < 4; ++i)
    {
        if (!(iMask & sPlaneBit[i]))
        {
            const PblVector3& plane = mPlane[i];
            float fDist = plane.x * dx + plane.y * dy + plane.z * dz;
            if (-fRadius > fDist)
            {
                return -1;
            }
            if (fDist > fRadius)
            {
                iMask |= sPlaneBit[i];
            }
        }
    }
    return iMask;
}

PblVector3 GetCornerFromIndex(const PblVector3& v, int i)
{
    float z = (i & 2) ? -v.z : v.z;
    float y = (i >= 4) ? -v.y : v.y;
    float x = (i & 1) ? v.x : -v.x;
    return PblVector3(x, y, z);
}

bool RedSceneAABox::IsInside(RedSceneObject* pObject)
{
    float fRadius = pObject->_Sphere.w;
    float dx = pObject->_Sphere.x - mMidPos.x;
    float dy = pObject->_Sphere.y - mMidPos.y;
    float dz = pObject->_Sphere.z - mMidPos.z;
    return mSize.x > (dx < 0.0f ? -dx : dx) + fRadius
        && mSize.y > (dy < 0.0f ? -dy : dy) + fRadius
        && mSize.z > (dz < 0.0f ? -dz : dz) + fRadius;
}

void RedSceneAABox::Move(RedSceneObject* pObject)
{
    if (mParent && !IsInside(pObject))
    {
        mParent->Move(pObject);
    }
    else
    {
        Add(pObject);
    }
}

template void PblHeap<RedSceneAABox*, float>::Pop();

template void PblHeap<RedSceneObject*, float>::Pop();

template void PblHeap<RedSceneObject*, float>::Push(RedSceneObject*&, float);

void RedSceneManager::Read_(PblFileChunk& chunk)
{
}

void RedSceneAABox::Remove(RedSceneObject* pObject)
{
    if (mObjects == pObject)
    {
        mObjects = pObject->mNextSceneObject;
    }
    else if (pObject->mPrevSceneObject)
    {
        pObject->mPrevSceneObject->mNextSceneObject = pObject->mNextSceneObject;
    }
    if (pObject->mNextSceneObject)
    {
        pObject->mNextSceneObject->mPrevSceneObject = pObject->mPrevSceneObject;
    }
    pObject->mSceneAABox = 0;
}

void RedScene::Render(unsigned int uiFlags) const
{
    const_cast<RedSceneAABox&>(mStaticWorldBox).Render(uiFlags, 0);
}

extern "C" { extern int g_r0Pld; extern int g_r0ScenePld; }
#include "r0_jobs.h"
extern "C" { extern int g_r0Pld; extern int g_r0ScenePld; extern int g_r0World; }

extern "C" { int g_r0NoOccl = 1; }

void RedSceneAABox::Render(unsigned int uiFlags, int iClip)
{
    RedSceneObject* pObject = mObjects;
    bool bPvs = pvs::IManager::GetInstance().IsActive();
    const bool bQuery = !(uiFlags & 0x260000) && !(g_r0NoOccl && g_r0World);
    while (pObject)
    {
        if (g_r0Pld)
        {
            const char* n = (const char*)pObject->mNextSceneObject; __builtin_prefetch(n);
            const char* s = (const char*)&((RedSceneObject*)n)->mNextSceneObject; __builtin_prefetch(s); __builtin_prefetch(s + 32); __builtin_prefetch(s + 64);
        }
        if (!bPvs || !pObject->PortalActive() || pObject->IsActive(pvs::GetCurrentFrame_()))
        {
            if (!bQuery || !pObject->IsOccluded())
            {
                R0SetWhere("boxRenderObject");
                RenderObject(pObject, uiFlags, iClip);
                R0SetWhere("boxAfterRenderObject");
            }
            if (bQuery)
            {
                R0SetWhere("boxOcclQuery");
                pObject->UpdateOcclusionQuery(iClip);
                R0SetWhere("boxAfterOccl");
            }
        }
        pObject = pObject->mNextSceneObject;
    }

    if (mChild)
    {
        PblHeap<RedSceneAABox*, float>::RECORD pool[5];
        PblHeap<RedSceneAABox*, float> heap(4, FLT_MAX, pool);
        heap.Push(mChild, mChild->SetupRenderOrder(heap));
        while (!heap.IsEmpty())
        {
            RedSceneAABox* pBox = heap.Get(0);
            heap.Pop();
            int iBoxClip = iClip;
            if (iClip != 63)
            {
                iBoxClip = sRedSceneCamera.ClassifyAABB(uiFlags, pBox->mMidPos, pBox->mSize, iClip);
                ++gCullingCount;
            }
            if (sDrawFullyVisibleBoxes && iClip != 63 && !(uiFlags & 0x200000) && iBoxClip == 63)
            {
                pBox->RenderBox(0, false);
            }
            if (iBoxClip != -1)
            {
                pBox->Render(uiFlags, iBoxClip);
            }
        }
    }
}

void RedSceneAABox::RenderBox(int iDepth, bool bSiblings)
{
    if (bSiblings && mSibling)
    {
        mSibling->RenderBox(iDepth, true);
    }

    PblBox box(mMidPos - mSize, mMidPos + mSize);
    RedDebug::DrawAABB(box, RedColor(RedColor::WHITE, 0x80));

    if (iDepth > 0 && mChild)
    {
        RenderBox(iDepth - 1, true);
    }
}

extern "C" { int g_r0NearFadeAll = 0;   int g_r0NearFadeOff = 0; unsigned g_r0NearFadeN = 0; }

extern "C" { float g_r0FadeLight = 0.0f; int g_r0FadeLightOld = 0; }
float R0NearFadeAlpha(RedSceneObject* p, unsigned int uiFlags)
{
    g_r0FadeLight = 0.0f;
    if (g_r0NearFadeOff || (uiFlags & 0x20240000)) return 1.0f;
    const float fS = FLRenderer::GetNearSceneFadeStart(), fE = FLRenderer::GetNearSceneFadeEnd();
    if (!(fS > 1.0f && fE > fS && FLRenderer::GetFarSceneRange() > fS)) return 1.0f;
    const float fR = p->_Sphere.w;
    const float fD = DotProduct(p->GetRenderPos() - sRedSceneCamera.mPosition, sRedSceneCamera.mFront) - fR;
    if (g_r0NearFadeAll && fD > 0.5f * fS) return 0.9f;
    float fGone = g_fCameraFar, fWidth = fE - fS;
    const RedLodData* l = p->_pLodData;
    if (l && l->HasLowRes() && !l->CrossFadeLowRes())
    {

        fGone = fS * (FLRenderer::GetFadeAdjustWithZoom() ? RedRenderer::GetCamera()->GetZoom() : 1.0f);
        fWidth = Min(20.0f, 2.0f * fR);
    }
    if (fWidth < 0.5f) return 1.0f;
    const float fA = (fGone - fD) / fWidth;
    if (fA >= 1.0f)
    {
        if (fA < 1.5f && !g_r0FadeLightOld) g_r0FadeLight = (1.5f - fA) * 2.0f;
        return 1.0f;
    }
    ++g_r0NearFadeN;
    { static unsigned s_n = 0; if (++s_n % 20000 == 1) Stage2Log("R0NEARFADE n=%u a=%.2f d=%.0f r=%.0f gone=%.0f width=%.0f", s_n, fA, fD, fR, fGone, fWidth); }
    return fA > 0.0f ? fA : 0.0f;
}

void RenderFarObjects()
{
    if (!sFarSceneObjects)
    {
        return;
    }

    float fMinScreenSize = RedLodManager::GetMinScreenSize();
    RedSceneObject* objects[256];
    int iCount = 0;
    int iMax = Min(sMaxNumFarObjects, 256);
    int iClass2Budget = 10;
    sMaxNumFarObjects = iMax;
    float fMinRatio = fMinScreenSize * fMinScreenSize / 798720.0f;
    if (g_r0PopLog > 1) R0PopFrame(sRedSceneCamera.mPosition.x, sRedSceneCamera.mPosition.y, sRedSceneCamera.mPosition.z, sRedSceneCamera.mFront.x, sRedSceneCamera.mFront.y, sRedSceneCamera.mFront.z);

    for (; iCount < iMax; ++iCount)
    {
        if (sFarSceneObjects->IsEmpty())
        {
            break;
        }
        objects[iCount] = sFarSceneObjects->Get(0);
        sFarSceneObjects->Pop();
        if (objects[iCount]->_pLodData->_LodClass == 2)
        {
            if (iClass2Budget > 0)
            {
                --iClass2Budget;
            }
            else
            {
                --iCount;
            }
        }
    }
    sFarSceneObjects->Flush();
    gRenderCount += iCount;
    if (g_r0PopLog) g_popFarCand += iCount;

    float fZoom = 1.0f;
    if (FLRenderer::GetFadeAdjustWithZoom())
    {
        fZoom = RedRenderer::GetCamera()->GetZoom();
    }
    float fFadeStart = FLRenderer::GetNearSceneFadeStart() * fZoom;
    float fFarRange = FLRenderer::GetFarSceneRange();

    for (int i = 0; i < iCount; ++i)
    {
        RedSceneObject* p = objects[i];
        if (g_r0ScenePld && i + 1 < iCount)
        {
            const char* const pcNext = (const char*)objects[i + 1];
            __builtin_prefetch(pcNext); __builtin_prefetch(pcNext + 32); __builtin_prefetch(pcNext + 64); __builtin_prefetch(pcNext + 96); __builtin_prefetch(pcNext + 128);
        }
        float fDist = DotProduct(p->GetRenderPos() - sRedSceneCamera.mPosition, sRedSceneCamera.mFront)
                    + p->_Sphere.w;
        float fLimit = p->_Sphere.w + fFarRange;
        if (!(fDist >= fLimit || fMinRatio > p->_Sphere.w * p->_Sphere.w / (fDist * fDist)))
        {
            if (fDist >= fLimit - 20.0f)
            {
                continue;
            }
            if (p->_pLodData->mLowRezFlags & 2)
            {
                if (!(fFadeStart > fDist))
                {
                    if (fFadeStart + 20.0f > fDist)
                    {
                        continue;
                    }
                    p->Render(3, 1.0f, p->_uiRenderFlags | 0x20000);
                    if (g_r0PopLog > 1) R0PopRec(p, p->_Sphere.x, p->_Sphere.y, p->_Sphere.z, p->_Sphere.w, 'F', 3, 1.0f);
                }
            }
            else if (!(fFadeStart >= fDist))
            {
                p->Render(3, 1.0f, p->_uiRenderFlags | 0x20000);
                if (g_r0PopLog > 1) R0PopRec(p, p->_Sphere.x, p->_Sphere.y, p->_Sphere.z, p->_Sphere.w, 'F', 3, 1.0f);
            }
        }
        objects[i] = 0;
    }

    for (int i = iCount - 1; i >= 0; --i)
    {
        RedSceneObject* p = objects[i];
        if (!p)
        {
            continue;
        }
        float fDist = DotProduct(p->GetRenderPos() - sRedSceneCamera.mPosition, sRedSceneCamera.mFront)
                    + p->_Sphere.w;
        float fAlpha = Min((fDist - fFadeStart) / 20.0f, 1.0f);
        float fLimit = p->_Sphere.w + fFarRange;
        if (fDist >= fLimit - 20.0f)
        {
            fAlpha = (fLimit - fDist) * fAlpha / 20.0f;
        }
        p->Render(3, fAlpha, p->_uiRenderFlags | 0x20000);
        if (g_r0PopLog > 1) R0PopRec(p, p->_Sphere.x, p->_Sphere.y, p->_Sphere.z, p->_Sphere.w, 'f', 3, fAlpha);
    }
    if (g_r0PopLog) for (int i = 0; i < iCount; ++i) g_popFarDrawn += 1;
}

bool RenderObject(RedSceneObject* pObject, unsigned int uiFlags, int iClip)
{
    static int s_obc = 0;
    if (R0TraceOn()) { if (s_s5ObjThisCall < 60) { Stage2Log("R0SM obj#%d=%p flags=%08x clip=%d", s_s5ObjThisCall, (void*)pObject, uiFlags, iClip); ++s_s5ObjThisCall; } }
    R0SetWhere("robj");
    R0WarmPut(pObject, 8);
    if (iClip != 63)
    {
        int iMask = sRedSceneCamera.ClassifySphere(*(const PblVector3*)&pObject->_Sphere,
                                                   pObject->_Sphere.w, 0);
        if (iMask == -1)
        {
            return false;
        }
        ++gObjCullingCount;
        if (iMask != 63)
        {
            ++gClippedCount;
            pObject->SetClipped(true);
        }
        else
        {
            pObject->SetClipped(false);
        }
    }
    else
    {
        pObject->SetClipped(false);
    }

    if ((uiFlags & 0x200000) && !pObject->IsReflected())
    {
        return false;
    }

    if (uiFlags & 0x40000)
    {
        if (g_r0PopLog) { ++g_popFarPass; if (sFarSceneObjects->IsFull()) ++g_popFarFull; else if (!pObject->_pLodData->HasLowRes()) ++g_popFarNoLow; }
        if (sFarSceneObjects->IsFull() || !pObject->_pLodData->HasLowRes())
        {
            return false;
        }
        float fZoom = 1.0f;
        if (FLRenderer::GetFadeAdjustWithZoom())
        {
            fZoom = RedRenderer::GetCamera()->GetZoom();
        }
        float fFadeStart = FLRenderer::GetNearSceneFadeStart() * fZoom;
        float fRadius = pObject->_Sphere.w;
        float fDist = (pObject->_Sphere.y - sRedSceneCamera.mPosition.y) * sRedSceneCamera.mFront.y
                    + (pObject->_Sphere.x - sRedSceneCamera.mPosition.x) * sRedSceneCamera.mFront.x
                    + (pObject->_Sphere.z - sRedSceneCamera.mPosition.z) * sRedSceneCamera.mFront.z
                    + fRadius - fFadeStart;
        if (0.0f > fDist)
        {
            return false;
        }
        if (FLRenderer::GetFarSceneRange() > fFadeStart)
        {
            sFarSceneObjects->Push(pObject, -(fDist - fRadius * 4.0f));
            if (g_r0PopLog) ++g_popFarPush;
        }
        return true;
    }

    const RedLodData* pLodData = pObject->_pLodData;
    const RedCamera* pCamera = RedRenderer::GetCamera();
    float fZoom = 1.0f;
    if (FLRenderer::GetFadeAdjustWithZoom())
    {
        fZoom = pCamera->GetZoom();
    }
    PblVector3 vView = pCamera->TransformWorldPointToCameraSpace(pObject->_Sphere.GetCenter());

    if (pLodData->HasLowRes() && !pLodData->CrossFadeLowRes())
    {
        float fFadeStart = FLRenderer::GetNearSceneFadeStart();
        if (FLRenderer::GetFarSceneRange() > fFadeStart)
        {
            if (FLRenderer::GetFadeAdjustWithZoom())
            {
                fFadeStart = RedRenderer::GetCamera()->GetZoom() * fFadeStart;
            }
            if (-vView.z - pObject->_Sphere.w >= fFadeStart)
            {
                if (g_r0PopLog) ++g_popNearToFar;
                return false;
            }
        }
    }

    if (pLodData->GetLodClass() < 0 || (sQueueTransparentLodSegments && pLodData->HasTransparentSegment()))
    {
        RedSceneManager::AddTransparentObject(pObject, -vView.z - pObject->_Sphere.w);
        if (g_r0PopLog > 1) { R0PopRec(pObject, pObject->_Sphere.x, pObject->_Sphere.y, pObject->_Sphere.z, pObject->_Sphere.w, 'T', -1, R0NearFadeAlpha(pObject, uiFlags)); g_r0FadeLight = 0.0f; }
        return true;
    }
    if (RedLodManager::IsFull(pLodData->GetLodClass()))
    {
        return true;
    }

    float fRadius = pObject->_Sphere.w * fZoom;
    float fLength2 = vView.x * vView.x + vView.y * vView.y + vView.z * vView.z;
    float fPriority = fLength2 > 1.0f ? fRadius * fRadius / fLength2 : fRadius * fRadius;

    if (pObject->IsClipped())
    {
        float fDepth = -vView.z;
        float fInvRadius = 1.0f / fRadius;
        float fNear = g_fCameraNear - fDepth;
        if (fNear > 0.0f)
        {
            float f = 1.0f - fNear * fInvRadius;
            fPriority *= f * f;
        }
        if (fDepth > 0.0f)
        {
            float fAbsX = vView.x < 0.0f ? -vView.x : vView.x;
            float fAbsY = vView.y < 0.0f ? -vView.y : vView.y;
            float fOutX = fAbsX - g_fCameraTanHalfFOVX * fDepth;
            if (fOutX > 0.0f)
            {
                float f = 1.0f - g_fCameraCosHalfFOVX * fOutX * fInvRadius;
                fPriority = f * f * fPriority;
            }
            float fOutY = fAbsY - g_fCameraTanHalfFOVY * fDepth;
            if (fOutY > 0.0f)
            {
                float f = 1.0f - g_fCameraCosHalfFOVY * fOutY * fInvRadius;
                fPriority = f * f * fPriority;
            }
        }
    }

    R0SetWhere("lodAdd");
    RedLodManager::Add(pObject, fPriority);
    R0SetWhere("lodAddDone");
    ++gRenderCount;
    return true;
}

void RedSceneCamera::Setup(const RedCamera* pCamera, float fNear, float fFar)
{
    const PblMatrix& m = pCamera->GetMatrix();
    mNearPlane = fNear;
    mFarPlane = fFar;
    mPosition = m.GetTranslation();
    mFront = PblVector3(-m.m[2][0], -m.m[2][1], -m.m[2][2]);
    SetupMinMaxIndex(mFront, mFrontMinIndex, mFrontMaxIndex);

    float fWidth, fHeight, fCamNear, fCamFar;
    pCamera->GetFrustum(fCamNear, fCamFar, fWidth, fHeight);
    SetupPlanes(m, fCamNear, fWidth, fHeight, mPlane, mMinIndex, mMaxIndex);
}

bool RedSceneAABox::SetupBox()
{
    RedSceneObject* pObject = mObjects;
    if (!pObject)
    {
        return false;
    }

    PblVector3 vMin(FLT_MAX, FLT_MAX, FLT_MAX);
    PblVector3 vMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    float fSumX = 0.0f;
    float fSumZ = 0.0f;
    int iCount = 0;
    do
    {
        PblVector3 vPos = *(const PblVector3*)&pObject->_Sphere;
        PblBox box;
        if (pObject->_uiRenderFlags & 2)
        {
            const PblBox& bbox = pObject->GetBBox();
            PblVector3 vHalf((bbox._vMax.x - bbox._vMin.x) * 0.5f,
                             (bbox._vMax.y - bbox._vMin.y) * 0.5f,
                             (bbox._vMax.z - bbox._vMin.z) * 0.5f);
            PblBox local;
            local._vMin = PblVector3(-vHalf.x, -vHalf.y, -vHalf.z);
            local._vMax = vHalf;
            PblMatrix m = pObject->GetBBoxMatrix();
            m.SetTranslation(vPos);
            box = local.GetTransformedBox(m);
        }
        else
        {
            float fRadius = pObject->_Sphere.w;
            box._vMin = PblVector3(vPos.x - fRadius, vPos.y - fRadius, vPos.z - fRadius);
            box._vMax = PblVector3(vPos.x + fRadius, vPos.y + fRadius, vPos.z + fRadius);
        }
        if (!(box._vMin.z > vMin.z))
        {
            vMin.z = box._vMin.z;
        }
        if (!(box._vMin.y > vMin.y))
        {
            vMin.y = box._vMin.y;
        }
        if (!(box._vMin.x > vMin.x))
        {
            vMin.x = box._vMin.x;
        }
        if (!(vMax.z > box._vMax.z))
        {
            vMax.z = box._vMax.z;
        }
        if (!(vMax.y > box._vMax.y))
        {
            vMax.y = box._vMax.y;
        }
        if (!(vMax.x > box._vMax.x))
        {
            vMax.x = box._vMax.x;
        }
        fSumZ += vPos.z;
        fSumX += vPos.x;
        ++iCount;
        pObject = pObject->mNextSceneObject;
    } while (pObject);

    float fInv = 1.0f / (float)iCount;
    float fMidZ = fSumZ * fInv;
    float fMidX = fInv * fSumX;
    mMidPos.x = (vMax.x + vMin.x) * 0.5f;
    mMidPos.y = (vMax.y + vMin.y) * 0.5f;
    mMidPos.z = (vMax.z + vMin.z) * 0.5f;
    mSize.x = (vMax.x - vMin.x) * 0.5f;
    mSize.y = (vMax.y - vMin.y) * 0.5f;
    mSize.z = (vMax.z - vMin.z) * 0.5f;
    float fMaxSize = mSize.x > mSize.y ? mSize.x : mSize.y;
    if (!(fMaxSize > mSize.z))
    {
        fMaxSize = mSize.z;
    }

    if (iCount > 10)
    {
        RedSceneAABox* pBoxes[4];
        for (int i = 0; i < 4; ++i)
        {
            pBoxes[i] = new RedSceneAABox;
        }

        pObject = mObjects;
        if (pObject)
        {
            fMaxSize *= 0.75f;
            do
            {
                RedSceneObject* pNext = pObject->mNextSceneObject;
                RedSceneAABox* pBox;
                if (pObject->_Sphere.w > fMaxSize)
                {
                    pBox = this;
                }
                else if (fMidX > pObject->_Sphere.x)
                {
                    pBox = fMidZ > pObject->_Sphere.z ? pBoxes[0] : pBoxes[1];
                }
                else
                {
                    pBox = fMidZ > pObject->_Sphere.z ? pBoxes[2] : pBoxes[3];
                }
                pBox->Add(pObject);
                pObject = pNext;
            } while (pObject);
        }

        for (int i = 0; i < 4; ++i)
        {
            RedSceneAABox* pBox = pBoxes[i];
            if (pBox->SetupBox())
            {
                AddChild(pBox);
            }
            else
            {
                delete pBox;
            }
        }
    }
    return true;
}

void RedSceneAABox::AddChild(RedSceneAABox* pBox)
{
    if (mChild)
    {
        mChild->AddSibling(pBox);
    }
    else
    {
        mChild = pBox;
    }
    pBox->mParent = this;
}

void SetupMinMaxIndex(const PblVector3& v, int& iMin, int& iMax)
{
    iMin = 0;
    iMax = 0;
    if (v.y > 0.0f)
    {
        iMin += 4;
    }
    else
    {
        iMax += 4;
    }
    if (0.0f > v.x)
    {
        iMin += 1;
    }
    else
    {
        iMax += 1;
    }
    if (v.z > 0.0f)
    {
        iMin += 2;
    }
    else
    {
        iMax += 2;
    }
}

void SetupPlanes(const PblMatrix& m, float fNear, float fWidth, float fHeight,
                 PblVector3* pPlanes, int* pMinIndex, int* pMaxIndex)
{
    const float* x = m.m[0];
    const float* z = m.m[2];
    float fHalfW = fWidth * 0.5f;
    float fHalfH = fHeight * 0.5f;
    PblVector3 vFront(z[0] * -fNear, z[1] * -fNear, z[2] * -fNear);
    PblVector3 vRight(x[0] * fHalfW, x[1] * fHalfW, x[2] * fHalfW);
    PblVector3 vUp((x[2] * z[1] - x[1] * z[2]) * fHalfH,
                   (x[0] * z[2] - x[2] * z[0]) * fHalfH,
                   (x[1] * z[0] - x[0] * z[1]) * fHalfH);

    PblVector3 v, n0, n1, n2, n3, vPlane;
    v = PblVector3(vFront.x - vRight.x + vUp.x, vFront.y - vRight.y + vUp.y, vFront.z - vRight.z + vUp.z);
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&n0), reinterpret_cast<const D3DXVECTOR3*>(&v));
    v = PblVector3(vRight.x + vFront.x + vUp.x, vRight.y + vFront.y + vUp.y, vRight.z + vFront.z + vUp.z);
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&n1), reinterpret_cast<const D3DXVECTOR3*>(&v));
    v = PblVector3(vFront.x - vRight.x - vUp.x, vFront.y - vRight.y - vUp.y, vFront.z - vRight.z - vUp.z);
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&n2), reinterpret_cast<const D3DXVECTOR3*>(&v));
    v = PblVector3(vRight.x + vFront.x - vUp.x, vRight.y + vFront.y - vUp.y, vRight.z + vFront.z - vUp.z);
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&n3), reinterpret_cast<const D3DXVECTOR3*>(&v));

    v = PblVector3(n0.z * n2.y - n0.y * n2.z, n2.z * n0.x - n0.z * n2.x, n0.y * n2.x - n2.y * n0.x);
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vPlane), reinterpret_cast<const D3DXVECTOR3*>(&v));
    pPlanes[0] = vPlane;
    v = PblVector3(n3.z * n1.y - n3.y * n1.z, n1.z * n3.x - n3.z * n1.x, n3.y * n1.x - n1.y * n3.x);
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vPlane), reinterpret_cast<const D3DXVECTOR3*>(&v));
    pPlanes[1] = vPlane;
    v = PblVector3(n1.z * n0.y - n1.y * n0.z, n0.z * n1.x - n1.z * n0.x, n1.y * n0.x - n0.y * n1.x);
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vPlane), reinterpret_cast<const D3DXVECTOR3*>(&v));
    pPlanes[2] = vPlane;
    v = PblVector3(n3.y * n2.z - n3.z * n2.y, n3.z * n2.x - n2.z * n3.x, n2.y * n3.x - n3.y * n2.x);
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vPlane), reinterpret_cast<const D3DXVECTOR3*>(&v));
    pPlanes[3] = vPlane;

    for (int i = 0; i < 4; ++i)
    {
        SetupMinMaxIndex(pPlanes[i], pMinIndex[i], pMaxIndex[i]);
    }
}

float RedSceneAABox::SetupRenderOrder(PblHeap<RedSceneAABox*, float>& heap)
{
    if (mSibling)
    {
        heap.Push(mSibling, mSibling->SetupRenderOrder(heap));
    }
    return -0.0f - DotProduct(sRedSceneCamera.mFront, mMidPos - sRedSceneCamera.mPosition);
}

void RedScene::SetupStaticWorld()
{
    mStaticWorldBox.SetupBox();
    sFarSceneObjects = new PblHeap<RedSceneObject*, float>(512, FLT_MAX, 0);
}

void RedSceneManager::Update(const RedCamera& camera)
{
    const pvs::ICamera* pCamera = &camera;
    pvs::IManager::GetInstance().Update(*pCamera, 0);
}

void RedSceneManager::_Add(RedSceneObject* pObject)
{
    if (mDoScene)
    {
        mScene.Add(pObject);
    }
}

void RedSceneManager::_AddTransparentObject(RedSceneObject* pObject, float fDist)
{
    if (!mTransparentObjects->IsFull())
    {
        mTransparentObjects->Push(pObject, fDist);
    }
}

void RedSceneManager::_LeaveClient()
{
    mDoScene = false;
}

void RedSceneManager::_EnterClient()
{
    mDoScene = true;
}

void RedSceneManager::_Remove(RedSceneObject* pObject)
{
    if (pObject->mSceneAABox)
    {
        pObject->mSceneAABox->Remove(pObject);
    }
}

void RedSceneManager::_Render(unsigned int uiFlags, const RedCamera* pCamera)
{
    BeginSceneRender();
    float fNear, fFar;
    if (pCamera)
    {
        float fWidth, fHeight;
        pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);
        sRedSceneCamera.Setup(pCamera, fNear, fFar);
    }
    else
    {
        if (uiFlags & 0x40000)
        {
            if (!sFarSceneObjects)
            {
                return;
            }
            float fZoom = 1.0f;
            if (FLRenderer::GetFadeAdjustWithZoom())
            {
                fZoom = RedRenderer::GetCamera()->GetZoom();
            }
            fNear = FLRenderer::GetNearSceneFadeStart() * fZoom;
            fFar = FLRenderer::GetFarSceneRange();
            if (fNear > fFar)
            {
                return;
            }
        }
        else
        {
            float fWidth, fHeight;
            RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
            float fZoom = RedRenderer::GetCamera()->GetZoom();
            fFar = FLRenderer::GetNearSceneFadeEnd() * fZoom;
        }
        sRedSceneCamera.Setup(RedRenderer::GetCamera(), fNear, fFar);
    }

    const unsigned int uiFarFlag = uiFlags & 0x40000;
    mState = uiFarFlag ? 2 : 1;
    gRenderCount = 0;
    gClippedCount = 0;
    gCullingCount = 0;
    gObjCullingCount = 0;
    RedRenderer::GetCamera()->GetFrustum(g_fCameraNear, g_fCameraFar,
                                         g_fCameraTanHalfFOVX, g_fCameraTanHalfFOVY);
    float fScale = 0.5f / g_fCameraNear;
    g_fCameraTanHalfFOVX *= fScale;
    g_fCameraTanHalfFOVY *= fScale;
    g_fCameraCosHalfFOVX = 1.0f / sqrtf(g_fCameraTanHalfFOVX * g_fCameraTanHalfFOVX + 1.0f);
    g_fCameraCosHalfFOVY = 1.0f / sqrtf(g_fCameraTanHalfFOVY * g_fCameraTanHalfFOVY + 1.0f);

    if (R0TraceOn()) Stage2Log("R0SM scene enter");
    s_s5ObjThisCall = 0;
    R0SetWhere("scene");
    { S4P_RSCOPE(s4pWalk, PF_R_WALK); mScene.Render(uiFlags); }
    R0SetWhere("lod");
    if (R0TraceOn()) Stage2Log("R0SM scene done");
    if (!uiFarFlag)
    {
        if (R0TraceOn()) Stage2Log("R0SM lod enter");
        RedLodManager::Render(uiFlags);
        R0SetWhere("transp");
        if (R0TraceOn()) Stage2Log("R0SM lod done");
    }
    else
    {
        if (R0TraceOn()) Stage2Log("R0SM far enter");
        RenderFarObjects();
        if (R0TraceOn()) Stage2Log("R0SM far done");
    }
    if (R0TraceOn()) Stage2Log("R0SM transparent enter");
    _RenderTransparentObjects(uiFlags);
    if (R0TraceOn()) Stage2Log("R0SM transparent done");
    EndSceneRender();
    if (R0TraceOn()) Stage2Log("R0SM end enter");
    mState = 0;
}

void RedSceneManager::_RenderTransparentObjects(unsigned int uiFlags)
{
    typedef PblHeap<RedSceneObject*, float> TransparentHeap;

    mTransparentPhase = true;
    R0SetWhere("transpLoop");
    static int s_tbc = 0;
    if (s_tbc < 40) { Stage2Log("R0SM transp enter"); ++s_tbc; }
    while (!((TransparentHeap*)mTransparentObjects)->IsEmpty())
    {
        RedSceneObject* pObject = ((TransparentHeap*)mTransparentObjects)->Get(0);
        ((TransparentHeap*)mTransparentObjects)->Pop();
        const float fR0A = R0NearFadeAlpha(pObject, uiFlags);
#ifdef STAGE4_PROF
        const unsigned uProfT0 = g_r0RProf ? R0ThreadProfNow() : 0;
#endif
        if (fR0A > 0.02f) pObject->Render(0, fR0A, pObject->_uiRenderFlags | uiFlags);
#ifdef STAGE4_PROF
        if (g_r0RProf) R0ThreadProfAdd((const char*)*(const void* const*)pObject + 1, R0ThreadProfNow() - uProfT0);
#endif
        g_r0FadeLight = 0.0f;
    }
    mTransparentPhase = false;
}

void RedSceneManager::_SetupStaticWorld()
{
    mScene.SetupStaticWorld();
}

void RedSceneManager::_Update(RedSceneObject* pObject)
{
    if (pObject->mSceneAABox)
    {
        pObject->mSceneAABox->Move(pObject);
    }
}
