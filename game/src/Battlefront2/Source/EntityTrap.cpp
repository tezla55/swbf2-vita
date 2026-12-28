#include <d3dx9math.h>
#include "EntityTrap.h"
#include "PebbleFL/Common/PblVector.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "CollisionBody.h"
#include "CollisionManager.h"
#include "CollisionMesh.h"
#include "CollisionObject.h"
#include "Damageable.h"
#include "EntityHologram.h"
#include "EntityProp.h"
#include "FLEffect.h"
#include "GameModel.h"
#include "NetGame.h"
#include "Team.h"
#include "Thread.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Util/RedAnimation.h"
#include "Zephyr/Source/ZephyrAnim.h"
#include "Zephyr/Source/ZephyrPoseStatic.h"

static PblMatrix _IdentityMatrix(
    PblVector4{ 1.0f, 0.0f, 0.0f, 0.0f },
    PblVector4{ 0.0f, 1.0f, 0.0f, 0.0f },
    PblVector4{ 0.0f, 0.0f, 1.0f, 0.0f },
    PblVector4{ 0.0f, 0.0f, 0.0f, 1.0f });

EntityTrapClass::EntityTrapClass(unsigned int uHash)
    : EntityBuildingClass(uHash)
{
    mAnimObj = 0;
    mAnimBuildTrap = 0;
    mBuildOffset = gMatrixIdentity;
    mBuildBoxOdf = 0;
    mAnimTriggerTrap = 0;
    mTriggerSide = 0;
    mResetSide = 0;
    mTriggerNode = 0;
    mTriggerOffset.z = 0.0f;
    mTriggerOffset.y = 0.0f;
    mTriggerOffset.x = 0.0f;
    mTriggerRadius = 3.0f;
    mMinEnemyRadius = 0.0f;
    mDeathTime = -1.0f;
    mDeathEffect = 0;
    mDeathEffectOffset.z = 0.0f;
    mDeathEffectOffset.y = 0.0f;
    mDeathEffectOffset.x = 0.0f;
    mCollisionOnTrigger = false;
    mCollisionOnBuilt = false;
    mHideUnbuiltModel = false;
    mDeathOnCollision = false;
    mRayTriggerWidth = -1.0f;
    mRayTriggerMinSpeed = -1.0f;
}

PblHash EntityTrapClass::rttiHashEntityTrapClass("EntityTrapClass");

const char EntityTrapClass::rttiNameEntityTrapClass[] = "EntityTrapClass";

PblHash EntityTrap::rttiHashEntityTrap("EntityTrap");

const char EntityTrap::rttiNameEntityTrap[] = "EntityTrap";

EntityTrap::EntityTrap(EntityTrapClass* pClass, const EntityDesc& desc)
    : EntityBuilding(pClass, desc)
{
    mAnimObj = pClass->mAnimObj;
    mTrapClass = pClass;
    mZephyrSkeleton.Open(*pClass->mAnimObj->GetZephyrSkeletonShared());
    mZephyrPoseDyn.Open(mZephyrSkeleton);
    mCurrAnim = 0;
    mBuildBox = 0;
    mAnimationTime = 0.0f;
    mBuildingTrap = false;
    mUnbuiltTime = 0.0f;
    mTrapCollisionSphere = GetCollisionSphere();
    NetGame::Created(this);
}

EntityTrap::~EntityTrap()
{
    NetGame::Destroyed(this);
}

const RedPose* EntityTrap::GetPose() const
{
    return &mPose;
}

EntityType EntityTrap::GetEntityType() const
{
    return ENT_TRAP;
}

void EntityTrap::SetAnimation(const ZephyrAnim* pAnim)
{
    mCurrAnim = const_cast<ZephyrAnim*>(pAnim);
    mTrapClass->SetupAnimation(mZephyrPoseDyn, pAnim, mAnimationTime);

    ZephyrPoseStatic<64> kPose;
    mZephyrSkeleton.Open(*mZephyrSkeleton.m_pShared, kPose);
    kPose.Open(mZephyrSkeleton);
    kPose.Set(mZephyrPoseDyn, true);
    mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
    mPose.ConvertFromZephyrPose(mZephyrSkeleton);
}

void EntityTrap::Render(unsigned char uFlags, float fDist, unsigned int uMask)
{
    if (mTrapClass->mHideUnbuiltModel && mState == STATE_UNBUILT &&
        mCollisionModel == &mTrapClass->mBuildBoxCollisionModel)
    {
        return;
    }
    EntityBuilding::Render(uFlags, fDist, uMask);
}

bool EntityTrap::CollisionCallback(const CollisionResult* pResult, CollisionObject* pOther,
                                   Restrictor* pRestrictor)
{
    if (mTrapClass->mDeathOnCollision && mState == STATE_ALIVE && mTriggered)
    {
        GameObject* pObject = pOther->GetGameObject();
        if (pObject && Team::sTeams[pObject->GetTeam()]->GetSide() == mTrapClass->mTriggerSide)
        {
            pObject->InstantDeath(DamageOwner(0, 0, 0, 0, 0, 1.0f), true);
        }
    }
    return CollisionObject::CollisionCallback(pResult, pOther, pRestrictor);
}

void EntityTrap::HealthChangeCallback(bool bArg, float fDelta)
{
    if (mState == STATE_UNBUILT && mCurHealth >= mMaxHealth)
    {
        if (mTrapClass->mBuildBoxOdf)
        {
            SetCollisionModel(&mTrapClass->mTrapCollisionModel);
            SetCollisionCenter(mTrapCollisionSphere.GetCenter());
            SetCollisionRadius(mTrapCollisionSphere.GetRadius());
            RecalculateAABB();
            if (IsInCollisionList())
            {
                RemoveFromCollisionManager();
            }
        }
        if (!mTrapClass->mCollisionOnBuilt)
        {
            if (IsInCollisionList())
            {
                RemoveFromCollisionManager();
            }
        }
        else if (!IsInCollisionList())
        {
            AddStaticToCollisionManager();
        }

        mIsAlive = true;
        mState = STATE_ALIVE;

        SetModel(mTrapClass->mModel);
        if (m_pHologram)
        {
            m_pHologram->TurnOnNow();
        }
        if (mBuildBox->IsRtti(EntityProp::GetRtti()))
        {
            EntityProp* pProp = (EntityProp*)mBuildBox;
            pProp->Deactivate();
            pProp->RemoveFromCollisionManager();
        }
        mHealthType = HEALTH_TYPE_BUILDING;
        mBuildingTrap = true;
        mTriggered = false;
        mCurHealth = mMaxHealth;
    }
    Damageable::HealthChangeCallback(bArg, fDelta);
    if (!mIsAlive)
    {
        mTriggered = true;
    }
}

bool EntityTrap::IsVisibleToMe(const GameObject* pObject) const
{
    return Team::sTeams[pObject->GetTeam()]->GetSide() != mTrapClass->mTriggerSide;
}

int EntityTrap::GetTargetBodyID(const PblVector3&, const PblVector3&) const
{
    return -1;
}

PblVector3 EntityTrap::GetTargetPoint(const PblVector3&, const PblVector3&, int) const
{
    return mBuildBoxCollisionSphere.GetCenter();
}

EntityTrapClass::EntityTrapClass(EntityTrapClass* pBase, unsigned int uHash)
    : EntityBuildingClass(pBase, uHash)
{
    mAnimObj = pBase->mAnimObj;
    mAnimBuildTrap = pBase->mAnimBuildTrap;
    mBuildOffset = pBase->mBuildOffset;
    mBuildBoxOdf = pBase->mBuildBoxOdf;
    mAnimTriggerTrap = pBase->mAnimTriggerTrap;
    mTriggerSide = pBase->mTriggerSide;
    mResetSide = pBase->mResetSide;
    mTriggerNode = pBase->mTriggerNode;
    mTriggerOffset = pBase->mTriggerOffset;
    mTriggerRadius = pBase->mTriggerRadius;
    mMinEnemyRadius = pBase->mMinEnemyRadius;
    mDeathTime = pBase->mDeathTime;
    mDeathEffect = pBase->mDeathEffect;
    mDeathEffectOffset = pBase->mDeathEffectOffset;
    mTriggerSound = pBase->mTriggerSound;
    mCollisionOnBuilt = pBase->mCollisionOnBuilt;
    mCollisionOnTrigger = pBase->mCollisionOnTrigger;
    mDeathOnCollision = pBase->mDeathOnCollision;
    mRayTriggerWidth = pBase->mRayTriggerWidth;
    mRayTriggerMinSpeed = pBase->mRayTriggerMinSpeed;
    mHideUnbuiltModel = pBase->mHideUnbuiltModel;
}

EntityTrapClass::~EntityTrapClass()
{
}

bool EntityTrapClass::InitAnimations(const char* pszName)
{
    mAnimObj = RedAnimation::Find(PblHash(pszName));
    return mAnimObj ? true : false;
}

bool EntityTrapClass::SetupAnimation(ZephyrPoseDyn<64>& kPose, const ZephyrAnim* pAnim, float fTime)
{
    if (!pAnim)
    {
        return false;
    }
    kPose.SetLoop(0);
    kPose.SetAnimation(pAnim, 30.0f);
    kPose.SetCurTime(fTime);
    kPose.Update(0.0f);
    return true;
}

void EntityTrapClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x98557a5e:
        InitAnimations(pszValue);
        break;

    case 0x2fd8a07b:
        if (mAnimObj)
        {
            mAnimBuildTrap = (ZephyrAnim*)mAnimObj->FindAnimation(pszValue);
        }
        break;

    case 0xf7a5d75b:
        if (mAnimObj)
        {
            mAnimTriggerTrap = (ZephyrAnim*)mAnimObj->FindAnimation(pszValue);
        }
        break;

    case 0x619005ab:
    {
        if (mUnbuiltModel)
        {
            mUnbuiltModel->GetRedModel(0)->GetBoneMatrix(PblTEMPHash(pszValue), mBuildOffset);
        }
        else
        {
            mModel->GetRedModel(0)->GetBoneMatrix(PblTEMPHash(pszValue), mBuildOffset);
        }
        break;
    }

    case 0x138b5187:
        mBuildBoxOdf = EntityClass::Find(PblHash(pszValue));
        break;

    case 0x47c86b4a:
    {
        EntityBuildingClass::SetProperty(uProperty, pszValue);
        const CollisionMesh* pMesh = CollisionMesh::Find(PblHash(pszValue));
        if (pMesh)
        {
            mTrapCollisionModel.AddBody(new CollisionBodyMesh(pMesh, "CollisionMesh", gMatrixIdentity, 0));
        }

        CollisionBodyPrimitive* pPrimitive;
        int i = 0;
        do
        {
            char acName[128];
            _snprintf(acName, 127, "%s%d", pszValue, i);
            acName[127] = 0;
            pPrimitive = CollisionBodyPrimitive::_HashTable.Find(PblHash(acName));
            if (pPrimitive)
            {
                mTrapCollisionModel.AddBody(pPrimitive);
            }
            i++;
        } while (pPrimitive);
        break;
    }

    case 0xabcb950a:
        switch (PblTEMPHash(pszValue))
        {
        case 0x335dfa3a:   mTriggerSide = 1; break;
        case 0x969c1fca:   mTriggerSide = 2; break;
        case 0x0df20559:   mTriggerSide = 3; break;
        case 0xd38f258c:   mTriggerSide = 4; break;
        default:         mTriggerSide = 0; break;
        }
        break;

    case 0x2e4c2b79:
        switch (PblTEMPHash(pszValue))
        {
        case 0x335dfa3a:   mResetSide = 1; break;
        case 0x969c1fca:   mResetSide = 2; break;
        case 0x0df20559:   mResetSide = 3; break;
        case 0xd38f258c:   mResetSide = 4; break;
        default:         mResetSide = 0; break;
        }
        break;

    case 0x58fe8213:
        mTriggerNode = PblTEMPHash(pszValue);
        break;

    case 0xfe7c5230:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mTriggerOffset.x = x;
        mTriggerOffset.y = y;
        mTriggerOffset.z = z;
        break;
    }

    case 0xc461d811:
        sscanf(pszValue, "%f", &mTriggerRadius);
        break;

    case 0x479e5b63:
        sscanf(pszValue, "%f", &mMinEnemyRadius);
        break;

    case 0xb4c6360c:
        sscanf(pszValue, "%f", &mDeathTime);
        break;

    case 0xf138015c:
        mDeathEffect = PblHash(pszValue);
        break;

    case 0x29824727:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mDeathEffectOffset.x = x;
        mDeathEffectOffset.y = y;
        mDeathEffectOffset.z = z;
        break;
    }

    case 0x836ff8c2:
        mTriggerSound.SetID(pszValue, false, false);
        break;

    case 0x146ffe85:
        if (atoi(pszValue))
        {
            mCollisionOnTrigger = true;
        }
        break;

    case 0x06b4bbb5:
        if (atoi(pszValue))
        {
            mCollisionOnBuilt = true;
        }
        break;

    case 0x3fd818d0:
        if (atoi(pszValue))
        {
            mDeathOnCollision = true;
        }
        break;

    case 0x42e950ab:
        sscanf(pszValue, "%f", &mRayTriggerWidth);
        break;

    case 0xdc6a93e6:
        sscanf(pszValue, "%f", &mRayTriggerMinSpeed);
        break;

    case 0x0d689977:
        if (atoi(pszValue))
        {
            mHideUnbuiltModel = true;
        }
        break;

    default:
        EntityBuildingClass::SetProperty(uProperty, pszValue);
        break;
    }
}

EntityClass* EntityTrapClass::Derive(unsigned int uHash)
{
    return new EntityTrapClass(this, uHash);
}

bool EntityTrap::Update(float fDeltaTime)
{
    if (GetTeam() == 0 && mTrapClass->mResetSide)
    {
        int iTeam = 0;
        for (int i = 0; i < Team::GetCount(); ++i)
        {
            if (Team::sTeams[i]->GetSide() == mTrapClass->mResetSide)
            {
                iTeam = i;
            }
        }
        SetTeam(iTeam);
        SetPerceivedTeam(iTeam);
    }

    if (!mCurrAnim && mTrapClass->mAnimTriggerTrap)
    {
        mAnimationTime = mTrapClass->mAnimTriggerTrap->GetNumFrames() / 30.0f;
        SetAnimation(mTrapClass->mAnimTriggerTrap);
    }

    if (mState == STATE_UNBUILT)
    {
        mUnbuiltTime += fDeltaTime;
        if (mUnbuiltTime > 10.0f)
        {
            if (mTrapClass->mBuildBoxOdf)
            {
                SetCollisionModel(&mTrapClass->mBuildBoxCollisionModel);
                SetCollisionCenter(mBuildBoxCollisionSphere.GetCenter());
                SetCollisionRadius(mBuildBoxCollisionSphere.GetRadius());
                RecalculateAABB();
                if (IsInCollisionList())
                {
                    RemoveFromCollisionManager();
                }
            }
            if (!IsInCollisionList())
            {
                AddStaticToCollisionManager();
            }
        }
        return true;
    }

    if (mState != STATE_ALIVE)
    {
        return true;
    }

    if (mBuildingTrap)
    {
        if (mCurrAnim != mTrapClass->mAnimBuildTrap)
        {
            mCurrAnim = mTrapClass->mAnimBuildTrap;
            mAnimationTime = 0.0f;
            if (mTrapClass->mAnimBuildTrap)
            {
                SetAnimation(mTrapClass->mAnimBuildTrap);
            }
        }
        mAnimationTime += fDeltaTime;
        mZephyrPoseDyn.Update(fDeltaTime);

        ZephyrPoseStatic<64> kPose;
        mZephyrSkeleton.Open(*mZephyrSkeleton.m_pShared, kPose);
        kPose.Open(mZephyrSkeleton);
        kPose.Set(mZephyrPoseDyn, true);
        mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
        mPose.ConvertFromZephyrPose(mZephyrSkeleton);

        if (mTrapClass->mAnimBuildTrap)
        {
            if (mAnimationTime >= mTrapClass->mAnimBuildTrap->GetNumFrames() / 30.0f)
            {
                mBuildingTrap = false;
                if (mTrapClass->mAnimTriggerTrap)
                {
                    mAnimationTime = 0.0f;
                    SetAnimation(mTrapClass->mAnimTriggerTrap);
                }
            }
        }
        else if (mTrapClass->mAnimTriggerTrap)
        {
            mBuildingTrap = false;
            mAnimationTime = 0.0f;
            SetAnimation(mTrapClass->mAnimTriggerTrap);
        }
        return true;
    }

    if (!mTriggered)
    {
        PblMatrix mNode = gMatrixIdentity;
        if (mTrapClass->mTriggerNode)
        {
            GetModel()->GetRedModel(0)->GetBoneMatrix(mTrapClass->mTriggerNode, mNode);
        }
        PblMatrix mOffset = gMatrixIdentity;
        mOffset.SetTranslation(mTrapClass->mTriggerOffset);
        PblMatrix mWorld = mOffset * mNode * mMatrix;

        PblVector3 vTrigger = mWorld.GetTranslation();
        if (RedTerrain::_bEnable)
        {
            vTrigger.y = RedTerrain::GetInterpolatedHeight(vTrigger.x, vTrigger.z);
        }

        PblVector3 vRight = mMatrix.GetXAxis();
        PblVector3 vForward = mMatrix.GetZAxis();
        const PblVector3& vPos = mMatrix.GetTranslation();

        GameObject* apObjects[5];
        int iCount;
        if (mTrapClass->mRayTriggerWidth > 0.0f)
        {
            PblBox kBox = GetModel()->_mModel->_TotalBoundingBox;
            float fHalfWidth = (kBox._vMax.x - kBox._vMin.x) * 0.5f;
            PblVector3 vFrom = vPos - vRight * fHalfWidth;
            PblVector3 vTo = vRight * fHalfWidth + vPos;
            iCount = CollisionManager::GetObjectsInFatRay(vTo, vFrom, mTrapClass->mRayTriggerWidth, apObjects,
                                                         5, 0, 10);
        }
        else
        {
            iCount = CollisionManager::GetObjectsInRange(vTrigger, mTrapClass->mTriggerRadius, apObjects, 5, 0,
                                                        10);
        }

        for (int i = 0; i < iCount; ++i)
        {
            CollisionObject* pCollision = apObjects[i]->GetCollisionObject();
            if (!pCollision || !(pCollision->GetCollisionRadius() > mTrapClass->mMinEnemyRadius))
            {
                continue;
            }
            if (mTrapClass->mRayTriggerWidth > 0.0f)
            {
                const PblVector3& vCenter = pCollision->GetCollisionCenter();
                float fDist = (float)fabs((double)DotProduct(vPos - vCenter, vForward));
                if (fDist > pCollision->GetCollisionRadius() + mTrapClass->mRayTriggerWidth)
                {
                    continue;
                }
                PblVector3 vVelocity = pCollision->GetGameObject()->GetVelocity();
                if (mTrapClass->mRayTriggerMinSpeed > (float)fabs((double)DotProduct(vVelocity, vForward)))
                {
                    continue;
                }
                const PblVector3& vTheirs = pCollision->GetCollisionCenter();
                const PblVector3& vMine = GetCollisionCenter();
                if (DotProduct(vMine - vTheirs, vVelocity) < 0.0f)
                {
                    continue;
                }
            }
            if (Team::sTeams[apObjects[i]->GetTeam()]->GetSide() != mTrapClass->mTriggerSide)
            {
                continue;
            }

            if (mTrapClass->mCollisionOnTrigger)
            {
                if (!IsInCollisionList())
                {
                    AddStaticToCollisionManager();
                }
            }
            else if (IsInCollisionList())
            {
                RemoveFromCollisionManager();
            }
            mTriggered = true;
            CreateChunkCluster(1.0f);
            mTrapClass->mTriggerSound.Play(&GetMatrix().GetTranslation(), 0, false, true);
            break;
        }
        if (!mTriggered)
        {
            return true;
        }
    }

    if (mCurrAnim != mTrapClass->mAnimTriggerTrap)
    {
        mCurrAnim = mTrapClass->mAnimTriggerTrap;
        mAnimationTime = 0.0f;
        if (mTrapClass->mAnimTriggerTrap)
        {
            SetAnimation(mTrapClass->mAnimTriggerTrap);
        }
    }

    float fDeathTime = mTrapClass->mDeathTime;
    if (fDeathTime > 0.0f && fDeathTime > mAnimationTime && mAnimationTime + fDeltaTime >= fDeathTime)
    {
        bool bKilled = false;
        PblMatrix mNode(gMatrixIdentity);
        if (mTrapClass->mTriggerNode)
        {
            GetModel()->GetRedModel(0)->GetBoneMatrix(mTrapClass->mTriggerNode, mNode);
        }
        PblMatrix mOffset(gMatrixIdentity);
        mOffset.SetTranslation(mTrapClass->mTriggerOffset);
        PblMatrix mWorld = mOffset * mNode * mMatrix;

        PblVector3 vTrigger = mWorld.GetTranslation();
        if (RedTerrain::_bEnable)
        {
            vTrigger.y = RedTerrain::GetInterpolatedHeight(vTrigger.x, vTrigger.z);
        }

        GameObject* apObjects[5];
        int iCount = CollisionManager::GetObjectsInRange(vTrigger, mTrapClass->mTriggerRadius, apObjects, 5, 0, 10);
        for (int i = 0; i < iCount; ++i)
        {
            CollisionObject* pCollision = apObjects[i]->GetCollisionObject();
            if (pCollision && pCollision->GetCollisionRadius() > mTrapClass->mMinEnemyRadius)
            {
                apObjects[i]->InstantDeath(DamageOwner(0, 0, 0, 0, 0, 1.0f), true);
                bKilled = true;
            }
        }
        if (bKilled)
        {
            FLEffectClass* pEffectClass = FLEffect::Get(mTrapClass->mDeathEffect);
            if (pEffectClass)
            {
                PblMatrix mEffect = gMatrixIdentity;
                mEffect.SetTranslation(mTrapClass->mDeathEffectOffset);
                FLEffectObject* pEffect = pEffectClass->BuildEffect();
                if (pEffect)
                {
                    pEffect->AttachEffectToObject(this, mEffect, true);
                }
            }
        }
    }

    mAnimationTime += fDeltaTime;
    mZephyrPoseDyn.Update(fDeltaTime);

    ZephyrPoseStatic<64> kPose;
    mZephyrSkeleton.Open(*mZephyrSkeleton.m_pShared, kPose);
    kPose.Open(mZephyrSkeleton);
    kPose.Set(mZephyrPoseDyn, true);
    mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
    mPose.ConvertFromZephyrPose(mZephyrSkeleton);

    if (!mTrapClass->mAnimTriggerTrap ||
        mAnimationTime >= mTrapClass->mAnimTriggerTrap->GetNumFrames() / 30.0f)
    {
        mIsAlive = false;
        mCurHealth = 0.0f;
        mHealthType = HEALTH_TYPE_BUILDING_UNBUILT;
        mState = STATE_UNBUILT;
        SetModel(mTrapClass->mUnbuiltModel);
        if (m_pHologram)
        {
            m_pHologram->TurnOn();
        }
        mUnbuiltTime = 0.0f;
        if (mBuildBox->IsRtti(EntityProp::GetRtti()))
        {
            EntityProp* pProp = (EntityProp*)mBuildBox;
            pProp->Activate();
            pProp->AddStaticToCollisionManager();
        }
        mBuildingTrap = false;
        mTriggered = false;
    }
    return true;
}

Entity* EntityTrapClass::Build(const EntityDesc& desc)
{
    EntityTrap* pTrap = new EntityTrap(this, desc);
    if (mBuildBoxOdf)
    {
        EntityDesc kBoxDesc;
        kBoxDesc.mMatrix = mBuildOffset * desc.mMatrix;
        PblVector3 vPos = kBoxDesc.mMatrix.GetTranslation();
        if (RedTerrain::_bEnable)
        {
            vPos.y = RedTerrain::GetInterpolatedHeight(vPos.x, vPos.z);
        }
        kBoxDesc.mMatrix.SetTranslation(vPos);
        pTrap->mBuildBox = mBuildBoxOdf->Build(kBoxDesc);

        if (pTrap->m_pHologram)
        {
            PblMatrix mHologram = kBoxDesc.mMatrix;
            if (pTrap->mBuildBox->IsRtti(EntityProp::rttiHashEntityProp))
            {
                EntityProp* pProp = (EntityProp*)pTrap->mBuildBox;
                if (pProp->GetModel())
                {
                    PblMatrix mBone;
                    if (pProp->GetModel()->GetRedModel(0)->GetBoneMatrix(0xD1E4CC7A  , mBone))
                    {
                        mHologram = mBone * pProp->GetMatrix();
                    }
                    else
                    {
                        mHologram = pProp->GetMatrix();
                    }
                }
            }
            pTrap->m_pHologram->SetStoredMatrix(mHologram);
        }

        CollisionPrimitive kPrimitive;
        PblVector3 vHalfSize(0.75f, 0.75f, 0.75f);
        if (pTrap->mBuildBox->IsRtti(EntityProp::rttiHashEntityProp))
        {
            EntityProp* pProp = (EntityProp*)pTrap->mBuildBox;
            if (pProp->GetModel())
            {
                PblBox kBox = pProp->GetModel()->_mModel->_TotalBoundingBox;
                vHalfSize.x = (kBox._vMax.x - kBox._vMin.x) * 0.5f;
                vHalfSize.y = (kBox._vMax.y - kBox._vMin.y) * 0.5f;
                vHalfSize.z = (kBox._vMax.z - kBox._vMin.z) * 0.5f;
            }
        }
        kPrimitive.SetBox(vHalfSize.x, vHalfSize.y, vHalfSize.z, -1.0f);

        PblVector3 vOffset(0.0f, vHalfSize.y * 0.5f, 0.0f);
        PblMatrix mBody = kBoxDesc.mMatrix;
        mBody.SetTranslation(kBoxDesc.mMatrix.GetTranslation() + vOffset);
        mBody.m[3][3] = 1.0f;
        mBody = mBody * pTrap->GetMatrix().GetInverseFast();

        mBuildBoxCollisionModel.AddBody(new CollisionBodyPrimitive(kPrimitive, "main_body", mBody, 0));
        pTrap->SetCollisionModel(&mBuildBoxCollisionModel);
        mBuildBoxCollisionModel.SetCollisionMask(COLL_SOFT, CollisionMask(0));
        mBuildBoxCollisionModel.SetCollisionMask(COLL_RIGID, CollisionMask(0));

        pTrap->mBuildBoxCollisionSphere.SetRadius(
            (float)sqrt(vHalfSize.x * vHalfSize.x + vHalfSize.y * vHalfSize.y + vHalfSize.z * vHalfSize.z));
        pTrap->mBuildBoxCollisionSphere.SetCenter(PblVector3(kBoxDesc.mMatrix.m[3][0] + vOffset.x,
                                                             kBoxDesc.mMatrix.m[3][1] + vOffset.y,
                                                             kBoxDesc.mMatrix.m[3][2] + vOffset.z));
        pTrap->SetCollisionCenter(pTrap->mBuildBoxCollisionSphere.GetCenter());
        pTrap->SetCollisionRadius(pTrap->mBuildBoxCollisionSphere.GetRadius());
        pTrap->RecalculateAABB();
    }

    pTrap->AddStaticToCollisionManager();
    if (!NetGame::IsEnabled() || !NetGame::IsClient())
    {
        pTrap->BuildEffects();
    }
    pTrap->ActivateThread(0, PER_FRAME);
    pTrap->mCurHealth = pTrap->mMaxHealth;
    pTrap->HealthChangeCallback(false, 0.0f);
    if (mAnimBuildTrap)
    {
        pTrap->mAnimationTime = mAnimBuildTrap->GetNumFrames() / 30.0f;
    }
    return pTrap;
}
