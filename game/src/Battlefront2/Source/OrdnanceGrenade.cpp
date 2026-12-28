#include "PebbleFL/Common/PblMath.h"
#include <d3dx9math.h>
#include "OrdnanceGrenade.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "CollisionManager.h"
#include "Damageable.h"
#include "GameObject.h"
#include "GameLoop.h"
#include "NetGame.h"
#include "NetPredict.h"
#include "WaterEffect.h"
#include "RedEngineFL/Application/RedWater.h"
#include "RedEngineFL/Graphics/RedModel.h"

extern bool netIsLateTurn;
extern bool netFrameLock;

namespace AIUtil
{

    void GrenadeAlert(const PblVector3& vPos, const GameObject* pObject, float* pBeginTime,
                      float* pLastEventTime);
}

class PblMatrix;
extern PblMatrix gMatrixIdentity;
#define _IdentityMatrix (gMatrixIdentity)

namespace
{

    Damageable* AsDamageable(GameObject* pObject)
    {
        return (Damageable*)pObject;
    }
}

PblHash OrdnanceGrenade::rttiHashOrdnanceGrenade("OrdnanceGrenade");

const char OrdnanceGrenade::rttiNameOrdnanceGrenade[] = "OrdnanceGrenade";

PblHash OrdnanceGrenadeClass::rttiHashOrdnanceGrenadeClass("OrdnanceGrenadeClass");

const char OrdnanceGrenadeClass::rttiNameOrdnanceGrenadeClass[] = "OrdnanceGrenadeClass";

OrdnanceGrenadeClass::OrdnanceGrenadeClass(unsigned int uHash)
    : OrdnanceShellClass(uHash)
{
    mRebound = 0.5f;
    mFriction = 0.2f;
    mStartTimerOnContact = true;
    mAlignVertical = true;
    mImpactEffectWater = 0;
}

OrdnanceGrenadeClass::OrdnanceGrenadeClass(OrdnanceGrenadeClass* pBase, unsigned int uHash)
    : OrdnanceShellClass(pBase, uHash)
{
    mRebound = pBase->mRebound;
    mFriction = pBase->mFriction;
    mSoundCollisionWater = pBase->mSoundCollisionWater;
    mSoundCollisionLeaf = pBase->mSoundCollisionLeaf;
    mSoundCollisionOther = pBase->mSoundCollisionOther;
    mStartTimerOnContact = pBase->mStartTimerOnContact;
    mAlignVertical = pBase->mAlignVertical;
    mImpactEffectWater = pBase->mImpactEffectWater;
}

void OrdnanceGrenadeClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x678DE338:
    {
        sscanf(pszValue, "%f", &mRebound);
            break;
    }
    case 0xA51BE2BB:
    {
        sscanf(pszValue, "%f", &mFriction);
            break;
    }
    case 0xB8C524F1:
    {
        mSoundCollisionLeaf.SetID(pszValue, false, false);
            break;
    }
    case 0xEDC6251A:
    {
        mSoundCollisionOther.SetID(pszValue, false, false);
            break;
    }
    case 0xECAAA59D:
    {
        mImpactEffectWater = PblHash(pszValue);
            break;
    }
    case 0x0D0CDE2B:
    {
        mStartTimerOnContact = atoi(pszValue) != 0;
            break;
    }
    case 0xDB873344:
    {
        mAlignVertical = atoi(pszValue) != 0;
            break;
    }
    default:
    {
        OrdnanceShellClass::SetProperty(uProperty, pszValue);
            break;
    }
    }
}

OrdnanceClass* OrdnanceGrenadeClass::Derive(unsigned int uHash)
{
    return new OrdnanceGrenadeClass(this, uHash);
}

Ordnance* OrdnanceGrenadeClass::Build(const OrdnanceDesc& desc)
{
    if (Ordnance::sMemoryPool.mUsed >= Ordnance::sMemoryPool.mCount)
    {
        return 0;
    }

    OrdnanceGrenade* pGrenade = new OrdnanceGrenade(this, desc);
    pGrenade->ActivateThread(-40, PER_LOCAL_TURN);
    pGrenade->AddOrdnanceToCollisionManager();
    return pGrenade;
}

OrdnanceGrenadeClass::~OrdnanceGrenadeClass()
{
}

OrdnanceGrenade::OrdnanceGrenade(OrdnanceGrenadeClass* pClass, const OrdnanceDesc& desc)
    : OrdnanceShell(pClass, desc)
{
    mNumBounces = 0;
    mDecrementLifeTime = !pClass->mStartTimerOnContact;
    mLastEventTime = -1.0f;
    mBeginTime = FLT_MAX;
}

OrdnanceGrenade::~OrdnanceGrenade()
{
}

void OrdnanceGrenade::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    OrdnanceGrenadeClass* pClass = (OrdnanceGrenadeClass*)mClass;
    if (pClass->mAlignVertical)
    {
        if (!pClass->mModel)
        {
            return;
        }

        PblVector3 vPos = mPosition;
        if (!netFrameLock && NetGame::IsEnabled() &&
            netInterpolator.GetIndex(mInterpIndex, 0, PblHandled::GetHandleId()))
        {
            netInterpolator.GetVec(mInterpIndex, vPos);
        }

        PblMatrix mat = _IdentityMatrix;
        mat.SetTranslation(vPos);
        ((OrdnanceGrenadeClass*)mClass)->mModel->Render(&mat, 0, RedColor::WHITE, uiFlags, 0);
        return;
    }
    OrdnanceBullet::Render(ucViewport, fDist, uiFlags);
}

bool OrdnanceGrenade::Update(float fDeltaTime)
{
    if (netIsLateTurn)
    {
        return true;
    }
    if (GameLoop::GetMissionTime() > mBeginTime)
    {
        SoundEvent();
    }
    return OrdnanceShell::Update(fDeltaTime);
}

bool OrdnanceGrenade::CheckCollision()
{
    PblVector3 vStart = GetOldPosition();
    const PblVector3& vEnd = GetPosition();
    const PblVector3 vDelta = vEnd - vStart;
    const float fDist = PblMath::Sqrt(vDelta.x * vDelta.x + vDelta.y * vDelta.y + vDelta.z * vDelta.z);
    if (fDist > 0.0f)
    {
        const float fInv = 1.0f / fDist;
        const PblVector3 vDir(vDelta.x * fInv, vDelta.y * fInv, vDelta.z * fInv);

        CollisionObject* pHitObject = 0;
        const GameObject* pIgnore = GetOwner();
        const float fLength = fDist + 0.2f;
        vStart -= vDir * 0.1f;
        PblVector3 vNormal;
        const float fHit = CollisionManager::RayHit(vStart, vDir, fLength, pHitObject, &vNormal, &pIgnore, 1,
                                                    mCheckStaticCollision ? 0x13BA : 0x132A, true);
        if (fHit < 1.0f)
        {
            return !Collide(pHitObject, vDir * (fHit * fLength) + vStart, vNormal,
                            CollisionManager::GetLastRayHitBodyId());
        }
    }
    return true;
}

bool OrdnanceGrenade::Collide(CollisionObject* pObject, const PblVector3& vPos,
                              const PblVector3& vNormal, int iBodyId)
{
    if (mBeginTime > GameLoop::GetMissionTime())
    {
        mBeginTime = GameLoop::GetMissionTime();
    }

    if (mNumBounces >= 4)
    {
        return false;
    }

    OrdnanceGrenadeClass* pClass = (OrdnanceGrenadeClass*)mClass;
    if (pObject->GetCollisionType() == COLL_WATER)
    {
        mNumBounces = 4;
        mVelocity = PblVector3(0.0f, -0.2f, 0.0f);
        pClass->mSoundCollisionWater.Play(&vPos, 0, false, true);
        RedWater::AddWaterRing(vPos, 1.5f, 0.01f);
        WaterEffect::AddWaterEffect(pClass->mImpactEffectWater, vPos);
        mDecrementLifeTime = true;
    }
    else if (pObject->GetCollisionType() == COLL_LEAFPATCH)
    {
        pClass->mSoundCollisionLeaf.Play(&vPos, 0, false, true);
    }
    else
    {
        if (pObject->GetCollisionType() != COLL_TERRAIN && mNumBounces == 0)
        {
            GameObject* pVictim = pObject->GetGameObject();
            if (pVictim)
            {
                PblVector3 vDir;
                D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&mVelocity));
                pVictim->ApplyDamage(GetDamage(), vDir, vPos, iBodyId, 0xFFFFFFFF);
            }
        }

        const float fDot = DotProduct(mVelocity, vNormal);
        if (fDot < 0.0f)
        {
            const float fRebound = pClass->mRebound;
            const float fFriction = pClass->mFriction;
            mPosition = vPos + vNormal * 0.01f;

            mVelocity -= vNormal * fDot;
            float fSlow = -(fFriction * fDot * (fRebound + 1.0f) /
                            PblMath::Sqrt(mVelocity.x * mVelocity.x + mVelocity.y * mVelocity.y +
                                  mVelocity.z * mVelocity.z));
            fSlow = fSlow < 1.0f ? fSlow : 1.0f;
            mVelocity -= mVelocity * fSlow;

            const float fBounce = fRebound * fDot;
            mVelocity -= fBounce * vNormal;
            if (mVelocity.x * mVelocity.x + mVelocity.y * mVelocity.y + mVelocity.z * mVelocity.z < 1.0f)
            {
                ++mNumBounces;
            }
        }
        else
        {
            mNumBounces = 4;
        }
        pClass->mSoundCollisionOther.Play(&vPos, 0, false, true);
        mDecrementLifeTime = true;
    }

    if (mNumBounces >= 4)
    {
        mGravity = 0.0f;
        mVelocity.z = 0.0f;
        mVelocity.y = 0.0f;
        mVelocity.x = 0.0f;
    }
    return false;
}

void OrdnanceGrenade::SoundEvent()
{
    AIUtil::GrenadeAlert(mPosition, GetOwner(), &mBeginTime, &mLastEventTime);
}
