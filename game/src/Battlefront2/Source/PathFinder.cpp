#include "PebbleFL/Common/PblMath.h"
#include <d3dx9math.h>
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#include <float.h>
#include <math.h>
#include <string.h>

#include "PathFinder.h"
#include "AIUtil.h"
#include "ListPool.h"
#include "GameObject.h"
#include "NetGame.h"
#include "PathManager.h"
#include "PebbleFL/Common/PblHeap.h"
#include "PebbleFL/Common/PblMatrix.h"

extern int WORLD_EXTENTS;

static const float EPSILON = 0.0001f;
static const float HEAP_MAX_VALUE = 100000.0f;
static const float EXTRA_OBSTACLE_PUSHOUT_OFFSET = 0.5f;

MemoryPool Obstacle::sMemoryPool("Obstacle", sizeof(Obstacle));

PathFinder::PathNode::PathNode(const PblVector3& rPos, float fLocalCost, const PathNode* pParent)
{
    Set(rPos, fLocalCost, pParent);
}

void PathFinder::PathNode::Set(const PblVector3& rPos, float fLocalCost, const PathNode* pParent)
{
    mPos = rPos;
    mCostSoFar = pParent ? pParent->GetCostSoFar() + fLocalCost : fLocalCost;
    mParentNode = pParent;
}

MemoryPool PathFinder::PathNode::sMemoryPool("PathNode", sizeof(PathFinder::PathNode));

bool PathFinder::mRespectEnabled = true;

bool sComplete = true;

TreeGrid* sObstacles;

ListPool<PblVector3, int>* sSearchedPos;

PblList<PathFinder::PathNode>* sClosedList;

int sCost;

PblHeap<PathFinder::PathNode*, float>* sOpenList;

int sPausedAtFinish;

bool sFoundDest;

PblVector3 sPerpVec;

PblVector3 sSrcPos;

PblVector3 sDestPos;

const Obstacle* sIgnore[2];

float sPerpLength;

int sProhibit;

int sIgnoreCnt;

float sRadiusVehicle;

int gPathResultFailureCount = 1;

Obstacle::Obstacle(const PblMatrix& rMatrix, const PblVector4& rSize, int eProhibit,
                   unsigned int uName)
    : TreeGridObject(-1)
{
    mNameHash = uName;
    mProhibitFlags = eProhibit;
    mIsEnabled = 1;
    mForwardX = rMatrix.m[2][0];
    mForwardZ = rMatrix.m[2][2];
    mPosX = rMatrix.m[3][0];
    mPosZ = rMatrix.m[3][2];
    mSizeX = rSize.x;
    mSizeZ = rSize.z;
    mSizeRad = (float)sqrt(mSizeX * mSizeX + mSizeZ * mSizeZ);
}

void Obstacle::UpdatePosition(const PblMatrix& rMatrix, float fOffsetX, float fOffsetZ,
                              const PblVector3& rVelocity)
{
    if (rVelocity.x * rVelocity.x + rVelocity.y * rVelocity.y + rVelocity.z * rVelocity.z < 36.0f)
    {
        SetEnabled(true);
        PblVector3 forward = AIUtil::GetSafeNormalXZ(rMatrix.GetZAxis());
        PblVector3 side(-forward.z, 0.0f, forward.x);
        PblVector3 pos = rMatrix.GetTranslation() + forward * fOffsetZ + side * fOffsetX;
        float fDX = pos.x - mPosX;
        float fDZ = pos.z - mPosZ;
        if (fDX * fDX + fDZ * fDZ > 0.25f || DotProduct(GetZAxis(), forward) < 0.99f)
        {
            mForwardX = forward.x;
            mForwardZ = forward.z;
            mPosX = pos.x;
            mPosZ = pos.z;
            PathFinder::MoveBarrier(this);
        }
    }
    else
    {
        SetEnabled(false);
    }
}

bool Obstacle::IsPointInside(const PblVector3& rPos, float fRadius) const
{
    if (!mIsEnabled && PathFinder::mRespectEnabled)
    {
        return false;
    }

    PblVector3 dist = GetTranslation() - rPos;
    if (fabsf(DotProduct(GetXAxis(), dist)) < mSizeX + fRadius)
    {
        if (fabsf(DotProduct(GetZAxis(), dist)) < mSizeZ + fRadius)
        {
            return true;
        }
    }
    return false;
}

PblVector3 Obstacle::GetVertexXZ(int iVertex, float fRadius, float fPushOut) const
{
    PblVector3 x = GetXAxis() * (mSizeX + fRadius + fPushOut);
    PblVector3 z = GetZAxis() * (mSizeZ + fRadius + fPushOut);

    if (iVertex == 0)
    {
        return (GetTranslation() + x + z);
    }
    else if (iVertex == 1)
    {
        return (GetTranslation() + x - z);
    }
    else if (iVertex == 2)
    {
        return (GetTranslation() - x - z);
    }
    else
    {
        return (GetTranslation() - x + z);
    }
}

PblVector3 Obstacle::GetPushedOutVertexXZ(int iVertex, float fRadius) const
{
    return GetVertexXZ(iVertex, fRadius, EXTRA_OBSTACLE_PUSHOUT_OFFSET);
}

float GetDistanceSquaredFromLineSegment(const PblVector3& rEnd, const PblVector3& rStart,
                                        const PblVector3& rPos, PblVector3& rClosest)
{
    PblVector3 dir = rEnd - rStart;
    float fT = DotProduct(rPos - rStart, dir);
    if (fT <= 0.0f)
    {
        rClosest = rStart;
    }
    else
    {
        float fLengthSq = DotProduct(dir, dir);
        if (fT >= fLengthSq)
        {
            rClosest = rEnd;
        }
        else
        {
            fT /= fLengthSq;
            rClosest = (rStart + dir * fT);
        }
    }
    return SquaredLength(rPos - rClosest);
}

float Obstacle::GetDistFromSideXZ(const PblVector3& rPos, float fRadius, int iSide,
                                  PblVector3& rClosest) const
{
    PblVector3 pos = rPos;
    pos.y = 0.0f;
    int iNext = iSide < 3 ? iSide + 1 : 0;
    PblVector3 v0 = GetVertexXZ(iSide, fRadius, 0.0f);
    PblVector3 v1 = GetVertexXZ(iNext, fRadius, 0.0f);

    PblVector3 closest;
    float fDistSq = GetDistanceSquaredFromLineSegment(v0, v1, pos, closest);

    PblVector3 edge = v1 - v0;
    PblVector3 normal(edge.z, 0.0f, -edge.x);
    PblVector3 n;
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&n), reinterpret_cast<const D3DXVECTOR3*>(&normal));
    rClosest = (closest + n * 0.1f);
    return fDistSq;
}

bool Obstacle::IntersectionNewer(const ObstacleTest& rTest, float fRadius, float* pDistSq,
                                 PblVector3* pNormal, PblVector3* pVertex0,
                                 PblVector3* pVertex1) const
{
    if (!mIsEnabled && PathFinder::mRespectEnabled)
    {
        return false;
    }

    float fTestRadius = rTest.mBoundRadius + fRadius;
    PblVector3 center = GetBoundingCircleCenter();
    float fDX = rTest.mBoundCenter.x - center.x;
    float fDZ = rTest.mBoundCenter.z - center.z;
    float fReach = GetBoundingCircleRadius() + fTestRadius;
    if (fDZ * fDZ + fDX * fDX >= fReach * fReach)
    {
        return false;
    }
    if (!IsPointInside(rTest.mBoundCenter, fTestRadius))
    {
        return false;
    }

    PathFinder::AddCost();

    PblVector3 vertex[4];
    for (int i = 0; i < 4; i++)
    {
        vertex[i] = GetVertexXZ(i, fRadius, 0.0f);
    }

    float fBest = 1e10f;
    PblVector3 src = rTest.mSrc;
    PblVector3 dir(rTest.mDest.x - src.x, 0.0f, rTest.mDest.z - src.z);
    for (int i = 0; i < 4; i++)
    {
        PblVector3 a = vertex[i];
        int j = (i + 1) & 3;
        float fEdgeX = vertex[j].x - a.x;
        float fEdgeZ = vertex[j].z - a.z;
        float fDet = fEdgeZ * dir.x - dir.z * fEdgeX;
        if ((float)fabs((double)fDet) > EPSILON)
        {
            float fInvDet = 1.0f / fDet;
            float fWZ = a.z - src.z;
            float fWX = a.x - src.x;
            float fT = (fEdgeZ * fWX - fWZ * fEdgeX) * fInvDet;
            float fU = (dir.z * fWX - fWZ * dir.x) * fInvDet;
            if (fT >= 0.0f && fT <= 1.0f && fU >= 0.0f && fU <= 1.0f && fT < fBest)
            {
                fBest = fT;
                *pNormal = PblVector3(-fEdgeZ, 0.0f, fEdgeX);
                if (pVertex0)
                {
                    *pVertex0 = vertex[i];
                }
                if (pVertex1)
                {
                    *pVertex1 = vertex[j];
                }
            }
        }
    }

    if (fBest < 1e10f)
    {
        *pDistSq = (dir.x * dir.x + dir.y * dir.y + dir.z * dir.z) * fBest * fBest;
        PblVector3 n;
        n = Normalize(*pNormal);
        *pNormal = n;
        return true;
    }
    return false;
}

void Obstacle::FindCorners(const PblVector3& rSrc, const PblVector3& rDest, float fRadius,
                           PblVector3* pLeft, PblVector3* pRight) const
{
    PblVector3 dir(rDest.x - rSrc.x, 0.0f, rDest.z - rSrc.z);
    if (SquaredLength(dir) < EPSILON * EPSILON)
    {
        dir = PblVector3(1.0f, 0.0f, 0.0f);
    }
    PblVector3 dirN;
    dirN = Normalize(dir);

    float fBestLeft = 1.0f;
    float fBestRight = 1.0f;
    for (int i = 0; i < 4; i++)
    {
        PblVector3 vertex = GetPushedOutVertexXZ(i, fRadius);
        PblVector3 d(vertex.x - rSrc.x, 0.0f, vertex.z - rSrc.z);
        if (SquaredLength(d) > EPSILON * EPSILON)
        {
            PblVector3 n;
            n = Normalize(d);
            float fDot = DotProduct(dirN, n);
            float fCross = CrossProduct(dirN, n).y;
            if (fCross < 0.0f && fDot < fBestLeft)
            {
                fBestLeft = fDot;
                *pLeft = vertex;
            }
            else if (fCross > 0.0f && fDot < fBestRight)
            {
                fBestRight = fDot;
                *pRight = vertex;
            }
        }
    }
}

bool Obstacle::Prohibits(int eProhibit) const
{
    if (!mIsEnabled && PathFinder::mRespectEnabled)
    {
        return false;
    }
    return (mProhibitFlags & eProhibit) != 0;
}

void Obstacle::ToggleEnabled()
{
    mIsEnabled = !mIsEnabled;
}

void Obstacle::SetEnabled(bool bEnabled)
{
    mIsEnabled = bEnabled;
}

void PathFinder::ResetCost()
{
    sCost = 0;
}

int PathFinder::GetCost()
{
    return sCost;
}

void PathFinder::AddCost()
{
    ++sCost;
}

void PathFinder::Initialize()
{
    PathNode::SetupMemoryPool(1024, PathNode::sMemoryPool.GetSize(), PathNode::sMemoryPool.GetGrow());
    Obstacle::SetupMemoryPool(512, Obstacle::sMemoryPool.GetSize(), Obstacle::sMemoryPool.GetGrow());

    sOpenList = new PblHeap<PathNode*, float>(512, HEAP_MAX_VALUE, 0);
    sSearchedPos = new ListPool<PblVector3, int>(100);
    sObstacles = new TreeGrid(PblVector3((float)-WORLD_EXTENTS, 0.0f, (float)-WORLD_EXTENTS),
                              PblVector3((float)WORLD_EXTENTS, 0.0f, (float)WORLD_EXTENTS), 16.0f);
    sClosedList = new PblList<PathNode>;
    sFoundDest = false;
    sComplete = true;
}

void PathFinder::Reset()
{
    sOpenList = 0;
    sSearchedPos = 0;
    sClosedList = 0;
    sObstacles = 0;
    PathNode::sMemoryPool.Reset();
    Obstacle::sMemoryPool.Reset();
}

void PathFinder::AddObstacle(const PblMatrix& rMatrix, const PblVector4& rSize, int eProhibit,
                             unsigned int uName)
{
    Obstacle* pObstacle = new Obstacle(rMatrix, rSize, eProhibit, uName);
    const PblVector3& rPos = rMatrix.GetTranslation();
    pObstacle->SetCollisionCenter(rPos);
    pObstacle->SetCollisionRadius(rSize.w);
    sObstacles->Add(pObstacle, rPos, rSize.w * 2.0f);
}

void PathFinder::CreateGameObjectBarrier(Obstacle*& rpObstacle, GameObject* pObject,
                                         float fSizeX, float fSizeZ,
                                         float fOffsetX, float fOffsetZ, unsigned int uName)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    if (rpObstacle)
    {
        delete rpObstacle;
    }
    if (fSizeX <= 0.0f)
    {
        fSizeX = pObject->m2dRadius;
    }
    if (fSizeZ <= 0.0f)
    {
        fSizeZ = pObject->m2dRadius;
    }
    PblVector4 size;
    size.x = fSizeX;
    size.y = 0.0f;
    size.z = fSizeZ;
    size.w = 0.0f;
    PblMatrix mat = pObject->GetMatrix();
    PblVector3 xAxis = AIUtil::GetSafeNormalXZ(mat.GetXAxis());
    PblVector3 zAxis = AIUtil::GetSafeNormalXZ(mat.GetZAxis());
    PblVector3 offset = zAxis * fOffsetZ + xAxis * fOffsetX;
    mat.m[3][0] += offset.x;
    mat.m[3][1] += offset.y;
    mat.m[3][2] += offset.z;
    rpObstacle = new Obstacle(mat, size, ~32, uName);
    sObstacles->Add(rpObstacle, rpObstacle->GetBoundingCircleCenter(),
                    rpObstacle->GetBoundingCircleRadius() * 2.0f);
}

void PathFinder::DeleteGameObjectBarrier(Obstacle*& rpObstacle)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    if (rpObstacle)
    {
        sObstacles->Remove(rpObstacle);
        delete rpObstacle;
        rpObstacle = 0;
    }
}

void PathFinder::MoveBarrier(Obstacle* pObstacle)
{
    sObstacles->Update(pObstacle, pObstacle->GetBoundingCircleCenter(),
                       pObstacle->GetBoundingCircleRadius() * 2.0f);
}

bool PathFinder::PointValidCallback(const TreeGridObject* pObj, TreeGridCallbackData* pData, float&)
{
    PointValidData* pValid = (PointValidData*)pData;
    const Obstacle* pObstacle = (const Obstacle*)pObj;
    for (int i = 0; i < pValid->mIgnoreCnt; i++)
    {
        if (pObstacle == pValid->mIgnore[i])
        {
            return true;
        }
    }
    if (pObstacle->Prohibits(pValid->mProhibit) && pObstacle->IsPointInside(pValid->mPos, pValid->mRadius))
    {
        pValid->hit = true;
        pValid->hitObs = pObstacle;
        return false;
    }
    return true;
}

bool PathFinder::IsPointValid(const PblVector3& rPos, float fRadius, int eProhibit,
                              const Obstacle** ppHit, const Obstacle** ppIgnore, int iIgnoreCnt)
{
    PointValidData data;
    data.mPos = rPos;
    data.mRadius = fRadius;
    data.mProhibit = eProhibit;
    PblVector3 min(rPos.x - fRadius, -FLT_MAX, rPos.z - fRadius);
    PblVector3 max(rPos.x + fRadius, FLT_MAX, rPos.z + fRadius);
    memcpy(data.mIgnore, ppIgnore, iIgnoreCnt * sizeof(Obstacle*));
    data.mIgnoreCnt = iIgnoreCnt;
    sObstacles->CallbackOnRect(min, max, PointValidCallback, &data);
    if (ppHit)
    {
        *ppHit = data.hitObs;
    }
    return !data.hit;
}

bool PathFinder::IsPointValid(const PblVector3& rPos, const Obstacle** ppHit, const GameObject* pObj)
{
    float fRadius = AIUtil::GetCollisionRadius(pObj);
    int eProhibit = AIUtil::GetAIType(pObj);
    const Obstacle* pIgnore = AIUtil::GetGameObjectBarrier(pObj);
    return IsPointValid(rPos, fRadius, eProhibit, ppHit, &pIgnore, 1);
}

bool PathFinder::PushValidPointCallback(const TreeGridObject* pObj, TreeGridCallbackData* pData, float&)
{
    PushValidPointData* pPush = (PushValidPointData*)pData;
    const Obstacle* pObstacle = (const Obstacle*)pObj;
    for (int i = 0; i < pPush->mIgnoreCnt; i++)
    {
        if (pPush->mIgnore[i] == pObstacle)
        {
            return true;
        }
    }
    if (pObstacle->Prohibits(pPush->mProhibit))
    {
        float fDistSq = FLT_MAX;
        if (pObstacle->IntersectionNewer(pPush->mObsTest, pPush->mRadius, &fDistSq, &pPush->mNormal, 0, 0))
        {
            float fDist = (float)sqrt(fDistSq);
            const PblVector3& rSrc = pPush->mObsTest.mSrc;
            PblVector3 dest(rSrc.x + pPush->mRayDir.x * fDist,
                            rSrc.y + pPush->mRayDir.y * fDist,
                            rSrc.z + pPush->mRayDir.z * fDist);
            ObstacleTest test(rSrc, dest);
            pPush->mTruncated = true;
            pPush->mObsTest = test;
        }
    }
    return true;
}

bool PathFinder::PushValidPoint(const PblVector3& rSrc, PblVector3& rDest, PblVector3& rNormal,
                                float fRadius, int eProhibit, const Obstacle** ppIgnore,
                                int iIgnoreCnt)
{
    PushValidPointData data;
    ObstacleTest test(rSrc, rDest);
    data.mObsTest = test;

    PblVector3 dir(rDest.x - rSrc.x, rDest.y - rSrc.y, rDest.z - rSrc.z);
    PblVector3 dirN;
    D3DXVec3Normalize(&dirN, &dir);
    data.mRayDir = dirN;
    data.mRadius = fRadius;
    data.mProhibit = eProhibit;
    memcpy(data.mIgnore, ppIgnore, iIgnoreCnt * sizeof(Obstacle*));
    data.mIgnoreCnt = iIgnoreCnt;

    sObstacles->CallbackOnFatRay(rSrc, rDest, fRadius * 2.0f, PushValidPointCallback, &data);

    rDest = data.mObsTest.mDest;
    rNormal = data.mNormal;
    return data.mTruncated;
}

bool PathFinder::PushValidPoint(const PblVector3& rSrc, PblVector3& rDest, const GameObject* pObj)
{
    PblVector3 normal;
    float fRadius = AIUtil::GetCollisionRadius(pObj);
    int eProhibit = AIUtil::GetAIType(pObj);
    const Obstacle* pIgnore = AIUtil::GetGameObjectBarrier(pObj);
    return PushValidPoint(rSrc, rDest, normal, fRadius, eProhibit, &pIgnore, 1);
}

bool PathFinder::GetClosestValidPoint(const PblVector3& rPos, PblVector3& rOut, const GameObject* pObj)
{
    float fRadius = AIUtil::GetCollisionRadius(pObj);
    int eProhibit = AIUtil::GetAIType(pObj);
    const Obstacle* pIgnore = AIUtil::GetGameObjectBarrier(pObj);
    return GetClosestValidPoint(rPos, rOut, fRadius, eProhibit, &pIgnore, 1);
}

bool PathFinder::GetClosestValidPoint(const PblVector3&, PblVector3& rOut, float fRadius,
                                      int eProhibit, const Obstacle** ppIgnore, int iIgnoreCnt)
{
    const Obstacle* pHit = 0;
    if (IsPointValid(rOut, fRadius, eProhibit, &pHit, ppIgnore, iIgnoreCnt) == true)
    {
        return true;
    }

    const Obstacle* pObstacle = pHit;
    PblVector3 side[4];
    float fDistSq[4];
    fDistSq[0] = pObstacle->GetDistFromSideXZ(rOut, fRadius, 0, side[0]);
    fDistSq[1] = pObstacle->GetDistFromSideXZ(rOut, fRadius, 1, side[1]);
    fDistSq[2] = pObstacle->GetDistFromSideXZ(rOut, fRadius, 2, side[2]);
    fDistSq[3] = pObstacle->GetDistFromSideXZ(rOut, fRadius, 3, side[3]);

    for (int iTry = 0; iTry < 4; iTry++)
    {
        int iBest = 0;
        float fBest = FLT_MAX;
        PblVector3 best;
        for (int i = 0; i < 4; i++)
        {
            if (fDistSq[i] < fBest)
            {
                fBest = fDistSq[i];
                iBest = i;
                best = side[i];
            }
        }
        if (IsPointValid(best, fRadius, eProhibit, &pHit, ppIgnore, iIgnoreCnt) == true)
        {
            rOut.x = best.x;
            rOut.z = best.z;
            return true;
        }
        fDistSq[iBest] = FLT_MAX;
    }
    return false;
}

float PathFinder::sInvertedTotalCost(const PathNode* pNode)
{
    float fCost = PblMath::Sqrt(SquaredLengthXZ(sDestPos - pNode->GetPos())) + pNode->GetCostSoFar() + 0.01f;
    if (fCost < HEAP_MAX_VALUE)
    {
        return HEAP_MAX_VALUE - fCost;
    }
    return 0.0f;
}

bool PathFinder::GenerateObstacleListCallback(const TreeGridObject* pObj, TreeGridCallbackData* pData,
                                              float&)
{
    ObstacleData* pList = (ObstacleData*)pData;
    if (pList->mLength < 300)
    {
        pList->mArray[pList->mLength] = (const Obstacle*)pObj;
        pList->mLength++;
        return true;
    }
    return false;
}

bool PathFinder::FindClosestObstacleIntersection(const PblVector3& rSrc, const PblVector3& rDest,
                                                 float fRadius, int eProhibit, const Obstacle** ppHit,
                                                 float* pDistSq, bool, const Obstacle** ppIgnore,
                                                 int iIgnoreCnt)
{
    bool bOldRespect = mRespectEnabled;
    mRespectEnabled = true;
    bool bHit = false;

    PblVector3 min((rSrc.x < rDest.x ? rSrc.x : rDest.x) - fRadius, -FLT_MAX,
                   (rSrc.z < rDest.z ? rSrc.z : rDest.z) - fRadius);
    PblVector3 max((rSrc.x > rDest.x ? rSrc.x : rDest.x) + fRadius, FLT_MAX,
                   (rSrc.z > rDest.z ? rSrc.z : rDest.z) + fRadius);

    static ObstacleData data;
    data.mLength = 0;
    sObstacles->CallbackOnRect(min, max, GenerateObstacleListCallback, &data);
    ObstacleTest test(rSrc, rDest);
    PblVector3 normal;

    *pDistSq = FLT_MAX;
    for (int i = 0; i < data.mLength; i++)
    {
        const Obstacle* pObstacle = data.mArray[i];
        int j;
        for (j = 0; j < iIgnoreCnt; j++)
        {
            if (ppIgnore[j] == pObstacle)
            {
                break;
            }
        }
        if (j < iIgnoreCnt)
        {
            continue;
        }
        if (pObstacle->Prohibits(eProhibit))
        {
            float fDistSq = *pDistSq;
            if (pObstacle->IntersectionNewer(test, fRadius, &fDistSq, &normal, 0, 0))
            {
                bHit = true;
                if (fDistSq < *pDistSq)
                {
                    *pDistSq = fDistSq;
                    *ppHit = pObstacle;
                }
            }
        }
    }
    mRespectEnabled = bOldRespect;
    return bHit;
}

bool PathFinder::TrivialIntersectCallback(const TreeGridObject* pObj, TreeGridCallbackData* pData, float&)
{
    TrivialIntersectData* pTrivial = (TrivialIntersectData*)pData;
    const Obstacle* pObstacle = (const Obstacle*)pObj;
    if (pTrivial->mOnlyDynamic && pObstacle->mNameHash != 0)
    {
        return true;
    }
    for (int i = 0; i < pTrivial->mIgnoreCnt; i++)
    {
        if (pTrivial->mIgnore[i] == pObstacle)
        {
            return true;
        }
    }
    float fDistSq = FLT_MAX;
    PblVector3 normal;
    if (pObstacle->Prohibits(pTrivial->mProhibit))
    {
        if (pObstacle->IntersectionNewer(pTrivial->mObsTest, pTrivial->mRadiusVehicle, &fDistSq, &normal, 0, 0))
        {
            pTrivial->hit = true;
            return false;
        }
    }
    return true;
}

bool PathFinder::TestTrivialStraightLineHit(const PblVector3& from, const PblVector3& to,
                                            const GameObject* pObj)
{
    float fRadius = AIUtil::GetCollisionRadius(pObj);
    int eProhibit = AIUtil::GetAIType(pObj);
    const Obstacle* pIgnore = AIUtil::GetGameObjectBarrier(pObj);
    return TestTrivialStraightLineHit(from, to, fRadius, eProhibit, &pIgnore, 1, false);
}

bool PathFinder::TestTrivialStraightLineHit(const PblVector3& from, const PblVector3& to, float fRadius,
                                            int eProhibit, const Obstacle* const* ppIgnore, int iIgnoreCnt,
                                            bool bOnlyDynamic)
{
    float fDX = from.x - to.x;
    float fDY = from.y - to.y;
    float fDZ = from.z - to.z;
    if (fDX * fDX + fDY * fDY + fDZ * fDZ < EPSILON)
    {
        return false;
    }

    PblVector3 min((to.x < from.x ? to.x : from.x) - fRadius, -FLT_MAX,
                   (to.z < from.z ? to.z : from.z) - fRadius);
    PblVector3 max((to.x > from.x ? to.x : from.x) + fRadius, FLT_MAX,
                   (to.z > from.z ? to.z : from.z) + fRadius);
    static TrivialIntersectData data;

    ObstacleTest test(from, to);

    data.mObsTest = test;
    data.mProhibit = eProhibit;
    data.mRadiusVehicle = fRadius;
    memcpy(data.mIgnore, ppIgnore, iIgnoreCnt * sizeof(Obstacle*));
    data.mOnlyDynamic = bOnlyDynamic;
    data.mIgnoreCnt = iIgnoreCnt;
    data.hit = false;
    sObstacles->CallbackOnRect(min, max, TrivialIntersectCallback, &data);
    return data.hit;
}

bool PathFinder::sSamePosXZ(const PblVector3& a, const PblVector3& b)
{
    return SquaredLengthXZ(a - b) < EPSILON * EPSILON;
}

void PathFinder::sExpandNode(PathFinder::PathNode* pParent, const PblVector3& rPos, int iDepth)
{
    using namespace PathFinder;

    if (iDepth >= 32)
    {
        return;
    }

    float fPerp = DotProduct(rPos - sDestPos, sPerpVec);
    if (fabsf(fPerp) > sPerpLength)
    {
        return;
    }

    int iSearched = sSearchedPos->GetLength();
    for (int i = 0; i < iSearched; i++)
    {
        if (sSamePosXZ(rPos, (*sSearchedPos)[i]))
        {
            return;
        }
    }
    sSearchedPos->Append(rPos);

    const Obstacle* pHit = 0;
    float fDistSq = -1.0f;

    if (FindClosestObstacleIntersection(pParent->GetPos(), rPos, sRadiusVehicle, sProhibit, &pHit,
                                        &fDistSq, false, sIgnore, sIgnoreCnt))
    {
        PblVector3 vLeft;
        PblVector3 vRight;
        pHit->FindCorners(pParent->GetPos(), rPos, sRadiusVehicle, &vLeft, &vRight);
        PathFinder::sExpandNode(pParent, vLeft, iDepth + 1);
        PathFinder::sExpandNode(pParent, vRight, iDepth + 1);
        return;
    }

    float fDX = pParent->GetPos().x - rPos.x;
    float fDZ = pParent->GetPos().z - rPos.z;
    float fDist = PblMath::Sqrt(fDZ * fDZ + fDX * fDX);
    float fCost = pParent->GetCostSoFar() + fDist;

    for (int i = 0; i < sOpenList->GetCount(); i++)
    {
        PathNode* pNode = sOpenList->Get(i);
        if (sSamePosXZ(rPos, pNode->GetPos()))
        {
            if (pNode->GetCostSoFar() > fCost)
            {
                pNode->Set(rPos, fDist, pParent);
                sOpenList->ReplaceLowest(pNode, sInvertedTotalCost(pNode), i);
            }
            return;
        }
    }

    for (PblList<PathNode>::Itor it(*sClosedList); (PathNode*)it; ++it)
    {
        PathNode* pNode = it;
        if (sSamePosXZ(rPos, pNode->GetPos()))
        {
            if (pNode->GetCostSoFar() > fCost)
            {
                pNode->Set(rPos, fDist, pParent);
            }
            return;
        }
    }

    PathNode* pNode = new PathNode(rPos, PblMath::Sqrt(SquaredLengthXZ(rPos - pParent->GetPos())),
                                   pParent);
    if (pNode)
    {
        sOpenList->Push(pNode, sInvertedTotalCost(pNode));
    }
}

void PathFinder::NewPathFind(const PblVector3& vStart, const PblVector3& vGoal, float fRadius,
                             int eProhibit, const Obstacle** ppIgnore, int iIgnoreCnt)
{
    if (!IsPointValid(vGoal, fRadius, eProhibit, 0, ppIgnore, iIgnoreCnt))
    {
        sComplete = true;
        sFoundDest = false;
        return;
    }

    while (!sOpenList->IsEmpty())
    {
        PathNode* pNode = sOpenList->Get(0);
        sOpenList->Pop();
        delete pNode;
    }
    for (PblList<PathNode>::Itor it(*sClosedList); (PathNode*)it;)
    {
        PathNode* pNode = it;
        ++it;
        sClosedList->Remove(&pNode->mNode);
        delete pNode;
    }

    sSrcPos = vStart;
    sDestPos = vGoal;
    sProhibit = eProhibit;
    sIgnoreCnt = iIgnoreCnt;
    sRadiusVehicle = fRadius;
    memcpy(sIgnore, ppIgnore, iIgnoreCnt * sizeof(Obstacle*));

    PblVector3 vDir(vGoal.x - vStart.x, 0.0f, vGoal.z - vStart.z);
    sComplete = false;
    sFoundDest = false;
    sPausedAtFinish = 0;
    sPerpLength = PblMath::Sqrt(vDir.x * vDir.x + vDir.y * vDir.y + vDir.z * vDir.z);
    float fInv = 1.0f / sPerpLength;
    sPerpVec = PblVector3(vDir.z * fInv, 0.0f, -(vDir.x * fInv));
    if (sPerpLength <= 25.0f)
    {
        sPerpLength = 25.0f;
    }

    if (!AIPath::sMemoryPool.IsFull() && AIPathNode::sMemoryPool.IsSufficientSpace(32) &&
        !PathNode::sMemoryPool.IsFull())
    {
        PathNode* pNode = new PathNode(vStart, 0.0f, 0);
        if (pNode)
        {
            sOpenList->Push(pNode, sInvertedTotalCost(pNode));
        }
    }
}

bool PathFinder::IsCompleted()
{
    return sComplete;
}

bool PathFinder::GetPausedAtFinish()
{
    return sPausedAtFinish > 0;
}

void PathFinder::UpdatePathFind()
{
    if (sPausedAtFinish > 0)
    {
        if (--sPausedAtFinish <= 0)
        {
            sComplete = true;
        }
        return;
    }

    while (!sOpenList->IsEmpty())
    {
        if (!PathManager::IsWithinTimeConstraint())
        {
            if (!sOpenList->IsEmpty())
            {
                return;
            }
            break;
        }

        sSearchedPos->Clear();
        PathNode* pNode = sOpenList->Get(0);
        if (sSamePosXZ(pNode->GetPos(), sDestPos))
        {
            sFoundDest = true;
            break;
        }

        sOpenList->Pop();
        sClosedList->Add(&pNode->mNode, pNode);
        int iDepth = 0;
        for (const PathNode* p = pNode; p; p = p->mParentNode)
        {
            iDepth++;
        }
        PathFinder::sExpandNode(pNode, sDestPos, iDepth);
    }

    if (AIDebug::PauseAfterPathFind())
    {
        sPausedAtFinish = 2;
        return;
    }
    sComplete = true;
}

void PathFinder::CancelPathFind()
{
    sComplete = true;
}

AIPath* PathFinder::GetPathResult()
{
    AIPath* pPath = 0;
    if (sFoundDest)
    {
        pPath = new AIPath;
        if (pPath)
        {
            float fLastY = 0.0f;
            for (const PathNode* pNode = sOpenList->Get(0); pNode; pNode = pNode->mParentNode)
            {
                PblVector3 vPos = pNode->GetPos();
                if (fabsf(vPos.y) < EPSILON)
                {
                    vPos.y = fLastY;
                }
                else
                {
                    fLastY = vPos.y;
                }
                pPath->Prepend(vPos, 0);
            }
        }
    }
    else
    {
        ++gPathResultFailureCount;
    }
    return pPath;
}

bool AIDebug::PauseAfterPathFind()
{
    return false;
}
#include <new>
