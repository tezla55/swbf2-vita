#include "CollisionObject.h"
#include "CollisionManager.h"
#include "CollisionModel.h"
#include "EntityFlyer.h"
#include "EntityCarrier.h"
#include "FoleyFXOrdnance.h"
#include "Controllable.h"
#include "GameObject.h"
#include "Restrictor.h"
#include <new>
#include "PebbleFL/Common/PblList.h"

bool CollisionObject::CanProcedurallyAnimate()
{
    return true;
}

void CollisionObject::SetPosition(const PblVector3&)
{
}

void CollisionObject::AddAsteroidToCollisionManager()
{
    CollisionManager::AddAsteroidBody(this);
}

bool CollisionObject::sCollidingWithMesh;

bool CollisionObject::sCollideTrisWithAllPrimitives;

extern PblVector3 gVectorZero;

CollisionObject::CollisionObject(CollisionObjectType eType, const CollisionModel* pModel,
                                 FoleyFXColliderClass* const pColliderClass,
                                 FoleyFXCollideeClass* const pCollideeClass)
    : TreeGridObject(eType),
      FoleyFXCollider(pColliderClass),
      FoleyFXCollidee(pCollideeClass)
{
    mProcedurallyAnimated = false;
    mCollisionModel = const_cast<CollisionModel*>(pModel);
    mParent = 0;
    mMass = 1.0f;
    mLastPosition = gVectorZero;
    mLastCollidedWithNonTerrain = true;
    mLastCollidedObjs[0] = 0;
    mLastCollidedObjs[1] = 0;
    mLastCollidedObjs[2] = 0;
}

void CollisionObject::SetMatrix(const PblMatrix&)
{
}

float CollisionObject::GetSmallestCollisionDim() const
{
    return GetCollisionRadius() * 2.0f;
}

float CollisionObject::RayHit(const PblVector3& vStart, const PblVector3& vEnd, float fMaxT, PblVector3* pNormal,
                              int* pBodyId, bool b, float f)
{
    if (!mCollisionModel)
    {
        return 1.0f;
    }
    return mCollisionModel->RayHit(GetMatrix(), GetPose(), vStart, vEnd, fMaxT, pNormal, pBodyId, b, f);
}

bool CollisionObject::RayTest(const PblVector3& vStart, const PblVector3& vEnd, float fMaxT)
{
    if (!mCollisionModel)
    {
        return false;
    }
    return mCollisionModel->RayTest(GetMatrix(), GetPose(), vStart, vEnd, fMaxT);
}

bool CollisionObject::CheckForCollision(CollisionObject* pOther, Restrictor* pRestrictor,
                                        CollisionOptimizationInfo* pOptInfo)
{
    bool bCollided = false;

    if (mCollisionModel && pOther->mCollisionModel)
    {
        if (mParent == pOther || this == pOther->mParent)
        {
            return false;
        }

        CollisionObjectType eThisType = (CollisionObjectType)GetObjectData(0);
        CollisionObjectType eOrigOtherType = (CollisionObjectType)pOther->GetObjectData(0);
        CollisionObjectType eOtherType = eOrigOtherType;

        if (mCollisionModel->mIsFlyerFlag)
        {
            const EntityFlyer* pFlyer = (const EntityFlyer*)GetGameObject();
            if (pFlyer && pFlyer->GetClass()->IsGuidedMissile())
            {
                eThisType = COLL_ORDNANCE;
                eOtherType = COLL_STATIC;
            }
            else if (pOther->mCollisionModel->mIsFlyerFlag)
            {
                eThisType = COLL_STATIC;
                eOtherType = COLL_STATIC;
            }
            else if (eOrigOtherType == COLL_SOFT)
            {
                eThisType = COLL_STATIC;
            }
            else if (pOther->mCollisionModel->mUseVehicleCollisionAgainstFlyers)
            {
                eThisType = COLL_RIGID;
            }
        }
        else if (pOther->mCollisionModel->mIsFlyerFlag)
        {
            if (mCollisionModel->mUseVehicleCollisionAgainstFlyers)
            {
                eOtherType = COLL_RIGID;
            }
            else
            {
                eOtherType = (eThisType == COLL_SOFT) ? COLL_STATIC : eOrigOtherType;
            }
        }

        if (!mCollisionModel->PrepareCollision(this, pOther->mCollisionModel, pOther,
                                               mCollisionModel->GetCollisionMask(eOtherType),
                                               pOther->mCollisionModel->GetCollisionMask(eThisType)))
        {
            return false;
        }

        sCollidingWithMesh = false;
        sCollideTrisWithAllPrimitives = CollideTrisWithAllPrimitives();

        for (;;)
        {
            bool bHit;
            if (GetCollisionType() == COLL_SOFT && !mCollisionModel->mIsFlyerFlag)
            {
                bHit = mCollisionModel->CheckForCollision_SSSC(this, pOther, pRestrictor, pOptInfo);
            }
            else
            {
                bHit = mCollisionModel->CheckForCollision(this, pOther, pRestrictor, pOptInfo);
            }
            if (!bHit)
            {
                break;
            }

            bCollided = true;
            CollisionResult& result = CollisionModel::sCollisionResult;
            CollisionModel::RegisterCollision(result.mColliderId, result.mReceiverId);
            if (!sCollidingWithMesh)
            {
                CollisionCallback(&result, pOther, pRestrictor);
            }

            unsigned char uId = result.mColliderId;
            result.mColliderId = result.mReceiverId;
            result.mReceiverId = uId;
            result.mSeparationNormal = -result.mSeparationNormal;
            pOther->CollisionCallback(&result, this, pRestrictor);

            if (pOptInfo && mCollisionModel)
            {
                for (int i = 0; i < mCollisionModel->GetNumBodies(); ++i)
                {
                    pOptInfo->refreshMatrices[i] = true;
                }
            }
        }
    }
    return bCollided;
}

const Entity* CollisionObject::GetEntity() const
{
    return 0;
}

Entity* CollisionObject::GetEntity()
{
    return 0;
}

const GameObject* CollisionObject::GetGameObject() const
{
    return 0;
}

GameObject* CollisionObject::GetGameObject()
{
    return 0;
}

void CollisionObject::SetTerrainHeight(int, float)
{
}

bool CollisionObject::CollideTrisWithAllPrimitives() const
{
    return true;
}

bool CollisionObject::IsAChunk() const
{
    return false;
}

const RedPose* CollisionObject::GetPose() const
{
    return 0;
}

void CollisionObject::RecalculateAABB()
{
    const PblVector3& vCenter = GetCollisionCenter();
    float fRadius = GetCollisionRadius();
    const PblVector3 vMax(vCenter.x + fRadius, vCenter.y + fRadius, vCenter.z + fRadius);
    const PblVector3 vMin(vCenter.x - fRadius, vCenter.y - fRadius, vCenter.z - fRadius);
    mAABB._vMin = vMin;
    mAABB._vMax = vMax;
}

void CollisionObject::AddItemToCollisionManager()
{
    CollisionManager::AddItemBody(this);
}

void CollisionObject::AddSoftToCollisionManager()
{
    CollisionManager::AddSoftBody(this);
}

void CollisionObject::AddRigidToCollisionManager()
{
    CollisionManager::AddRigidBody(this);
}

void CollisionObject::AddStaticToCollisionManager()
{
    CollisionManager::AddStaticBody(this);
}

void CollisionObject::AddAttachedToCollisionManager()
{
    CollisionManager::AddAttachedBody(this);
}

void CollisionObject::AddShieldToCollisionManager()
{
    CollisionManager::AddShieldBody(this);
}

CollisionObject::~CollisionObject()
{
    RemoveFromCollisionManager();
}

void CollisionObject::RemoveFromCollisionManager()
{
    CollisionManager::RemoveBody(this);
}

bool CollisionObject::IsInCollisionList()
{
    return mCollisionObjectNode.IsInList();
}

void CollisionObject::PlayImpactEffects(const PblVector3* pPos, const PblVector3* pVel) const
{
    FoleyFXImpact* pFoleyFX = (FoleyFXImpact*)GetFoleyFX(0x7c13cb48  );
    if (pFoleyFX)
    {
        pFoleyFX->mImpact.Play(pPos, pVel, false, true);
    }
}

void CollisionObject::SeparateObject(const PblVector3& vNormal, float fOverlap)
{
    PblVector3 vMove(vNormal.x * fOverlap, vNormal.y * fOverlap, vNormal.z * fOverlap);
    const PblVector3& vPos = GetPosition();
    SetPosition(PblVector3(vPos.x + vMove.x, vPos.y + vMove.y, vPos.z + vMove.z));
}

void CollisionObject::RestrictObject(const PblVector3& vNormal, float fOverlap, Restrictor* pRestrictor)
{
    if (pRestrictor)
    {
        PblVector3 vMove = pRestrictor->GetRestrictedMovement(vNormal, fOverlap);
        const PblVector3& vPos = GetPosition();
        SetPosition(PblVector3(vPos.x + vMove.x, vPos.y + vMove.y, vPos.z + vMove.z));
        pRestrictor->AddRestriction(vNormal);
    }
    else
    {
        PblVector3 vMove(vNormal.x * fOverlap, vNormal.y * fOverlap, vNormal.z * fOverlap);
        const PblVector3& vPos = GetPosition();
        SetPosition(PblVector3(vPos.x + vMove.x, vPos.y + vMove.y, vPos.z + vMove.z));
    }
}

void CollisionObject::SetCollisionModel(CollisionModel* pModel)
{
    mCollisionModel = pModel;
}

bool CollisionObject::CollisionCallback(const CollisionResult* pResult, CollisionObject* pOther,
                                        Restrictor* pRestrictor)
{
    if (GetGameObject() && GetGameObject()->GetControllable() && pOther && pOther->GetGameObject())
    {
        GetGameObject()->GetControllable()->SetCurrentCollision(pOther->GetGameObject());
    }

    CollisionObjectType eThisType = GetCollisionType();
    FoleyFXCollidee* pCollidee = pOther;
    CollisionObjectType eOtherType = pOther->GetCollisionType();
    FoleyFXCollider::CollisionCallback(eOtherType, pCollidee, &GetPosition());

    switch (eThisType)
    {
    case COLL_ITEM:
        switch (pOther->GetCollisionType())
        {
        case COLL_STATIC:
        case COLL_TERRAIN:
            RestrictObject(pResult->mSeparationNormal, pResult->mOverlap, pRestrictor);
            return true;
        }
        break;

    case COLL_SOFT:
        switch (pOther->GetCollisionType())
        {
        case COLL_SOFT:
            SeparateObject(pResult->mSeparationNormal,
                           pResult->mOverlap * pOther->mMass / (mMass + pOther->mMass));
            return true;
        case COLL_ASTEROID:
        case COLL_RIGID:
        case COLL_STATIC:
        case COLL_TERRAIN:
            RestrictObject(pResult->mSeparationNormal, pResult->mOverlap, pRestrictor);
            return true;
        }
        break;

    case COLL_ASTEROID:
    case COLL_RIGID:
        switch (pOther->GetCollisionType())
        {
        case COLL_ASTEROID:
        case COLL_RIGID:
            SeparateObject(pResult->mSeparationNormal,
                           pResult->mOverlap * pOther->mMass / (mMass + pOther->mMass));
            return true;
        case COLL_STATIC:
        case COLL_TERRAIN:
            RestrictObject(pResult->mSeparationNormal, pResult->mOverlap, pRestrictor);
            return true;
        }
        break;
    }
    return false;
}
