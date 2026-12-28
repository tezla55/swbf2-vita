#include <d3dx9math.h>
#include <new>
#include <stdio.h>
#include <string.h>

#include "EntityCarrier.h"
#include "CommandFlyer.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "GameModel.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Graphics/RedSkeleton.h"
#include "Character.h"
#include "CollisionObject.h"
#include "EntitySquadron.h"
#include "FirstPerson.h"
#include "Tracker.h"
#include "NetGame.h"
#include "WeaponCannonInstance.h"
#include "CameraManager.h"
#include "ChaseCamera.h"
#include "CollisionManager.h"
#include "GameLoop.h"
#include "MotionBlurEffect.h"
#include "Trackable.h"
#include <float.h>
float GetDefaultFOV();

EntityCarrier::~EntityCarrier()
{
}

EntityCarrier::EntityCarrier(EntityCarrierClass* pClass, const EntityDesc& desc)
    : EntityFlyer(pClass, desc)
{
    memset(mCargoArray, 0, sizeof(mCargoArray));
    mCargoCount = pClass->mCargoCount;
    VehicleEngine::TurnOn(GetClass(), mMatrix.GetTranslation(), mVelocity, 1.0f);
}

void EntityCarrier::Kill()
{
    if (mTracker && mTracker->IsFirstPersonView())
    {
        int iPlayer = NetGame::GetJoystickIndex(mPlayerId);
        if (iPlayer >= 0)
        {
            FirstPerson::Activate(iPlayer, false);
            FirstPerson::Update(iPlayer, TYPE_COCKPIT, -2, 0, 0);
        }
    }
    for (int i = 0; i < mCargoCount; ++i)
    {
        GameObject* pObject = mCargoArray[i].mObject;
        if (pObject)
        {
            Controllable* pControllable = pObject->GetControllable();
            if (pControllable)
            {
                pControllable->Kill();
            }
            DetachCargo(i);
        }
    }
    EntityFlyer::Kill();
}

bool EntityCarrier::Update(float fDeltaTime)
{
    if (!EntityFlyer::Update(fDeltaTime))
    {
        return false;
    }

    for (int i = 0; i < mCargoCount; ++i)
    {
        GameObject* pObject = mCargoArray[i].mObject;
        if (!pObject)
        {
            continue;
        }

        PblMatrix matrix = mMatrix;
        PblVector3 position = matrix.ApplyTransform(mCargoArray[i].mOffset);
        matrix.SetTranslation(position);
        pObject->SetMatrix(matrix);
        pObject->SetVelocity(mVelocity);
    }
    return true;
}

namespace
{

    inline void EntityFlyerUpdateCollisionSphere(EntityFlyer* pFlyer)
    {
        const PblMatrix& matrix = pFlyer->mMatrix;
        const GameModel* pModel = pFlyer->mModel;
        PblVector3 center;
        D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&center), reinterpret_cast<const D3DXVECTOR3*>(&pModel->_mModel->_BoundingSphere.GetCenter()), reinterpret_cast<const D3DXMATRIX*>(&matrix));
        CollisionObject* pCollision = (CollisionObject*)pFlyer;
        pCollision->SetCollisionCenter(center);
        pCollision->RecalculateAABB();
    }
}

void EntityFlyer::SetPosition(const PblVector3& vPos)
{
    mMatrix.SetTranslation(vPos);
    PblVector3 center;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&center), reinterpret_cast<const D3DXVECTOR3*>(&mModel->_mModel->_BoundingSphere.GetCenter()), reinterpret_cast<const D3DXMATRIX*>(&mMatrix));
    SetCollisionCenter(center);
    RecalculateAABB();
}

void EntityFlyer::SetMatrix(const PblMatrix& mMatrix)
{
    this->mMatrix = mMatrix;
    PblVector3 center;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&center), reinterpret_cast<const D3DXVECTOR3*>(&mModel->_mModel->_BoundingSphere.GetCenter()), reinterpret_cast<const D3DXMATRIX*>(&this->mMatrix));
    SetCollisionCenter(center);
    RecalculateAABB();
}

Trackable* EntityFlyer::GetTrackable()
{
    return this;
}

unsigned int EntityFlyer::GetAllegiance()
{
    const Character* pCharacter = mCharacter;
    return pCharacter ? pCharacter->mTeamNumber : 0;
}

bool EntityFlyer::CanJoinSquadron() const
{
    return !EntitySquadron::InSquadron() && GetFollowingPath();
}

int EntityFlyerClass::GetVehicleType() const
{
    return mVehicleType;
}

int EntityFlyerClass::GetWeaponCount() const
{
    return mWeaponCount;
}

const WeaponClass* EntityFlyerClass::GetWeaponClass(int iIndex) const
{
    return mWeaponClass[iIndex];
}

float EntityFlyerClass::GetTimeRequiredToEject() const
{
    return mTimeRequiredToEject;
}

float EntityFlyerClass::GetReboardTime() const
{
    return mTimeTilReboard;
}

const ControllableClass* EntityFlyerClass::GetControllableClass() const
{
    return this ? (const ControllableClass*)this : 0;
}

PblHash EntityCarrier::rttiHashEntityCarrier("EntityCarrier");

const char EntityCarrier::rttiNameEntityCarrier[] = "EntityCarrier";

MemoryPool EntityCarrier::sMemoryPool("EntityCarrier", sizeof(EntityCarrier));

PblHash EntityCarrierClass::rttiHashEntityCarrierClass("EntityCarrierClass");

const char EntityCarrierClass::rttiNameEntityCarrierClass[] = "EntityCarrierClass";

bool EntityCarrier::AttachCargo(int, GameObject* pGameObject)
{
    if (mCargoArray[0].mObject)
    {
        return false;
    }

    EntityCarrierClass* pClass = GetClass();
    mCargoArray[0].mOffset = pClass->mCargoInfo[0].mOffset - pGameObject->GetAttachOffset();
    mCargoArray[0].mObject = pGameObject;
    mCargoArray[0].mObject->mParent = (CollisionObject*)this;

    UpdateLandedHeight();

    GetClass()->mSoundCargoPickup.Play(&mMatrix.GetTranslation(), &GetVelocity(), true, true);
    return true;
}

bool EntityCarrier::DetachCargo(int iSlot)
{
    if (!mCargoArray[iSlot].mObject)
    {
        return false;
    }

    mCargoArray[iSlot].mObject->mParent = 0;
    mCargoArray[iSlot].mObject = 0;

    UpdateLandedHeight();

    const PblVector3* pVelocity = &GetVelocity();
    GetClass()->mSoundCargoDropoff.Play(&mMatrix.GetTranslation(), pVelocity, true, true);
    return true;
}

void EntityCarrier::UpdateLandedHeight()
{
    mLandedHeight = GetClass()->mLandedHeight;

    for (int i = 0; i < mCargoCount; ++i)
    {
        CargoSlot* pSlot = &mCargoArray[i];
        if (!pSlot->mObject.mObject)
        {
            continue;
        }

        if (pSlot->mObject.mObject->GetHandleId() == pSlot->mObject.mSavedHandleId)
        {
            const GameModel* pModel = pSlot->mObject.mObject->GetModel();
            if (pModel)
            {
                float fCandidate = -pSlot->mOffset.y - pModel->_mModel->_TotalBoundingBox._vMin.y;
                mLandedHeight = mLandedHeight > fCandidate ? mLandedHeight : fCandidate;
            }
        }
        else
        {
            pSlot->mObject.mObject = 0;
            pSlot->mObject.mSavedHandleId = 0;
        }
    }
}

void EntityCarrier::ActivatePhysics()
{
    ActivateThread(-1, PER_TURN);
}

EntityCarrierClass::EntityCarrierClass(unsigned int uHash)
    : EntityFlyerClass(uHash)
{
    mPilotType = PILOT_NONE;

    memset(mCargoInfo, 0, sizeof(mCargoInfo));

    mCargoCount = 0;
}

EntityCarrierClass::~EntityCarrierClass()
{
}

CommandFlyerClass::~CommandFlyerClass()
{
}

EntityCarrierClass::EntityCarrierClass(EntityCarrierClass* pSrc, unsigned int uHash)
    : EntityFlyerClass(pSrc, uHash)
{
    memcpy(mCargoInfo, pSrc->mCargoInfo, sizeof(mCargoInfo));
    mCargoCount = pSrc->mCargoCount;
}

void EntityCarrierClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x759C8F54u:
        mSoundCargoPickup.SetID(pszValue, true, false);
        break;

    case 0x3E2C4DA4u:
        mCargoInfo[mCargoCount].mHash = PblTEMPHash(pszValue);

        if (mModel)
        {
            const RedSkeleton* pSkeleton = mModel->GetRedModel(0)->GetSkeleton();
            if (pSkeleton)
            {
                for (int i = 0; i < 128; ++i)
                {
                    if (pSkeleton->GetBoneNameHash(i) == mCargoInfo[mCargoCount].mHash)
                    {

                        const PblMatrix& mBone = pSkeleton->GetDefaultPoseMatrix(i);
                        mCargoInfo[mCargoCount].mOffset = mBone.GetTranslation();
                        ++mCargoCount;
                        break;
                    }
                }
            }
        }
        break;

    case 0x8897DB28u:
        mSoundCargoDropoff.SetID(pszValue, true, false);
        break;

    default:
        EntityFlyerClass::SetProperty(uProperty, pszValue);
        break;

    case 0x910A89FCu:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mCargoInfo[mCargoCount].mHash = 0;
        PblVector3& vOffset = mCargoInfo[mCargoCount].mOffset;
        vOffset.x = x;
        vOffset.y = y;
        vOffset.z = z;
        ++mCargoCount;
        break;
    }
    }
}

EntityClass* EntityCarrierClass::Derive(unsigned int uHash)
{
    return (EntityClass*)new EntityCarrierClass(this, uHash);
}

Entity* EntityCarrierClass::Build(const EntityDesc& desc)
{
    if (EntityCarrier::sMemoryPool.IsFull())
    {
        return 0;
    }

    EntityCarrier* pCarrier = new EntityCarrier(this, desc);
    if (pCarrier)
    {
        ((CollisionObject*)pCarrier)->AddRigidToCollisionManager();
        pCarrier->ActivatePhysics();
        ((EntityGeometry*)pCarrier)->BuildEffects();
    }
    return (Entity*)pCarrier;
}

inline void* EntityCarrier::operator new(unsigned int uSize)
{
    return sMemoryPool.Allocate(uSize);
}

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

namespace FLRenderer
{
unsigned int GetViewportCount();
}
