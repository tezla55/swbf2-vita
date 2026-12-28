#include <d3dx9math.h>
#include "PassengerSlot.h"
#include "PebbleFL/Common/PblVector.h"

#include "NetGame.h"
#include "PlayerController.h"
#include "UnitController.h"
#include "UnitStationaryController.h"
#include "AILowLevel.h"
#include "GameObject.h"
#include "Character.h"
#include "Tracker.h"
#include "FirstPerson.h"
#include "PowerupUtility.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"

MemoryPool PassengerSlot::sMemoryPool("PassengerSlot", sizeof(PassengerSlot));

PblHash PassengerSlot::rttiHashPassengerSlot("PassengerSlot");

const char PassengerSlot::rttiNamePassengerSlot[] = "PassengerSlot";

PassengerSlotClass::PassengerSlotClass(unsigned int uHash)
    : EntityClass(uHash)
{
    mCameraSettings.mCameraMoveTensionL = 50.0f;
    mCameraSettings.mCameraMoveTensionR = 50.0f;
    mCameraSettings.mCameraMoveTensionU = 50.0f;
    mCameraSettings.mCameraMoveTensionD = 50.0f;
    mCameraSettings.mCameraMoveTensionF = 50.0f;
    mCameraSettings.mCameraMoveTensionB = 50.0f;
    mCameraSettings.mCameraAimTension = 50.0f;
    mAddHealth = 15.0f;
    mAddAmmo = 1.0f;
    mPowerupDelay = 1.0f;
    mMountMatrix = gMatrixIdentity;
}

EntityClass* PassengerSlotClass::Derive(unsigned int uHash)
{
    return 0;
}

Entity* PassengerSlotClass::Build(const EntityDesc& desc)
{
    return 0;
}

bool PassengerSlotClass::SetProperty(unsigned int uProperty, const char* pszValue, const RedModel* pModel)
{
    if (uProperty != 0xBFBBAB62  )
    {
        if (!mCameraSettings.SetProperty(uProperty, pszValue))
        {
            return ControllableClass::SetProperty(uProperty, pszValue, pModel);
        }
        return true;
    }
    if (pModel)
    {
        PblMatrix mat;
        unsigned int uBone = PblTEMPHash(pszValue);
        if (pModel->GetParentBoneAndOffsetMatrix(uBone, mat))
        {
            mMountMatrix = mat;
        }
    }
    return true;
}

float GetDefaultFOV();

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

void PassengerSlot::ActivatePhysics()
{
    ActivateThread(-20, PER_TURN);
}

void PassengerSlot::DeactivatePhysics()
{
    DeactivateThread();
}

bool PassengerSlot::UpdateIndirect(float fDeltaTime)
{
    UnitControllerPtr(mCtrl)->mLowLevel.UpdateIndirect(fDeltaTime);
    return true;
}

void PassengerSlot::SetupController()
{
    Controller* pController = 0;
    if (mPlayerId >= 0)
    {
        pController = new PlayerController(this);
        Track(mPilot->mPlayerId);
    }
    else if (mPilot && !(NetGame::IsEnabled() && NetGame::IsClient()))
    {
        pController = new UnitStationaryController(this);
    }
    if (pController)
    {
        AddController(pController, mPilot->mPlayerId < 0);
    }
    ClearControllable();
}

CameraTrackSetting* PassengerSlot::GetCameraTrackSettings()
{
    return &mClass->mCameraSettings;
}

void PassengerSlot::SetupCameraTrackMatrix(PblMatrix& rMatrix, float fDeltaTime)
{
    PblVector3 vDir(-mEyeDir.x, -mEyeDir.y, -mEyeDir.z);
    rMatrix = DirectionMatrix(vDir, mAimMatrix.GetYAxis(), mEyePoint);
}

void PassengerSlot::SetupCameraZoomFactor(float& rZoom)
{
    rZoom = 1.0f;
}

void PassengerSlot::SetupCameraFOV(float& rFOV)
{
    rFOV = GetDefaultFOV();
}

PassengerSlot::PassengerSlot(GameObject* pParent, PassengerSlotClass* pClass, RedPose*)
    : EntityEx(0, pClass), Controllable(pClass ? (ControllableClass*)pClass : 0, -1),
      mPowerupTimer(0.0f), mParent(pParent), mClass(pClass)
{
    mAimMatrix = mClass->mMountMatrix * mParent->GetMatrix();
    mEyePoint = mClass->mCameraSettings.CalcEyePoint(mAimMatrix);
    mEyeDir = mAimMatrix.GetZAxis();
}

PassengerSlot::~PassengerSlot()
{
}

unsigned int PassengerSlot::GetDerivedRtti() const { return rttiHashPassengerSlot; }

const char* PassengerSlot::GetDerivedRttiName() const { return rttiNamePassengerSlot; }

Entity* PassengerSlot::GetEntity() { return this; }

const Entity* PassengerSlot::GetEntity() const { return this; }

GameObject* PassengerSlot::GetGameObject() { return mParent; }

const GameObject* PassengerSlot::GetGameObject() const { return mParent; }

Trackable* PassengerSlot::GetTrackable() { return this; }

const Controllable* PassengerSlot::GetControllable() const { return this; }

Controllable* PassengerSlot::GetControllable() { return this; }

const PblMatrix& PassengerSlot::GetMatrix() const { return mAimMatrix; }

void PassengerSlot::Init() {}

ControllableClass* PassengerSlot::GetControllableClass()
{
    return mClass ? (ControllableClass*)mClass : 0;
}

const ControllableClass* PassengerSlot::GetControllableClass() const
{
    return mClass ? (const ControllableClass*)mClass : 0;
}

void PassengerSlot::Kill()
{
    if (mTracker && mTracker->IsFirstPersonView())
    {
        int iJoystick = NetGame::GetJoystickIndex(mPlayerId);
        if (iJoystick >= 0)
        {
            FirstPerson::Activate(iJoystick, false);
            FirstPerson::Update(iJoystick, TYPE_COCKPIT, -2, 0, 0);
        }
    }
    Controllable::Kill();
}

bool PassengerSlot::Update(float fDeltaTime)
{
    Controllable::Update(fDeltaTime);

    Controllable* pPilot = GetPilot();

    if (pPilot)
    {
        if (mControlView.IsPressed() && !IsForcedThirdPerson() && !IsForcedFirstPerson() &&
            mClass->mForceMode != 1 && mClass->mForceMode != 2 && mTracker)
        {
            SwitchControlView(mPlayerId);
        }

        if (!NetGame::IsEnabled() || !NetGame::IsClient())
        {
            if (mControlUse.IsPressed() || mParent->mDisableTime > 0.0f)
            {
                if (IsRemoteVehicle())
                {
                    pPilot->ExitRemote();
                }
                else if (IsPilotable())
                {
                    if (pPilot->mCharacter && pPilot->mCharacter->mRemote)
                    {
                        pPilot->ExitRemote();
                    }
                    pPilot->ExitVehicle(true, true);
                }
            }
            else if (mParent->GetControllableList().GetCount() > 1 && mControlSwitch[0] != 0.0f)
            {
                pPilot->CyclePosition(mControlSwitch[0] > 0.0f);
            }
        }
    }

    mAimMatrix = mClass->mMountMatrix * mParent->GetMatrix();
    mEyePoint = mClass->mCameraSettings.CalcEyePoint(mAimMatrix);
    mEyeDir = mAimMatrix.GetZAxis();
    mPowerupTimer += fDeltaTime;
    if (mPowerupTimer >= mClass->mPowerupDelay)
    {
        mPowerupTimer -= mClass->mPowerupDelay;
        float fAddHealth = mClass->mAddHealth;
        float fAddAmmo = mClass->mAddAmmo;
        if (pPilot)
        {
            GameObject* pPilotObject = mPilot->GetGameObject();
            if (pPilotObject)
            {
                PowerupUtility::ApplyHealth(pPilotObject, fAddHealth, 0, false);
                PowerupUtility::ApplyAmmo(pPilotObject, fAddAmmo, false);
            }
        }
    }
    if (pPilot)
    {
        mClass->UpdatePilotAnimation(pPilot, 0, mParent->GetMatrix(), mParent->GetVelocity(),
                                     fDeltaTime, -1.0f, -1.0f, -1.0f);
    }
    return true;
}
