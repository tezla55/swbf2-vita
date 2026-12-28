#include <stdlib.h>

#include "WeaponRemote.h"
#include "Controllable.h"
#include "Damageable.h"
#include "GameObject.h"
#include "NetGame.h"
#include "Trigger.h"

PblHash WeaponRemoteClass::rttiHashWeaponRemoteClass("WeaponRemoteClass");

const char WeaponRemoteClass::rttiNameWeaponRemoteClass[] = "WeaponRemoteClass";

PblHash WeaponRemote::rttiHashWeaponRemote("WeaponRemote");
const char WeaponRemote::rttiNameWeaponRemote[] = "WeaponRemote";

WeaponRemoteClass::WeaponRemoteClass(unsigned int uHash)
    : WeaponDispenserClass(uHash)
{
    mSwitchImmediately = false;
    mAllowDestruct = true;
}

WeaponRemoteClass::WeaponRemoteClass(WeaponRemoteClass* pBase, unsigned int uHash)
    : WeaponDispenserClass(pBase, uHash)
{
    mSwitchImmediately = pBase->mSwitchImmediately;
    mAllowDestruct = pBase->mAllowDestruct;
}

WeaponRemoteClass::~WeaponRemoteClass()
{
}

void WeaponRemoteClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0xC43B77DD:
        mSwitchImmediately = atoi(pszValue) != 0;
        break;

    case 0xED422F60:
        mAllowDestruct = atoi(pszValue) != 0;
        break;

    default:
        WeaponDispenserClass::SetProperty(uProperty, pszValue);
        break;
    }
}

WeaponDispenserClass* WeaponRemoteClass::Derive(unsigned int uHash)
{
    return new WeaponRemoteClass(this, uHash);
}

WeaponDispenser* WeaponRemoteClass::Build(const WeaponDesc& desc)
{
    PostLoadInit();
    return new WeaponRemote(this, desc);
}

WeaponRemote::WeaponRemote(const WeaponRemoteClass* pClass, const WeaponDesc& desc)
    : WeaponDispenser(pClass, desc)
{
}

bool WeaponRemote::Update(float fDeltaTime)
{
    if (mSelectedFlag && mItem && !(NetGame::IsEnabled() && NetGame::IsClient()))
    {
        Controllable* pPilot;
        if (mTrigger->IsPressed() && (pPilot = mOwner->mPilot) != 0)
        {
            if (mOwner->mPlayerId >= 0)
            {
                pPilot->EnterRemote(mItem);
            }
        }
        else if (mReload && mReload->IsPressed() && ((const WeaponRemoteClass*)mClass)->mAllowDestruct)
        {
            Controllable* pOwner = mOwner;
            Character* pCharacter = pOwner->mCharacter;
            DamageOwner owner(pCharacter, pOwner->GetGameObject(), mItem->GetTeam(),
                              mItem->GetEntityClass(), mClass, 1.0f);
            mItem->InstantDeath(owner, false);
        }
    }
    return WeaponDispenser::Update(fDeltaTime);
}

WeaponRemote::~WeaponRemote()
{
    if (mItem)
    {
        mItem->InstantDeath(DamageOwner(0, 0, 0, 0, 0, 1.0f), false);
    }
}

bool WeaponRemote::IsBusy() const
{
    return WeaponDispenser::IsBusy();
}

bool WeaponRemote::CheckCharge() const
{
    if (mItem)
    {
        return false;
    }
    return WeaponDispenser::CheckCharge();
}

bool WeaponRemote::CheckFire() const
{
    if (mItem)
    {
        return false;
    }
    return WeaponDispenser::CheckFire();
}

bool WeaponRemote::FireDone() const
{
    return mFired && mStateTimer >= mStateLimit;
}

Entity* WeaponRemote::Fire()
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return 0;
    }

    Entity* pEntity = WeaponDispenser::Fire();
    if (pEntity)
    {
        if (GameObject* pObject = pEntity->GetGameObject())
        {
            if (!mItem)
            {
                mItem = pObject;
            }
            if (((const WeaponRemoteClass*)mClass)->mSwitchImmediately && mItem)
            {
                if (Controllable* pPilot = mOwner->mPilot)
                {
                    pPilot->EnterRemote(mItem);
                }
            }
        }
    }
    return pEntity;
}
