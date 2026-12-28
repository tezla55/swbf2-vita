extern "C" { void R0PopRec(const void*, float, float, float, float, int, int, float); void R0PopFrame(float, float, float, float, float, float); }
extern "C" { extern int g_r0PopLog; extern unsigned g_popFarPass, g_popFarPush, g_popFarNoLow, g_popFarFull, g_popNearToFar, g_popFarDrawn, g_popFarCand, g_popLodSkip[8], g_popLodDraw[8]; }
extern "C" void Stage2Log(const char*, ...);
#include "stage4_prof.h"
#ifdef STAGE4_PROF
extern "C" { unsigned R0ThreadProfNow(void); void R0ThreadProfAdd(const void* pTable, unsigned uUs); }
#endif
#include "RedLodManager.h"
#include "PebbleFL/Common/PblMath.h"
#include "Battlefront2/Source/Battlefront2Lod.h"
#include "RedSceneManager.h"
#include "RedSceneObject.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
namespace FLRenderer { bool GetFadeAdjustWithZoom(); }
float R0NearFadeAlpha(RedSceneObject* p, unsigned int uiFlags);
extern "C" int g_r0ScenePld;
extern "C" float g_r0FadeLight;
extern unsigned g_r0FolTagged;
extern "C" { extern int g_r0PropDbg; extern unsigned g_r0PropCls[4]; extern unsigned g_r0PropAMin, g_r0PropAMax; extern float g_r0PropDMin, g_r0PropMinD; }
extern "C" { float g_r0FolFar = 0.0f; unsigned g_r0FolFarN = 0; }

static float rMinScreenSize = 5.0f;

static float rMaxVertexDensity = 1.0f;

bool bRenderSoldiers = true;

bool bShowMissingLOD;

static const float rPixelCount = 798720.0f;

int GetNextAvailableLod(const RedLodData* pLodData, int iLod)
{
    int i;
    for (i = iLod + 1; i < 4; i++)
    {
        if (pLodData->_LodBitmask & (1 << i))
        {
            break;
        }
    }
    return i;
}

namespace RedLodManager
{

RedLodClass* mClass;

int mNumClass;

void Add(RedSceneObject* pObject, float fPriority)
{
    float fKey = fPriority < 100.0f ? fPriority : 100.0f;
    PblHeap<RedSceneObject*, float>* pHeap = mClass[pObject->GetLodData()->GetLodClass()].mHeap;
    if (!pHeap->IsFull())
    {
        pHeap->Push(pObject, fKey);
    }
}

void Cleanup()
{
    for (int i = 0; i < mNumClass; i++)
    {
        delete mClass[i].mHeap;
    }
    delete[] mClass;
    mClass = 0;
    mNumClass = 0;
}

void Init(int iNumClass)
{
    mNumClass = iNumClass;
    mClass = new RedLodClass[iNumClass];
    for (int i = 0; i < iNumClass; i++)
    {
        mClass[i].mFadeSpeed = 1.0f;
        mClass[i].mHeap = 0;
        for (int j = 0; j < 4; j++)
        {
            mClass[i].mData[j].mCostHint = -1;
            mClass[i].mData[j].mMaxCost = 0;
        }
    }
}

float GetMinScreenSize()
{
    return rMinScreenSize;
}

bool IsFull(int iClass)
{
    return mClass[iClass].mHeap->mCount == mClass[iClass].mHeap->mMaxCount;
}

void Render(unsigned int uiFlags)
{
    float fMinSize = rMinScreenSize * rMinScreenSize / rPixelCount;

    for (int iClass = 0; iClass < mNumClass; iClass++)
    {
        int iCost[4] = {0, 0, 0, 0};

        if (!bRenderSoldiers && iClass == 2)
        {
            mClass[iClass].mHeap->Flush();
            continue;
        }

        if (iClass == 3)
        {
            int iCount = 400;
            while (!mClass[3].mHeap->IsEmpty() && iCount--)
            {
                RedSceneObject* pObject = mClass[3].mHeap->Get(0);
                mClass[3].mHeap->Pop();
                RedSceneManager::AddTransparentObject(pObject);
            }
        }
        else
        {
            float fDetail = RedRenderer::pcGetRenderOptions().mNearSceneFadeFactor * 2.0f;

            while (!mClass[iClass].mHeap->IsEmpty())
            {
                RedSceneObject* pObject = mClass[iClass].mHeap->Get(0);
                float fSize = mClass[iClass].mHeap->Value(0);
                mClass[iClass].mHeap->Pop();
                if (g_r0ScenePld && !mClass[iClass].mHeap->IsEmpty())
                {
                    const char* const pcNext = (const char*)mClass[iClass].mHeap->Get(0);
                    __builtin_prefetch(pcNext); __builtin_prefetch(pcNext + 32); __builtin_prefetch(pcNext + 64); __builtin_prefetch(pcNext + 96); __builtin_prefetch(pcNext + 128);
                }

                if (fMinSize > fSize)
                {
                    continue;
                }

                float fPriorityMod = pObject->GetPriorityMod();
                if (fPriorityMod > 1.1f)
                {
                    fPriorityMod += 0.0001f;
                }

                const RedLodData* pLodData = pObject->GetLodData();
                float fInvSize = 1.0f / (fPriorityMod * fSize);
                float fTarget = rMaxVertexDensity * rPixelCount * fDetail;

                int iLod;
                for (iLod = 0; iLod < 4; iLod++)
                {
                    int iMaxCost = mClass[iClass].mData[iLod].mMaxCost;
                    int iLodCost = pLodData->GetCost(iLod);
                    float fDensity = iLodCost * fInvSize;

                    if (!pLodData->HasLod(iLod))
                    {
                        continue;
                    }

                    int iNextLod = GetNextAvailableLod(pLodData, iLod);
                    float fNextDensity = fDensity;
                    if (iNextLod < 4)
                    {
                        fNextDensity = pLodData->GetCost(iNextLod) * fInvSize;
                    }

                    bool bCompare = bShowMissingLOD ||
                                    ((pLodData->mLowRezFlags & 1) && iNextLod != 4);

                    if (fDensity < 0.001f)
                    {
                        fDensity = 0.001f;
                    }
                    if (fNextDensity < 0.001f)
                    {
                        fNextDensity = 0.001f;
                    }

                    float fError = fDensity / fTarget;
                    if (fTarget / fDensity > fError)
                    {
                        fError = fTarget / fDensity;
                    }
                    float fNextError = fNextDensity / fTarget;
                    if (fTarget / fNextDensity > fNextError)
                    {
                        fNextError = fTarget / fNextDensity;
                    }

                    if (bCompare && fError > fNextError)
                    {
                        continue;
                    }

                    if (iCost[iLod] + iLodCost <= iMaxCost)
                    {
                        break;
                    }
                }

                if (iLod == 4)
                {
                    if (!(pLodData->mLowRezFlags & 1))
                    {
                        if (g_r0PopLog) ++g_popLodSkip[iClass & 7];
                        continue;
                    }
                    iLod = 3;
                }

                if (g_r0FolFar > 0.0f && (pLodData->mLowRezFlags & 0x10) && iLod < 3)
                {
                    const PblMatrix& mCamF = RedRenderer::GetCamera()->GetMatrix();
                    float fFrontF = -DotProduct(mCamF.GetZAxis(), pObject->GetRenderPos() - mCamF.GetTranslation()) - pObject->_Sphere.w;
                    float fZoomF = FLRenderer::GetFadeAdjustWithZoom() ? RedRenderer::GetCamera()->GetZoom() : 1.0f;
                    if (fFrontF > g_r0FolFar * fZoomF) { iLod = 3; ++g_r0FolFarN; }
                }
                unsigned int uiObjectFlags = uiFlags;
                if (uiFlags & 0x20000000)
                {
                    const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();
                    float fFront = -DotProduct(mCamera.GetZAxis(), pObject->GetRenderPos() - mCamera.GetTranslation());
                    fFront += pObject->_Sphere.w;
                    if (RedRenderer::pcGetNearSceneStart() > fFront)
                    {
                        uiObjectFlags &= ~0x20000000;
                    }
                }

                const float fR0A = R0NearFadeAlpha(pObject, uiFlags);
                if (!(fR0A > 0.02f)) continue;
#ifdef STAGE4_PROF
                const unsigned uProfT0 = g_r0RProf ? R0ThreadProfNow() : 0;
#endif
                pObject->Render((unsigned char)iLod, fR0A, uiObjectFlags | pObject->_uiRenderFlags);
#ifdef STAGE4_PROF
                if (g_r0RProf) R0ThreadProfAdd((const char*)*(const void* const*)pObject + 1, R0ThreadProfNow() - uProfT0);
#endif
                g_r0FadeLight = 0.0f;
                if (g_r0PopLog > 1) R0PopRec(pObject, pObject->_Sphere.x, pObject->_Sphere.y, pObject->_Sphere.z, pObject->_Sphere.w, 'N', iLod, fR0A);
                iCost[iLod] += pLodData->GetCost(iLod);
                if (g_r0PopLog) ++g_popLodDraw[iClass & 7];
            }
        }

        mClass[iClass].mHeap->Flush();
    }
    { static unsigned s_p = 0; if (++s_p % 600 == 0) { Stage2Log("R0PROPDBG mode=%d /600 nearfade=%u farfade=%u opaque=%u nearA=%u..%u lastD=%.2f minDist=%.2f", g_r0PropDbg, g_r0PropCls[1], g_r0PropCls[2], g_r0PropCls[3], g_r0PropAMin, g_r0PropAMax, g_r0PropDMin, g_r0PropMinD); g_r0PropAMin = 255; g_r0PropAMax = 0; g_r0PropCls[1] = g_r0PropCls[2] = g_r0PropCls[3] = 0; } }
    if (g_r0FolFar > 0.0f)
    {
        static unsigned s_f = 0;
        if (++s_f % 600 == 0) { Stage2Log("R0FOLFAR dist=%.0f lowres-swaps/600=%u tagged-models=%u", g_r0FolFar, g_r0FolFarN, g_r0FolTagged); g_r0FolFarN = 0; }
    }
    if (g_r0PopLog)
    {
        static unsigned s_n = 0;
        if (++s_n % 300 == 0)
        {
            Stage2Log("R0POPIN /300 passes: far pass=%u push=%u noLowRes=%u full=%u nearToFar=%u farCand=%u | lod draw c0=%u c1=%u c2=%u c3=%u skip(budget,no lowres) c0=%u c1=%u c2=%u c3=%u",
                      g_popFarPass, g_popFarPush, g_popFarNoLow, g_popFarFull, g_popNearToFar, g_popFarCand,
                      g_popLodDraw[0], g_popLodDraw[1], g_popLodDraw[2], g_popLodDraw[3], g_popLodSkip[0], g_popLodSkip[1], g_popLodSkip[2], g_popLodSkip[3]);
            g_popFarPass = g_popFarPush = g_popFarNoLow = g_popFarFull = g_popNearToFar = g_popFarCand = g_popFarDrawn = 0;
            for (int k = 0; k < 8; ++k) { g_popLodSkip[k] = 0; g_popLodDraw[k] = 0; }
        }
    }
}

void SetClassLodHint(int iClass, int iHint0, int iHint1, int iHint2)
{
    mClass[iClass].mData[0].mCostHint = iHint0;
    mClass[iClass].mData[1].mCostHint = iHint1;
    mClass[iClass].mData[2].mCostHint = iHint2;
}

void SetClassMaxCost(int iClass, int iHeapSize, int iCost0, int iCost1,
                     int iCost2, int iCost3)
{
    mClass[iClass].mData[0].mMaxCost = iCost0;
    mClass[iClass].mData[1].mMaxCost = iCost1;
    mClass[iClass].mData[2].mMaxCost = iCost2;
    mClass[iClass].mData[3].mMaxCost = iCost3;
    mClass[iClass].mHeap = new PblHeap<RedSceneObject*, float>(
        Max(iHeapSize, 256), 1000000.0f, 0);
}

void SetFadeSpeed(int iClass, float fSpeed)
{
    mClass[iClass].mFadeSpeed = fSpeed;
}

}
