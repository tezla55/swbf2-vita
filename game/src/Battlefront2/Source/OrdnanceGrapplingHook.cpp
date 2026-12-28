#include "PebbleFL/Common/PblMath.h"
#include <d3dx9math.h>
#include <math.h>

#include "OrdnanceGrapplingHook.h"
#include "Aimer.h"
#include "CollisionManager.h"
#include "CollisionModel.h"
#include "Controllable.h"
#include "EntitySoldier.h"
#include "WeaponGrapplingHook.h"

extern PblVector3 gVectorZero;

PblHash OrdnanceGrapplingHook::rttiHashOrdnanceGrapplingHook("OrdnanceGrapplingHook");

const char OrdnanceGrapplingHook::rttiNameOrdnanceGrapplingHook[] = "OrdnanceGrapplingHook";

OrdnanceGrapplingHook::OrdnanceGrapplingHook(OrdnanceGrapplingHookClass* pClass, const OrdnanceDesc& desc)
    : OrdnanceBullet(pClass, desc),
      mWeaponOffset(gVectorZero)
{
    if (desc.mFireWeapon->IsRtti(WeaponGrapplingHook::rttiHashWeaponGrapplingHook))
    {
        mFireWeapon = (WeaponGrapplingHook*)desc.mFireWeapon;
        mWeaponOffset = mOwner->GetMatrix().GetInverseFast().ApplyTransform(mFireWeapon->mAimer->mFirePos);
    }
    else
    {
        mFireWeapon = NULL;
    }

    if (mOwner && mOwner->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        ((EntitySoldier*)(GameObject*)mOwner)->SetGrapplingHook(this);
    }

    mState = HOOK_ATTACHING;
    mMaxLifetime = -1.0f;
    mWaitTime = 0.4f;
    mDeltaTime = 0.0f;
    mCollBodyID = -1;
    mCollOffset = gVectorZero;
}

OrdnanceGrapplingHook::~OrdnanceGrapplingHook()
{
    if (mOwner && mFireWeapon)
    {
        if (mOwner->IsRtti(EntitySoldier::rttiHashEntitySoldier))
        {
            EntitySoldier* pSoldier = (EntitySoldier*)(GameObject*)mOwner;
            pSoldier->LockInput(-1.0f);
            pSoldier->SetGrapplingHook(NULL);
        }
        mFireWeapon->SetOrdnance(NULL);
        mFireWeapon = NULL;
    }
}

void OrdnanceGrapplingHook::HookFailure()
{
    if (mState == HOOK_ABORTING)
    {
        return;
    }

    mState = HOOK_ABORTING;
    CollisionManager::RemoveOrdnance(this);
    mVelocity = -mVelocity;
    mFinalCollisionOnNextUpdate = false;
    mDecrementLifeTime = false;
    mLifeTime = 20.0f;
}

bool OrdnanceGrapplingHook::Collide(CollisionObject* pObject, const PblVector3& vPos,
                                    const PblVector3& vNormal, int iBodyId)
{
    PblVector3 vDir;
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&(vPos - mFireWeapon->mAimer->mFirePos)));

    CollisionObjectType eType = pObject->GetCollisionType();
    if (eType != COLL_STATIC && eType != COLL_RIGID)
    {
        HookFailure();
        return false;
    }

    mState = HOOK_WAITING;
    mHitObject = pObject->GetGameObject();
    if (mHitObject)
    {
        CollisionModel* pModel = pObject->mCollisionModel;
        PblMatrix world = pModel->GetWorldMatrix(iBodyId, mHitObject->GetMatrix(), pObject->GetPose());
        mCollBodyID = iBodyId;
        PblVector3 vOffset;
        D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vOffset), reinterpret_cast<const D3DXVECTOR3*>(&vPos), reinterpret_cast<const D3DXMATRIX*>(&world.GetInverseFast()));
        mCollOffset = vOffset;
    }

    CollisionManager::RemoveOrdnance(this);
    mFinalCollisionOnNextUpdate = false;
    mDecrementLifeTime = false;
    mLifeTime = 20.0f;
    mVelocity = mVelocity * 0.5f;

    if (mOwner->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        EntitySoldier* pSoldier = (EntitySoldier*)(GameObject*)mOwner;
        if (pSoldier->IsInCollisionList())
        {
            pSoldier->RemoveFromCollisionManager();
        }
    }
    return false;
}

void OrdnanceGrapplingHook::MoveSoldier(EntitySoldier* pSoldier, float fDeltaTime)
{
    if (!pSoldier)
    {
        return;
    }

    PblMatrix matrix = pSoldier->GetMatrix();
    if (mState == HOOK_LIFTING)
    {
        matrix.m[3][3] = 1.0f;
        matrix.SetTranslation(matrix.GetTranslation() + mVelocity * fDeltaTime);
        pSoldier->SetPosition(matrix.GetTranslation());
        PblVector3 vOffset(0.0f, 0.0f, 0.0f);
        pSoldier->SetPilotInfo(matrix, vOffset,
                               ((OrdnanceGrapplingHookClass*)mClass)->mAttachSoldierAnimation, true,
                               -1.0f, -1.0f, -1.0f, fDeltaTime);
    }
    pSoldier->SetVelocity(gVectorZero);
}

bool OrdnanceGrapplingHook::Update(float fDeltaTime)
{
    if (!mOwner)
    {
        return false;
    }

    mDeltaTime = fDeltaTime;
    if (mCollBodyID >= 0 && mHitObject)
    {
        mPosition = mHitObject->GetCollisionObject()->GetCollisionModel()->GetWorldMatrix(
            mCollBodyID, mHitObject->GetMatrix(), mHitObject->GetCollisionObject()->GetPose()).ApplyTransform(mCollOffset);

        float fSpeed = PblMath::Sqrt(SquaredLength(mVelocity));
        PblVector3 vDelta = mPosition - mFireWeapon->mAimer->mFirePos;
        mVelocity = Normalize(vDelta) * fSpeed;
    }

    EntitySoldier* pSoldier = NULL;
    if (mOwner->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        pSoldier = (EntitySoldier*)(GameObject*)mOwner;
        pSoldier->LockInput(1.0f);
    }

    if (mState == HOOK_LIFTING)
    {
        if (!mFireWeapon->mTrigger->IsUp())
        {
            GameObject* pOwner = mOwner;
            float fRadius = mOwner->GetCollisionObject()->GetCollisionRadius();
            const PblVector3& vCenter = pOwner->GetCollisionObject()->GetCollisionCenter();
            const PblVector3& vPos = GetPosition();
            float fDx = vCenter.x - vPos.x;
            float fDz = vCenter.z - vPos.z;
            float fDist = PblMath::Sqrt(fDz * fDz + fDx * fDx);
            if (!(fDist < fRadius * 2.0f))
            {
                return true;
            }
        }

        if (!pSoldier)
        {
            return false;
        }
        if (pSoldier->IsInCollisionList())
        {
            pSoldier->RemoveFromCollisionManager();
        }
        pSoldier->AddSoftToCollisionManager();
        pSoldier->SetVelocity(gVectorZero);
        ((Controllable*)pSoldier)->Stand();
        return false;
    }

    if (mState == HOOK_ABORTING)
    {
        const PblVector3& vFirePos = mFireWeapon->mAimer->mFirePos;
        const PblVector3& vPos = GetPosition();
        float fDx = vFirePos.x - vPos.x;
        float fDy = vFirePos.y - vPos.y;
        float fDz = vFirePos.z - vPos.z;
        float fDist = PblMath::Sqrt(fDy * fDy + fDx * fDx + fDz * fDz);
        float fStep = PblMath::Sqrt(mVelocity.x * mVelocity.x + mVelocity.y * mVelocity.y +
                            mVelocity.z * mVelocity.z) * fDeltaTime;
        if (fDist < fStep)
        {
            return false;
        }
    }
    else if (mState == HOOK_WAITING)
    {
        mWaitTime -= fDeltaTime;
        if (mWaitTime < 0.0f)
        {
            mState = HOOK_LIFTING;
        }
        return true;
    }

    if (mCollBodyID >= 0 && !mHitObject)
    {
        return false;
    }
    if (mFireWeapon->mTrigger->IsUp())
    {
        return false;
    }

    if (!OrdnanceBullet::Update(fDeltaTime) && mState != HOOK_LIFTING && mState != HOOK_WAITING)
    {
        HookFailure();
    }
    if (mMaxLifetime < 0.0f)
    {
        mMaxLifetime = mLifeTime;
    }
    return true;
}

PblHash OrdnanceGrapplingHookClass::rttiHashOrdnanceGrapplingHookClass("OrdnanceGrapplingHookClass");

const char OrdnanceGrapplingHookClass::rttiNameOrdnanceGrapplingHookClass[] = "OrdnanceGrapplingHookClass";

OrdnanceGrapplingHookClass::OrdnanceGrapplingHookClass(unsigned int uHash)
    : OrdnanceBulletClass(uHash)
{
    mAttachSoldierAnimation = SoldierAnimationBank::INVALID_ANIMATION;
}

OrdnanceGrapplingHookClass::OrdnanceGrapplingHookClass(OrdnanceGrapplingHookClass* pBase, unsigned int uHash)
    : OrdnanceBulletClass(pBase, uHash)
{
    mAttachSoldierAnimation = pBase->mAttachSoldierAnimation;
}

void OrdnanceGrapplingHookClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty != 0x5F0CE10D  )
    {
        OrdnanceBulletClass::SetProperty(uProperty, pszValue);
    }
    else
    {
        mAttachSoldierAnimation = SoldierAnimationBank::AddAnimation(pszValue);
    }
}

OrdnanceClass* OrdnanceGrapplingHookClass::Derive(unsigned int uHash)
{
    return new OrdnanceGrapplingHookClass(this, uHash);
}

Ordnance* OrdnanceGrapplingHookClass::Build(const OrdnanceDesc& desc)
{
    if (Ordnance::sMemoryPool.mUsed >= Ordnance::sMemoryPool.mCount)
    {
        return 0;
    }

    OrdnanceGrapplingHook* pHook = new OrdnanceGrapplingHook(this, desc);
    pHook->ActivateThread(-40, PER_LOCAL_TURN);
    pHook->AddOrdnanceToCollisionManager();
    return pHook;
}

unsigned int OrdnanceGrapplingHook::sTextureHash;

OrdnanceGrapplingHookClass::~OrdnanceGrapplingHookClass()
{
}
