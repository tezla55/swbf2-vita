#include "AmmoCounter.h"
#include <float.h>
#include "PebbleFL/Common/PblVector.h"
#include <stdio.h>

#include <d3dx9math.h>

#include "WeaponShield.h"
#include "CollisionBody.h"
#include "CollisionPrimitive.h"
#include "Controllable.h"
#include "EntityDroideka.h"
#include "FLEffect.h"
#include "GameObject.h"
#include "NetGame.h"
#include "EnergyBar.h"
#include "Trigger.h"
#include "SoundFL/source/sndvoicevirtual.h"

#include "GameLoop.h"

PblHash WeaponShield::rttiHashWeaponShield("WeaponShield");

PblHash WeaponShieldClass::rttiHashWeaponShieldClass("WeaponShieldClass");

const char WeaponShieldClass::rttiNameWeaponShieldClass[] = "WeaponShieldClass";

PblVector3 gVectorZero;

WeaponShieldClass::WeaponShieldClass(unsigned int uHash)
    : WeaponClass(uHash)
{
    mLockOnAngle = 0.0f;
    mTargetSides = 0;
    mTargetTypes = 0;
    mAITargetTypes = 0;

    mMaxShield = 0.0f;
    mAddShield = 0.0f;
    mAddShieldOff = 0.0f;
    m_vShieldOffset = gVectorZero;
    m_vShieldSize = gVectorZero;
    mCollisionBody = 0;
    mShieldEffect = 0;
}

WeaponShieldClass::WeaponShieldClass(WeaponShieldClass* pBase, unsigned int uHash)
    : WeaponClass(pBase, uHash)
{
    mMaxShield = pBase->mMaxShield;
    mAddShield = pBase->mAddShield;
    mAddShieldOff = pBase->mAddShieldOff;
    m_vShieldOffset = pBase->m_vShieldOffset;
    m_vShieldSize = pBase->m_vShieldSize;
    mCollisionBody = pBase->mCollisionBody;
    mCollisionModel = pBase->mCollisionModel;
    mShieldEffect = pBase->mShieldEffect;
    mSoundShield = pBase->mSoundShield;
    mSoundShieldOff = pBase->mSoundShieldOff;
}

WeaponShieldClass::~WeaponShieldClass()
{
}

void WeaponShieldClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0xda3491bc:
        sscanf(pszValue, "%f", &mMaxShield);
        break;
    case 0xbad94c15:
        sscanf(pszValue, "%f", &mAddShield);
        break;
    case 0x729dfa7a:
        sscanf(pszValue, "%f", &mAddShieldOff);
        break;
    case 0x1d726313:
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        m_vShieldOffset.x = x;
        m_vShieldOffset.y = y;
        m_vShieldOffset.z = z;
        break;
    }
    case 0x5a9201b6:
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        int iCount = sscanf(pszValue, "%f %f %f", &x, &y, &z);
        if (iCount < 3)
        {
            z = x;
        }
        if (iCount < 2)
        {
            y = x;
        }
        m_vShieldSize.x = x;
        m_vShieldSize.y = y;
        m_vShieldSize.z = z;
        break;
    }
    case 0xddb924a1:
        mShieldEffect = FLEffect::s_EffectClasses.Find(PblHash(pszValue));
        break;
    case 0xd85503ff:
        mSoundShield.SetID(pszValue, false, false);
        break;
    case 0x5df6c1a4:
        mSoundShieldOff.SetID(pszValue, false, false);
        break;
    default:
        WeaponClass::SetProperty(uProperty, pszValue);
        break;
    }
}

void WeaponShieldClass::PostReadInit()
{
    CollisionPrimitive primitive;
    primitive.SetBubble(m_vShieldSize);
    PblMatrix matrix = gMatrixIdentity;
    matrix.SetTranslation(m_vShieldOffset);
    mCollisionBody = new CollisionBodyPrimitive(primitive, "shield", matrix, 0);
    mCollisionModel.AddBody(mCollisionBody);
}

WeaponClass* WeaponShieldClass::Derive(unsigned int uHash)
{
    return new WeaponShieldClass(this, uHash);
}

WeaponShield::WeaponShield(const WeaponShieldClass* pClass, const WeaponDesc& desc)
    : Weapon(pClass, desc),
      CollisionObject(COLL_SHIELD, &pClass->mCollisionModel, 0, 0)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        ActivatePhysics();
    }

    if (pClass->m_vShieldSize.x > 0.0f)
    {
        float fRadius = pClass->m_vShieldSize.x;
        if (pClass->m_vShieldSize.y > fRadius)
        {
            fRadius = pClass->m_vShieldSize.y;
        }
        if (pClass->m_vShieldSize.z > fRadius)
        {
            fRadius = pClass->m_vShieldSize.z;
        }
        SetCollisionRadius(fRadius);
    }

    mParent = mOwner->GetGameObject()->GetCollisionObject();
    mParent->mParent = this;
    mShieldEffect = 0;

    mOwner->GetGameObject()->SetMaxShield(((const WeaponShieldClass*)mClass)->mMaxShield);
    if (m_pAmmoCounter->HasInfiniteAmmo())
    {
        mOwner->GetGameObject()->SetCurShield(((const WeaponShieldClass*)mClass)->mMaxShield, false, 0);
    }
    else
    {
        mOwner->GetGameObject()->SetCurShield(0.0f, false, 0);
    }
    mOwner->GetGameObject()->SetAddShield(((const WeaponShieldClass*)mClass)->mAddShieldOff);
    mOwner->GetGameObject()->SetIsShielded(false);
}

WeaponShield::~WeaponShield()
{
    if (mShieldEffect)
    {
        mShieldEffect->StopAndFinish();
        mSoundControl.Stop(true);
    }
}

const CollisionObject* WeaponShield::GetCollisionObject() const
{
    return this ? (const CollisionObject*)this : 0;
}

CollisionObject* WeaponShield::GetCollisionObject()
{
    return this ? (CollisionObject*)this : 0;
}

bool WeaponShield::IsBusy() const
{
    return (mState == FIRE || mState == FIRE2) &&
           mStateLimit > mStateTimer + GameLoop::sClientDeltaTime;
}

bool WeaponShield::Update(float fDeltaTime)
{
    float fCurShield = mOwner->GetGameObject()->GetCurShield();
    bool bShielded = mOwner->GetGameObject()->IsShielded();

    bool bBlocked = fCurShield <= 0.0f || !mOwner->GetGameObject()->IsAlive();
    if (!bBlocked && mOwner->GetGameObject()->IsRtti(EntityDroideka::rttiHashEntityDroideka))
    {
        const EntityDroideka* pDroideka = reinterpret_cast<const EntityDroideka*>(mOwner->GetGameObject());
        bBlocked = pDroideka->mState == EntityDroideka::Rolling || pDroideka->mState == EntityDroideka::IdleToRoll ||
                   pDroideka->mState == EntityDroideka::RollToIdle;
    }
    if (bBlocked)
    {
        bShielded = false;
    }
    else
    {
        if (!m_pAmmoCounter->HasInfiniteAmmo())
        {
            if (fCurShield > 0.0f)
            {
                bShielded = true;
            }
        }
        else if (mTrigger->IsPressed())
        {
            bShielded = !bShielded;
        }
    }

    if (bShielded)
    {
        mOwner->GetGameObject()->SetAddShield(((const WeaponShieldClass*)mClass)->mAddShield);
        if (!mShieldEffect)
        {
            FLEffectClass* pShieldEffectClass = ((const WeaponShieldClass*)mClass)->mShieldEffect;
            if (pShieldEffectClass)
            {
                mSoundControl.Play(&((const WeaponShieldClass*)mClass)->mSoundShield,
                                   &mOwner->GetGameObject()->GetMatrix().GetTranslation(),
                                   &mOwner->GetGameObject()->GetVelocity(), true);
                PlayFireSound(false);
                mShieldEffect = pShieldEffectClass->BuildEffect();
                if (mShieldEffect)
                {
                    const PblMatrix& rOffset = ((const WeaponShieldClass*)mClass)->mCollisionBody->mMatrix;
                    mShieldEffect->AttachEffectToObject(mOwner->GetGameObject(), rOffset, true);
                    mShieldEffect->ActivateEffect();
                }
            }
        }
        if (mSoundControl.GetPlaying())
        {
            mSoundControl.Update(&((const WeaponShieldClass*)mClass)->mSoundShield,
                                 &mOwner->GetGameObject()->GetMatrix().GetTranslation(),
                                 &mOwner->GetGameObject()->GetVelocity());
        }

        float fSpent = 1.0f - fCurShield / mOwner->GetGameObject()->GetMaxShield();
        if (Snd::VoiceVirtual* pVoice = mSoundControl.GetVoiceVirtual())
        {
            pVoice->SetGain(((const WeaponShieldClass*)mClass)->mSoundShield.GetGain() * (1.0f - fSpent * fSpent));
        }

        if (((const WeaponShieldClass*)mClass)->m_vShieldSize.x > 0.0f)
        {
            PblVector3 vCenter = GetMatrix().ApplyTransform(
                static_cast<const WeaponShieldClass*>(mClass)->mCollisionBody->mMatrix.GetTranslation());
            SetCollisionCenter(vCenter);
            RecalculateAABB();
            if (!IsInCollisionList())
            {
                AddShieldToCollisionManager();
            }
        }
    }
    else
    {
        mOwner->GetGameObject()->SetAddShield(((const WeaponShieldClass*)mClass)->mAddShieldOff);
        if (mShieldEffect)
        {
            mShieldEffect->StopAndFinish();
            mShieldEffect = 0;
        }
        if (mSoundControl.GetPlaying())
        {
            mSoundControl.Stop(true);
            ((const WeaponShieldClass*)mClass)->mSoundShieldOff.Play(&mOwner->GetGameObject()->GetMatrix().GetTranslation(),
                                         &mOwner->GetGameObject()->GetVelocity(), false, true);
        }
        if (IsInCollisionList())
        {
            RemoveFromCollisionManager();
        }
    }

    mOwner->GetGameObject()->SetIsShielded(bShielded);
    return Weapon::Update(fDeltaTime);
}

bool WeaponShield::CheckFire() const
{
    if (!mTrigger)
    {
        return false;
    }
    if (CheckOverheat())
    {
        return false;
    }
    if (m_pAmmoCounter->HasInfiniteAmmo())
    {
        return false;
    }
    return mTrigger->IsDown();
}

bool WeaponShield::CollisionCallback(const CollisionResult* pResult,
                                     CollisionObject* pOther, Restrictor* pRestrictor)
{
    return mParent->CollisionCallback(pResult, pOther, pRestrictor);
}

void WeaponShield::EnterFire()
{
    Weapon::EnterFire();
    mStateTimer = 0.0f;
    mStateLimit = 0.0001f;
    if (mClass->mTriggerSingle)
    {
        mTrigger->ClearUntilPressed();
    }
}

bool WeaponShield::UpdateFire(float fDeltaTime)
{
    if (mStateTimer == 0.0f)
    {
        GameObject* pObject = mOwner->GetGameObject();
        pObject->SetMaxShield(((const WeaponShieldClass*)mClass)->mMaxShield);
        pObject->SetCurShield(((const WeaponShieldClass*)mClass)->mMaxShield, false, 0);
        pObject->SetAddShield(((const WeaponShieldClass*)mClass)->mAddShield);
        pObject->SetIsShielded(true);
        m_pAmmoCounter->ExpendRounds(mClass->mRoundsPerShot);
        m_pEnergyBar->SpendEnergy(mClass->mHeatPerShot);
    }
    mStateTimer += fDeltaTime;
    return Weapon::UpdateFire(fDeltaTime);
}

void WeaponShield::ExitFire()
{
    Weapon::ExitFire();
}

bool WeaponShield::FireDone() const
{
    return mStateTimer >= mStateLimit &&
           (mClass->mTriggerSingle || !CheckFire() || CheckReload() || CheckEmpty());
}

Weapon* WeaponShieldClass::Build(const WeaponDesc& desc)
{
    PostLoadInit();
    return new WeaponShield(this, desc);
}

const PblVector3& WeaponShield::GetPosition() const
{
    return mParent->GetPosition();
}

const PblMatrix& WeaponShield::GetMatrix() const
{
    return mParent->GetMatrix();
}
