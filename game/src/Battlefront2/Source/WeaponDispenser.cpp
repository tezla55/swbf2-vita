#include "AmmoCounter.h"
#include <d3dx9math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "WeaponDispenser.h"
#include "Entity.h"
#include "NetGame.h"
#include "Trigger.h"
#include "Character.h"
#include "Controllable.h"
#include "EnergyBar.h"
#include "GameObject.h"
#include "SoldierAnimatorClass.h"
#include "Aimer.h"
#include "Damageable.h"
#include "EntitySoldier.h"
#include "EntityItem.h"
#include "EntityMine.h"
#include "EntityPortableTurret.h"
#include "EventManager_Character.h"
#include "UnitController.h"
#include "UnitStationaryController.h"
#include "CollisionManager.h"

namespace gf
{
bool isInitialized(); bool checkError();
}
void ProcessGalaxyData();

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

#include "GameLoop.h"

PblHash WeaponDispenserClass::rttiHashWeaponDispenserClass("WeaponDispenserClass");

const char WeaponDispenserClass::rttiNameWeaponDispenserClass[] = "WeaponDispenserClass";

WeaponDispenserClass::WeaponDispenserClass(WeaponDispenserClass* pBase, unsigned int uHash)
    : WeaponClass(pBase, uHash)
{
    mDispenseClass = pBase->mDispenseClass;
    mVelocity = pBase->mVelocity;
    mShotDelay = pBase->mShotDelay;
    mMaxPressedTime = pBase->mMaxPressedTime;
    mMinStrength = pBase->mMinStrength;
    mMaxStrength = pBase->mMaxStrength;
    mInitialSalvoDelay[0] = pBase->mInitialSalvoDelay[0];
    mInitialSalvoDelay[1] = pBase->mInitialSalvoDelay[1];
    mMaxItems = pBase->mMaxItems;
    mHideOnFire = pBase->mHideOnFire;
    mHideOnEmpty = pBase->mHideOnEmpty;
    mFirePointExtraOffset = pBase->mFirePointExtraOffset;
    memcpy(m_avFireOffset, pBase->m_avFireOffset, sizeof(m_avFireOffset));
}

WeaponDispenserClass::~WeaponDispenserClass()
{
}

void WeaponDispenserClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x399BF05D:
    case 0xF8899C5E:
        mDispenseClass = EntityClass::Find(PblHash(pszValue));
        break;
    case 0x32741C32:
        sscanf(pszValue, "%f", &mVelocity);
        break;
    case 0xD9356908:
        sscanf(pszValue, "%f", &mShotDelay);
        if (mShotDelay < 0.01f)
        {
            mShotDelay = 0.01f;
        }
        break;
    case 0xC8388D9D:
        sscanf(pszValue, "%f", &mInitialSalvoDelay[0]);
        break;
    case 0x36F0BFCD:
        sscanf(pszValue, "%f", &mInitialSalvoDelay[1]);
        break;
    case 0x2819FFA0:
        sscanf(pszValue, "%f", &mMaxPressedTime);
        break;
    case 0x4D832102:
        sscanf(pszValue, "%f", &mMinStrength);
        break;
    case 0x40BD9B1C:
        sscanf(pszValue, "%f", &mMaxStrength);
        break;
    case 0x54C3C993:
        sscanf(pszValue, "%d", &mMaxItems);
        break;
    case 0x5578D44C:
        mHideOnFire = atoi(pszValue) != 0;
        break;
    case 0xDD65D239:
        mHideOnEmpty = atoi(pszValue) != 0;
        break;
    case 0x389C8E46:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mFirePointExtraOffset = PblVector3(x, y, z);
        break;
    }
    default:
        WeaponClass::SetProperty(uProperty, pszValue);
        break;
    }
}

void WeaponDispenserClass::PostReadInit()
{
    mTrackItemPool = 0;
    memset(mTrackItemArray, 0, sizeof(mTrackItemArray));
    memset(mTrackItemCount, 0, sizeof(mTrackItemCount));
    if (mMaxItems > 0)
    {
        mTrackItemPool = new PblHandle<GameObject>[600 * mMaxItems];
        PblHandle<GameObject>* pItem = mTrackItemPool;
        for (int i = 0; i < 600; ++i)
        {
            mTrackItemArray[i] = pItem;
            pItem += mMaxItems;
        }
    }
}

WeaponClass* WeaponDispenserClass::Derive(unsigned int uHash)
{
    return new WeaponDispenserClass(this, uHash);
}

Weapon* WeaponDispenserClass::Build(const WeaponDesc& desc)
{
    PostLoadInit();
    return new WeaponDispenser(this, desc);
}

bool WeaponDispenserClass::PostLoadInit()
{
    if (!WeaponClass::PostLoadInit())
    {
        return false;
    }

    PblMatrix mBone;
    if (mIsOffhand)
    {
        if (SoldierAnimatorClass::Instance()->GetAnimationBoneMatrix(
                SoldierAnimationBank::HUMAN_RIFLE, SoldierAnimType::STAND, SoldierAnimType::SHOOT_SECONDARY,
                0xB7EC1D31  , mInitialSalvoDelay[0], mBone))
        {
            m_avFireOffset[0] = mBone.GetTranslation();
        }
        if (SoldierAnimatorClass::Instance()->GetAnimationBoneMatrix(
                SoldierAnimationBank::HUMAN_RIFLE, SoldierAnimType::STAND, SoldierAnimType::SHOOT_SECONDARY2,
                0xB7EC1D31  , mInitialSalvoDelay[1], mBone))
        {
            m_avFireOffset[1] = mBone.GetTranslation();
        }
    }
    else
    {
        PblVector3 vPos;
        if (SoldierAnimatorClass::Instance()->GetAnimationBoneMatrix(
                SoldierAnimationBank::HUMAN_RIFLE, SoldierAnimType::STAND, SoldierAnimType::SHOOT_SECONDARY,
                0x2B960099  , mInitialSalvoDelay[0], mBone))
        {
            D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vPos), reinterpret_cast<const D3DXVECTOR3*>(&mFirePointOffset), reinterpret_cast<const D3DXMATRIX*>(&mBone));
            m_avFireOffset[0] = vPos;
        }
        if (SoldierAnimatorClass::Instance()->GetAnimationBoneMatrix(
                SoldierAnimationBank::HUMAN_RIFLE, SoldierAnimType::STAND, SoldierAnimType::SHOOT_SECONDARY2,
                0x2B960099  , mInitialSalvoDelay[1], mBone))
        {
            D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vPos), reinterpret_cast<const D3DXVECTOR3*>(&mFirePointOffset), reinterpret_cast<const D3DXMATRIX*>(&mBone));
            m_avFireOffset[1] = vPos;
        }
    }
    return true;
}

WeaponDispenserClass::WeaponDispenserClass(unsigned int uHash)
    : WeaponClass(uHash)
{
    mLockOnAngle = 0.0f;
    mReloadTime = 0.6f;

    mDispenseClass = 0;
    mVelocity = 10.0f;
    mShotDelay = 0.125f;
    mMaxPressedTime = 0.0f;
    mMinStrength = 0.3f;
    mMaxStrength = 1.0f;
    mInitialSalvoDelay[0] = 0.5f;
    mInitialSalvoDelay[1] = 0.584f;
    mMaxItems = 0;

    mHideOnFire = true;
    mHideOnEmpty = true;

    mFirePointExtraOffset.x = 0.0f;
    mFirePointExtraOffset.y = 0.0f;
    mFirePointExtraOffset.z = 0.0f;

    memset(m_avFireOffset, 0, sizeof(m_avFireOffset));
}

PblHash WeaponDispenser::rttiHashWeaponDispenser("WeaponDispenser");

const char WeaponDispenser::rttiNameWeaponDispenser[] = "WeaponDispenser";

WeaponDispenser::WeaponDispenser(const WeaponDispenserClass* pClass, const WeaponDesc& desc)
    : Weapon(pClass, desc)
{
    mNetFiredFlag = false;
    mFired = false;
    mItemArray = 0;
    mItemCount = 0;
}

WeaponDispenser::~WeaponDispenser()
{
}

bool WeaponDispenser::Update(float fDeltaTime)
{
    if (Character* pCharacter = mOwner->mCharacter)
    {
        const int iIndex = pCharacter - Character::sCharacters;
        WeaponDispenserClass* pClass = (WeaponDispenserClass*)mStart;
        while (pClass)
        {
            int iCount = 0;
            for (int i = 0; i < pClass->mTrackItemCount[iIndex]; ++i)
            {
                if (pClass->mTrackItemArray[iIndex][i] && pClass->mTrackItemArray[iIndex][i]->IsAlive())
                {
                    if (iCount != i)
                    {
                        pClass->mTrackItemArray[iIndex][iCount] = pClass->mTrackItemArray[iIndex][i];
                    }
                    ++iCount;
                }
            }
            pClass->mTrackItemCount[iIndex] = iCount;

            if (pClass == pClass->mNextCharge || pClass->mNextCharge == mStart)
            {
                break;
            }
            pClass = (WeaponDispenserClass*)pClass->mNextCharge;
        }
        WeaponDispenserClass* pMyClass = (WeaponDispenserClass*)mClass;
        mItemArray = &pMyClass->mTrackItemArray[iIndex];
        mItemCount = &pMyClass->mTrackItemCount[iIndex];
    }
    return Weapon::Update(fDeltaTime);
}

bool WeaponDispenser::IsBusy() const
{
    if (mState == FIRE || mState == FIRE2)
    {
        if (!mFired || mStateLimit > mStateTimer + GameLoop::sClientDeltaTime)
        {
            return true;
        }
    }
    return false;
}

void WeaponDispenser::SignalFire()
{
    const bool bFiredFlag = mFiredFlag;
    Weapon::SignalFire();
    mFiredFlag = bFiredFlag;
}

void WeaponDispenser::EnterFire()
{
    const WeaponDispenserClass* pClass = (const WeaponDispenserClass*)mClass;

    if (pClass->mHideOnFire)
    {
        mHideWeapon = 1;
    }
    mFired = false;

    if (pClass->mMaxPressedTime > 0.0f)
    {
        mStrength = mStateTimer / pClass->mMaxPressedTime;
    }
    else
    {
        mStrength = 1.0f;
    }

    mFiredFlag = 1;
    mStateTimer = -1.0f;
    mNetFiredFlag = true;

    if (pClass->mTriggerSingle)
    {
        mTrigger->ClearUntilPressed();
    }
}

bool WeaponDispenser::UpdateFire(float fDeltaTime)
{
    if (mStateTimer >= 0.0f)
    {
        mStateTimer += fDeltaTime;
    }
    else
    {
        mStateTimer = 0.0f;
    }

    if (!mSelectedFlag)
    {
        mFired = true;
    }

    if (!mFired)
    {
        const WeaponDispenserClass* pClass = (const WeaponDispenserClass*)mClass;
        if (mStateTimer >= pClass->mInitialSalvoDelay[m_iSoldierState == 2])
        {
            if (m_pAmmoCounter->CanExpendRounds(pClass->mRoundsPerShot) &&
                (!m_pEnergyBar->IsOverheating() || pClass->mHeatPerShot <= 0.0f) && Fire())
            {
                m_pAmmoCounter->ExpendRounds(mClass->mRoundsPerShot);
                m_pEnergyBar->SpendEnergy(mClass->mHeatPerShot);
            }
            mStateLimit = ((const WeaponDispenserClass*)mClass)->mShotDelay;
            mNetFiredFlag = false;
            mFired = true;
        }
    }
    return true;
}

void WeaponDispenser::ExitFire()
{
    Weapon::ExitFire();
}

void WeaponDispenser::EnterCharge()
{
    mStateTimer = 0.0f;
    mStateLimit = ((const WeaponDispenserClass*)mClass)->mMaxPressedTime;
    Weapon::EnterCharge();
}

bool WeaponDispenser::UpdateCharge(float fDeltaTime)
{
    mStateTimer += fDeltaTime;
    if (mStateTimer >= mStateLimit)
    {
        mStateTimer = mStateLimit;
    }
    Weapon::UpdateCharge(fDeltaTime);
    return true;
}

void WeaponDispenser::ExitCharge()
{
    Weapon::ExitCharge();
}

void WeaponDispenser::ExitReload()
{
    mHideWeapon = 0;
    Weapon::ExitReload();
}

void WeaponDispenser::EnterEmpty()
{
    const WeaponDispenserClass* pClass = (const WeaponDispenserClass*)mClass;
    if (pClass->mHideOnEmpty)
    {
        mHideWeapon = 1;
    }
    Weapon::EnterEmpty();
    mStateLimit = ((const WeaponDispenserClass*)mClass)->mShotDelay;
}

void WeaponDispenser::ExitEmpty()
{
    mHideWeapon = 0;
}

bool WeaponDispenser::CheckCharge() const
{
    if (!mTrigger)
    {
        return false;
    }
    if (((const WeaponDispenserClass*)mClass)->mMaxPressedTime <= 0.0f)
    {
        return false;
    }
    return mTrigger->IsDown();
}

bool WeaponDispenser::CheckFire() const
{
    if (NetGame::IsPreGame())
    {
        return false;
    }
    const WeaponDispenserClass* pClass = (const WeaponDispenserClass*)mClass;
    if (!pClass->mDispenseClass)
    {
        return false;
    }
    if (!mTrigger)
    {
        return false;
    }
    if (reinterpret_cast<const Weapon*>(this)->CheckOverheat())
    {
        return false;
    }
    if (((const WeaponDispenserClass*)mClass)->mMaxPressedTime > 0.0f)
    {
        return mTrigger->IsRelease();
    }
    return mTrigger->IsDown();
}

bool WeaponDispenser::FireDone() const
{
    return mFired && mStateTimer >= mStateLimit;
}

Entity* WeaponDispenser::Fire()
{
    if (!mOwner->mCharacter)
    {
        return 0;
    }
    const WeaponDispenserClass* pClass = (const WeaponDispenserClass*)mClass;
    if (!pClass->mDispenseClass)
    {
        return 0;
    }

    if (!NetGame::IsEnabled())
    {
        PlayFireSound(false);
    }
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return 0;
    }

    if (pClass->mMaxItems > 0 && *mItemCount >= pClass->mMaxItems)
    {
        GameObject* pOldest = (*mItemArray)[0];
        if (pOldest->IsRtti(EntityMine::rttiHashEntityMine))
        {
            reinterpret_cast<EntityMine*>(pOldest)->mLifeTimer = 0.0f;
        }
        else
        {
            pOldest->InstantDeath(DamageOwner(0, 0, 0, 0, 0, 1.0f), false);
        }

        --*mItemCount;
        for (int i = 0; i < *mItemCount; ++i)
        {
            (*mItemArray)[i] = (*mItemArray)[i + 1];
        }
    }

    EntityDesc desc;
    PblVector3 vPos;
    if (mOwner)
    {
        vPos = pClass->m_avFireOffset[m_iSoldierState == 2];
        if (mOwner->GetGameObject()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
        {
            float fScale =
                ((EntitySoldier*)mOwner->GetGameObject())->mClass->mSkeletonRootScale;
            if (fScale != 1.0f)
            {
                vPos.x *= fScale;
                vPos.y *= fScale;
                vPos.z *= fScale;
            }
        }
        PblVector3 vWorld;
        D3DXVec3TransformCoord(&vWorld, &vPos, reinterpret_cast<const D3DXMATRIX*>(&mOwner->GetMatrix()));
        vPos = vWorld;
    }
    else
    {
        vPos = mAimer->mFirePos;
    }

    {
        PblVector3 vExtra;
        D3DXVec3TransformNormal(&vExtra, &pClass->mFirePointExtraOffset, reinterpret_cast<const D3DXMATRIX*>(&mOwner->GetMatrix()));
        vPos.x = vExtra.x + vPos.x;
        vPos.y = vExtra.y + vPos.y;
        vPos.z = vExtra.z + vPos.z;
    }

    if (const GameObject* pMe = mOwner->GetGameObject())
    {
        PblVector3 vCenter = pMe->GetCollisionCenter();
        PblVector3 vEnd = vPos;
        PblVector3 vDelta = vPos - vCenter;
        PblVector3 vDir;
        D3DXVec3Normalize(&vDir, &vDelta);
        const GameObject* pIgnore = pMe;
        vEnd += vDir;
        CollisionObject* pHit;
        PblVector3 vNormal;
        if (CollisionManager::RayHit(vCenter, vEnd, pHit, &vNormal, &pIgnore, 1, 0x98, false) < 1.0f)
        {
            vPos = vCenter;
        }
    }

    desc.mMatrix = DirectionMatrix(mAimer->mDirection, mOwner->GetMatrix().GetYAxis(), vPos);
    Entity* pEntity = pClass->mDispenseClass->Build(desc);
    if (!pEntity)
    {
        if (pClass->mMaxItems <= 0)
        {
            return pEntity;
        }

        GameObject* pMe = mOwner->GetGameObject();
        GameObject* pOldest = 0;
        PblHandle<GameObject>* pHandle = pClass->mTrackItemPool;
        for (int i = 0; i < 600 * pClass->mMaxItems; ++i, ++pHandle)
        {
            GameObject* pItem = *pHandle;
            if (pItem && pItem->IsAlive() && (*pHandle)->GetAffiliationToMe(pMe) >= 0)
            {
                if (!pOldest || (*pHandle)->GetCreatedTime() < pOldest->GetCreatedTime())
                {
                    pOldest = *pHandle;
                }
            }
        }
        if (!pOldest)
        {
            return pEntity;
        }

        pOldest->Kill();
        delete pOldest;
        pEntity = pClass->mDispenseClass->Build(desc);
        if (!pEntity)
        {
            return pEntity;
        }
    }

    GameObject* pObject = pEntity->GetGameObject();
    if (!pObject)
    {
        return pEntity;
    }

    float fStrength = (pClass->mMaxStrength - pClass->mMinStrength) * mStrength + pClass->mMinStrength;
    float fVelocity = pClass->mVelocity;
    GameObject* pThrower = mOwner->GetGameObject();
    const PblVector3 vThrow = mAimer->mDirection * (fVelocity * fStrength);
    PblVector3 vVel = pThrower->GetVelocity() + vThrow;
    pObject->SetVelocity(vVel);

    int iTeam = mOwner->mCharacter->mTeamNumber;
    pObject->SetTeam(iTeam);
    pObject->SetPerceivedTeam(iTeam);
    if (pObject->GetEntity()->IsRtti(EntityPortableTurret::rttiHashEntityPortableTurret))
    {
        reinterpret_cast<EntityPortableTurret*>(pObject)->mOwnerChar = mOwner->mCharacter;
    }
    pObject->Init();

    if (pObject->IsRtti(EntityItem::rttiHashEntityItem))
    {
        ((EntityItem*)pObject)->mOwner = mOwner->mCharacter;
        EventManager::CharacterEvent::mDispensePowerup.Trigger(*mOwner->mCharacter, *pObject);
    }
    else
    {
        EventManager::CharacterEvent::mDispenseControllable.Trigger(*mOwner->mCharacter, *pObject);

        Controllable* pControllable = pObject->GetControllable();
        if (pControllable &&
            (pControllable->mPilotType == PILOT_SELF || pControllable->mPilotType == PILOT_VEHICLESELF) &&
            !pControllable->GetPilot())
        {
            Controller* pController = pControllable->mCtrl;
            if (pController && pController->IsRtti(UnitController::rttiHashUnitController) &&
                !pController->IsRtti(UnitStationaryController::rttiHashUnitStationaryController))
            {
                const GameObject* pTarget = mTarget;
                GameObject* pOwnerObject = mOwner->GetGameObject();
                if (!pTarget)
                {
                    pTarget = pOwnerObject;
                }
                ((UnitController*)pController)
                    ->ForceCommand(DroidRepairInfo(pTarget, pOwnerObject));
            }
        }
    }

    if (pClass->mMaxItems > 0)
    {
        (*mItemArray)[(*mItemCount)++] = pObject;
    }
    return pEntity;
}

int* WeaponDispenser::GetItemCount() const
{
    return mItemCount;
}

const GameObject* WeaponDispenser::GetItem(int iIndex) const
{
    if (iIndex < 0 || iIndex >= *mItemCount)
    {
        return 0;
    }
    return (*mItemArray)[iIndex];
}

bool PumpGalaxyMatchmaking()
{
    if (!gf::isInitialized())
    {
        return false;
    }
    ProcessGalaxyData();
    return !gf::checkError();
}
