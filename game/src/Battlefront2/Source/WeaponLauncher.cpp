#include <d3dx9math.h>
#include <stdio.h>
#include <stdlib.h>

#include "WeaponLauncher.h"
#include "Controllable.h"
#include "GameObject.h"
#include "OrdnanceMissile.h"

namespace AIUtil
{

    bool CanSeePosition(const PblVector3& vFrom, Controllable* pMe, const PblVector3& vPos, const GameObject* pObj);

    float GetRandomFloat(float fMin, float fMax);
}

PblHash WeaponLauncherClass::rttiHashWeaponLauncherClass("WeaponLauncherClass");

const char WeaponLauncherClass::rttiNameWeaponLauncherClass[] = "WeaponLauncherClass";

WeaponLauncherClass::WeaponLauncherClass(unsigned int uHash)
    : WeaponCannonClass(uHash)
{
    mReloadTime = 0.6f;

    mLockTime = 0.0f;

    mClearLockOnFire = true;
    mHasTrackingAmmo = false;
}

WeaponLauncherClass::WeaponLauncherClass(WeaponLauncherClass* pBase, unsigned int uHash)
    : WeaponCannonClass(pBase, uHash)
{
    mLockTime = pBase->mLockTime;
    mClearLockOnFire = pBase->mClearLockOnFire;
    mHasTrackingAmmo = pBase->mHasTrackingAmmo;
}

WeaponLauncherClass::~WeaponLauncherClass()
{
}

void WeaponLauncherClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x448FBCE3:
        sscanf(pszValue, "%f", &mLockTime);
        break;
    case 0xC61C7CCC:
        mClearLockOnFire = atoi(pszValue) != 0;
        break;
    case 0xE8345A43:
        break;
    case 0x399BF05D:
    case 0xF8899C5E:
        WeaponCannonClass::SetProperty(uProperty, pszValue);
        mHasTrackingAmmo = mOrdnanceClass &&
                           mOrdnanceClass->IsRtti(OrdnanceMissileClass::rttiHashOrdnanceMissileClass);
        break;
    default:
        WeaponCannonClass::SetProperty(uProperty, pszValue);
        break;
    }
}

WeaponClass* WeaponLauncherClass::Derive(unsigned int uHash)
{
    return new WeaponLauncherClass(this, uHash);
}

WeaponLauncher* WeaponLauncherClass::Build(const WeaponDesc& desc)
{
    PostLoadInit();
    return new WeaponLauncher(this, desc);
}

PblHash WeaponLauncher::rttiHashWeaponLauncher("WeaponLauncher");

const char WeaponLauncher::rttiNameWeaponLauncher[] = "WeaponLauncher";

WeaponLauncher::WeaponLauncher(const WeaponLauncherClass* pClass, const WeaponDesc& desc)
    : WeaponCannon(pClass, desc)
{
    mCurTarget = 0;
    mCurTargetBodyID = -1;
    mLocked = !((const WeaponLauncherClass*)mClass)->mHasTrackingAmmo;
}

bool WeaponLauncher::IsLocked() const
{
    return mLocked;
}

const GameObject* WeaponLauncher::GetLocked() const
{
    return const_cast<WeaponLauncher*>(this)->mCurTarget;
}

int WeaponLauncher::GetLockedTargetBodyId() const
{
    return mCurTargetBodyID;
}

void WeaponLauncher::SetupTarget(const GameObject** ppTarget, int* pBodyId) const
{
    if (mOwner && mOwner->mPlayerId >= 0)
    {
        if (ppTarget)
        {
            const GameObject* pTarget = mOwner->GetTargetLockedObj();
            *ppTarget = pTarget;
            if (pTarget)
            {
                if (!(mClass->mTargetTypes & (1 << pTarget->mHealthType)))
                {
                    *ppTarget = 0;
                }
                else
                {
                    PblVector3 vDelta = pTarget->GetCollisionCenter() - mOwner->mEyePoint;
                    PblVector3 vDir;
                    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vDelta));
                    float fDot = mOwner->mEyeDir.x * vDir.x + mOwner->mEyeDir.y * vDir.y +
                                 mOwner->mEyeDir.z * vDir.z;
                    if (fDot < 0.9f ||
                        !AIUtil::CanSeePosition(mOwner->mEyePoint, mOwner, (*ppTarget)->GetCollisionCenter(),
                                                *ppTarget))
                    {
                        *ppTarget = 0;
                    }
                }
            }
        }
        if (pBodyId)
        {
            *pBodyId = -1;
        }
    }
    else
    {
        if (ppTarget)
        {
            *ppTarget = mTarget;
        }
        if (pBodyId)
        {
            *pBodyId = mTargetBodyID;
        }
    }
}

bool WeaponLauncher::CheckCharge() const
{
    if (((const WeaponLauncherClass*)mClass)->mHasTrackingAmmo)
    {
        const GameObject* pTarget;
        SetupTarget(&pTarget, 0);
        if (!pTarget)
        {
            return false;
        }
        if (((const WeaponLauncherClass*)mClass)->mLockTime > 0.0f)
        {
            return true;
        }
    }
    return WeaponCannon::CheckCharge();
}

bool WeaponLauncher::CheckFire() const
{
    return WeaponCannon::CheckFire();
}

WeaponLauncher::~WeaponLauncher()
{
}

void WeaponLauncher::EnterIdle()
{
    mStateTimer = 0.0f;
    mLocked = !((const WeaponLauncherClass*)mClass)->mHasTrackingAmmo;
    mCurTarget = 0;
    mCurTargetBodyID = -1;
    Weapon::EnterIdle();
}

void WeaponLauncher::ExitFire()
{
    const WeaponLauncherClass* pClass = (const WeaponLauncherClass*)mClass;
    if (pClass->mHasTrackingAmmo && pClass->mClearLockOnFire)
    {
        mLocked = false;
    }
    WeaponCannon::ExitFire();
}

void WeaponLauncher::EnterCharge()
{
    if (!((const WeaponLauncherClass*)mClass)->mHasTrackingAmmo)
    {
        WeaponCannon::EnterCharge();
        return;
    }
    Weapon::EnterCharge();

    const GameObject* pTarget;
    int iBodyId;
    SetupTarget(&pTarget, &iBodyId);

    const WeaponLauncherClass* pClass = (const WeaponLauncherClass*)mClass;
    mStateLimit = pClass->mLockTime > 0.0f ? pClass->mLockTime : pClass->mMaxPressedTime;
    if (!pClass->mClearLockOnFire && pTarget && mCurTarget == pTarget && mCurTargetBodyID == mTargetBodyID)
    {
        mStateTimer = mStateLimit;
        mLocked = true;
    }
    else
    {
        mStateTimer = 0.0f;
        mLocked = false;
    }
    mCurTarget = pTarget;
    mCurTargetBodyID = iBodyId;
}

bool WeaponLauncher::UpdateCharge(float fDeltaTime)
{
    if (!((const WeaponLauncherClass*)mClass)->mHasTrackingAmmo)
    {
        return WeaponCannon::UpdateCharge(fDeltaTime);
    }

    mStateTimer += fDeltaTime;
    if (mStateTimer >= mStateLimit)
    {
        mStateTimer = mStateLimit;
        mLocked = true;
    }

    const GameObject* pTarget;
    int iBodyId;
    SetupTarget(&pTarget, &iBodyId);
    if (!pTarget || mCurTarget != pTarget || mCurTargetBodyID != iBodyId)
    {
        mStateTimer = 0.0f;
        mCurTarget = pTarget;
        mCurTargetBodyID = iBodyId;
        mLocked = false;
    }
    return Weapon::UpdateCharge(fDeltaTime);
}

void WeaponLauncher::ExitCharge()
{
    if (!((const WeaponLauncherClass*)mClass)->mHasTrackingAmmo)
    {
        WeaponCannon::ExitCharge();
        return;
    }

    const GameObject* pTarget;
    int iBodyId;
    SetupTarget(&pTarget, &iBodyId);
    if (!pTarget || mCurTarget != pTarget || mCurTargetBodyID != iBodyId)
    {
        mStateTimer = 0.0f;
        mCurTarget = pTarget;
        mCurTargetBodyID = iBodyId;
        mLocked = false;
    }
    Weapon::ExitCharge();
}

void WeaponLauncher::EnterEmpty()
{
    WeaponCannon::EnterEmpty();
    const WeaponCannonClass* pClass = (const WeaponCannonClass*)mClass;
    mStateLimit = AIUtil::GetRandomFloat(pClass->mShotDelayMin, pClass->mShotDelayMax);
}
