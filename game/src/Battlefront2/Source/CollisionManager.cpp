#include "stage4_prof.h"
#include <math.h>

#include "CollisionManager.h"
#include "CameraManager.h"
#include "CollisionModel.h"
#include "CollisionObject.h"
#include "EntityMine.h"
#include "EntityTerrain.h"
#include "EntityWater.h"
#include "Ordnance.h"
#include "GameObject.h"
#include "NetGame.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Util/RedRegion.h"
#include "RedEngineFL/Util/RedStack.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "Restrictor.h"

#include <d3dx9math.h>
#include "TreeGridCache.h"
#include "PebbleFL/Common/PblMath.h"
extern "C" int g_r0SimFast;

namespace TeamManager
{
void AddObject(GameObject* pObject);
void RemoveObject(GameObject* pObject);
}

class CollisionObjectCallbackData : public TreeGridCallbackData
{
public:
    void SetObjectTypeFilter(int iFilter) { mData[0] = iFilter; }
    int GetObjectTypeFilter() const { return mData[0]; }
};

struct CollectData : public CollisionObjectCallbackData
{
    PblVector3 mMinPos;
    PblVector3 mMaxPos;
    PblVector3 mCenter;
    float mRadius;
    CollisionObject* mMe;
    CollisionObject* mArray[100];
    int mLength;
};

struct GetObjectsRectData : public CollisionObjectCallbackData
{
    GameObject** mArray;
    int mMaxLength;
    int mLength;
    PblVector3 mMinPos;
    PblVector3 mMaxPos;
    const GameObject* mMe;
};

struct GetObjectsRangeData : public CollisionObjectCallbackData
{
    GameObject** mArray;
    int mMaxLength;
    int mLength;
    PblVector3 mCenter;
    float mRadius;
    const GameObject* mMe;
};

struct GetObjectsRegionData : public CollisionObjectCallbackData
{
    GameObject** mArray;
    int mMaxLength;
    int mLength;
    const RedRegion* mRegion;
    const GameObject* mMe;
};

struct RayData : public CollisionObjectCallbackData
{
    CollisionObject* mFirstHit;
    GameObject** mIgnore;
    int mIgnoreCount;
    PblVector3 mStartPos;
    PblVector3 mDirection;
    float mLength;
    PblVector3* mNormal;
    bool mRayTestFlag;
    int* mBodyID;
    bool mOrdnanceCollision;
};

PblVector3 Min(const PblVector3& a, const PblVector3& b)
{
    return PblVector3(b.x > a.x ? a.x : b.x, b.y > a.y ? a.y : b.y, b.z > a.z ? a.z : b.z);
}

PblVector3 Max(const PblVector3& a, const PblVector3& b)
{
    return PblVector3(a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y, a.z > b.z ? a.z : b.z);
}

static const int kDefaultRayFilter = COLL_SOFT | COLL_ASTEROID | COLL_RIGID | COLL_STATIC | COLL_ATTACHED |
                                     COLL_TERRAIN;

static const int kDefaultObjectFilter = COLL_SOFT | COLL_ASTEROID | COLL_RIGID | COLL_STATIC;

CollisionManager* CollisionManager::sInstance;

CollisionManager* CollisionManager::sHostInstance;

CollisionManager* CollisionManager::sClientInstance;

extern PblVector3 sMinPos;
extern PblVector3 sMaxPos;

bool CollisionManager::CreateClient()
{
    if (!NetGame::IsOneWorld())
    {
        sClientInstance = new CollisionManager(sMinPos, sMaxPos);
        sClientInstance->mTerrain = sHostInstance->mTerrain;
    }
    else
    {
        sClientInstance = 0;
        sHostInstance->DeactivateThread();
        sHostInstance->mOrdnanceUpdate.DeactivateThread();
        sHostInstance->ActivateThread(-10, PER_TURN);
        sHostInstance->mOrdnanceUpdate.ActivateThread(-60, PER_LOCAL_TURN);
    }
    return true;
}

bool CollisionManager::DestroyClient()
{
    if (sClientInstance)
    {
        delete sClientInstance;
        sClientInstance = 0;
    }
    return true;
}

void CollisionManager::EnterClient()
{
    if (!NetGame::IsOneWorld())
    {
        sInstance = sClientInstance;
    }
}

void CollisionManager::LeaveClient()
{
    if (!NetGame::IsOneWorld())
    {
        sInstance = sHostInstance;
    }
}

static PblList<CollisionObject>::Itor* sSafetyIt;

static CollisionObject** sSafetyObjPointer;

static CollisionObject** sSafetyColliderPointer;

static inline PblList<CollisionObject>::Node* CollisionNode(CollisionObject* pObject)
{

    return &pObject->mCollisionObjectNode;
}

void PerformSafeRemove(CollisionObject* pObject)
{
    if (sSafetyColliderPointer && pObject == *sSafetyColliderPointer)
    {
        *sSafetyColliderPointer = 0;
    }
    if (sSafetyObjPointer && pObject == *sSafetyObjPointer)
    {
        *sSafetyObjPointer = 0;
    }
    if (sSafetyIt && sSafetyIt->GetNode()->_pObject == pObject)
    {
        ++*sSafetyIt;
    }
}

bool CollisionManager::I_AddBody(CollisionObject* pObject, PblList<CollisionObject>& list)
{
    PblList<CollisionObject>::Node* pNode = CollisionNode(pObject);
    if (pNode->IsInList())
    {
        return false;
    }

    list.Add(pNode, pObject);
    if (mTreeGrid)
    {
        const float f2dRadius = pObject->m2dRadius;
        const float fRadius = pObject->GetCollisionRadius();
        const PblVector3& vCenter = pObject->GetCollisionCenter();
        mTreeGrid->Add(pObject, vCenter, fRadius * 2.0f, f2dRadius * 2.0f);
    }

    GameObject* pGameObject = pObject->GetGameObject();
    if (pGameObject)
    {
        TeamManager::AddObject(pGameObject);
    }
    return true;
}

bool CollisionManager::I_AddOrdnance(Ordnance* pOrdnance)
{
    if (pOrdnance->mCollisionManagerNode.IsInList())
    {
        return false;
    }
    mOrdnance.Add(&pOrdnance->mCollisionManagerNode, pOrdnance);
    return true;
}

bool CollisionManager::I_RemoveOrdnance(Ordnance* pOrdnance)
{
    if (!pOrdnance->mCollisionManagerNode.IsInList())
    {
        return false;
    }
    mOrdnance.Remove(&pOrdnance->mCollisionManagerNode);
    return true;
}

bool CollisionManager::I_DeactivateItem(CollisionObject* pObject)
{
    CollisionManager* pManager = this;
    PerformSafeRemove(pObject);
    PblList<CollisionObject>::Node* pNode = &pObject->mCollisionObjectNode;
    if (!pNode->IsInList())
    {
        return false;
    }

    GameObject* pGameObject = pObject->GetGameObject();
    if (pGameObject)
    {
        TeamManager::RemoveObject(pGameObject);
    }
    if (pObject->GetCollisionType() == COLL_ITEM)
    {
        pManager->mItemBodies.Remove(pNode);
    }
    return true;
}

bool CollisionManager::I_RemoveBody(CollisionObject* pObject)
{
    PerformSafeRemove(pObject);

    PblList<CollisionObject>::Node* pNode = CollisionNode(pObject);
    if (!pNode->IsInList())
    {
        if (pObject->GetCollisionType() == COLL_ITEM)
        {
            if (mTreeGrid && pObject->mTreeGridCellIndex >= 0)
            {
                mTreeGrid->Remove(pObject);
            }
            GameObject* pGameObject = pObject->GetGameObject();
            if (pGameObject)
            {
                TeamManager::RemoveObject(pGameObject);
            }
        }
        return false;
    }

    if (mTreeGrid)
    {
        mTreeGrid->Remove(pObject);
    }
    GameObject* pGameObject = pObject->GetGameObject();
    if (pGameObject)
    {
        TeamManager::RemoveObject(pGameObject);
    }

    switch (pObject->GetCollisionType())
    {
    case COLL_UNKNOWN:
        return false;
    case COLL_ITEM:
        mItemBodies.Remove(pNode);
        break;
    case COLL_SOFT:
        mSoftBodies.Remove(pNode);
        break;
    case COLL_ASTEROID:
        mAsteroidBodies.Remove(pNode);
        break;
    case COLL_RIGID:
        mRigidBodies.Remove(pNode);
        break;
    case COLL_STATIC:
        mStaticBodies.Remove(pNode);
        break;
    case COLL_ATTACHED:
        mAttachedBodies.Remove(pNode);
        break;
    case COLL_LEAFPATCH:
        mLeafPatchBodies.Remove(pNode);
        break;
    case COLL_SHIELD:
        mShieldBodies.Remove(pNode);
        break;
    }
    return true;
}

bool CollisionManager::Destroy()
{
    if (sInstance)
    {
        delete sHostInstance;
        sHostInstance = 0;
        sInstance = 0;
        return true;
    }
    return false;
}

bool CollisionManager::AddItemBody(CollisionObject* pObject)
{
    if (sInstance && sInstance->I_AddBody(pObject, sInstance->mItemBodies))
    {
        pObject->mLastPosition = pObject->GetPosition();
        pObject->SetCollisionType(COLL_ITEM);
        return true;
    }
    return false;
}

bool CollisionManager::AddSoftBody(CollisionObject* pObject)
{
    if (sInstance && sInstance->I_AddBody(pObject, sInstance->mSoftBodies))
    {
        pObject->mLastPosition = pObject->GetPosition();
        pObject->SetCollisionType(COLL_SOFT);
        return true;
    }
    return false;
}

bool CollisionManager::AddRigidBody(CollisionObject* pObject)
{
    if (sInstance && sInstance->I_AddBody(pObject, sInstance->mRigidBodies))
    {
        pObject->mLastPosition = pObject->GetPosition();
        pObject->SetCollisionType(COLL_RIGID);
        return true;
    }
    return false;
}

bool CollisionManager::AddAsteroidBody(CollisionObject* pObject)
{
    if (sInstance && sInstance->I_AddBody(pObject, sInstance->mAsteroidBodies))
    {
        pObject->mLastPosition = pObject->GetPosition();
        pObject->SetCollisionType(COLL_ASTEROID);
        return true;
    }
    return false;
}

bool CollisionManager::AddStaticBody(CollisionObject* pObject)
{
    if (sInstance && sInstance->I_AddBody(pObject, sInstance->mStaticBodies))
    {
        pObject->mLastPosition = pObject->GetPosition();
        pObject->SetCollisionType(COLL_STATIC);
        return true;
    }
    return false;
}

bool CollisionManager::AddAttachedBody(CollisionObject* pObject)
{
    if (sInstance && sInstance->I_AddBody(pObject, sInstance->mAttachedBodies))
    {
        pObject->mLastPosition = pObject->GetPosition();
        pObject->SetCollisionType(COLL_ATTACHED);
        return true;
    }
    return false;
}

bool CollisionManager::AddLeafPatchBody(CollisionObject* pObject)
{
    if (sInstance && sInstance->I_AddBody(pObject, sInstance->mLeafPatchBodies))
    {
        pObject->mLastPosition = pObject->GetPosition();
        pObject->SetCollisionType(COLL_LEAFPATCH);
        return true;
    }
    return false;
}

bool CollisionManager::AddShieldBody(CollisionObject* pObject)
{
    if (sInstance && sInstance->I_AddBody(pObject, sInstance->mShieldBodies))
    {
        pObject->mLastPosition = pObject->GetPosition();
        pObject->SetCollisionType(COLL_SHIELD);
        return true;
    }
    return false;
}

bool CollisionManager::AddOrdnance(Ordnance* pOrdnance)
{
    if (sInstance)
    {
        return sInstance->I_AddOrdnance(pOrdnance);
    }
    return false;
}

bool CollisionManager::RemoveBody(CollisionObject* pObject)
{
    if (sInstance)
    {
        return sInstance->I_RemoveBody(pObject);
    }
    return false;
}

bool CollisionManager::RemoveOrdnance(Ordnance* pOrdnance)
{
    if (sInstance)
    {
        return sInstance->I_RemoveOrdnance(pOrdnance);
    }
    return false;
}

bool CollisionManager::SetTerrain(EntityTerrain* pTerrain)
{
    if (sInstance)
    {
        sInstance->mTerrain = pTerrain;
        return true;
    }
    return false;
}

bool CollisionManager::SetWater(EntityWater* pWater)
{
    if (sInstance)
    {
        sInstance->mWater = pWater;
        return true;
    }
    return false;
}

int CollisionManager::GetObjectsInRect(const PblVector3& vMin, const PblVector3& vMax, GameObject** const pObjects,
                                       int iMaxCount, const GameObject* pIgnore, int iFilter)
{
    if (sInstance)
    {
        return sInstance->I_GetObjectsInRect(vMin, vMax, pObjects, iMaxCount, pIgnore, iFilter);
    }
    return 0;
}

int CollisionManager::GetObjectsInRange(const PblVector3& vCenter, float fRadius, GameObject** const pObjects,
                                        int iMaxCount, const GameObject* pIgnore, int iFilter)
{
    if (sInstance)
    {
        if (iFilter == 0)
        {
            iFilter = kDefaultObjectFilter;
        }
        return sInstance->I_GetObjectsInRange(vCenter, fRadius, pObjects, iMaxCount, pIgnore, iFilter);
    }
    return 0;
}

int CollisionManager::GetObjectsInFatRay(const PblVector3& vFrom, const PblVector3& vTo, float fRadius,
                                         GameObject** const pObjects, int iMaxCount, const GameObject* pIgnore,
                                         int iFilter)
{
    if (sInstance)
    {
        return sInstance->I_GetObjectsInFatRay(vFrom, vTo, fRadius, pObjects, iMaxCount, pIgnore, iFilter);
    }
    return 0;
}

int CollisionManager::GetObjectsInRegion(const RedRegion& rRegion, GameObject** const pObjects, int iMaxCount,
                                         const GameObject* pIgnore, int iFilter)
{
    if (sInstance)
    {
        return sInstance->I_GetObjectsInRegion(rRegion, pObjects, iMaxCount, pIgnore,
                                               iFilter == 0 ? kDefaultObjectFilter : iFilter);
    }
    return 0;
}

float CollisionManager::RayHit(const PblVector3& vStart, const PblVector3& vEnd, CollisionObject*& pHitObject,
                               PblVector3* pNormal, const GameObject** const pIgnore, int iIgnoreCount,
                               int iFilter, bool bOrdnance)
{
    if (sInstance)
    {
        PblVector3 vDelta = vEnd - vStart;
        float fLength = Length(vDelta);
        if (fLength != 0.0f)
        {
            PblVector3 vDir = vDelta / fLength;
            return RayHit(vStart, vDir, fLength, pHitObject, pNormal, pIgnore, iIgnoreCount, iFilter, bOrdnance);
        }
    }
    return 1.0f;
}

float CollisionManager::RayHit(const PblVector3& vStart, const PblVector3& vDir, float fLength,
                               CollisionObject*& pHitObject, PblVector3* pNormal, const GameObject** const pIgnore,
                               int iIgnoreCount, int iFilter, bool bOrdnance)
{
    S4P_COUNT(PF_RAYHIT);
    pHitObject = NULL;
    float fHit = 1.0f;
    if (fLength != 0.0f && sInstance)
    {
        fHit = sInstance->I_RayHit(vStart, vDir, fLength, pHitObject, pNormal, pIgnore, iIgnoreCount,
                                   iFilter == 0 ? kDefaultRayFilter : iFilter, &sInstance->mLastRayHitBodyId,
                                   bOrdnance);
    }
    return fHit;
}

bool CollisionManager::RayTest(const PblVector3& vStart, const PblVector3& vEnd, const GameObject** const pIgnore,
                               int iIgnoreCount, int iFilter)
{
    if (sInstance)
    {
        PblVector3 vDelta = vEnd - vStart;
        float fLength = Length(vDelta);
        if (fLength != 0.0f)
        {
            PblVector3 vDir = vDelta / fLength;
            return sInstance->I_RayTest(vStart, vDir, fLength, pIgnore, iIgnoreCount,
                                        iFilter == 0 ? kDefaultRayFilter : iFilter);
        }
    }
    return false;
}

bool CollisionManager::RayTest(const PblVector3& vStart, const PblVector3& vDir, float fLength,
                               const GameObject** const pIgnore, int iIgnoreCount, int iFilter)
{
    if (sInstance)
    {
        if (!iFilter)
        {
            iFilter = kDefaultRayFilter;
        }
        return sInstance->I_RayTest(vStart, vDir, fLength, pIgnore, iIgnoreCount, iFilter);
    }
    return false;
}

CollisionManager::CollisionManager(const PblVector3& vMin, const PblVector3& vMax)
    : mOrdnanceUpdate(this)
{
    float fSize = Max(vMax.x - vMin.x, vMax.z - vMin.z);
    mTreeGrid = new TreeGrid(vMin, vMax, fSize / 64.0f * 0.999f);
    ActivateThread(-10, PER_TURN);
    mOrdnanceUpdate.ActivateThread(-60, PER_LOCAL_TURN);
    mUpdateRestrictedCounter = 0;
    mWater = NULL;
    mMaxCollisionDistanceSq = 3600.0f;
}

CollisionManager::~CollisionManager()
{
    mOrdnanceUpdate.DeactivateThread();
    DeactivateThread();
    delete mTreeGrid;
    mOrdnance.Clear();
    mItemBodies.Clear();
    mSoftBodies.Clear();
    mRigidBodies.Clear();
    mAsteroidBodies.Clear();
    mStaticBodies.Clear();
    mAttachedBodies.Clear();
    mLeafPatchBodies.Clear();
    mShieldBodies.Clear();
}

void CollisionManager::BeginList(PblList<CollisionObject>::Itor& itor)
{
    itor = PblList<CollisionObject>::Itor(sInstance->mStaticBodies);
}

void CollisionManager::ListObjects(PblList<CollisionObject>::Itor& itor, CollisionObject** const pObjects,
                                   int& iCount)
{
    int iMaxCount = iCount;
    iCount = 0;
    while (iCount < iMaxCount)
    {
        CollisionObject* pObject = itor;
        if (!pObject)
        {
            PblList<CollisionObject>* pList = itor.GetNode()->GetList();
            if (pList == &sInstance->mStaticBodies)
            {
                itor = PblList<CollisionObject>::Itor(sInstance->mRigidBodies);
            }
            else if (pList == &sInstance->mRigidBodies)
            {
                itor = PblList<CollisionObject>::Itor(sInstance->mAsteroidBodies);
            }
            else
            {
                return;
            }
        }
        else
        {
            pObjects[iCount++] = pObject;
            ++itor;
        }
    }
}

bool CollisionManager::CollectDataCallback(const TreeGridObject* pTreeObject, TreeGridCallbackData* pData,
                                           float& fDist)
{
    CollisionObject* pObject = (CollisionObject*)pTreeObject;
    CollectData* pCollect = (CollectData*)pData;

    if (pObject == pCollect->mMe)
    {
        return true;
    }
    if (pCollect->mMinPos.x > pObject->mAABB._vMax.x)
    {
        return true;
    }
    if (pCollect->mMinPos.z > pObject->mAABB._vMax.z)
    {
        return true;
    }
    if (pObject->mAABB._vMin.x > pCollect->mMaxPos.x)
    {
        return true;
    }
    if (pObject->mAABB._vMin.z > pCollect->mMaxPos.z)
    {
        return true;
    }
    if (pCollect->mMinPos.y > pObject->mAABB._vMax.y)
    {
        return true;
    }
    if (pObject->mAABB._vMin.y > pCollect->mMaxPos.y)
    {
        return true;
    }

    pCollect->mArray[pCollect->mLength++] = pObject;
    if (pCollect->mLength == 100)
    {
        return false;
    }
    return true;
}

bool CollisionManager::GetObjectsRectCallback(const TreeGridObject* pTreeObject, TreeGridCallbackData* pData,
                                              float& fDist)
{
    CollisionObject* pObject = (CollisionObject*)pTreeObject;
    if (!pObject)
    {
        return true;
    }

    GetObjectsRectData* pRect = (GetObjectsRectData*)pData;
    GameObject* pGameObject = pObject->GetGameObject();
    if (pRect->GetObjectTypeFilter() != COLL_LEAFPATCH && (!pGameObject || pGameObject == pRect->mMe))
    {
        return true;
    }

    pRect->mArray[pRect->mLength++] = pGameObject;
    if (pRect->mLength == pRect->mMaxLength)
    {
        return false;
    }
    return true;
}

bool CollisionManager::GetObjectsRayCallback(const TreeGridObject* pTreeObject, TreeGridCallbackData* pData,
                                             float& fDist)
{
    CollisionObject* pObject = (CollisionObject*)pTreeObject;
    if (!pObject)
    {
        return true;
    }

    GetObjectsRectData* pRay = (GetObjectsRectData*)pData;
    GameObject* pGameObject = pObject->GetGameObject();
    if (pRay->GetObjectTypeFilter() != COLL_LEAFPATCH && (!pGameObject || pGameObject == pRay->mMe))
    {
        return true;
    }

    pRay->mArray[pRay->mLength++] = pGameObject;
    if (pRay->mLength == pRay->mMaxLength)
    {
        return false;
    }
    return true;
}

bool CollisionManager::I_GetObjectsFromList(const PblVector3& vMin, const PblVector3& vMax,
                                            TreeGridCallback pCallback, TreeGridCallbackData* pData,
                                            PblList<CollisionObject>& list)
{
    PblList<CollisionObject>::Itor it(list);
    float fDist = 1.0f;
    while (CollisionObject* pObject = it)
    {
        ++it;
        PblVector3 vCenter;
        vCenter = pObject->GetCollisionCenter();
        float fRadius = pObject->GetCollisionRadius();

        bool bOverlaps = true;
        for (int i = 0; i < 3; ++i)
        {
            if (vMax[i] < vCenter[i] - fRadius || vCenter[i] + fRadius < vMin[i])
            {
                bOverlaps = false;
                break;
            }
        }
        if (bOverlaps && !pCallback(pObject, pData, fDist))
        {
            return false;
        }
    }
    return true;
}

void CollisionManager::I_GetObjectsFromLists(const PblVector3& vMin, const PblVector3& vMax,
                                             TreeGridCallback pCallback, int iFilter, TreeGridCallbackData* pData)
{
    if ((iFilter & COLL_ITEM) && !I_GetObjectsFromList(vMin, vMax, pCallback, pData, mItemBodies))
    {
        return;
    }
    if ((iFilter & COLL_SOFT) && !I_GetObjectsFromList(vMin, vMax, pCallback, pData, mSoftBodies))
    {
        return;
    }
    if ((iFilter & COLL_RIGID) && !I_GetObjectsFromList(vMin, vMax, pCallback, pData, mRigidBodies))
    {
        return;
    }
    if ((iFilter & COLL_ASTEROID) && !I_GetObjectsFromList(vMin, vMax, pCallback, pData, mAsteroidBodies))
    {
        return;
    }
    if ((iFilter & COLL_STATIC) && !I_GetObjectsFromList(vMin, vMax, pCallback, pData, mStaticBodies))
    {
        return;
    }
    if ((iFilter & COLL_ATTACHED) && !I_GetObjectsFromList(vMin, vMax, pCallback, pData, mAttachedBodies))
    {
        return;
    }
    if ((iFilter & COLL_LEAFPATCH) && !I_GetObjectsFromList(vMin, vMax, pCallback, pData, mLeafPatchBodies))
    {
        return;
    }
    if (iFilter & COLL_SHIELD)
    {
        I_GetObjectsFromList(vMin, vMax, pCallback, pData, mShieldBodies);
    }
}

int CollisionManager::I_GetObjectsInRect(const PblVector3& vMin, const PblVector3& vMax, GameObject** const pObjects,
                                         int iMaxCount, const GameObject* pIgnore, int iFilter)
{
    GetObjectsRectData data;
    data.mArray = pObjects;
    data.SetObjectTypeFilter(iFilter);
    data.mLength = 0;
    data.mMaxLength = iMaxCount;
    data.mMinPos = vMin;
    data.mMaxPos = vMax;
    data.mMe = (GameObject*)pIgnore;

    if (mTreeGrid)
    {
        TreeGridCache::CallbackOnRect(mTreeGrid, vMin, vMax, GetObjectsRectCallback, &data);
    }
    else
    {
        I_GetObjectsFromLists(vMin, vMax, GetObjectsRectCallback, iFilter, &data);
    }
    return data.mLength;
}

bool CollisionManager::GetObjectsRangeCallback(const TreeGridObject* pTreeObject, TreeGridCallbackData* pData,
                                               float& fDist)
{
    CollisionObject* pObject = (CollisionObject*)pTreeObject;
    if (!pObject)
    {
        return true;
    }

    GetObjectsRangeData* pRange = (GetObjectsRangeData*)pData;
    GameObject* pGameObject = pObject->GetGameObject();
    if (pRange->GetObjectTypeFilter() != COLL_LEAFPATCH && (!pGameObject || pGameObject == pRange->mMe))
    {
        return true;
    }

    PblVector3 vCenter;
    vCenter = pObject->GetCollisionCenter();
    float fReach = pRange->mRadius + pObject->GetCollisionRadius();
    float fDZ = pRange->mCenter.z - vCenter.z;
    float fDX = pRange->mCenter.x - vCenter.x;
    if (fDX * fDX + fDZ * fDZ > fReach * fReach)
    {
        return true;
    }

    pRange->mArray[pRange->mLength++] = pGameObject;
    if (pRange->mLength == pRange->mMaxLength)
    {
        return false;
    }
    return true;
}

int CollisionManager::I_GetObjectsInRange(const PblVector3& vCenter, float fRadius, GameObject** const pObjects,
                                          int iMaxCount, const GameObject* pIgnore, int iFilter)
{
    GetObjectsRangeData data;
    data.SetObjectTypeFilter(iFilter);
    data.mMaxLength = iMaxCount;
    data.mArray = pObjects;
    data.mMe = pIgnore;
    data.mLength = 0;
    data.mCenter = vCenter;
    data.mRadius = fRadius;

    if (mTreeGrid)
    {
        TreeGridCache::CallbackOnRect(mTreeGrid, vCenter - PblVector3(fRadius, fRadius, fRadius),
                                      vCenter + PblVector3(fRadius, fRadius, fRadius),
                                      GetObjectsRangeCallback, &data);
    }
    else
    {
        I_GetObjectsFromLists(vCenter - PblVector3(fRadius, fRadius, fRadius),
                              vCenter + PblVector3(fRadius, fRadius, fRadius),
                              GetObjectsRangeCallback, iFilter, &data);
    }
    return data.mLength;
}

bool CollisionManager::GetObjectsRegionCallback(const TreeGridObject* pTreeObject, TreeGridCallbackData* pData,
                                                float& fDist)
{
    CollisionObject* pObject = (CollisionObject*)pTreeObject;
    if (!pObject)
    {
        return true;
    }

    GetObjectsRegionData* pRegion = (GetObjectsRegionData*)pData;
    GameObject* pGameObject = pObject->GetGameObject();
    if (pRegion->GetObjectTypeFilter() != COLL_LEAFPATCH && (!pGameObject || pGameObject == pRegion->mMe))
    {
        return true;
    }

    PblVector3 vCenter;
    vCenter = pObject->GetCollisionCenter();
    if (!pRegion->mRegion->DoesSphereIntersect(vCenter, pObject->GetCollisionRadius()))
    {
        return true;
    }

    pRegion->mArray[pRegion->mLength++] = pGameObject;
    if (pRegion->mLength == pRegion->mMaxLength)
    {
        return false;
    }
    return true;
}

int CollisionManager::I_GetObjectsInRegion(const RedRegion& rRegion, GameObject** const pObjects, int iMaxCount,
                                           const GameObject* pIgnore, int iFilter)
{
    GetObjectsRegionData data;
    data.SetObjectTypeFilter(iFilter);
    data.mMaxLength = iMaxCount;
    data.mArray = pObjects;
    data.mLength = 0;
    data.mRegion = &rRegion;
    data.mMe = pIgnore;

    PblVector3 vSize(rRegion.mSize.w, rRegion.mSize.w, rRegion.mSize.w);
    PblVector3 vMin = rRegion.mMatrix.GetTranslation() - vSize;
    PblVector3 vMax = rRegion.mMatrix.GetTranslation() + vSize;
    if (mTreeGrid)
    {
        TreeGridCache::CallbackOnRect(mTreeGrid, vMin, vMax, GetObjectsRegionCallback, &data);
    }
    else
    {
        I_GetObjectsFromLists(vMin, vMax, GetObjectsRectCallback, iFilter, &data);
    }
    return data.mLength;
}

int CollisionManager::I_GetObjectsInFatRay(const PblVector3& vFrom, const PblVector3& vTo, float fRadius,
                                           GameObject** const pObjects, int iMaxCount, const GameObject* pIgnore,
                                           int iFilter)
{
    GetObjectsRectData data;
    data.SetObjectTypeFilter(iFilter);
    data.mLength = 0;
    data.mMaxLength = iMaxCount;
    data.mArray = pObjects;
    data.mMe = (GameObject*)pIgnore;

    if (mTreeGrid)
    {
        mTreeGrid->CallbackOnFatRay(vFrom, vTo, fRadius, GetObjectsRayCallback, &data);
        return data.mLength;
    }
    return 0;
}

bool CollisionManager::RayCallback(const TreeGridObject* pTreeObject, TreeGridCallbackData* pData, float& fDist)
{
    CollisionObject* pObject = (CollisionObject*)pTreeObject;
    if (!pObject)
    {
        return true;
    }

    RayData* pRay = (RayData*)pData;
    GameObject* pGameObject = pObject->GetGameObject();
    for (int i = 0; i < pRay->mIgnoreCount; ++i)
    {
        if (pGameObject && pGameObject == pRay->mIgnore[i])
        {
            return true;
        }
    }

    float fHit = pObject->RayHit(pRay->mStartPos, pRay->mDirection, pRay->mLength, pRay->mNormal, pRay->mBodyID,
                                 pRay->mOrdnanceCollision, 0.0f);
    if (fHit < 1.0f)
    {
        if (pRay->mRayTestFlag)
        {
            pRay->mLength = 0.0f;
            return false;
        }
        pRay->mFirstHit = pObject;
        pRay->mLength *= fHit;
        fDist = pRay->mLength;
    }
    return true;
}

float CollisionManager::I_RayHit(const PblVector3& vStart, const PblVector3& vDir, float fLength,
                                 CollisionObject*& pHitObject, PblVector3* pNormal, const GameObject** const pIgnore,
                                 int iIgnoreCount, int iFilter, int* pBodyId, bool bOrdnance)
{
    RayData data;
    data.SetObjectTypeFilter(iFilter);
    data.mFirstHit = NULL;
    data.mRayTestFlag = false;
    data.mStartPos = vStart;
    data.mDirection = vDir;
    data.mNormal = pNormal;
    data.mIgnore = (GameObject**)pIgnore;
    data.mIgnoreCount = iIgnoreCount;
    data.mLength = fLength;
    data.mBodyID = pBodyId;
    data.mOrdnanceCollision = bOrdnance;

    if ((iFilter & COLL_TERRAIN) && mTerrain)
    {
        float fHit = mTerrain->RayHit(vStart, vDir, fLength, pNormal, pBodyId, false);
        if (fHit < 1.0f)
        {
            data.mFirstHit = mTerrain;
            data.mLength = fHit * data.mLength;
        }
    }
    if ((iFilter & COLL_WATER) && mWater)
    {
        float fHit = mWater->RayHit(vStart, vDir, data.mLength, pNormal, pBodyId, false);
        if (fHit < 1.0f)
        {
            data.mFirstHit = mWater;
            data.mLength = fHit * data.mLength;
        }
    }

    PblVector3 vEnd = vStart + vDir * data.mLength;
    PblVector3 vMin = Min(vStart, vEnd);
    PblVector3 vMax = Max(vStart, vEnd);
    if (mTreeGrid)
    {
        TreeGridCache::CallbackOnLazyRay(mTreeGrid, vStart, vEnd, RayCallback, &data);
    }
    else
    {
        I_GetObjectsFromLists(vMin, vMax, RayCallback, iFilter, &data);
    }

    pHitObject = data.mFirstHit;
    return data.mLength / fLength;
}

bool CollisionManager::I_RayTest(const PblVector3& vStart, const PblVector3& vDir, float fLength,
                                 const GameObject** const pIgnore, int iIgnoreCount, int iFilter)
{
    if ((iFilter & COLL_TERRAIN) && mTerrain->RayTest(vStart, vDir, fLength))
    {
        return true;
    }

    RayData data;
    data.SetObjectTypeFilter(iFilter);
    data.mFirstHit = NULL;
    data.mStartPos = vStart;
    data.mDirection = vDir;
    data.mLength = fLength;
    data.mIgnore = (GameObject**)pIgnore;
    data.mIgnoreCount = iIgnoreCount;
    data.mNormal = NULL;
    data.mRayTestFlag = true;
    data.mBodyID = NULL;
    data.mOrdnanceCollision = true;

    PblVector3 vEnd = vStart + vDir * fLength;
    PblVector3 vMin = Min(vStart, vEnd);
    PblVector3 vMax = Max(vStart, vEnd);
    if (mTreeGrid)
    {
        TreeGridCache::CallbackOnRect(mTreeGrid, vMin, vMax, RayCallback, &data);
    }
    else
    {
        I_GetObjectsFromLists(vMin, vMax, RayCallback, iFilter, &data);
    }
    return data.mLength == 0.0f;
}

void CollisionManager::UpdateSimple(PblList<CollisionObject>& list, int iFilter)
{
    S4P_RSCOPE(s4p_cs, PF_C_SIMPLE);
    PblVector3 vCameraPos[1];
    CollectData data;
    data.SetObjectTypeFilter(iFilter);
    data.mLength = 0;

    int iNumCameras = CameraManager::Instance()->GetNumCameras();
    for (int i = 0; i < iNumCameras; ++i)
    {
        vCameraPos[i] = CameraManager::Instance()->GetCamera(i)->GetMatrix().GetTranslation();
    }

    PblList<CollisionObject>::Itor it(list);
    bool bDistanceGated = !NetGame::IsEnabled() || NetGame::OnClient();
    bool bClient = NetGame::IsEnabled() && NetGame::OnClient();

    while (CollisionObject* pObject = it)
    {
        bool bMine = pObject->GetGameObject() &&
                     pObject->GetGameObject()->IsRtti(EntityMine::rttiHashEntityMine);
        ++it;

        bool bNear = false;
        data.mMe = pObject;
        PblVector3 vCenter = pObject->GetCollisionCenter();
        for (int i = 0; i < iNumCameras && !bNear; ++i)
        {
            PblVector3 cameraDiff = vCameraPos[i] - vCenter;
            bNear = mMaxCollisionDistanceSq > DotProduct(cameraDiff, cameraDiff);
        }

        if (bClient && bNear)
        {
            float fDeltaTime = 0.05f;
            if (NetGame::IsSkipped(pObject->GetGameObject(), fDeltaTime))
            {
                continue;
            }
        }
        else if (bDistanceGated && !bNear)
        {
            continue;
        }

        int iTypes = iFilter;
        if ((iFilter & COLL_SOFT) && pObject->mCollisionModel->GetCollisionMask(COLL_SOFT).IsEmpty())
        {
            iTypes &= ~COLL_SOFT;
        }
        if ((iFilter & COLL_RIGID) && pObject->mCollisionModel->GetCollisionMask(COLL_RIGID).IsEmpty())
        {
            iTypes &= ~COLL_RIGID;
        }
        if ((iFilter & COLL_ASTEROID) && pObject->mCollisionModel->GetCollisionMask(COLL_ASTEROID).IsEmpty())
        {
            iTypes &= ~COLL_ASTEROID;
        }
        if ((iFilter & COLL_STATIC) && pObject->mCollisionModel->GetCollisionMask(COLL_STATIC).IsEmpty())
        {
            iTypes &= ~COLL_STATIC;
        }

        data.SetObjectTypeFilter(iTypes);
        data.mCenter = vCenter;
        data.mRadius = pObject->GetCollisionRadius();
        data.mMinPos = pObject->mAABB._vMin;
        data.mMaxPos = pObject->mAABB._vMax;

        if (mTreeGrid)
        {
            TreeGridCache::CallbackOnRect(mTreeGrid, data.mMinPos, data.mMaxPos, CollectDataCallback, &data);
        }
        else
        {
            I_GetObjectsFromLists(data.mMinPos, data.mMaxPos, CollectDataCallback, iFilter, &data);
        }

        while (data.mLength > 0)
        {
            CollisionObject* pOther = data.mArray[--data.mLength];
            if (bMine || (int)pOther > (int)pObject)
            {
                pObject->CheckForCollision(pOther, NULL, NULL);
            }
        }
    }
}

struct MatrixStruct
{
    MatrixStruct() : objPtr(NULL), matrices(NULL) {}

    CollisionObject* objPtr;
    PblMatrix* matrices;
};

static const float EPSILON = 0.0001f;

void CollisionManager::UpdateRestricted(PblList<CollisionObject>& aList, int aTypeMask)
{

    const int MAX_OBJECTS_STORED = 1;
    const int maxStoredMatrices = 0;
    PblMatrix* const storedMatrices = NULL;

    MatrixStruct structInfo[MAX_OBJECTS_STORED];
    int structMap[100];
    int testFrame[100];
    PblVector3 camPos[1];

    CollectData data;
    data.SetObjectTypeFilter(aTypeMask);
    data.mLength = 0;
    Restrictor restrictor(10);

    int numStoredMatrices = 0;
    int numStoredObjects = 0;
    int numCams = CameraManager::Instance()->GetNumCameras();
    for (int i = 0; i < numCams; ++i)
    {
        camPos[i] = CameraManager::Instance()->GetCamera(i)->GetMatrix().GetTranslation();
    }

    bool bClient = !NetGame::IsEnabled() || NetGame::OnClient();
    bool bNetClient = NetGame::IsEnabled() && NetGame::OnClient();

    PblList<CollisionObject>::Itor it(aList);
    sSafetyIt = &it;
    unsigned char ctr = 0;
    while (it)
    {
        CollisionObject* obj = it;
        ++it;
        restrictor.Clear();
        sSafetyObjPointer = &obj;

        PblVector3 diff = obj->GetPosition() - obj->mLastPosition;
        float totalDist = Length(diff);
        if (totalDist > 100.0f)
        {
            obj->mLastPosition = obj->GetPosition();
            continue;
        }

        PblVector3 lastDir = diff / (totalDist + EPSILON);
        int maxTests = (int)(totalDist / Min(obj->GetCollisionRadius(),
            obj->GetSmallestCollisionDim() * 0.5f) + 1.0f);
        float deltaDist = totalDist / (float)maxTests;
        PblVector3 deltaMove = lastDir * deltaDist;

        bool bNear = false;
        PblVector3 pos = obj->GetCollisionCenter();
        for (int i = 0; i < numCams && !bNear; ++i)
        {
            PblVector3 cameraDiff = camPos[i] - pos;
            bNear = mMaxCollisionDistanceSq > DotProduct(cameraDiff, cameraDiff);
        }

        bool bTest = false;
        if (maxTests > 1 || !bClient || ctr == mUpdateRestrictedCounter || obj->mLastCollidedWithNonTerrain || bNear)
        {
            bTest = true;
            if (bNetClient)
            {
                float aDt = 0.05f;
                if (NetGame::IsSkipped(obj->GetGameObject(), aDt))
                {
                    bTest = false;
                }
            }
        }
        obj->mLastCollidedWithNonTerrain = false;

        int currTest = 0;
        data.mLength = 0;
        CollisionOptimizationInfo optimizationInfo;
        RedStack stack;
        CollisionMask** ignoreMasks = NULL;
        if (bTest)
        {
            data.mMe = obj;
            data.mCenter = obj->GetCollisionCenter() - 0.5f * diff;
            data.mRadius = totalDist * 0.5f + obj->GetCollisionRadius();
            PblVector3 size;
            size.SetAll(data.mRadius);
            data.mMinPos = data.mCenter - size;
            data.mMaxPos = data.mCenter + size;
            if (mTreeGrid)
            {
                S4P_RSCOPE(s4p_cq, PF_C_GATHER);
                TreeGridCache::CallbackOnSphere(mTreeGrid, data.mCenter, data.mRadius, CollectDataCallback, &data);
            }
            else
            {
                I_GetObjectsFromLists(data.mMinPos, data.mMaxPos, CollectDataCallback, data.GetObjectTypeFilter(),
                                      &data);
            }

            for (int i = 0; i < CollisionObject::kNumLastCollided; ++i)
            {
                if (i >= data.mLength)
                {
                    break;
                }
                for (int j = 0; j < data.mLength; ++j)
                {
                    if (obj->mLastCollidedObjs[i] == data.mArray[j] && j != i)
                    {
                        CollisionObject* pSwap = data.mArray[i];
                        data.mArray[i] = data.mArray[j];
                        data.mArray[j] = pSwap;
                        break;
                    }
                }
            }

            for (int i = 0; g_r0SimFast && i < data.mLength; ++i) __builtin_prefetch(&data.mArray[i]->mCollisionModel);
            for (int i = 0; g_r0SimFast && i < data.mLength; ++i)
            {
                if (const CollisionModel* pModel = data.mArray[i]->mCollisionModel)
                {
                    __builtin_prefetch(pModel);
                    __builtin_prefetch(&pModel->mSoftMask);
                    __builtin_prefetch(&pModel->mBody[0]);
                }
            }
            ignoreMasks = (CollisionMask**)stack.Alloc(data.mLength * sizeof(CollisionMask*));
            optimizationInfo.bodyMatrices =
                (PblMatrix*)stack.Alloc(obj->mCollisionModel->GetNumBodies() * sizeof(PblMatrix));

            for (int i = 0; i < data.mLength; ++i)
            {
                CollisionObject* pOther = data.mArray[i];
                testFrame[i] = 0;
                if (ignoreMasks)
                {
                    if (pOther && pOther->mCollisionModel && pOther->mCollisionModel->GetNumBodies() > 0)
                    {
                        ignoreMasks[i] = (CollisionMask*)stack.Alloc(pOther->mCollisionModel->GetNumBodies() *
                                                                     sizeof(CollisionMask));
                        for (int t = 0; t < pOther->mCollisionModel->GetNumBodies(); ++t)
                        {
                            ignoreMasks[i][t].ClearAll();
                        }
                    }
                    else
                    {
                        ignoreMasks[i] = NULL;
                    }
                }

                int mat = -1;
                for (int k = 0; k < numStoredObjects && mat == -1; ++k)
                {
                    if (structInfo[k].objPtr == pOther)
                    {
                        mat = k;
                    }
                }
                if (mat != -1)
                {
                    structMap[i] = mat;
                }
                else if (numStoredObjects < MAX_OBJECTS_STORED - 1 &&
                         numStoredMatrices + pOther->mCollisionModel->GetNumBodies() < maxStoredMatrices)
                {
                    CollisionModel* model = pOther->mCollisionModel;
                    structMap[i] = numStoredObjects;
                    structInfo[numStoredObjects].objPtr = pOther;
                    structInfo[numStoredObjects].matrices = storedMatrices + numStoredMatrices;
                    PblMatrix obj2Mat = pOther->GetMatrix();
                    for (int t = 0; t < model->GetNumBodies(); ++t)
                    {
                        structInfo[numStoredObjects].matrices[t] = model->GetBodyMatrix(t) * obj2Mat;
                    }
                    numStoredMatrices += pOther->mCollisionModel->GetNumBodies();
                    ++numStoredObjects;
                }
                else
                {
                    structMap[i] = -1;
                }
            }
        }

        bool collision = false;
        while (currTest < maxTests && obj)
        {
            ++currTest;
            const PblVector3& vLast = obj->mLastPosition;
            PblVector3 vStep;
            vStep.x = deltaMove.x + vLast.x;
            vStep.y = vLast.y + deltaMove.y;
            vStep.z = vLast.z + deltaMove.z;
            obj->SetPosition(vStep);
            for (int b = 0; b < obj->mCollisionModel->GetNumBodies(); ++b)
            {
                optimizationInfo.refreshMatrices[b] = true;
            }
            {
                S4P_RSCOPE(s4p_ct, PF_C_TERR);
                if (mTerrain->CheckForCollision(obj, &restrictor))
                {
                    collision = true;
                }
            }

            S4P_RSCOPE(s4p_cp, PF_C_PAIR);

            for (int i = 0; i < data.mLength && obj;)
            {
                CollisionObject* pOther = data.mArray[i];
                optimizationInfo.ignoreMasks = NULL;
                sSafetyColliderPointer = &data.mArray[i];
                if (ignoreMasks)
                {
                    optimizationInfo.ignoreMasks = ignoreMasks[i];
                }
                optimizationInfo.otherModelMatrices = NULL;
                int mat = structMap[i];
                if (mat > -1 && structInfo[mat].objPtr == pOther)
                {
                    optimizationInfo.otherModelMatrices = structInfo[mat].matrices;
                }

                if (pOther && testFrame[i] != currTest &&
                    obj->CheckForCollision(pOther, &restrictor, &optimizationInfo))
                {
                    testFrame[i] = currTest;
                    i = 0;
                    collision = true;
                    if (obj)
                    {
                        obj->mLastCollidedWithNonTerrain = true;
                    }
                }
                else
                {
                    ++i;
                }
            }

            if (obj)
            {
                obj->mLastPosition = obj->GetPosition();
            }
            if (collision)
            {
                restrictor.RestrictMovement(deltaMove);
            }
        }

        if (++ctr >= mMaxUpdateRestrictedGroups)
        {
            ctr = 0;
        }
    }

    sSafetyColliderPointer = NULL;
    sSafetyObjPointer = NULL;
    sSafetyIt = NULL;
}

void CollisionManager::UpdateTreeGrid(PblList<CollisionObject>& aList)
{
    S4P_RSCOPE(s4p_cg, PF_C_GRID);
    PblList<CollisionObject>::Itor it(aList);
    while (CollisionObject* obj = it)
    {
        ++it;
        if (mTreeGrid)
        {
            mTreeGrid->Update(obj, obj->GetCollisionCenter(), obj->GetCollisionRadius() * 2.0f,
                              obj->m2dRadius * 2.0f);
        }
    }
}

bool CollisionManager::Update(float fDeltaTime)
{
    S4P_SCOPE(s4p_coll, PF_COLLISION);
    mMaxUpdateRestrictedGroups = 2;
    if (!RedTerrain::_bEnable)
    {
        mMaxUpdateRestrictedGroups = 1;
    }
    if (++mUpdateRestrictedCounter >= mMaxUpdateRestrictedGroups)
    {
        mUpdateRestrictedCounter = 0;
    }

    UpdateSimple(mRigidBodies, COLL_ITEM | COLL_ASTEROID | COLL_RIGID);
    UpdateRestricted(mRigidBodies, COLL_STATIC);
    UpdateRestricted(mAsteroidBodies, COLL_STATIC);
    UpdateTreeGrid(mRigidBodies);
    UpdateTreeGrid(mAsteroidBodies);

    UpdateSimple(mSoftBodies, COLL_ITEM | COLL_SOFT | COLL_ATTACHED);
    UpdateRestricted(mSoftBodies, COLL_ITEM | COLL_ASTEROID | COLL_RIGID | COLL_STATIC);
    UpdateTreeGrid(mSoftBodies);

    UpdateSimple(mItemBodies, COLL_SOFT | COLL_RIGID);
    UpdateRestricted(mItemBodies, COLL_STATIC);
    UpdateTreeGrid(mItemBodies);

    UpdateTreeGrid(mAttachedBodies);
    UpdateTreeGrid(mShieldBodies);
    return true;
}

CollisionManager::OrdnanceUpdate::OrdnanceUpdate(CollisionManager* pOwner)
    : mOwner(pOwner)
{
}

bool CollisionManager::OrdnanceUpdate::Update(float fDeltaTime)
{
    PblList<Ordnance>::Itor it(mOwner->mOrdnance);
    while (Ordnance* pOrdnance = it)
    {
        ++it;
        if (!pOrdnance->CheckCollision())
        {
            pOrdnance->KillOrdnance();
        }
    }
    return true;
}

bool CollisionManager::Create(const PblVector3& vMin, const PblVector3& vMax)
{
    if (CollisionManager::sInstance)
    {
        return false;
    }
    CollisionManager::sInstance = new CollisionManager(vMin, vMax);
    CollisionManager::sHostInstance = CollisionManager::sInstance;
    sMinPos = vMin;
    sMaxPos = vMax;
    return true;
}

PblVector3 sMinPos;

PblVector3 sMaxPos;

TreeGrid* CollisionManager::GetTreeGrid()
{
    return sInstance ? sInstance->mTreeGrid : 0;
}
