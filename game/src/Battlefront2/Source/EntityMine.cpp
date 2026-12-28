#include <d3dx9math.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "EntityMine.h"
#include "CollisionManager.h"
#include "CollisionObject.h"
#include "Damageable.h"
#include "Explosion.h"
#include "NetGame.h"
#include "StickInfo.h"
#include "CollisionModel.h"
#include "Controllable.h"
#include "EntitySoldier.h"
#include "GameSound.h"
#include "FLEffect.h"
#include "ItemTimerDisplay.h"
#include "PebbleFL/Common/PblQuaternion.h"
#include "SoundFL/source/sndvoicevirtual.h"

extern PblVector3 gVectorZero;

PblMatrix NormalMatrix(const PblVector3& vDir, const PblVector3& vNormal, const PblVector3& vPos);

EntityMineClass::EntityMineClass(unsigned int uHash)
    : EntityItemClass(uHash)
{
    mIsNeutralWhenEmpty = false;
    mExplosionTrigger = 0;
    mExplosionExpire = 0;
    mExplosionDeath = 0;
    mTriggerContact = false;
    mTriggerRadius = 0.0f;
    mSuppressRadius = 0.0f;
    mTickPitch = 1.0f;
}

PblHash EntityMineClass::rttiHashEntityMineClass("EntityMineClass");

const char EntityMineClass::rttiNameEntityMineClass[] = "EntityMineClass";

Entity* EntityMineClass::Build(const EntityDesc& desc)
{
    if (EntityMine::sMemoryPool.mUsed >= EntityMine::sMemoryPool.mCount)
    {
        return 0;
    }

    EntityMine* pMine = new EntityMine(this, desc);
    if (pMine)
    {
        ((CollisionObject*)pMine)->AddItemToCollisionManager();

        pMine->ActivatePhysics();

        pMine->BuildEffects();
    }
    return pMine;
}

EntityMineClass::EntityMineClass(EntityMineClass* pBase, unsigned int uHash)
    : EntityItemClass(pBase, uHash)
{
    mExplosionTrigger = pBase->mExplosionTrigger;
    mExplosionExpire = pBase->mExplosionExpire;
    mExplosionDeath = pBase->mExplosionDeath;
    mTriggerContact = pBase->mTriggerContact;
    mTriggerRadius = pBase->mTriggerRadius;
    mSuppressRadius = pBase->mSuppressRadius;
    mTick = pBase->mTick;
    mTickPitch = pBase->mTickPitch;
}

EntityMineClass::~EntityMineClass()
{
}

EntityClass* EntityMineClass::Derive(unsigned int uHash)
{
    return new EntityMineClass(this, uHash);
}

void EntityMineClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x02BB1FE0:
    case 0x6A5E371C:
    case 0x9B30E763:
    {
        mExplosionTrigger = ExplosionClass::Find(PblHash(pszValue));
            break;
    }
    case 0x2E51081F:
    {
        mExplosionExpire = ExplosionClass::Find(PblHash(pszValue));
            break;
    }
    case 0xA2723442:
    {
        mExplosionDeath = ExplosionClass::Find(PblHash(pszValue));
            break;
    }
    case 0xACFE0D9B:
    {
        mTick.SetID(pszValue, false, false);
            break;
    }
    case 0x18953967:
    {
        sscanf("%f", pszValue, &mTickPitch);
            break;
    }
    case 0xBFB22E35:
    {
        mTriggerContact = atoi(pszValue) != 0;
            break;
    }
    case 0xC461D811:
    {
        sscanf(pszValue, "%f", &mTriggerRadius);
            break;
    }
    case 0xCE754894:
    {
        sscanf(pszValue, "%f", &mSuppressRadius);
            break;
    }
    default:
    {
        EntityItemClass::SetProperty(uProperty, pszValue);
            break;
    }
    }
}

PblHash EntityMine::rttiHashEntityMine("EntityMine");

const char EntityMine::rttiNameEntityMine[] = "EntityMine";

MemoryPool EntityMine::sMemoryPool("EntityMine", sizeof(EntityMine));

EntityMine::EntityMine(EntityMineClass* pClass, const EntityDesc& desc)
    : EntityItem(pClass, desc)
{
    mNetDead = false;
    mPrevTimerVal = 0;
    mStickInfo = 0;
    mHitSurface = 0;
    mTrigger = false;
    NetGame::Created(this);
}

EntityMine::~EntityMine()
{
    ItemTimerDisplay::RemoveItemTimer(this);
    NetGame::Destroyed(this);
    if (mStickInfo)
    {
        StickInfo::sMemoryPool.Free(mStickInfo);
    }
}

EntityType EntityMine::GetEntityType() const
{
    return (EntityType)8;
}

void EntityMine::Kill()
{
    mTrigger = true;
}

void EntityMine::ClientKill()
{
    if (mLifeTimer <= 0.1f)
    {
        if (((EntityMineClass*)mClass)->mExplosionExpire)
        {
            DamageOwner owner(mOwner, reinterpret_cast<GameObject*>(this), mTeam, mClass, 0, 1.0f);
            ((EntityMineClass*)mClass)->mExplosionExpire->CreateExplosion(
                GetPosition(), owner, false, COLL_UNKNOWN);
        }
    }
    else if (!IsAlive())
    {
        if (((EntityMineClass*)mClass)->mExplosionDeath)
        {
            DamageOwner owner(mOwner, reinterpret_cast<GameObject*>(this), mTeam, mClass, 0, 1.0f);
            ((EntityMineClass*)mClass)->mExplosionDeath->CreateExplosion(
                GetPosition(), owner, false, COLL_UNKNOWN);
        }
    }
    else
    {
        if (((EntityMineClass*)mClass)->mExplosionTrigger)
        {
            DamageOwner owner(mOwner, reinterpret_cast<GameObject*>(this), mTeam, mClass, 0, 1.0f);
            ((EntityMineClass*)mClass)->mExplosionTrigger->CreateExplosion(
                GetPosition(), owner, false, COLL_UNKNOWN);
        }
    }
}

bool EntityMine::Update(float fDeltaTime)
{
    const bool bClient = NetGame::IsEnabled() && (netEnabledNext && netClientActive);

    StickInfo* pStick = mStickInfo;
    if (pStick)
    {
        GameObject* pStuckTo = pStick->mCollHandle.mObject;
        if (pStuckTo && pStuckTo->GetHandleId() != pStick->mCollHandle.mSavedHandleId)
        {
            mParent = 0;
            delete pStick;
            mStickInfo = 0;
            mStationary = false;
        }
        else
        {
            PblMatrix mStick(pStick->mLocalRotation, pStick->mLocalPosition);
            CollisionObject* pObject = mStickInfo->mCollObject;
            CollisionModel* pModel = pObject->mCollisionModel;
            if (pModel)
            {
                StickInfo* pInfo = pStick;
                PblMatrix mBody = pModel->GetWorldMatrix(pInfo->mCollBodyID,
                                                         pObject->GetMatrix(), pObject->GetPose());
                mStick *= mBody;
            }
            SetMatrix(mStick);
            if (fDeltaTime > 0.0f)
            {
                mVelocity = (mMatrix.GetTranslation() - mOldPosition) / fDeltaTime;
                mOldPosition = mMatrix.GetTranslation();
            }
            mStationary = true;
        }
    }

    if (mNetDead)
    {
        return true;
    }

    const int iTimer = (int)mLifeTimer;
    if (iTimer != mPrevTimerVal)
    {
        const GameSound* pTick = &((EntityMineClass*)mClass)->mTick;
        const float fTickPitch = ((EntityMineClass*)mClass)->mTickPitch;
        GameSoundControllable tick;
        tick.Play(pTick, (const PblVector3*)mMatrix.m[3], 0, true);
        Snd::VoiceVirtual* pVoice = tick.GetVoiceVirtual();
        if (pVoice && ((EntityMineClass*)mClass)->mLifeSpan > 0.0f)
        {
            const float fLife = mLifeTimer / ((EntityMineClass*)mClass)->mLifeSpan;
            pVoice->SetPitch(pTick->GetPitch() * ((1.0f - fLife) * fTickPitch + fLife));
        }
        mPrevTimerVal = iTimer;
    }

    if (mLifeTimer <= 1.0f && mTrailEmitterObj)
    {
        mTrailEmitterObj->DeactivateEffect();
    }

    if (mLifeTimer <= fDeltaTime)
    {
        if (!bClient && ((EntityMineClass*)mClass)->mExplosionExpire)
        {
            ((EntityMineClass*)mClass)->mExplosionExpire->CreateExplosion(
                GetPosition(), DamageOwner(mOwner, this, mTeam, mClass, 0, 1.0f), false, COLL_UNKNOWN);
        }
        mNetDead = true;
        return bClient;
    }

    if (!IsAlive())
    {
        if (!bClient && ((EntityMineClass*)mClass)->mExplosionDeath)
        {
            ((EntityMineClass*)mClass)->mExplosionDeath->CreateExplosion(
                GetPosition(), DamageOwner(mOwner, this, mTeam, mClass, 0, 1.0f), false, COLL_UNKNOWN);
        }
        mNetDead = true;
        return bClient;
    }

    if (mStationary && ((EntityMineClass*)mClass)->mExplosionTrigger &&
        ((EntityMineClass*)mClass)->mTriggerRadius > 0.0f)
    {
        PblVector3 vPos = mMatrix.GetTranslation();
        const float fRange = ((EntityMineClass*)mClass)->mTriggerRadius >
                                     ((EntityMineClass*)mClass)->mSuppressRadius
                                 ? ((EntityMineClass*)mClass)->mTriggerRadius
                                 : ((EntityMineClass*)mClass)->mSuppressRadius;
        GameObject* apObjects[64];
        const int iCount = CollisionManager::GetObjectsInRange(vPos, fRange, apObjects, 64, this, 42);
        for (int i = 0; i < iCount; ++i)
        {
            if (IsMyEnemy(apObjects[i]) && apObjects[i]->IsAlive())
            {
                if (apObjects[i]->GetEntityClass()->IsRtti(EntitySoldierClass::GetRtti()) &&
                    ((EntitySoldierClass*)(
                        (GameObjectClass*)apObjects[i]->GetEntityClass()))->mImmuneToMines)
                {
                    continue;
                }

                const PblVector3 vCenter = apObjects[i]->GetCollisionObject()->GetCollisionCenter();
                const float fRadius = apObjects[i]->GetCollisionObject()->GetCollisionRadius();
                const float fDX = vCenter.x - mMatrix.m[3][0];
                const float fDY = vCenter.y - mMatrix.m[3][1];
                const float fDZ = vCenter.z - mMatrix.m[3][2];
                const float fReach = ((EntityMineClass*)mClass)->mTriggerRadius + fRadius;
                if (fReach * fReach > fDY * fDY + fDX * fDX + fDZ * fDZ)
                {
                    const PblVector3& vVelocity = apObjects[i]->GetVelocity();
                    if (vVelocity.y * fDY + fDX * vVelocity.x + vVelocity.z * fDZ >= 0.0f)
                    {
                        mTrigger = true;
                    }
                }
            }
            else if (IsMyFriend(apObjects[i]) && apObjects[i]->IsAlive() &&
                     ((EntityMineClass*)mClass)->mSuppressRadius > 0.0f)
            {
                const PblVector3 vCenter = apObjects[i]->GetCollisionObject()->GetCollisionCenter();
                const float fRadius = apObjects[i]->GetCollisionObject()->GetCollisionRadius();
                const float fDX = vCenter.x - vPos.x;
                const float fDY = vCenter.y - vPos.y;
                const float fDZ = vCenter.z - vPos.z;
                const float fReach = ((EntityMineClass*)mClass)->mSuppressRadius + fRadius;
                if (fReach * fReach > fDY * fDY + fDX * fDX + fDZ * fDZ)
                {
                    mTrigger = false;
                    break;
                }
            }
        }
    }

    if (mTrigger)
    {
        if (mTrailEmitterObj)
        {
            mTrailEmitterObj->DeactivateEffect();
        }
        if (!bClient && ((EntityMineClass*)mClass)->mExplosionTrigger)
        {
            DamageOwner owner(mOwner, this, mTeam, mClass, 0, 1.0f);
            ((EntityMineClass*)mClass)->mExplosionTrigger->CreateExplosion(
                GetPosition(), owner, false, COLL_UNKNOWN);
        }
        mNetDead = true;
        return bClient;
    }

    if (!(NetGame::IsEnabled() && (netEnabledNext && netClientActive)))
    {
        const PblVector3 vPos = mMatrix.GetTranslation();
        if (vPos.y < -500.0f)
        {
            Kill();
            return false;
        }
    }
    return EntityItem::Update(fDeltaTime);
}

bool EntityMine::CollisionCallback(const CollisionResult* pResult, CollisionObject* pOther,
                                   Restrictor* pRestrictor)
{
    if (mStationary)
    {
        if (mStickInfo && mStickInfo->mCollObject == pOther)
        {
            return true;
        }

        EntityMineClass* pClass = (EntityMineClass*)mClass;
        if (pClass->mTriggerContact && pClass->mExplosionTrigger)
        {
            GameObject* pObject = pOther->GetGameObject();
            if (pObject)
            {
                FoleyFXCollider::CollisionCallback(pOther->GetCollisionType(), pOther, &GetPosition());
                PlayImpactEffects((const PblVector3*)mMatrix.m[3], &mVelocity);
                if (IsMyEnemy(pObject) &&
                    !(pObject->GetEntityClass()->IsRtti(EntitySoldierClass::GetRtti()) &&
                      ((EntitySoldierClass*)(
                          (GameObjectClass*)pObject->GetEntityClass()))->mImmuneToMines))
                {
                    DamageOwner owner(mOwner, this, mTeam, mClass, 0, 1.0f);
                    ((EntityMineClass*)mClass)->mExplosionTrigger->CreateExplosion(
                        GetPosition(), owner, false, COLL_UNKNOWN);
                    InstantDeath(owner, true);
                    return true;
                }
            }
        }
        return false;
    }

    const bool bResult = CollisionObject::CollisionCallback(pResult, pOther, pRestrictor);
    const CollisionObjectType eType = pOther->GetCollisionType();
    if (eType == COLL_WATER)
    {
        if (!mHitSurface)
        {
            mHitSurface = 1;
            ((EntityMineClass*)mClass)->mCollisionWaterSound.Play(
                (const PblVector3*)mMatrix.m[3], 0, false, true);
        }
        mVelocity = PblVector3(0.0f, -0.2f, 0.0f);
        return false;
    }
    if (eType == COLL_LEAFPATCH)
    {
        if (!mHitSurface)
        {
            mHitSurface = 1;
            ((EntityMineClass*)mClass)->mCollisionFoliageSound.Play(
                (const PblVector3*)mMatrix.m[3], 0, false, true);
        }
        return false;
    }

    if (mLifeTimer > ((EntityMineClass*)mClass)->mLifeSpan - 0.5f && mOwner && pOther->GetGameObject() &&
        pOther->GetGameObject()->GetControllable() &&
        pOther->GetGameObject()->GetControllable()->mCharacter == mOwner)
    {
        return bResult;
    }

    if ((!pOther->GetGameObject() || (HealthType)pOther->GetGameObject()->mHealthType >= HEALTH_TYPE_VEHICLE) &&
        StickInfo::sMemoryPool.mUsed < StickInfo::sMemoryPool.mCount)
    {
        CollisionModel* pModel = pOther->mCollisionModel;
        PblVector3 vNormal = pResult->mSeparationNormal;
        PblVector3 vDown = -vNormal;
        PblVector3 vStart = mMatrix.GetTranslation() + vNormal * 0.5f;
        pOther->RayHit(vStart, vDown, 1.0f, &vNormal, 0, true, 0.0f);
        PblMatrix mStick = NormalMatrix(mMatrix.GetZAxis(), vNormal,
                                      mMatrix.GetTranslation());

        mStickInfo = new StickInfo;
        mStickInfo->mCollHandle = pOther->GetGameObject();
        mStickInfo->mCollObject = pOther;
        if (pModel)
        {
            PblMatrix mBody = pModel->GetWorldMatrix(pResult->mReceiverId, pOther->GetMatrix(), pOther->GetPose());
            mStick *= mBody.GetInverseFast();
            mStickInfo->mCollBodyID = pResult->mReceiverId;
        }
        else
        {
            mStickInfo->mCollBodyID = -1;
        }
        mStickInfo->mLocalPosition = mStick.GetTranslation();
        mStickInfo->mLocalRotation = PblQuaternion(mStick);

        mParent = pOther;
        mVelocity = gVectorZero;
        mOldPosition = mMatrix.GetTranslation();
        if (!mHitSurface)
        {
            mHitSurface = 1;
            FoleyFXCollider::CollisionCallback(pOther->GetCollisionType(), pOther, &GetPosition());
            PlayImpactEffects((const PblVector3*)mMatrix.m[3], &mVelocity);
            ((EntityMineClass*)mClass)->mCollisionSound.Play(
                (const PblVector3*)mMatrix.m[3], 0, false, true);
        }
        mStationary = true;
        ItemTimerDisplay::RemoveItemTimer(this);
        ItemTimerDisplay::AddItemTimer(this);
        return bResult;
    }

    const PblVector3& vNormal = pResult->mSeparationNormal;
    const float fDot = mVelocity.x * vNormal.x + vNormal.y * mVelocity.y + vNormal.z * mVelocity.z;
    if (fDot < 0.0f)
    {
        const float fRebound = ((EntityMineClass*)mClass)->mRebound;
        const float fFriction = ((EntityMineClass*)mClass)->mFriction * fDot * (fRebound + 1.0f);
        mVelocity -= vNormal * fDot;
        float fScale = -(fFriction / Length(mVelocity));
        if (!(1.0f > fScale))
        {
            fScale = 1.0f;
        }
        mVelocity -= mVelocity * fScale;
        const float fBounce = fRebound * fDot;
        mVelocity -= vNormal * fBounce;
        if (!mHitSurface)
        {
            mHitSurface = 1;
            FoleyFXCollider::CollisionCallback(pOther->GetCollisionType(), pOther, &GetPosition());
            PlayImpactEffects((const PblVector3*)mMatrix.m[3], &mVelocity);
            ((EntityMineClass*)mClass)->mCollisionSound.Play(
                (const PblVector3*)mMatrix.m[3], 0, false, true);
        }
    }
    return bResult;
}
