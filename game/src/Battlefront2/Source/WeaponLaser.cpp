#include "AmmoCounter.h"
#include <stdio.h>

#include "WeaponLaser.h"
#include "Aimer.h"
#include "Controllable.h"
#include "EnergyBar.h"
#include "GameObject.h"
#include "NetGame.h"
#include "Ordnance.h"
#include "Trigger.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include <new>

extern bool netIsLocalTurn;
#include "GameLoop.h"

namespace CombatUtil
{
void SendDamageEvent(const Controllable* pOwner, const GameObject* pTarget, const Trigger* pTrigger);
}

namespace
{
    inline EntityClass* GetEntityClass(GameObject* pObject)
    {
        typedef EntityClass* (__thiscall *Fn)(GameObject*);
        return pObject->GetEntityClass();
    }
}

PblHash WeaponLaser::rttiHashWeaponLaser("WeaponLaser");

const char WeaponLaser::rttiNameWeaponLaser[] = "WeaponLaser";

WeaponLaser::WeaponLaser(const WeaponLaserClass* pClass, const WeaponDesc& desc)
    : Weapon(pClass, desc)
{
    mSalvoTimer = 0.0f;
}

WeaponLaser::~WeaponLaser()
{
}

bool WeaponLaser::IsBusy() const
{
    if (mState == FIRE || mState == FIRE2)
    {
        if (mSalvoTimer - GameLoop::sClientDeltaTime > 0.0f ||
            mStateLimit > mStateTimer + GameLoop::sClientDeltaTime)
        {
            return true;
        }
    }
    return false;
}

void WeaponLaser::EnterFire()
{
    Weapon::EnterFire();
    const WeaponLaserClass* pClass = (const WeaponLaserClass*)mClass;
    mStateTimer = 0.0f;
    mStateLimit = pClass->mShotDelay;
    mSalvoTimer = pClass->mSalvoTime;
    if (pClass->mTriggerSingle)
    {
        mTrigger->ClearUntilPressed();
    }
}

bool WeaponLaser::UpdateFire(float fDeltaTime)
{
    float fRemaining = fDeltaTime;
    if (!mSelectedFlag)
    {
        mSalvoTimer = 0.0f;
    }
    while (fRemaining > 0.0f)
    {
        float fStep = mSalvoTimer;
        if (fStep <= 0.0f)
        {
            float fWait = mStateLimit - mStateTimer;
            if (fWait > fRemaining)
            {
                fWait = fRemaining;
            }
            fRemaining -= fWait;
            mStateTimer += fWait;
            if (!(mStateTimer >= mStateLimit) || mClass->mTriggerSingle || !CheckFire() || CheckReload() || CheckEmpty())
            {
                mSoundControl.Stop(true);
                break;
            }
            mStateTimer -= mStateLimit;
            if (((const WeaponLaserClass*)mClass)->mShotDelay > 0.0f)
            {
                Weapon::ExitFire();
                Weapon::EnterFire();
            }
            mSalvoTimer = ((const WeaponLaserClass*)mClass)->mSalvoTime;
        }
        else
        {
            if (fStep > fRemaining)
            {
                fStep = fRemaining;
            }
            Aimer* pFirst = mAimer;
            do
            {
                if (mAimer->WeaponShouldFire())
                {
                    Fire(fStep);
                    const float fShare = fStep / ((const WeaponLaserClass*)mClass)->mSalvoTime;
                    m_pAmmoCounter->ExpendRounds(mClass->mRoundsPerShot * fShare);
                    m_pEnergyBar->SpendEnergy(mClass->mHeatPerShot * fShare);
                }
            } while (!mAimer->UpdateFire(mAimer, true) || mAimer != pFirst);
            fRemaining -= fStep;
            mSalvoTimer -= fStep;
        }
    }
    return Weapon::UpdateFire(fDeltaTime);
}

void WeaponLaser::ExitFire()
{
    Weapon::ExitFire();
}

bool WeaponLaser::CheckFire() const
{
    if (!mTrigger)
    {
        return false;
    }
    if (CheckOverheat())
    {
        return false;
    }
    return mTrigger->IsDown();
}

bool WeaponLaser::FireDone() const
{
    return mSalvoTimer <= 0.0f && mStateTimer >= mStateLimit &&
           (mClass->mTriggerSingle || !CheckFire() || CheckReload() || CheckEmpty());
}

bool WeaponLaser::Fire(float fTime)
{
    OrdnanceDesc desc;
    desc.mPosition = mAimer->mFirePos;
    desc.mDirection = mAimer->mDirection;
    desc.mStrength = fTime / ((const WeaponLaserClass*)mClass)->mSalvoTime;
    desc.mOwner = mOwner->GetGameObject();
    desc.mDamageOwner.mCharacter = mOwner->mCharacter;
    desc.mDamageOwner.mGameObject = PblHandle<GameObject>(mOwner->GetGameObject());
    desc.mDamageOwner.mDamageMultiplier = mOwner->GetOffenseMultiplier();
    desc.mDamageOwner.mTeam = mOwner->GetGameObject()->GetTeam();
    desc.mDamageOwner.mClass = mOwner->GetGameObject()->GetEntityClass();
    desc.mDamageOwner.mWeapon = mClass;
    desc.mTarget = const_cast<GameObject*>((const GameObject*)mTarget);
    desc.mBodyID = mTargetBodyID;

    bool bFlash = true;
    if (NetGame::IsEnabled())
    {
        if (NetGame::IsClient())
        {
            if (!netIsLocalTurn || NetGame::GetJoystickIndex(mOwner->mPlayerId) < 0)
            {
                return true;
            }
        }
        else
        {
            bFlash = NetGame::IsOneWorld() && !NetGame::IsDedicated();
            NetGame::CreateEvent_CreateOrdnance(mClass->mOrdnanceClass, desc);
        }
    }
    if (bFlash)
    {
        mClass->CreateMuzzleFlash(mFirePointMatrix);
    }
    mClass->mOrdnanceClass->Build(desc);
    CombatUtil::SendDamageEvent(mOwner, (const GameObject*)mTarget, mTrigger);
    return true;
}

void WeaponLaser::EnterEmpty()
{
    Weapon::EnterEmpty();
    mStateLimit = ((const WeaponLaserClass*)mClass)->mShotDelay;
}

PblHash WeaponLaserClass::rttiHashWeaponLaserClass("WeaponLaserClass");

const char WeaponLaserClass::rttiNameWeaponLaserClass[] = "WeaponLaserClass";

WeaponLaserClass::WeaponLaserClass(unsigned int uHash)
    : WeaponClass(uHash)
{
    mShotDelay = 1.0f;
    mSalvoTime = 0.5f;
}

WeaponLaserClass::WeaponLaserClass(WeaponLaserClass* pBase, unsigned int uHash)
    : WeaponClass(pBase, uHash)
{
    mShotDelay = pBase->mShotDelay;
    mSalvoTime = pBase->mSalvoTime;
}

WeaponLaserClass::~WeaponLaserClass()
{
}

void WeaponLaserClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x4225631D:
        sscanf(pszValue, "%f", &mSalvoTime);
        break;

    case 0xD9356908:
        sscanf(pszValue, "%f", &mShotDelay);
        break;

    default:
        WeaponClass::SetProperty(uProperty, pszValue);
        break;
    }
}

WeaponClass* WeaponLaserClass::Derive(unsigned int uHash)
{
    return new WeaponLaserClass(this, uHash);
}

Weapon* WeaponLaserClass::Build(const WeaponDesc& desc)
{
    PostLoadInit();
    return new WeaponLaser(this, desc);
}
