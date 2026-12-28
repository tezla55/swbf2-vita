#include "WeaponDetonator.h"
#include "Aimer.h"
#include "Character.h"
#include "Controllable.h"
#include "GameObject.h"
#include "EntityItem.h"
#include "EntityPortableTurret.h"
#include "UnitController.h"
#include "UnitStationaryController.h"
#include "EventManager_Character.h"
#include "Trigger.h"
#include "PebbleFL/Common/PblVector.h"

PblHash WeaponDetonatorClass::rttiHashWeaponDetonatorClass("WeaponDetonatorClass");

const char WeaponDetonatorClass::rttiNameWeaponDetonatorClass[] = "WeaponDetonatorClass";

PblHash WeaponDetonator::rttiHashWeaponDetonator("WeaponDetonator");

const char WeaponDetonator::rttiNameWeaponDetonator[] = "WeaponDetonator";

unsigned int WeaponDetonator::GetNameHash() const
{
    const WeaponDetonatorClass* pClass = (const WeaponDetonatorClass*)mClass;
    if (pClass && HasItemsDispensed() && pClass->mPlantedHash)
    {
        return pClass->mPlantedHash;
    }
    return Weapon::GetNameHash();
}

WeaponDetonatorClass::WeaponDetonatorClass(unsigned int uHash)
    : WeaponDispenserClass(uHash)
{
    mPlantedHash = 0x2E4D0225u  ;
    mMaxItems = 1;
}

WeaponDetonatorClass::WeaponDetonatorClass(WeaponDetonatorClass* pBase, unsigned int uHash)
    : WeaponDispenserClass(pBase, uHash)
{
    mPlantedHash = pBase->mPlantedHash;
}

void WeaponDetonatorClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty != 0x83CF5063  )
    {
        WeaponDispenserClass::SetProperty(uProperty, pszValue);
        return;
    }
    mPlantedHash = PblHash(pszValue);
}

WeaponClass* WeaponDetonatorClass::Derive(unsigned int uHash)
{
    return new WeaponDetonatorClass(this, uHash);
}

WeaponDispenser* WeaponDetonatorClass::Build(const WeaponDesc& desc)
{
    PostLoadInit();
    return new WeaponDetonator(this, desc);
}

WeaponDetonatorClass::~WeaponDetonatorClass()
{
}

WeaponDetonator::WeaponDetonator(const WeaponDetonatorClass* pClass, const WeaponDesc& desc)
    : WeaponDispenser(pClass, desc)
{
}

void WeaponDetonator::NetAttachItem(Entity* pAttach)
{
    WeaponDetonator* pWeapon = this;
    EntityItem* pItem = (EntityItem*)pAttach;
    WeaponDispenserClass* pClass = (WeaponDispenserClass*)pWeapon->mClass;
    if (!pClass->mDispenseClass || !pWeapon->mItemArray || !pWeapon->mItemCount || !pItem)
    {
        return;
    }
    GameObject* pObject = pItem->GetGameObject();
    if (!pObject)
    {
        return;
    }

    const float strength = (pClass->mMaxStrength - pClass->mMinStrength) *
                           pWeapon->mStrength + pClass->mMinStrength;
    const float launchSpeed = pClass->mVelocity;
    GameObject* pOwnerObject = pWeapon->mOwner->GetGameObject();
    const PblVector3& direction = pWeapon->mAimer->GetDirection();
    const float scale = launchSpeed * strength;
    const PblVector3 dispenseVelocity(direction.x * scale,
                                      direction.y * scale,
                                      direction.z * scale);
    const PblVector3& ownerVelocity = pOwnerObject->GetVelocity();
    PblVector3 launchVelocity(ownerVelocity.x + dispenseVelocity.x,
                              ownerVelocity.y + dispenseVelocity.y,
                              ownerVelocity.z + dispenseVelocity.z);
    pObject->SetVelocity(launchVelocity);
    const int team = pWeapon->mOwner->mCharacter->mTeamNumber;
    pObject->SetTeam(team);
    pObject->SetPerceivedTeam(team);
    Entity* pEntity = pObject->GetEntity();
    if (pEntity->IsRtti(EntityPortableTurret::rttiHashEntityPortableTurret))
    {
        ((EntityPortableTurret*)pObject)->mOwnerChar = pWeapon->mOwner->mCharacter;
    }
    pObject->Init();

    if (pObject->IsRtti(EntityItem::rttiHashEntityItem))
    {
        ((EntityItem*)pObject)->mOwner = pWeapon->mOwner->mCharacter;
        EventManager::CharacterEvent::mDispensePowerup.Trigger(*pWeapon->mOwner->mCharacter, *pObject);
    }
    else
    {
        EventManager::CharacterEvent::mDispenseControllable.Trigger(*pWeapon->mOwner->mCharacter, *pObject);
        Controllable* pControllable = pObject->GetControllable();
        if (pControllable && pControllable->IsSelfPilotable() && !pControllable->GetPilot())
        {
            Controller* pController = pControllable->mCtrl;
            if (pController && pController->IsRtti(UnitController::rttiHashUnitController) &&
                !pController->IsRtti(UnitStationaryController::rttiHashUnitStationaryController))
            {
                const GameObject* pTarget = pWeapon->mTarget;
                pOwnerObject = pWeapon->mOwner->GetGameObject();
                if (!pTarget)
                {
                    pTarget = pOwnerObject;
                }
                DroidRepairInfo info(pTarget, pOwnerObject);
                CommandFsm* pFsm = (UnitController*)pController;
                pFsm->ForceCommand(info);
            }
        }
    }

    if (pClass->mMaxItems > 0)
    {
        const int index = (*pWeapon->mItemCount)++;
        (*pWeapon->mItemArray)[index] = pObject;
    }
}

WeaponDetonator::~WeaponDetonator()
{
}

bool WeaponDetonator::HasItemsDispensed() const
{
    Character* pCharacter = mOwner->mCharacter;
    if (!pCharacter)
    {
        return false;
    }
    const int iIndex = pCharacter - Character::sCharacters;
    for (WeaponDispenserClass* pClass = (WeaponDispenserClass*)mStart; pClass;
         pClass = (WeaponDispenserClass*)pClass->mNextCharge)
    {
        if (pClass->mTrackItemCount[iIndex] > 0)
        {
            return true;
        }
        if (pClass == pClass->mNextCharge || pClass->mNextCharge == mStart)
        {
            break;
        }
    }
    return false;
}

bool WeaponDetonator::CheckCharge() const
{
    if (HasItemsDispensed())
    {
        return false;
    }
    return WeaponDispenser::CheckCharge();
}

bool WeaponDetonator::CheckFire() const
{
    if (HasItemsDispensed())
    {
        return false;
    }
    return WeaponDispenser::CheckFire();
}

bool WeaponDetonator::Update(float fDeltaTime)
{
    const bool bResult = WeaponDispenser::Update(fDeltaTime);
    if (mSelectedFlag && mTrigger && mTrigger->IsPressed() && HasItemsDispensed())
    {
        const int iIndex = mOwner->mCharacter - Character::sCharacters;
        for (WeaponDispenserClass* pClass = (WeaponDispenserClass*)mStart; pClass;)
        {
            for (int i = 0; i < pClass->mTrackItemCount[iIndex]; ++i)
            {
                if (pClass->mTrackItemArray[iIndex][i] && pClass->mTrackItemArray[iIndex][i]->IsAlive())
                {
                    pClass->mTrackItemArray[iIndex][i]->Kill();
                }
            }
            pClass->mTrackItemCount[iIndex] = 0;

            WeaponDispenserClass* pNext = (WeaponDispenserClass*)pClass->mNextCharge;
            if (pNext == pClass || pNext == (WeaponDispenserClass*)mStart)
            {
                break;
            }
            pClass = pNext;
        }
        mTrigger->ClearUntilPressed();
    }
    return bResult;
}
