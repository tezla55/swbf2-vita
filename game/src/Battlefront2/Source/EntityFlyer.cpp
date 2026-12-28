extern "C" int g_r0FlyTest; extern "C" void Stage4Log(const char*, ...);
#include "stage4_prof.h"
#include <d3dx9math.h>
#include "RedEngineFL/Util/RedCommandConsole.h"

#include <stdio.h>
#include "PebbleFL/Common/PblVector.h"
#include <stdlib.h>

#include "EntityFlyer.h"
#include "CollisionBody.h"
#include "CollisionMesh.h"
#include "CollisionObject.h"
#include "CollisionPrimitive.h"
#include "Explosion.h"
#include "FirstPerson.h"
#include "GameModel.h"
#include "MountedTurret.h"
#include "PassengerSlot.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Util/RedAnimation.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "CameraManager.h"
#include "MotionBlurEffect.h"
#include "ChaseCamera.h"
#include "DeathCamera.h"
#include "EntityCarrier.h"
#include "EventManager_Character.h"
#include "NetGame.h"
#include "Aimer.h"
#include <string.h>
#include "CollisionManager.h"
#include "PathFinder.h"
#include "TargetManager.h"
#include "VehicleManager.h"
#include "WeaponCannonInstance.h"
#include "PebbleFL/Common/PblRandom.h"
#include "Zephyr/Source/ZephyrPoseStatic.h"
#include "AILowLevel.h"
#include "AIUtil.h"
#include "Character.h"
#include "EntityPath.h"
#include "PlayerController.h"
#include "UnitController.h"
#include "UnitFlyController.h"
#include "FLEffect.h"
#include "FlagItem.h"
#include "ParticleEmitterObject.h"
#include "Tracker.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Graphics/RedPose.h"
#include "AIDifficulty.h"
#include "Controller.h"
#include "EntitySoldier.h"
#include "PebbleFL/Common/PblQuaternion.h"
#include "RedEngineFL/Application/RedWater.h"
#include "LockOnManager.h"
#include "MedalsMgr.h"
#include "SpaceDustEffect.h"
#include "Team.h"
#include "ToolTips.h"
#include "TriggerRegionManager.h"
#include "CommandFlyer.h"
#include "EntityPortableTurret.h"
#include "Restrictor.h"
#include "UnitThreatManager.h"

EnergyMode EntityFlyer::GetEnergyMode() const
{
    if (mTrick <= 0.0f)
    {
        return (EnergyMode)0;
    }
    return (EnergyMode)(mTrickDoubleclick != 0.0f ? 2 : 1);
}

float EntityFlyer::GetAimTurnRate() const
{
    return mClass->mPitchRate;
}

void EntityFlyer::SetWeaponIndex(int iWeaponIndex, int iChannel)
{
    mWeaponIndex[iChannel] = iWeaponIndex;
}

bool EntityFlyer::IsForcedThirdPerson() const
{
    return mInRoll || mInFlip;
}

void EntityFlyer::DeactivatePhysics()
{
    for (int i = 0; i < mClass->mNumPassengerSlots; ++i)
    {
        if (mPassengerSlots[i])
        {
            mPassengerSlots[i]->DeactivatePhysics();
        }
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        if (mTurret[i])
        {
            mTurret[i]->DeactivatePhysics();
        }
    }
    for (int i = 0; i < mClass->mWeaponCount; ++i)
    {
        if (mAimer[i])
        {
            mAimer[i]->DeactivatePhysics();
        }
    }
    mPostCollision.DeactivateThread();
    ((Controllable*)this)->DeactivateThread();
}

void EntityFlyer::ClientKill()
{
    Kill();
    if (mState == CRASHED || mState == LANDED)
    {
        DamageOwner owner(mCharacter, this, GetTeam(), mClass, 0, 1.0f);
        mClass->mExplosionDestruct->CreateExplosion(
            mMatrix.GetTranslation(), owner, false, (CollisionObjectType)0);
    }
}

PblVector3 EntityFlyer::GetTargetPointMissVector() const
{
    PblMatrix unbanked, unpitched, matrix;
    if (mSideRoll.x == 0.0f && mSideRoll.y == 0.0f)
    {
        if (mInFlip)
        {
            D3DXMatrixRotationZ(reinterpret_cast<D3DXMATRIX*>(&unbanked), -mBankRollAngle);
            D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&unbanked), reinterpret_cast<const D3DXMATRIX*>(&unbanked),
                               D3DXMatrixRotationX(reinterpret_cast<D3DXMATRIX*>(&unpitched), -mBankPitchAngle));
            D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&matrix), reinterpret_cast<const D3DXMATRIX*>(&unbanked), reinterpret_cast<const D3DXMATRIX*>(&mMatrix));

            switch (mLastTrickPerformed)
            {
            case FLIP_UP:
                return PblVector3(matrix.m[1][0] * -10.0f, matrix.m[1][1] * -10.0f, matrix.m[1][2] * -10.0f);
            case FLIP_DOWN:
                return PblVector3(matrix.m[1][0] * 10.0f, matrix.m[1][1] * 10.0f, matrix.m[1][2] * 10.0f);
            case FLIP_UP_RIGHT:
            case FLIP_DOWN_RIGHT:
                return PblVector3(matrix.m[0][0] * 10.0f, matrix.m[0][1] * 10.0f, matrix.m[0][2] * 10.0f);
            case FLIP_UP_LEFT:
            case FLIP_DOWN_LEFT:
                return PblVector3(matrix.m[0][0] * -10.0f, matrix.m[0][1] * -10.0f, matrix.m[0][2] * -10.0f);
            default:
                break;
            }
        }
        return PblVector3(0.0f, 0.0f, 0.0f);
    }

    D3DXMatrixRotationZ(reinterpret_cast<D3DXMATRIX*>(&unbanked), -mBankRollAngle);
    D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&unbanked), reinterpret_cast<const D3DXMATRIX*>(&unbanked),
                       D3DXMatrixRotationX(reinterpret_cast<D3DXMATRIX*>(&unpitched), -mBankPitchAngle));
    D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&matrix), reinterpret_cast<const D3DXMATRIX*>(&unbanked), reinterpret_cast<const D3DXMATRIX*>(&mMatrix));
    return (matrix[0] * mSideRoll.x + matrix[1] * mSideRoll.y) * 17.0f;
}

ExplosionClass* EntityFlyer::GetExplosionClass()
{
    return mClass ? mClass->mExplosionCritical : 0;
}

float EntityFlyer::GetMaxStrafe() const
{
    return mClass->mStrafeSpeed;
}

bool EntityFlyer::ShouldShowReticule() const
{
    return IsAlive() && !mInFlip && !(mClass->mGuidedMissile && mEnergyBar.m_fEnergy <= 0.0f);
}

bool EntityFlyerClass::InitAnimations(const char* pszName)
{
    mAnimObj = RedAnimation::Find(PblHash(pszName));
    if (!mAnimObj)
    {
        return false;
    }

    mAnimTakeoff = const_cast<ZephyrAnim*>(mAnimObj->FindAnimation("takeoff"));
    mAnimFins = const_cast<ZephyrAnim*>(mAnimObj->FindAnimation("fins"));
    return true;
}

static int sCurrentSection = -1;

static int sCurThrustEffect = -1;

static int sCurContrailEffect = -1;

static int sWeaponSection;

static bool sPassengerSlotSection;

static unsigned int sSoftCollisionMask;

static unsigned int sOrdnanceCollisionMask;

EntityFlyerClass::EntityFlyerClass(unsigned int uHash)
    : GameObjectClass(uHash)
{
    mFlyingCollisionInited = false;
    m_bDynamicLighting = true;
    mHealthType = HEALTH_TYPE_VEHICLE;
    mPilotType = PILOT_VEHICLE;

    mAnimObj = 0;
    mAnimTakeoff = 0;
    mAnimFins = 0;
    mAcceleration = 5.0f;
    mBoostAcceleration = 0.0f;
    mMinFlyerSpeed = 10.0f;
    mMidFlyerSpeed = 20.0f;
    mMaxFlyerSpeed = 30.0f;
    mBoostFlyerSpeed = 0.0f;
    mStrafeSpeed = 0.0f;
    mPitchRate = 1.0f;
    mPitchFilter = 10.0f;
    mPitchFilterDecel = 10.0f;
    mTurnRate = 2.0f;
    mTurnFilter = 10.0f;
    mTurnFilterDecel = 10.0f;
    mPitchBuildupMultiplier = 1.0f;
    mTurnBuildupMultiplier = 1.0f;
    mThrustPitchAngle = 0.0f;
    mStrafeRollAngle = 0.0f;
    mBankAngle = 0.5f;
    mBankFilter = 2.0f;
    mLevelFilter = 3.0f;
    mLevelFilterLanding = 5.0f;
    mRollRate = 3.15f;
    mRollRateAccel = 4.0f;
    mTakeoffHeight = 5.0f;
    mTakeoffTime = 5.0f;
    mTakeoffSpeed = 3.0f;
    mLandingTime = 5.0f;
    mLandingSpeed = 3.0f;
    mLandedHeight = 0.0f;

    sCurrentSection = -1;
    sWeaponSection = 0;

    mCollisionThreshold[0] = 7.5f;
    mCollisionThreshold[1] = 2.5f;
    mCollisionThreshold[2] = 0.0f;
    mCollisionScale[0] = 1.0f;
    mCollisionScale[1] = 0.0f;
    mCollisionScale[2] = 0.0f;
    mCollisionInflict = 1.0f;
    mCrashShakeStart = 1.0f;
    mCrashShakeEnd = 0.5f;
    mCrashShakeLength = 2.0f;
    mMinCrashRollRate = 3.0f;
    mMaxCrashRollRate = 6.0f;

    mBlurEffect = 0.0f;
    mBlurStartV = 1.0f;
    mFOVEffect1st = 0.0f;
    mFOVEffect3rd = 0.0f;
    mFOVEFFectMinCamOffset3rd.x = 0.0f;
    mFOVEFFectMinCamOffset3rd.y = 0.0f;
    mFOVEFFectMinCamOffset3rd.z = 0.0f;
    mFOVEFFectMaxCamOffset3rd.x = 0.0f;
    mFOVEFFectMaxCamOffset3rd.y = 0.0f;
    mFOVEFFectMaxCamOffset3rd.z = 0.0f;

    mEnergyBarClass.Init(100.0f, 20.0f);

    mEnergyAutoRestore = 0.0f;
    mEnergyBoostDrain = 1.0f;
    mEnergyTrickDrainSingleTap = 15.0f;
    mEnergyTrickDrainDoubleTap = 50.0f;
    mTrickRollSpeed = 1.0f;
    mTrickFlipSpeed = 1.0f;
    mTrickFlipCameraDetach = 0.24f;
    mTrickSideRollCameraDetach = 0.48f;
    mTrickSideRollStrafeSpeed = 0.0f;
    mMomentumFilter = 8.0f;
    memset(mWeaponClass, 0, sizeof(mWeaponClass));
    memset(mWeaponAmmo, 0, sizeof(mWeaponAmmo));
    for (int i = 0; i < kMaxWeapons; ++i)
    {
        mWeaponAmmo[i].bFlagAmmoInfinite = 1;
    }
    for (int i = 0; i < kMaxWeapons; ++i)
    {
        mWeaponChannel[i] = i;
    }
    mWeaponCount = 0;

    memset(mTurretClass, 0, sizeof(mTurretClass));

    mPassengerSlotClass = 0;
    mNumPassengerSlots = 0;

    mExplosionCritical = 0;
    mExplosionDestruct = 0;
    mLODClass = 1;

    for (int i = 0; i < kMaxThrustEffects; ++i)
    {
        mThrustEffectName[i] = 0;
        mThrustEffectHardPoint[i] = 0;
        mThrustEffectAttachOffset[i].x = mThrustEffectAttachOffset[i].y = mThrustEffectAttachOffset[i].z = 0.0f;
        mThrustEffectMinScale[i] = 1.0f;
        mThrustEffectMaxScale[i] = 1.0f;
        mThrustEffectScaleStart[i] = 0.0f;
    }

    for (int i = 0; i < kMaxContrailEffects; ++i)
    {
        mContrailEffectName[i] = 0;
        mContrailEffectHardPoint[i] = 0;
        mContrailEffectAttachOffset[i].x = mContrailEffectAttachOffset[i].y = mContrailEffectAttachOffset[i].z = 0.0f;
        mContrailEffectMinScale[i] = 1.0f;
        mContrailEffectMaxScale[i] = 1.0f;
        mContrailEffectMinSpeed[i] = 1.1f;
        mContrailEffectMaxSpeed[i] = 1.6f;
    }

    mNeverCrashWhenUnpiloted = false;
    mGuidedMissile = false;

    mCockpitModelHandle = -1;
    mAIType = 32;
    mBarrierX = mBarrierZ = -1.0f;
    mBarrierOX = mBarrierOZ = 0.0f;
    mHoldForPlayer = true;
    mCollisionModel.mDenyFlyerLand = true;
    mFreeFlyTime = 2.0f;
    mSquadronSquaredDist = mSquadronMaxAngle = 0.0f;
    mTrickTimeMid = 1.0f;
    mTrickTimeRange = 1.0f;
    mCircleATATFrequency = 0.25f;
    mTimeRequiredToEject = 4.0f;
    mEjectResist = 0.1f;
    mTimeTilReboard = 5.0f;
    mMapParams.mViewRangeMin = 1200.0f;
    mMapParams.mViewRangeMax = 1200.0f;

    mGuidedMissileDamage = 500.0f;
    mGuidedMissileDamageBoost = 2000.0f;

    for (int i = 0; i < 8; ++i)
    {
        mGuidedMissileHealthScale[i] = 1.0f;
    }

    mGuidedMissileShieldScale = 1.0f;
    mGuidedMissileDeathCamPause = 1.0f;
    mGuidedMissileDeathCamPullbackSpeed = 60.0f;
    mGuidedMissileDeathCamMinDistance = 20.0f;
    mGuidedMissileBoostExplosionSpeedThreshold = 0.8f;
    mVORadius = 500.0f;
}

PblHash EntityFlyerClass::rttiHashEntityFlyerClass("EntityFlyerClass");

const char EntityFlyerClass::rttiNameEntityFlyerClass[] = "EntityFlyerClass";

PblHash EntityFlyer::rttiHashEntityFlyer("EntityFlyer");

MemoryPool EntityFlyer::sMemoryPool("EntityFlyer", sizeof(EntityFlyer));

const ControllableClass* EntityFlyer::GetControllableClass() const
{
    return mClass ? (const ControllableClass*)mClass : 0;
}

ControllableClass* EntityFlyer::GetControllableClass()
{
    return mClass ? (ControllableClass*)mClass : 0;
}

int EntityFlyer::GetWeaponCount() const
{
    return mClass->mWeaponCount;
}

inline Trackable* CameraManager::GetChaseCameraTarget(int iCam)
{
    if (mCurGameCamera[iCam] == mDeathCamera[iCam])
    {
        return mDeathCamera[iCam]->mOwner;
    }
    return mChaseCamera[iCam]->mOwner;
}

void EntityFlyer::SetTowCableWalker(GameObject* pWalker)
{
    if (mTowCableWalker != pWalker)
    {
        for (unsigned int i = 0; i < CameraManager::sInstance->GetNumCameras(); i++)
        {
            if (CameraManager::sInstance->GetChaseCameraTarget(i) &&
                CameraManager::sInstance->GetChaseCameraTarget(i)->GetGameObject() == this)
            {
                CameraManager::sInstance->mChaseCamera[i]->mTimer = 0.0f;
                break;
            }
        }
    }
    mTowCableWalker = pWalker;
}

float EntityFlyer::GetFlyerMaxSpeed() const
{
    if (mInLandingRegionFactor != 0.0f)
    {
        return Min(mClass->mMaxFlyerSpeed, 60.0f);
    }
    return mClass->mMaxFlyerSpeed;
}

float EntityFlyer::GetFlyerMidSpeed() const
{
    if (mInLandingRegionFactor != 0.0f)
    {
        return Min(mClass->mMidFlyerSpeed, 20.0f);
    }
    return mClass->mMidFlyerSpeed;
}

float EntityFlyer::GetFlyerMinSpeed() const
{
    if (mInLandingRegionFactor != 0.0f)
    {
        return Min(mClass->mMinFlyerSpeed * 0.2f, 10.0f);
    }
    return mClass->mMinFlyerSpeed;
}

float EntityFlyer::GetMaxSpeed() const
{
    return mClass->mMaxFlyerSpeed;
}

int EntityFlyer::GetReservableSlots(ReserveType) const
{
    return GetControllableList().GetCount();
}

bool EntityFlyer::PostCollision::Update(float fDeltaTime)
{
    return mOwner->PostCollisionUpdate(fDeltaTime);
}

EntityFlyerClass::EntityFlyerClass(EntityFlyerClass* pSrc, unsigned int uHash)
    : GameObjectClass(pSrc, uHash),
      ControllableClass(pSrc),
      VehicleMusicClass(pSrc),
      VehicleEngineClass(pSrc)
{

    mFlyingCollisionInited = false;
    sCurrentSection = -1;
    sWeaponSection = 0;

    mAnimObj = pSrc->mAnimObj;
    mAnimTakeoff = pSrc->mAnimTakeoff;
    mAnimFins = pSrc->mAnimFins;
    mAcceleration = pSrc->mAcceleration;
    mBoostAcceleration = pSrc->mBoostAcceleration;
    mMinFlyerSpeed = pSrc->mMinFlyerSpeed;
    mMidFlyerSpeed = pSrc->mMidFlyerSpeed;
    mMaxFlyerSpeed = pSrc->mMaxFlyerSpeed;
    mBoostFlyerSpeed = pSrc->mBoostFlyerSpeed;
    mStrafeSpeed = pSrc->mStrafeSpeed;
    mPitchRate = pSrc->mPitchRate;
    mPitchFilter = pSrc->mPitchFilter;
    mPitchFilterDecel = pSrc->mPitchFilterDecel;
    mTurnRate = pSrc->mTurnRate;
    mTurnFilter = pSrc->mTurnFilter;
    mTurnFilterDecel = pSrc->mTurnFilterDecel;
    mPitchBuildupMultiplier = pSrc->mPitchBuildupMultiplier;
    mTurnBuildupMultiplier = pSrc->mTurnBuildupMultiplier;
    mThrustPitchAngle = pSrc->mThrustPitchAngle;
    mStrafeRollAngle = pSrc->mStrafeRollAngle;
    mBankAngle = pSrc->mBankAngle;
    mBankFilter = pSrc->mBankFilter;
    mLevelFilter = pSrc->mLevelFilter;
    mLevelFilterLanding = pSrc->mLevelFilterLanding;
    mRollRate = pSrc->mRollRate;
    mRollRateAccel = pSrc->mRollRateAccel;
    mTakeoffHeight = pSrc->mTakeoffHeight;
    mTakeoffTime = pSrc->mTakeoffTime;
    mTakeoffSpeed = pSrc->mTakeoffSpeed;
    mLandingTime = pSrc->mLandingTime;
    mLandingSpeed = pSrc->mLandingSpeed;
    mLandedHeight = pSrc->mLandedHeight;

    mBlurEffect = pSrc->mBlurEffect;
    mBlurStartV = pSrc->mBlurStartV;
    mFOVEffect1st = pSrc->mFOVEffect1st;
    mFOVEffect3rd = pSrc->mFOVEffect3rd;
    mFOVEFFectMinCamOffset3rd = pSrc->mFOVEFFectMinCamOffset3rd;
    mFOVEFFectMaxCamOffset3rd = pSrc->mFOVEFFectMaxCamOffset3rd;
    mEnergyBarClass = pSrc->mEnergyBarClass;
    mEnergyAutoRestore = pSrc->mEnergyAutoRestore;
    mEnergyBoostDrain = pSrc->mEnergyBoostDrain;
    mEnergyTrickDrainSingleTap = pSrc->mEnergyTrickDrainSingleTap;
    mEnergyTrickDrainDoubleTap = pSrc->mEnergyTrickDrainDoubleTap;
    mTrickRollSpeed = pSrc->mTrickRollSpeed;
    mTrickFlipSpeed = pSrc->mTrickFlipSpeed;
    mTrickFlipCameraDetach = pSrc->mTrickFlipCameraDetach;
    mTrickSideRollCameraDetach = pSrc->mTrickSideRollCameraDetach;
    mTrickSideRollStrafeSpeed = pSrc->mTrickSideRollStrafeSpeed;
    mMomentumFilter = pSrc->mMomentumFilter;

    memcpy(mCollisionThreshold, pSrc->mCollisionThreshold, sizeof(mCollisionThreshold));
    memcpy(mCollisionScale, pSrc->mCollisionScale, sizeof(mCollisionScale));
    mCollisionInflict = pSrc->mCollisionInflict;
    mCrashShakeStart = pSrc->mCrashShakeStart;
    mCrashShakeEnd = pSrc->mCrashShakeEnd;
    mCrashShakeLength = pSrc->mCrashShakeLength;
    mMinCrashRollRate = pSrc->mMinCrashRollRate;
    mMaxCrashRollRate = pSrc->mMaxCrashRollRate;

    memcpy(mWeaponClass, pSrc->mWeaponClass, sizeof(mWeaponClass));
    memcpy(mWeaponAmmo, pSrc->mWeaponAmmo, sizeof(mWeaponAmmo));
    memcpy(mWeaponChannel, pSrc->mWeaponChannel, sizeof(mWeaponChannel));
    mWeaponCount = pSrc->mWeaponCount;
    mVehicleType = VEHICLE_UNKNOWN;
    for (int i = 0; i < 4; ++i)
    {
        mAimerClass[i] = pSrc->mAimerClass[i];
    }

    mExplosionCritical = pSrc->mExplosionCritical;
    mExplosionDestruct = pSrc->mExplosionDestruct;
    mCameraSettings = pSrc->mCameraSettings;
    memcpy(mTurretClass, pSrc->mTurretClass, sizeof(mTurretClass));
    mPassengerSlotClass = pSrc->mPassengerSlotClass;
    mNumPassengerSlots = pSrc->mNumPassengerSlots;

    mNoiseFactor = 1.0f;
    mBarrierX = pSrc->mBarrierX;
    mBarrierZ = pSrc->mBarrierZ;
    mBarrierOX = pSrc->mBarrierOX;
    mBarrierOZ = pSrc->mBarrierOZ;
    mLODClass = 1;

    for (int i = 0; i < kMaxThrustEffects; ++i)
    {
        mThrustEffectName[i] = pSrc->mThrustEffectName[i];
        mThrustEffectHardPoint[i] = pSrc->mThrustEffectHardPoint[i];
        mThrustEffectAttachOffset[i] = pSrc->mThrustEffectAttachOffset[i];
        mThrustEffectMinScale[i] = pSrc->mThrustEffectMinScale[i];
        mThrustEffectMaxScale[i] = pSrc->mThrustEffectMaxScale[i];
        mThrustEffectScaleStart[i] = pSrc->mThrustEffectScaleStart[i];
    }

    for (int i = 0; i < kMaxContrailEffects; ++i)
    {
        mContrailEffectName[i] = pSrc->mContrailEffectName[i];
        mContrailEffectHardPoint[i] = pSrc->mContrailEffectHardPoint[i];
        mContrailEffectAttachOffset[i] = pSrc->mContrailEffectAttachOffset[i];
        mContrailEffectMinScale[i] = pSrc->mContrailEffectMinScale[i];
        mContrailEffectMaxScale[i] = pSrc->mContrailEffectMaxScale[i];
        mContrailEffectMinSpeed[i] = pSrc->mContrailEffectMinSpeed[i];
        mContrailEffectMaxSpeed[i] = pSrc->mContrailEffectMaxSpeed[i];
    }

    mCockpitModelHandle = -1;
    mCollisionModel.mDenyFlyerLand = true;
    mFreeFlyTime = pSrc->mFreeFlyTime;
    mTrickTimeMid = pSrc->mTrickTimeMid;
    mTrickTimeRange = pSrc->mTrickTimeRange;
    mCircleATATFrequency = pSrc->mCircleATATFrequency;
    mSquadronMaxAngle = pSrc->mSquadronMaxAngle;
    mSquadronSquaredDist = pSrc->mSquadronSquaredDist;
    mTimeRequiredToEject = pSrc->mTimeRequiredToEject;
    mEjectResist = pSrc->mEjectResist;
    mTimeTilReboard = pSrc->mTimeTilReboard;
    mNeverCrashWhenUnpiloted = pSrc->mNeverCrashWhenUnpiloted;
    mGuidedMissile = pSrc->mGuidedMissile;
    mGuidedMissileDamage = pSrc->mGuidedMissileDamage;
    mGuidedMissileDamageBoost = pSrc->mGuidedMissileDamageBoost;
    for (int i = 0; i < 8; ++i)
    {
        mGuidedMissileHealthScale[i] = pSrc->mGuidedMissileHealthScale[i];
    }
    mGuidedMissileShieldScale = pSrc->mGuidedMissileShieldScale;
    mGuidedMissileDeathCamPause = pSrc->mGuidedMissileDeathCamPause;
    mGuidedMissileDeathCamPullbackSpeed = pSrc->mGuidedMissileDeathCamPullbackSpeed;
    mGuidedMissileDeathCamMinDistance = pSrc->mGuidedMissileDeathCamMinDistance;
    mGuidedMissileBoostExplosionSpeedThreshold = pSrc->mGuidedMissileBoostExplosionSpeedThreshold;
    mSoundTrick = pSrc->mSoundTrick;
    mSoundFlip = pSrc->mSoundFlip;
}

void EntityFlyerClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty == 0x4cbe283c  )
    {
        switch (PblHash(pszValue))
        {
        case 0xfb2aa4b7:
        case 0xea20fef2:
            sCurrentSection = 0;
            break;
        case 0xe920fd5f:
            sCurrentSection = 1;
            break;
        case 0xe820fbcc:
            sCurrentSection = 2;
            break;
        case 0xe720fa39:
            sCurrentSection = 3;
            break;
        case 0xe620f8a6:
            sCurrentSection = 4;
            break;
        case 0xe520f713:
            sCurrentSection = 5;
            break;
        case 0xe420f580:
            sCurrentSection = 6;
            break;
        case 0xf3210d1d:
            sCurrentSection = 7;
            break;
        case 0xdbaa7975:
            sCurrentSection = -1;
            return;
        default:
            sCurrentSection = -1;
            return;
        }
        if (!mTurretClass[sCurrentSection])
        {
            sPassengerSlotSection = false;
            mTurretClass[sCurrentSection] = new MountedTurretClass(mId);
        }
        return;
    }

    if (sCurrentSection >= 0 &&
        mTurretClass[sCurrentSection]->SetProperty(uProperty, pszValue, mModel->GetRedModel(0)))
    {
        return;
    }

    switch (uProperty)
    {
    case 0x2fa0ba9d:
    case 0x9f8a0040:
        sscanf(pszValue, "%f", &mAcceleration);
        break;
    case 0x7b001920:
        sscanf(pszValue, "%f", &mBoostAcceleration);
        break;
    case 0xfbe2eb62:
        sscanf(pszValue, "%f", &mMinFlyerSpeed);
        break;
    case 0x838bda20:
        sscanf(pszValue, "%f", &mMidFlyerSpeed);
        break;
    case 0x86df0364:
        sscanf(pszValue, "%f", &mMaxFlyerSpeed);
        break;
    case 0xa5900707:
        sscanf(pszValue, "%f", &mBoostFlyerSpeed);
        break;
    case 0xfe1ce511:
        sscanf(pszValue, "%f", &mStrafeSpeed);
        break;
    case 0xb9b8abc3:
        sscanf(pszValue, "%f", &mPitchRate);
        break;
    case 0x0f77c4e8:
        sscanf(pszValue, "%f", &mTurnRate);
        break;
    case 0x9b0ca8c3:
        sscanf(pszValue, "%f", &mPitchFilter);
        break;
    case 0x53d5cdc8:
        sscanf(pszValue, "%f", &mPitchFilterDecel);
        break;
    case 0xde721cb4:
        sscanf(pszValue, "%f", &mTurnFilter);
        break;
    case 0x1795170d:
        sscanf(pszValue, "%f", &mTurnFilterDecel);
        break;
    case 0x4d32015d:
        sscanf(pszValue, "%f", &mPitchBuildupMultiplier);
        if (mPitchBuildupMultiplier < 1.0f)
        {
            mPitchBuildupMultiplier = 1.0f;
        }
        break;
    case 0x482c5704:
        sscanf(pszValue, "%f", &mTurnBuildupMultiplier);
        if (mTurnBuildupMultiplier < 1.0f)
        {
            mTurnBuildupMultiplier = 1.0f;
        }
        break;
    case 0x4c5b08a6:
        sscanf(pszValue, "%f", &mThrustPitchAngle);
        break;
    case 0xf1a4896c:
        sscanf(pszValue, "%f", &mStrafeRollAngle);
        break;
    case 0x6d7c9f7e:
        sscanf(pszValue, "%f", &mBankAngle);
        break;
    case 0x35de28f1:
        sscanf(pszValue, "%f", &mBankFilter);
        break;
    case 0xf4f5f38f:
        sscanf(pszValue, "%f", &mLevelFilter);
        break;
    case 0xbe55a77e:
        sscanf(pszValue, "%f", &mLevelFilterLanding);
        break;
    case 0x24eaf25c:
        sscanf(pszValue, "%f", &mRollRate);
        break;
    case 0x61151c4c:
        sscanf(pszValue, "%f", &mRollRateAccel);
        break;
    case 0x5107fafc:
        sscanf(pszValue, "%f", &mTakeoffHeight);
        break;
    case 0x61195c0a:
        sscanf(pszValue, "%f", &mTakeoffTime);
        break;
    case 0x8255424e:
        sscanf(pszValue, "%f", &mTakeoffSpeed);
        break;
    case 0x1283209d:
        sscanf(pszValue, "%f", &mLandingTime);
        break;
    case 0x6ae3a957:
        sscanf(pszValue, "%f", &mLandingSpeed);
        break;
    case 0x7642977a:
        sscanf(pszValue, "%f", &mLandedHeight);
        break;
    case 0x2cdb588a:
        sscanf(pszValue, "%f %f %f", &mCollisionThreshold[0], &mCollisionThreshold[1], &mCollisionThreshold[2]);
        break;
    case 0x1a87bacf:
        sscanf(pszValue, "%f %f %f", &mCollisionScale[0], &mCollisionScale[1], &mCollisionScale[2]);
        break;
    case 0x2ef03732:
        sscanf(pszValue, "%f", &mCollisionInflict);
        break;
    case 0x28adda49:
        mCombatInterrupts = atoi(pszValue) == 0;
        break;

    case 0xd0329e80:
        sWeaponSection = atoi(pszValue) - 1;
        break;
    case 0x6f332041:
    case 0xfbf47dba:
    {
        mWeaponClass[sWeaponSection] = WeaponClass::Find(PblHash(pszValue));
        int iCount = sWeaponSection + 1;
        if (mWeaponCount > iCount)
        {
            iCount = mWeaponCount;
        }
        mWeaponCount = iCount;
        break;
    }
    case 0x16472328:
        sscanf(pszValue, "%d", &mWeaponChannel[sWeaponSection]);
        break;
    case 0xdc19bd13:
    {
        int iAmmo = 0;
        sscanf(pszValue, "%d", &iAmmo);
        WeaponAmmoDesc& ammo = mWeaponAmmo[sWeaponSection];
        ammo.bFlagShareAmmo = 0;
        ammo.bFlagAmmoInfinite = iAmmo <= 0;
        if (!ammo.bFlagAmmoInfinite)
        {
            ammo.uiAmmo = iAmmo;
        }
        break;
    }
    case 0x8585bb8a:
    {
        int iWeapon = 0;
        sscanf(pszValue, "%d", &iWeapon);
        WeaponAmmoDesc& ammo = mWeaponAmmo[sWeaponSection];
        if (iWeapon > 0 && iWeapon <= sWeaponSection)
        {
            ammo.bFlagAmmoInfinite = 0;
            ammo.bFlagShareAmmo = 1;
            ammo.uiAmmo = iWeapon - 1;
        }
        else
        {
            ammo.bFlagShareAmmo = 0;
            ammo.bFlagAmmoInfinite = 1;
        }
        break;
    }
    case 0x9455a446:
    {
        int iWeapon = 0;
        sscanf(pszValue, "%d", &iWeapon);
        WeaponAmmoDesc& ammo = mWeaponAmmo[sWeaponSection];
        if (iWeapon > 0 && iWeapon <= sWeaponSection)
        {
            ammo.bFlagShareHeat = 1;
            ammo.uiHeat = iWeapon - 1;
        }
        else
        {
            ammo.bFlagShareHeat = 0;
        }
        break;
    }
    case 0x5233b817:
        mVehicleType = FindVehicleType(pszValue);
        break;

    case 0xb9282909:
        sscanf(pszValue, "%f", &mBlurEffect);
        break;
    case 0x04afc6a4:
        sscanf(pszValue, "%f", &mBlurStartV);
        break;
    case 0xaaa6d95c:
        sscanf(pszValue, "%f", &mFOVEffect3rd);
        mFOVEffect3rd *= 0.017453292f;
        break;
    case 0x5dbcabb0:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mFOVEFFectMinCamOffset3rd.x = x;
        mFOVEFFectMinCamOffset3rd.y = y;
        mFOVEFFectMinCamOffset3rd.z = z;
        break;
    }
    case 0x8d0cfc36:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mFOVEFFectMaxCamOffset3rd.x = x;
        mFOVEFFectMaxCamOffset3rd.y = y;
        mFOVEFFectMaxCamOffset3rd.z = z;
        break;
    }
    case 0xd158caab:
        sscanf(pszValue, "%f", &mFOVEffect1st);
        mFOVEffect1st *= 0.017453292f;
        break;

    case 0x4f9d8bb4:
        sscanf(pszValue, "%f", &mEnergyAutoRestore);
        break;
    case 0x645f56f6:
        sscanf(pszValue, "%f", &mEnergyBoostDrain);
        break;
    case 0x4cd7e18f:
        sscanf(pszValue, "%f", &mEnergyTrickDrainSingleTap);
        mEnergyBarClass.SetPropertyEnergyCost(mEnergyTrickDrainSingleTap);
        break;
    case 0x89c72ee4:
        sscanf(pszValue, "%f", &mEnergyTrickDrainDoubleTap);
        mEnergyBarClass.SetPropertyEnergyCost(mEnergyTrickDrainDoubleTap);
        break;
    case 0xa69ed102:
        sscanf(pszValue, "%f", &mTrickRollSpeed);
        break;
    case 0xb9ab019a:
        sscanf(pszValue, "%f", &mTrickFlipSpeed);
        break;
    case 0x77eb7aa7:
        sscanf(pszValue, "%f", &mTrickFlipCameraDetach);
        break;
    case 0xc4ae94d0:
        sscanf(pszValue, "%f", &mTrickSideRollCameraDetach);
        break;
    case 0x3dfbe65e:
        sscanf(pszValue, "%f", &mTrickSideRollStrafeSpeed);
        break;
    case 0xd937dce9:
        sscanf(pszValue, "%f", &mMomentumFilter);
        break;
    case 0x7e6b2efb:
        mSoundTrick.SetID(pszValue, true, false);
        break;
    case 0x3da7ba35:
        mSoundFlip.SetID(pszValue, true, false);
        break;

    case 0x02bb1fe0:
    case 0x9b30e763:
    case 0x8a323f32:
        mExplosionDestruct = ExplosionClass::Find(PblHash(pszValue));
        break;
    case 0xe04f08c1:
        mExplosionCritical = ExplosionClass::Find(PblHash(pszValue));
        break;

    case 0x64c511a4:
    {
        mPassengerSlotClass = new PassengerSlotClass(mId);
        int iNumSlots = atoi(pszValue);
        sPassengerSlotSection = true;
        if (iNumSlots < 0)
        {
            iNumSlots = 0;
        }
        else if (iNumSlots > 4)
        {
            iNumSlots = 4;
        }
        mNumPassengerSlots = (unsigned char)iNumSlots;
        break;
    }
    case 0x6363d774:
        mCockpitModelHandle = FirstPerson::AddGeometry(pszValue);
        break;
    case 0x98557a5e:
        InitAnimations(pszValue);
        break;
    case 0xef563a98:
        if (mAnimObj)
        {
            mAnimFins = const_cast<ZephyrAnim*>(mAnimObj->FindAnimation(pszValue));
        }
        break;

    case 0x0894d756:
        sCurThrustEffect = -1;
        for (int i = 0; i < kMaxThrustEffects; ++i)
        {
            if (!mThrustEffectName[i])
            {
                sCurThrustEffect = i;
                break;
            }
        }
        if (sCurThrustEffect != -1)
        {
            mThrustEffectName[sCurThrustEffect] = PblHash(pszValue);
        }
        break;
    case 0x2e0557f0:
        if (sCurThrustEffect != -1)
        {
            mThrustEffectHardPoint[sCurThrustEffect] = PblTEMPHash(pszValue);
        }
        break;
    case 0x34775769:
        if (sCurThrustEffect != -1)
        {
            float x, y, z;
            sscanf(pszValue, "%f %f %f", &x, &y, &z);
            mThrustEffectAttachOffset[sCurThrustEffect] = PblVector3(x, y, z);
        }
        break;
    case 0xf174a3f8:
        if (sCurThrustEffect != -1)
        {
            mThrustEffectMinScale[sCurThrustEffect] = (float)atof(pszValue);
        }
        break;
    case 0xc3fd784a:
        if (sCurThrustEffect != -1)
        {
            mThrustEffectMaxScale[sCurThrustEffect] = (float)atof(pszValue);
        }
        break;
    case 0xe97041b8:
        if (sCurThrustEffect != -1)
        {
            mThrustEffectScaleStart[sCurThrustEffect] = (float)atof(pszValue);
        }
        break;

    case 0x050dfa58:
        sCurContrailEffect = -1;
        for (int i = 0; i < kMaxContrailEffects; ++i)
        {
            if (!mContrailEffectName[i])
            {
                sCurContrailEffect = i;
                break;
            }
        }
        if (sCurContrailEffect != -1)
        {
            mContrailEffectName[sCurContrailEffect] = PblHash(pszValue);
        }
        break;
    case 0x58b81b76:
        if (sCurContrailEffect != -1)
        {
            mContrailEffectHardPoint[sCurContrailEffect] = PblTEMPHash(pszValue);
        }
        break;
    case 0x84c7e963:
        if (sCurContrailEffect != -1)
        {
            float x, y, z;
            sscanf(pszValue, "%f %f %f", &x, &y, &z);
            mContrailEffectAttachOffset[sCurContrailEffect] = PblVector3(x, y, z);
        }
        break;
    case 0x86caf00e:
        if (sCurContrailEffect != -1)
        {
            mContrailEffectMinScale[sCurContrailEffect] = (float)atof(pszValue);
        }
        break;
    case 0x72a09574:
        if (sCurContrailEffect != -1)
        {
            mContrailEffectMaxScale[sCurContrailEffect] = (float)atof(pszValue);
        }
        break;
    case 0x75ee599f:
        if (sCurContrailEffect != -1)
        {
            mContrailEffectMinSpeed[sCurContrailEffect] = (float)atof(pszValue);
        }
        break;
    case 0x64e60f49:
        if (sCurContrailEffect != -1)
        {
            mContrailEffectMaxSpeed[sCurContrailEffect] = (float)atof(pszValue);
        }
        break;

    case 0xc80a91f1:
        sscanf(pszValue, "%f", &mFreeFlyTime);
        break;
    case 0xc4605e25:
        sscanf(pszValue, "%f", &mTrickTimeMid);
        break;
    case 0x2dc13b12:
        sscanf(pszValue, "%f", &mTrickTimeRange);
        break;
    case 0x0490b19d:
        sscanf(pszValue, "%f", &mCircleATATFrequency);
        break;
    case 0x459ce661:
        sscanf(pszValue, "%f", &mSquadronMaxAngle);
        mSquadronMaxAngle = PblMath::Cos(mSquadronMaxAngle * 0.017453292f);
        break;
    case 0x14989eaf:
        sscanf(pszValue, "%f", &mSquadronSquaredDist);
        mSquadronSquaredDist *= mSquadronSquaredDist;
        break;
    case 0xbb9297d5:
        sscanf(pszValue, "%f", &mTimeRequiredToEject);
        break;
    case 0xa6aa3d07:
        sscanf(pszValue, "%f", &mEjectResist);
        break;
    case 0x165e67e0:
        sscanf(pszValue, "%f", &mTimeTilReboard);
        break;
    case 0xdf92a1d2:
        mNeverCrashWhenUnpiloted = atoi(pszValue) != 0;
        break;
    case 0xc6e9c80b:
        mGuidedMissile = atoi(pszValue) != 0;
        if (mGuidedMissile)
        {
            mPilotType = PILOT_REMOTE;
        }
        break;
    case 0x376b238a:
        sscanf(pszValue, "%f", &mGuidedMissileDamage);
        break;
    case 0x487b2329:
        sscanf(pszValue, "%f", &mGuidedMissileDamageBoost);
        break;
    case 0xc37970cf:
    {
        float fScale;
        sscanf(pszValue, "%f", &fScale);
        for (int i = 0; i < 3; ++i)
        {
            mGuidedMissileHealthScale[i] = fScale;
        }
        break;
    }
    case 0x0bb94602:
        sscanf(pszValue, "%f", &mGuidedMissileHealthScale[0]);
        break;
    case 0x9aa17a49:
        sscanf(pszValue, "%f", &mGuidedMissileHealthScale[1]);
        break;
    case 0x338a07cd:
        sscanf(pszValue, "%f", &mGuidedMissileHealthScale[2]);
        break;
    case 0x6ccdc5ef:
        sscanf(pszValue, "%f", &mGuidedMissileHealthScale[3]);
        break;
    case 0xa0bb60ce:
    {
        float fScale;
        sscanf(pszValue, "%f", &fScale);
        for (int i = 3; i < 7; ++i)
        {
            mGuidedMissileHealthScale[i] = fScale;
        }
        break;
    }
    case 0x02168f61:
    {
        float fScale;
        sscanf(pszValue, "%f", &fScale);
        for (int i = 4; i < 7; ++i)
        {
            mGuidedMissileHealthScale[i] = fScale;
        }
        break;
    }
    case 0xd0545c72:
        sscanf(pszValue, "%f", &mGuidedMissileShieldScale);
        break;
    case 0x9bdfa490:
        sscanf(pszValue, "%f", &mGuidedMissileDeathCamPause);
        break;
    case 0x962e0745:
        sscanf(pszValue, "%f", &mGuidedMissileDeathCamPullbackSpeed);
        break;
    case 0x325bf479:
        sscanf(pszValue, "%f", &mGuidedMissileDeathCamMinDistance);
        break;
    case 0xbb3082af:
        sscanf(pszValue, "%f", &mGuidedMissileBoostExplosionSpeedThreshold);
        break;

    case 0x47c86b4a:
    {
        GameObjectClass::SetProperty(uProperty, pszValue);
        sSoftCollisionMask = 0;
        sOrdnanceCollisionMask = 0;
        int iNumBodies = mCollisionModel.GetNumBodies();
        const CollisionMesh* pMesh = CollisionMesh::Find(PblHash(pszValue));
        if (pMesh)
        {
            mCollisionModel.AddBody(new CollisionBodyMesh(pMesh, "CollisionMesh", gMatrixIdentity, 0));
            int iMaskId = mCollisionModel.GetMaskId(0x29173102  );
            if (iMaskId >= 0)
            {
                sSoftCollisionMask |= 1 << iMaskId;
                sOrdnanceCollisionMask |= 1 << iMaskId;
            }
            PblBox box = pMesh->GetWorldspaceAABB(gMatrixIdentity);
            mBarrierX = box._vMax.x - box._vMin.x;
            mBarrierZ = box._vMax.z - box._vMin.z;
            mBarrierOX = (box._vMin.x + box._vMax.x) * 0.5f;
            mBarrierOZ = (box._vMin.z + box._vMax.z) * 0.5f;
        }
        if (mModel)
        {
            mCameraSettings.mCameraSafePoint.x = 0.0f;
            mCameraSettings.mCameraSafePoint.y = mModel->_mModel->_TotalBoundingBox._vMax.y * 0.9f;
            mCameraSettings.mCameraSafePoint.z = 0.0f;
        }
        if (iNumBodies == 0 && mModel)
        {
            const PblBox& box = mModel->_mModel->_TotalBoundingBox;
            float fCenterX = (box._vMin.x + box._vMax.x) * 0.5f;
            float fCenterY = (box._vMin.y + box._vMax.y) * 0.5f;
            float fCenterZ = (box._vMin.z + box._vMax.z) * 0.5f;
            float fHalfX = (box._vMax.x - box._vMin.x) * 0.5f;
            float fHalfY = (box._vMax.y - box._vMin.y) * 0.5f;
            float fHalfZ = (box._vMax.z - box._vMin.z) * 0.5f;
            CollisionPrimitive primitive;
            PblMatrix matrix = gMatrixIdentity;
            primitive.SetAACylinder((fHalfZ + fHalfX) * 0.5f, fHalfY * 2.0f);
            matrix.SetTranslation(PblVector3(fCenterX, fCenterY, fCenterZ));
            mCollisionModel.AddBody(new CollisionBodyPrimitive(primitive, "main_body", matrix, 0));
        }
        if (pMesh)
        {
            CollisionMask softMask = mCollisionModel.GetCollisionMask(COLL_SOFT);
            CollisionMask ordnanceMask = mCollisionModel.GetCollisionMask(COLL_ORDNANCE);
            for (int i = 0; i < 32; ++i)
            {
                if (sSoftCollisionMask & (1u << i))
                {
                    softMask.SetId(i);
                }
                if (sOrdnanceCollisionMask & (1u << i))
                {
                    ordnanceMask.SetId(i);
                }
            }
            mCollisionModel.SetCollisionMask(COLL_SOFT, softMask);
            mCollisionModel.SetCollisionMask(COLL_ORDNANCE, ordnanceMask);
        }
        if (mModel)
        {
            mLandedHeight = -mModel->_mModel->_TotalBoundingBox._vMin.y;
        }
        mCollisionModel.mIsFlyerFlag = true;
        break;
    }
    case 0x5dfdc07f:
    {
        int iMaskId = mCollisionModel.GetMaskId(PblHash(pszValue));
        if (iMaskId >= 0)
        {
            sSoftCollisionMask |= 1 << iMaskId;
            mCollisionModel.SetCollisionMask(COLL_SOFT, CollisionMask(sSoftCollisionMask));
        }
        break;
    }
    case 0xfb2bdf07:
    {
        int iMaskId = mCollisionModel.GetMaskId(PblHash(pszValue));
        if (iMaskId >= 0)
        {
            sOrdnanceCollisionMask |= 1 << iMaskId;
            mCollisionModel.SetCollisionMask(COLL_ORDNANCE, CollisionMask(sOrdnanceCollisionMask));
        }
        break;
    }

    default:
    {
        if (mEnergyBarClass.SetProperty(uProperty, pszValue))
        {
            break;
        }
        const RedModel* pModel = mModel ? mModel->GetRedModel(0) : 0;

        if ((!mPassengerSlotClass || !sPassengerSlotSection ||
             !mPassengerSlotClass->SetProperty(uProperty, pszValue, pModel)) &&
            !VehicleEngineClass::SetProperty(uProperty, pszValue) &&
            !VehicleMusicClass::SetProperty(uProperty, pszValue) &&
            !EntityPathFollowerClass::SetProperty(uProperty, pszValue) &&
            !mAimerClass[sWeaponSection].SetProperty(uProperty, pszValue, pModel, 0) &&
            !mCameraSettings.SetProperty(uProperty, pszValue) &&
            !ControllableClass::SetProperty(uProperty, pszValue, pModel))
        {
            GameObjectClass::SetProperty(uProperty, pszValue);
        }
        break;
    }
    }
}

EntityClass* EntityFlyerClass::Derive(unsigned int uHash)
{
    return new EntityFlyerClass(this, uHash);
}

namespace EventManager
{

template <>
void Event<Character, GameObject>::Callback::Trigger(Character& item, GameObject& param)
{
    AddRef();
    if ((*this)(item, param))
    {
        Callback* pChild = (Callback*)mChild;
        if (pChild)
        {
            pChild->AddRef();
        }
        while (pChild)
        {
            if (!pChild->IsAlive())
            {
                pChild->Release();
                break;
            }
            Callback* pNext = (Callback*)pChild->mSibling;
            if (pNext)
            {
                pNext->AddRef();
            }
            pChild->Trigger(item, param);
            pChild->Release();
            pChild = pNext;
        }
    }
    Release();
}
}

namespace EventManager
{

}

extern PblVector3 gVectorZero;

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

inline void* EntityFlyer::operator new(unsigned int uSize)
{
    return sMemoryPool.Allocate(uSize);
}

inline void EntityFlyer::operator delete(void* pBlock)
{
    sMemoryPool.Free(pBlock);
}

GameObject* EntityFlyer::GetGameObject()
{
    return this;
}

const GameObject* EntityFlyer::GetGameObject() const
{
    return this;
}

Entity* EntityFlyer::GetEntity()
{
    return this;
}

const Entity* EntityFlyer::GetEntity() const
{
    return this;
}

const PblMatrix& EntityFlyer::GetMatrix() const
{
    return mMatrix;
}

bool EntityFlyer::ResetSquadronTime()
{
    if (!mProcedurallyAnimated && mAIEng.ai.mSquadronFormationTime <= 0.0f)
    {
        mAIEng.ai.mSquadronFormationTime = PblRandom::GetGlobalFloatRange(7.0f, 3.0f);
        return true;
    }
    return false;
}

void EntityFlyer::SendLandedEvent()
{
    if (mCharacter)
    {
        GameObject* pObject = GetGameObject();
        EventManager::CharacterEvent::mLandedFlyer.Trigger(*mCharacter, *pObject);
    }
}

void EntityFlyer::InitAsLanded()
{
    mOmega = gVectorZero;
    mVelocity.z = 0.0f;
    mVelocity.y = 0.0f;
    mVelocity.x = 0.0f;
    mSetSpeed = 0.0f;
    mSetStrafe = 0.0f;
    mSetStrafeVertical = 0.0f;
    mState = LANDED;
    SendLandedEvent();
    mWorldRoll = 0.0f;
    mAutoLevelingAllowed = 15.0f;
    mFlightRatio = 0.0f;
    mCrashTimer = 0.0f;
    const float fHeight = mClass->mLandedHeight;
    const PblVector3& vPos = GetPosition();
    PblVector3 vLanded;
    vLanded.x = vPos.x + 0.0f;
    vLanded.y = vPos.y + fHeight;
    vLanded.z = vPos.z + 0.0f;
    SetPosition(vLanded);
}

EntityFlyer::EntityFlyer(EntityFlyerClass* pClass, const EntityDesc& desc)
    : GameObject(pClass, desc, COLL_RIGID, &pClass->mModel->_mLodData)
    , Controllable(pClass, desc.mPlayerId)
    , EntityPathFollower(pClass)
    , VehicleMusic(pClass)
    , VehicleEngine(pClass)
    , mEnergyBar(&pClass->mEnergyBarClass)
    , mTurbulance(0.0f)
    , mObstacle(0)
    , mPostCollision(this)
{
    mControllableList.AddLast(&this->Controllable::mNode, this);
    mTrickEngineValue = 0.0f;
    memset(mThrustEffect, 0, sizeof(mThrustEffect));
    memset(mContrailEffect, 0, sizeof(mContrailEffect));

    mNumTurrets = 0;
    for (int i = 0; i < kMaxTurrets; ++i)
    {
        if (pClass->mTurretClass[i])
        {
            mTurret[mNumTurrets] = new MountedTurret(this, pClass->mTurretClass[i], &mPose);
            mControllableList.AddLast(&mTurret[mNumTurrets]->mNode, mTurret[mNumTurrets]);
            ++mNumTurrets;
        }
    }

    mClass = pClass;
    if (mClass->mPassengerSlotClass)
    {
        for (int i = 0; i < mClass->mNumPassengerSlots; ++i)
        {
            mPassengerSlots[i] = new PassengerSlot(this, mClass->mPassengerSlotClass, &mPose);
            mControllableList.AddLast(&mPassengerSlots[i]->mNode, mPassengerSlots[i]);
        }
    }

    mEyeDir = mMatrix.GetZAxis();
    mEyePoint = mClass->mCameraSettings.CalcEyePoint(mMatrix);
    mAnimObj = pClass->mAnimObj;
    AddToScene();

    if (mClass->mGuidedMissile)
    {
        InitAsFlying();
    }
    else
    {
        InitAsLanded();
    }

    mInRoll = false;
    mBankPitchAngle = 0.0f;
    mBankPitchAngleDelta = 0.0f;
    mBankRollAngle = 0.0f;
    mBankRollAngleDelta = 0.0f;
    mLastAltitude = 0.0f;
    mRoll = 0.0f;
    mRollTarget = 0.0f;
    mSideRoll.x = 0.0f;
    mSideRoll.y = 0.0f;
    mSideRoll.z = 0.0f;
    mInFlip = false;
    mLastTrickPerformed = TRICK_MAX;
    mPitchControllerPrevUpdate = 0.0f;
    mTurnControllerPrevUpdate = 0.0f;
    mFlip = 0.0f;
    mFlipTarget = 0.0f;
    mBoost = false;
    mGetSpeedSpeed = 0.0f;
    mTrickCameraInterpDetach = 0.0f;
    mTrickCameraInterpDir = 0.0f;
    mTrickCameraDetach = 0.0f;
    mTrick = -1.0f;
    mTrickDoubleclick = 0.0f;
    mInLandingRegionFlag = false;
    mInLandingRegionFlag_ToolTip = true;
    mInLandingRegionFactor = 0.0f;
    mFlyerAutoCorrectingToStayInBattlefield = false;
    mAutoLevelingAllowed = 15.0f;
    mWorldRoll = 0.0f;
    mCrashTimer = 0.0f;
    mFollowingPath = false;
    mLandedHeight = mClass->mLandedHeight;
    ResetSquadronTime();

    mAmbientShift.x = 0.0f;
    mAmbientShift.y = 0.0f;
    mAmbientShift.z = 0.0f;
    mAmbientShiftTarget.x = 0.1f;
    mAmbientShiftTarget.y = 0.08f;
    mAmbientShiftTarget.z = 0.06f;
    mAmbientShiftSpeedMax = 0.4f;
    mAmbientShiftSpeed.x = 0.0f;
    mAmbientShiftSpeed.y = 0.0f;
    mAmbientShiftSpeed.z = 0.0f;
    memset(mAimer, 0, sizeof(mAimer));
    memset(mWeapon, 0, sizeof(mWeapon));

    for (int i = 0; i < mClass->mWeaponCount; ++i)
    {
        if (!mClass->mWeaponClass[i])
        {
            continue;
        }
        Aimer* pAimer = new Aimer(&pClass->mAimerClass[i], this, &mMatrix, &mPose, 0);
        WeaponDesc weaponDesc;
        weaponDesc.mOwner = this;
        weaponDesc.mAimer = pAimer;
        weaponDesc.mTrigger = 0;
        weaponDesc.mReload = 0;
        weaponDesc.mNumClips = 0;
        weaponDesc.m_pAmmoCounter = 0;
        weaponDesc.m_pEnergyBar = 0;
        weaponDesc.mTrigger = &mControlFire[mClass->mWeaponChannel[i]];
        weaponDesc.mReload = &mControlReload;
        mAimer[i] = pAimer;
        if (mClass->mWeaponAmmo[i].bFlagShareAmmo)
        {
            weaponDesc.m_pAmmoCounter = mWeapon[mClass->mWeaponAmmo[i].uiAmmo]->m_pAmmoCounter;
        }
        else if (mClass->mWeaponAmmo[i].bFlagAmmoInfinite)
        {
            weaponDesc.mNumClips = 0x7fffffff;
        }
        else
        {
            weaponDesc.mNumClips = mClass->mWeaponAmmo[i].uiAmmo;
        }
        if (mClass->mWeaponAmmo[i].bFlagShareHeat)
        {
            weaponDesc.m_pEnergyBar = mWeapon[mClass->mWeaponAmmo[i].uiHeat]->m_pEnergyBar;
        }
        mWeapon[i] = mClass->mWeaponClass[i]->Build(weaponDesc);
    }
    for (int iChannel = 0; iChannel < kNumWeaponChannels; ++iChannel)
    {
        mWeaponIndex[iChannel] = -1;
        for (int i = 0; i < mClass->mWeaponCount; ++i)
        {
            if (mWeapon[i] && mClass->mWeaponChannel[i] == iChannel)
            {
                mWeaponIndex[iChannel] = i;
                break;
            }
        }
    }

    TargetManager::AddTarget(this, true);
    ClearControllable();
    VehicleManager::Add(this);

    if (mAnimObj)
    {
        ZephyrPoseStatic<32> kPoseFinal;
        mZephyrSkeleton.Open(*mClass->mAnimObj->GetZephyrSkeletonShared(), kPoseFinal);
        kPoseFinal.Open(mZephyrSkeleton);
        mZephyrPoseDyn.Open(mZephyrSkeleton);
        if (mClass->mAnimTakeoff)
        {
            mZephyrPoseDyn.SetAnimation(mClass->mAnimTakeoff, 30.0f);
            mZephyrPoseDyn.SetLoop(false);
            mZephyrPoseDyn.SetFrameNum(0);
            kPoseFinal.Set(mZephyrPoseDyn, true);
            mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
            mPose.ConvertFromZephyrPose(mZephyrSkeleton);
        }
    }
    mModel->GetRedModel(0)->SetupPose(mPose);
    NetGame::Created(this);

    mSpeedPrev = 0.0f;
    mNextBarrierCheck = -1.0f;
    mTowCableWalker = 0;
    mReserveForPlayer = 0.0f;
    memset(&mAIEng, 0, sizeof(mAIEng));
    if (!mProcedurallyAnimated)
    {
        mAIEng.ai.mFreeFlyTime = 0.0f;
        mAIEng.ai.mTrickTime = 0.0f;
        mAIEng.ai.mTimeToNextTrick = 0.0f;
        mAIEng.ai.mReactionTime = 0.0f;
        mAIEng.ai.mReactionThinkTime = 0.0f;
        mAIEng.ai.mSquadronFormationTime = 0.0f;
        mAIEng.ai.mTimeSinceLastHack = 0.0f;
    }
    mTotalUpdateDt = 0.0f;
    mJustRendered = false;
    mLastDistanceToTarget = mClass->mProximityMax;
}

EntityFlyer::~EntityFlyer()
{
    if (mFollowingPath)
    {
        EntityPathFollower::Reset(mClass);
    }
    NetGame::Destroyed(this);
    mControllableList.Remove(&this->Controllable::mNode);
    while (mNumTurrets)
    {
        --mNumTurrets;
        mControllableList.Remove(&mTurret[mNumTurrets]->mNode);
        delete mTurret[mNumTurrets];
    }
    for (int i = 0; i < mClass->mNumPassengerSlots; ++i)
    {
        mControllableList.Remove(&mPassengerSlots[i]->mNode);
        delete mPassengerSlots[i];
    }
    TargetManager::RemoveTarget(this);
    for (int i = 0; i < mClass->mWeaponCount; ++i)
    {
        delete mWeapon[i];
        delete mAimer[i];
    }
    VehicleManager::Remove(this);
}

void EntityFlyer::Init()
{
    mBoost = false;
    GameObject::Init();
    for (int i = 0; i < mClass->mWeaponCount; ++i)
    {
        if (mWeapon[i])
        {
            mWeapon[i]->Init();
        }
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        if (mTurret[i])
        {
            mTurret[i]->Init();
        }
    }
    for (int i = 0; i < mClass->mNumPassengerSlots; ++i)
    {
        mPassengerSlots[i]->Init();
    }
    const PblList<Controllable>& list = GetControllableList();
    if (list.GetCount() > 1)
    {
        for (int i = 0; i < mClass->mWeaponCount; ++i)
        {
            if (mWeapon[i])
            {
                mWeapon[i]->Select(0, false);
            }
        }
    }
    else
    {
        for (int iChannel = 0; iChannel < kNumWeaponChannels; ++iChannel)
        {
            int iIndex = mWeaponIndex[iChannel];
            if (iIndex >= 0 && mWeapon[iIndex])
            {
                mWeapon[iIndex]->Select(iChannel, false);
            }
        }
    }
    if (!(NetGame::IsEnabled() && NetGame::IsClient()))
    {
        for (PblList<Controllable>::Itor it(list); it; ++it)
        {
            it->SetupController();
        }
    }
    PathFinder::CreateGameObjectBarrier(mObstacle, this, mClass->mBarrierX * 0.5f, mClass->mBarrierZ * 0.5f,
                                        mClass->mBarrierOX, mClass->mBarrierOZ, 0);
}

void EntityFlyer::ActivatePhysics()
{
    ActivateThread(0, PER_TURN);
    mPostCollision.ActivateThread(-15, PER_TURN);
    for (int i = 0; i < mClass->mWeaponCount; ++i)
    {
        if (mAimer[i])
        {
            mAimer[i]->ActivatePhysics();
        }
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        if (mTurret[i])
        {
            mTurret[i]->ActivatePhysics();
        }
    }
    for (int i = 0; i < mClass->mNumPassengerSlots; ++i)
    {
        if (mPassengerSlots[i])
        {
            mPassengerSlots[i]->ActivatePhysics();
        }
    }
}

Entity* EntityFlyerClass::Build(const EntityDesc& desc)
{
    if (!mFlyingCollisionInited)
    {
        mFlyingCollisionModel = mCollisionModel;
        CollisionMask mask = mCollisionModel.GetCollisionMask(COLL_ORDNANCE);
        CollisionMask special = mCollisionModel.GetCollisionMask(COLL_SPECIAL);
        for (int i = 0; i < 64; ++i)
        {
            if (special.IsSet(i))
            {
                mask.SetId(i);
            }
        }
        mFlyingCollisionModel.SetCollisionMask(COLL_ORDNANCE, mask);
        mFlyingCollisionInited = true;
    }

    if (EntityFlyer::sMemoryPool.IsFull())
    {
        return 0;
    }

    EntityFlyer* pFlyer = new EntityFlyer(this, desc);
    if (pFlyer)
    {
        pFlyer->AddSoftToCollisionManager();
        pFlyer->ActivatePhysics();
        pFlyer->BuildEffects();
    }
    return pFlyer;
}

void EntityFlyer::SetupController()
{
    Controller* pController = 0;
    if (mPlayerId >= 0)
    {
        pController = new PlayerController(this);
        Track(mPlayerId);
        mFollowingPath = false;
    }
    else if (mPilot)
    {
        if (!(NetGame::IsEnabled() && NetGame::IsClient()))
        {
            pController = new UnitFlyController(this);
        }
        mFollowingPath = EntityPath::AllPathsIsClassSupported(mClass->mEntityClassID);
    }
    if (!mCtrl && pController)
    {
        AddController(pController, mPilot->mPlayerId < 0);
    }
    ClearControllable();
}

void EntityFlyer::SetupCameraTrackMatrix(PblMatrix& rMatrix, float fDeltaTime)
{
    if (mClass->IsGuidedMissile() &&
        (!mPilot || mEnergyBar.GetEnergy() <= 0.0f || mCrashTimer != 0.0f))
    {
        int iJoystick = GetJoystickIndex();
        if (iJoystick >= 0)
        {
            ChaseCamera* pCamera = CameraManager::sInstance->mChaseCamera[iJoystick];
            if (pCamera)
            {
                pCamera->ClearShake();
            }
        }
        PblVector3 vCamera = rMatrix.GetTranslation();
        const PblMatrix& mBody = GetMatrix();
        PblVector3 vBack(-mBody.m[2][0], -mBody.m[2][1], -mBody.m[2][2]);
        const PblVector3& vCenter = GetCollisionCenter();
        if ((vCamera.y - vCenter.y) * vBack.y + (vCamera.x - vCenter.x) * vBack.x +
                (vCamera.z - vCenter.z) * vBack.z - mClass->mGuidedMissileDeathCamMinDistance < 0.0f)
        {
            float fPullback = mClass->mGuidedMissileDeathCamPullbackSpeed * fDeltaTime;
            const PblMatrix& mNow = GetMatrix();
            PblVector3 vDir(-mNow.m[2][0], -mNow.m[2][1], -mNow.m[2][2]);
            const GameObject* pIgnore = GetGameObject();
            CollisionObject* pHit;
            if (CollisionManager::RayHit(vCamera, vDir, fPullback, pHit, 0, &pIgnore, 1, 0x90, false) >= 1.0f)
            {
                rMatrix.SetTranslation(vDir * fPullback + vCamera);
            }
        }
        return;
    }

    const PblMatrix& mTarget = GetSmoothedMatrix();
    if (IsAlive() && (mTargetInfo.mIsAiming || (mTracker && mTracker->IsFirstPersonView())))
    {
        mTrickCameraInterpDir = 0.0f;
        mTrickCameraInterpDetach = 0.0f;
        const PblVector3 vBack(-mEyeDir.x, -mEyeDir.y, -mEyeDir.z);
        rMatrix = DirectionMatrix(vBack, mTarget.GetYAxis(), mEyePoint);
        int iFirstPerson = GetFirstPersonIndex();
        if (iFirstPerson >= 0 && !mTargetInfo.mIsAiming)
        {
            FirstPerson::UpdateCamera(iFirstPerson, rMatrix);
        }
    }
    else
    {
        PblMatrix mUnbank;
        mUnbank.SetRotateZ(-mBankRollAngle);
        mUnbank.RotateX(-mBankPitchAngle);
        PblMatrix mBody = mUnbank * mTarget;

        if (mTowCableWalker != 0)
        {
            const PblVector3 vSavedOffset = mClass->mCameraSettings.mCameraTrackOffset;
            PblVector3 vPos = mBody.GetTranslation();
            const PblVector3& vWalker = mTowCableWalker->GetCollisionObject()->GetPosition();
            PblVector3 vToCamera = vPos - vWalker;
            vToCamera = Normalize(vToCamera);
            const float fSide = vToCamera.x * mTarget.m[0][0] + vToCamera.y * mTarget.m[0][1] + vToCamera.z * mTarget.m[0][2];
            PblVector3& vOffset = mClass->mCameraSettings.mCameraTrackOffset;
            vOffset.y = 0.5f;
            vOffset.z = 8.0f;
            if (fSide > 0.0f)
            {
                vOffset.x = 2.0f;
            }
            else
            {
                vOffset.x = -2.0f;
            }
            const float fRadius = GetCollisionRadius();
            mClass->mCameraSettings.mCameraTrackOffset *= fRadius;
            mClass->mCameraSettings.SetupCameraTrackMatrix(this, rMatrix, fDeltaTime, mBody, mEyeDir, 1.0f, 1.0f, this);
            mClass->mCameraSettings.mCameraTrackOffset = vSavedOffset;
            mTrickCameraInterpDir = 0.0f;
            mTrickCameraInterpDetach = 0.0f;
        }
        else
        {
            CameraTrackSetting settings = mClass->mCameraSettings;
            if (mInFlip)
            {
                mTrickCameraInterpDir = 1.0f;
                mTrickCameraDetach = 0.2f;
                mTrickCameraInterpDetach = 1.0f;
            }
            else if (mSideRoll.x != 0.0f || mSideRoll.y != 0.0f)
            {
                mTrickCameraDetach = 0.48f;
                mTrickCameraInterpDetach = 1.0f;
            }
            else if (mState == CRASHING || mState == CRASHED)
            {
                mTrickCameraDetach = 0.25f;
                mTrickCameraInterpDetach = 1.0f;
            }

            if (mTrickCameraInterpDir > 0.0f)
            {
                settings.mCameraAimTension = (1.0f - mTrickCameraInterpDir) * 50.0f + mTrickCameraInterpDir * 20.0f;
            }
            else
            {
                settings.mCameraAimTension = FLT_MAX;
            }
            settings.mCameraTiltValue = 0.087665f;
            if (FLRenderer::GetViewportCount() == 2)
            {
                settings.mCameraMoveTensionU *= 1.5f;
                settings.mCameraMoveTensionD *= 1.5f;
                settings.mCameraTrackCenter.y *= 0.6666667f;
                settings.mCameraTrackOffset.y *= 0.6666667f;
            }

            const float fDetach = mTrickCameraDetach * mTrickCameraInterpDetach + (1.0f - mTrickCameraInterpDetach);
            if (fDetach < 0.99f)
            {
                int iJoystick = GetJoystickIndex();
                ChaseCamera* pCamera = iJoystick >= 0 ? CameraManager::sInstance->mChaseCamera[iJoystick] : 0;
                if (pCamera)
                {
                    pCamera->mTimer = fDetach;
                }
                if (NetGame::IsEnabled())
                {
                    for (unsigned int i = 0; i < GameLoop::GetNumCameras(); ++i)
                    {
                        if (NetGame::GetSpectator(i) == mPlayerId)
                        {
                            ChaseCamera* pSpectator = CameraManager::sInstance->mChaseCamera[i];
                            if (pSpectator)
                            {
                                pSpectator->mTimer = fDetach;
                            }
                        }
                    }
                }
            }

            const PblVector3 vAhead(0.0f, 0.0f, 5.0f);
            const PblVector3 vAim = mTrickCameraInterpDir > 0.0f
                                        ? Normalize(mBody.ApplyTransform(vAhead) - rMatrix.GetTranslation())
                                        : mEyeDir;

            if (mGetSpeedSpeed > 0.0001f)
            {
                settings.SetupAmbientShift(mBody, mAmbientShift, mAmbientShiftTarget, mAmbientShiftSpeed,
                                           mAmbientShiftSpeedMax, fDeltaTime);
            }
            else
            {
                mAmbientShift.x = 0.0f;
                mAmbientShift.y = 0.0f;
                mAmbientShift.z = 0.0f;
            }

            const float fInterp = mTrickCameraInterpDir;
            settings.SetupCameraTrackMatrix(this, rMatrix, fDeltaTime, mBody,
                                            vAim * fInterp + mEyeDir * (1.0f - fInterp), 1.0f, 1.0f, this);

            const float fDecay = fDeltaTime * 0.9f;
            mTrickCameraInterpDir -= fDecay;
            if (mTrickCameraInterpDir < 0.0f)
            {
                mTrickCameraInterpDir = 0.0f;
            }
            mTrickCameraInterpDetach -= fDecay;
            if (mTrickCameraInterpDetach < 0.0f)
            {
                mTrickCameraInterpDetach = 0.0f;
            }
        }
    }

    if (!NetGame::IsEnabled())
    {
        const float fBlurStart = mClass->mBlurStartV;
        const float fBlurEnd = mClass->mMaxFlyerSpeed > mClass->mBoostFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                                 : mClass->mBoostFlyerSpeed;
        const float fSpeed = mGetSpeedSpeed;
        int iJoystick = GetJoystickIndex();
        if (iJoystick >= 0 && fSpeed > fBlurStart)
        {
            const float fBlend = Clamp((fSpeed - fBlurStart) / (fBlurEnd - fBlurStart), 0.0f, 1.0f);
            if (mClass->mBlurEffect * fBlend > 0.0f)
            {
                MotionBlurEffect::Start(0, mClass->mBlurEffect * fBlend, iJoystick);
            }
        }
    }
}

bool EntityFlyer::UpdateIndirect(float fDeltaTime)
{
    AILowLevel& lowLevel = UnitControllerPtr(mCtrl)->GetLowLevel();
    lowLevel.UpdateIndirect(fDeltaTime);
    if (!mCtrl)
    {
        return true;
    }

    if (mState == TAKEOFF || mState == FLYING)
    {
        if (!GetFollowingPath())
        {
            float fPitch = 0.0f;
            float fTurn = 0.0f;
            float fStrafe = 0.0f;
            float fThrust = 1.0f;
            float fSpeedScale = 1.0f;
            if (mState != TAKEOFF)
            {
                ControllableDestination dest;
                PblVector3 vPos;
                PblVector3 vDir;
                if (CalculateDest(fDeltaTime, &dest, &vPos, &fSpeedScale, &vDir))
                {
                    dest.mPos = vPos;
                    dest.mHasDest = true;
                    fPitch = mControlPitch;
                    float fTurnIn = mControlZoom.IsDown() ? 0.0f : mControlTurn;
                    fTurn = fTurnIn;
                    AIUtil::UpdatePhysics(this, fDeltaTime, dest, lowLevel.mHeading, GetFlyerMaxSpeed(),
                               mClass->mStrafeSpeed, mClass->mTurnRate, mClass->mPitchRate, &fThrust, &fStrafe,
                               &fTurn, &fPitch);
                }
            }

            float fRatio = fSpeedScale;
            float fMinRatio = lowLevel.mMinControlSpeed / GetFlyerMaxSpeed();
            if (fMinRatio > fRatio)
            {
                fRatio = fMinRatio;
            }
            float fFloor = AIUtil::GetTargetSpeedForRealSpeed(5.0f, GetFlyerMinSpeed(),
                                                           GetFlyerMidSpeed(), GetFlyerMaxSpeed());
            if (!(fRatio > fFloor))
            {
                fRatio = fFloor;
            }
            float fSpeed = AIUtil::GetThrustForTargetSpeed(fRatio, GetFlyerMinSpeed(), GetFlyerMidSpeed(), GetFlyerMaxSpeed());
            mControlMove = fSpeed * fThrust;
            mControlStrafe = fSpeed * fStrafe;
            mControlPitch = fPitch;
            mControlTurn = fTurn;
        }
    }

    if (!mInRoll && !mInFlip && lowLevel.GetTarget() &&
        (!mCharacter || !mCharacter->mCarriedFlagPtr) && !AIUtil::gGroundFlyerMap)
    {
        const PblMatrix& mTarget = lowLevel.GetTarget()->GetMatrix();
        const PblMatrix& mMine = GetMatrix();
        PblVector3 vDelta = mTarget.GetTranslation() - mMine.GetTranslation();
        float fDistSq = vDelta.y * vDelta.y + vDelta.x * vDelta.x + vDelta.z * vDelta.z;
        if (40000.0f > fDistSq)
        {
            bool bReact = true;
            if (!(1600.0f > fDistSq))
            {
                PblVector3 vDir;
                D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vDelta));
                const PblVector3& vFront = mMine.GetZAxis();
                if (!(0.965925f > vFront.y * vDir.y + vFront.x * vDir.x + vFront.z * vDir.z))
                {
                    bReact = false;
                }
            }
            if (bReact)
            {
                const PblVector3& vFront = mMine.GetZAxis();
                float fDot = vFront.y * vDelta.y + vFront.x * vDelta.x + vFront.z * vDelta.z;
                PblVector3 vSide(vDelta.x - vFront.x * fDot, vDelta.y - vFront.y * fDot,
                                 vDelta.z - vFront.z * fDot);
                mSideRoll = AIUtil::GetSafeNormal(vSide);
                DoTrick(SIDE_ROLL);
            }
        }
    }

    if (mState == FLYING)
    {
        if (mFireTimer > 0.0f && mClass->mbFlyerVsFlyer)
        {
            mFireTimer -= fDeltaTime;
            if (0.6f > mFireTimer)
            {
                lowLevel.SetFireRequest(true, false);
                if (0.0001f >= mFireTimer)
                {
                    mFireTimer = PblRandom::GetGlobalFloatRange(6.0f, 1.5f);
                }
            }
        }

        lowLevel.ProcessFire(fDeltaTime, &lowLevel.mHeading);
    }
    return true;
}

extern bool netFrameLock;

extern bool bRenderContrails;

void EntityFlyer::HealthChangeCallback(bool bArg, float fDelta)
{
    if (bArg)
    {
        mState = CRASHED;
    }
    Damageable::HealthChangeCallback(bArg, fDelta);
}

void EntityFlyer::Kill()
{
    mIsAlive = false;
    if (mObstacle)
    {
        PathFinder::DeleteGameObjectBarrier(mObstacle);
    }
    if (mTracker && mTracker->IsFirstPersonView())
    {
        int iJoystick = GetJoystickIndex();
        if (iJoystick >= 0)
        {
            FirstPerson::Activate(iJoystick, false);
            FirstPerson::Update(iJoystick, TYPE_COCKPIT, -2, 0, 0);
        }
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->Kill();
    }
    for (int i = 0; i < mClass->mNumPassengerSlots; ++i)
    {
        mPassengerSlots[i]->Kill();
    }
    GameObject::Kill();
    Controllable::Kill();
    DeactivateEngine();
}

bool EntityFlyer::RenderTrackable(unsigned int uView) const
{
    for (int i = 0; i < mNumTurrets; ++i)
    {
        if (!mTurret[i]->RenderTrackable(mTurret[i]->mPlayerId))
        {
            return false;
        }
    }
    if (mTargetInfo.mIsAiming)
    {
        int iIndex = mWeaponIndex[0];
        if (iIndex >= 0)
        {
            Weapon* pWeapon = mWeapon[iIndex];
            if (pWeapon && pWeapon->ZoomFirstPerson() &&
                NetGame::GetJoystickIndex(uView) == (int)FLRenderer::GetCurrentViewport())
            {
                return false;
            }
        }
    }
    return Trackable::RenderTrackable(uView);
}

void EntityFlyer::Render(unsigned char renderMode, float lod, unsigned int flags)
{
    if (!RenderTrackable(mPlayerId))
    {
        return;
    }

    if (!mClass->m_bDynamicLighting)
    {
        flags |= 0x80;
    }
    else
    {
        flags &= ~0x80;
    }

    if (NetGame::IsEnabled() && !netFrameLock)
    {
        mJustRendered = true;
    }

    if (mAnimObj)
    {
        if (mClass->mAnimTakeoff)
        {
            float fRatio = mFlightRatio;
            if (NetGame::IsEnabled() && !netFrameLock && fRatio > 0.0001f && fRatio < 0.9999f)
            {
                float fStep = (1.0f - NetGame::GetTurnRatio()) * mTotalUpdateDt;
                if (mState == LANDING && mClass->mLandingTime > 0.0f)
                {
                    fRatio += fStep / mClass->mLandingTime;
                    if (0.0f > fRatio)
                    {
                        fRatio = 0.0f;
                    }
                    else if (fRatio > 1.0f)
                    {
                        fRatio = 1.0f;
                    }
                }
                else if (mState == TAKEOFF && mClass->mTakeoffTime > 0.0f)
                {
                    fRatio -= fStep / mClass->mTakeoffTime;
                    if (0.0f > fRatio)
                    {
                        fRatio = 0.0f;
                    }
                    else if (fRatio > 1.0f)
                    {
                        fRatio = 1.0f;
                    }
                }
            }
            mZephyrPoseDyn.SetAnimation(mClass->mAnimTakeoff, 30.0f);
            mZephyrPoseDyn.SetFrameNumFloat((float)(mZephyrPoseDyn.GetNumFrames() - 1) * fRatio);
            ZephyrPoseStatic<32> kPose;
            mZephyrSkeleton.Open(*mZephyrSkeleton.m_pShared, kPose);
            kPose.Open(mZephyrSkeleton);
            kPose.Set(mZephyrPoseDyn, true);
            mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
            mPose.ConvertFromZephyrPose(mZephyrSkeleton);
        }
        else if (mClass->mAnimFins)
        {
            float fTurn = mControlZoom.IsDown() ? 0.0f : mControlTurn;
            float fSpeed = mSetSpeed;
            float fBlend;
            if (GetFlyerMinSpeed() >= fSpeed)
            {
                fBlend = -1.0f;
            }
            else if (GetFlyerMidSpeed() > fSpeed)
            {
                fBlend = (fSpeed - GetFlyerMidSpeed()) / (GetFlyerMidSpeed() - GetFlyerMinSpeed());
            }
            else if (GetFlyerMaxSpeed() > fSpeed)
            {
                fBlend = (fSpeed - GetFlyerMidSpeed()) / (GetFlyerMaxSpeed() - GetFlyerMidSpeed());
            }
            else
            {
                fBlend = 1.0f;
            }
            mZephyrPoseDyn.SetAnimation(mClass->mAnimFins, 30.0f);
            mZephyrPoseDyn.SetLoop(0);
            mZephyrPoseDyn.SetFrameNumFloat(fTurn + 4.0f);
            ZephyrPoseStatic<32> kPose;
            mZephyrSkeleton.Open(*mZephyrSkeleton.m_pShared, kPose);
            kPose.Open(mZephyrSkeleton);
            kPose.Set(mZephyrPoseDyn, true);
            mZephyrPoseDyn.SetFrameNumFloat(fBlend > 0.0f ? fTurn + 1.0f : fTurn + 7.0f);
            kPose.Blend(mZephyrPoseDyn, (float)fabs((double)fBlend));
            mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
            mPose.ConvertFromZephyrPose(mZephyrSkeleton);
        }
    }

    PblMatrix mWorld = GetSmoothedMatrix();
    if (!netFrameLock && NetGame::IsEnabled())
    {
        gameObjectInterpolator.GetMatrix(mNetUniqueId, mWorld);
    }
    const PblMatrix mInverse = mWorld.GetInverseFast();

    for (int i = 0; i < mClass->mWeaponCount; ++i)
    {
        if (mAimer[i])
        {
            mAimer[i]->SetupPose(mInverse, mPose, true);
        }
    }

    PblMatrix aTurretSave[8];
    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->Render(mWorld, mInverse, mPose, flags, aTurretSave[i]);
    }

    SetupShadow(this, mModel, renderMode, flags, 0);
    mModel->Render(renderMode, lod, &mWorld, &mPose, RedColor::WHITE, flags, 0);
    PblMatrix mReflection;
    if (!(flags & 0x200000) && FLRenderer::IsReflected(GetRenderPos(), _Sphere.w, mReflection, false))
    {
        PblMatrix mat;
        mat = mWorld * mReflection;
        mReflection = mat;
        mModel->Render(renderMode, lod, &mReflection, &mPose, RedColor::WHITE,
                       (flags & ~0x10000) | 0x10000100, 0);
    }

    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->PostRender(aTurretSave[i]);
    }

    FlagItem* pFlag = GetGameObject()->GetCarriedFlagItem();
    if (pFlag)
    {
        const FlagItemClass* pFlagClass = static_cast<const FlagItemClass*>(pFlag->mClass);
        PblVector3 vPos = mWorld.ApplyTransform(pFlagClass->mCarriedOffset);
        mWorld.SetTranslation(vPos);
        reinterpret_cast<GameObject*>(pFlag)->SetMatrix(mWorld);
        reinterpret_cast<GameObject*>(pFlag)->SetVelocity(GetVelocity());
        pFlag->RenderHelper(renderMode, lod, flags);
    }
}

void EntityFlyer::PlayDustEffect()
{
    PblVector3 vStart = mMatrix.GetTranslation();
    vStart.y += 1.0f;
    const PblVector3 vDown(0.0f, -1.0f, 0.0f);
    CollisionObject* pHit = 0;
    const GameObject* pIgnore = this;
    float fDist = CollisionManager::RayHit(vStart, vDown, 1024.0f, pHit, 0, &pIgnore, 1, 0x90, false) * 1024.0f;
    if (!pHit)
    {
        return;
    }
    if (pHit->GetCollisionType() != COLL_TERRAIN && RedTerrain::_bEnable)
    {
        return;
    }
    FLEffectClass* pEffectClass = FLEffect::Get(0xd63ee91a  );
    if (!pEffectClass)
    {
        return;
    }
    FLEffectObject* pEffect = pEffectClass->BuildEffect();
    if (!pEffect)
    {
        return;
    }
    PblVector3 vHit(vStart.x - 0.0f, vStart.y - fDist, vStart.z - 0.0f);
    pEffect->AttachEffectToVector(&vHit, false);
}

void EntityFlyer::TurnOnThrustEffects()
{
    for (int i = 0; i < kMaxThrustEffects; ++i)
    {
        if (!mClass->mThrustEffectName[i])
        {
            return;
        }
        if (mThrustEffect[i])
        {
            continue;
        }
        FLEffectClass* pEffectClass = FLEffect::Get(mClass->mThrustEffectName[i]);
        if (!pEffectClass)
        {
            continue;
        }
        mThrustEffect[i] = (ParticleEmitterObject*)pEffectClass->BuildEffect();
        if (!mThrustEffect[i])
        {
            continue;
        }
        mThrustEffect[i]->ScaleSet(mClass->mThrustEffectMinScale[i]);
        PblMatrix mOffset = gMatrixIdentity;
        mOffset.SetTranslation(mClass->mThrustEffectAttachOffset[i]);
        if (!mClass->mThrustEffectHardPoint[i])
        {
            mThrustEffect[i]->AttachEffectToObject(this, mOffset, true);
        }
        else
        {
            mThrustEffect[i]->AttachEffectToObject(this, mClass->mThrustEffectHardPoint[i], mOffset, true);
        }
    }
}

void EntityFlyer::RecalculateSpeed()
{
    if (mFollowingPath && mState == FLYING && IsAlive() && mAIEng.ai.mFreeFlyTime <= 0.0f && !mInRoll && !mInFlip)
    {
        float fMax = mClass->mBoostFlyerSpeed;
        if (fMax == 0.0f)
        {
            fMax = GetFlyerMaxSpeed();
        }
        float fSpeed = GetFlyerMidSpeed() * mCurSpeed;
        float fMin = GetFlyerMinSpeed();
        if (fMin > fSpeed)
        {
            mGetSpeedSpeed = fMin;
        }
        else if (fSpeed > fMax)
        {
            mGetSpeedSpeed = fMax;
        }
        else
        {
            mGetSpeedSpeed = fSpeed;
        }
    }
    else
    {
        const PblVector3& vNose = mMatrix.GetZAxis();
        mGetSpeedSpeed = vNose.x * mVelocity.x + mVelocity.y * vNose.y + mVelocity.z * vNose.z;
    }
}

void EntityFlyer::TurnOffContrailEffects()
{
    for (int i = 0; i < EntityFlyerClass::kMaxContrailEffects; ++i)
    {
        if (!mClass->mContrailEffectName[i])
        {
            return;
        }
        if (mContrailEffect[i])
        {
            mContrailEffect[i]->DeactivateEffect();
            mContrailEffect[i] = 0;
        }
    }
}

bool EntityFlyer::TurnOnContrailEffect(int iIndex)
{
    if (!bRenderContrails)
    {
        return false;
    }
    if (mContrailEffect[iIndex])
    {
        return true;
    }

    FLEffectClass* pEffectClass = FLEffect::Get(mClass->mContrailEffectName[iIndex]);
    if (!pEffectClass)
    {
        return false;
    }
    mContrailEffect[iIndex] = (ParticleEmitterObject*)pEffectClass->BuildEffect();
    if (!mContrailEffect[iIndex])
    {
        return false;
    }

    ((ParticleEmitterObject*)mContrailEffect[iIndex])->ScaleSet(mClass->mContrailEffectMinScale[iIndex]);
    PblMatrix mOffset = gMatrixIdentity;
    mOffset.SetTranslation(mClass->mContrailEffectAttachOffset[iIndex]);
    if (!mClass->mContrailEffectHardPoint[iIndex])
    {
        ((ParticleEmitterObject*)mContrailEffect[iIndex])->AttachEffectToObject(this, mOffset, true);
        return false;
    }
    ((ParticleEmitterObject*)mContrailEffect[iIndex])->AttachEffectToObject(this, mClass->mContrailEffectHardPoint[iIndex], mOffset, true);
    return true;
}

void EntityFlyer::UpdateContrailEffects()
{
    if (!bRenderContrails)
    {
        return;
    }
    if (mState != FLYING)
    {
        mTurbulance = 0.0f;
        TurnOffContrailEffects();
        return;
    }

    float maxEffectSpeed = mClass->mBoostFlyerSpeed;
    float minEffectSpeed = (maxEffectSpeed - mClass->mMaxFlyerSpeed) * 0.1f + mClass->mMaxFlyerSpeed;
    if (minEffectSpeed >= maxEffectSpeed)
    {
        maxEffectSpeed = minEffectSpeed * 1.5f;
    }
    if (minEffectSpeed > mGetSpeedSpeed)
    {
        mTurbulance = 0.0f;
        TurnOffContrailEffects();
        return;
    }

    float effectScale;
    if (maxEffectSpeed > minEffectSpeed)
    {
        effectScale = (mGetSpeedSpeed - minEffectSpeed) / (maxEffectSpeed - minEffectSpeed);
        if (0.0f > effectScale)
        {
            effectScale = 0.0f;
        }
        else if (effectScale > 1.0f)
        {
            effectScale = 1.0f;
        }
    }
    else
    {
        effectScale = 0.0f;
    }
    mTurbulance = effectScale;

    for (int a = 0; a < EntityFlyerClass::kMaxContrailEffects; ++a)
    {
        if (!mClass->mContrailEffectName[a])
        {
            return;
        }
        if (0.5f > mClass->mContrailEffectMinSpeed[a])
        {
            if (mContrailEffect[a])
            {
                mContrailEffect[a]->DeactivateEffect();
                mContrailEffect[a] = 0;
            }
        }
        else if (TurnOnContrailEffect(a))
        {
            mContrailEffect[a]->ScaleSet(
                (mClass->mContrailEffectMaxScale[a] - mClass->mContrailEffectMinScale[a]) * effectScale +
                mClass->mContrailEffectMinScale[a]);
        }
    }
}

void EntityFlyer::UpdatePathFollower(float fDeltaTime, PblMatrix& rMatrix)
{

    if (mProcedurallyAnimated)
    {
        return;
    }

    BranchParams params = GetBranchParams();
    params.mFallbackToClosest = true;
    float fSpeedLimit = (mClass->mBoostFlyerSpeed > 0.0f) ? GetFlyerMaxSpeed() / GetFlyerMidSpeed() : 0.0f;
    float fSpeedHold = (!mEnergyBar.IsOverheating() && mEnergyBar.GetEnergyMax() > 0.0f)
                           ? mEnergyBar.GetEnergy() / mEnergyBar.GetEnergyMax()
                           : 0.0f;

    if (EntityPathFollower::Update(params, fDeltaTime, mVelocity, &rMatrix, false, fSpeedLimit, fSpeedHold))
    {
        SetMatrix(mMatrix);
        if (!InSquadron())
        {
            mAIEng.ai.mSquadronFormationTime -= fDeltaTime;
            if (ResetSquadronTime())
            {
                float fSquareDist = mClass->mSquadronSquaredDist;
                if (fSquareDist == 0.0f)
                {
                    float fDist = mClass->GetModel()->_mModel->_BoundingSphere.GetRadius() * 30.0f;
                    fSquareDist = fDist * fDist;
                }
                if (!CreateSquadronForFlyby(params))
                {
                    PblVector3 vPos;
                    PblVector3 vDir;
                    vDir = mMatrix.GetZAxis();
                    vPos = mMatrix.GetTranslation();
                    CreateSquadronFromClosestEntities(vPos, vDir, fSquareDist, mClass->mSquadronMaxAngle);
                }
            }
        }
    }
    else
    {
        mAIEng.ai.mFreeFlyTime = 2.0f;
        if (!mInRoll && !mInFlip && mAIEng.ai.mTimeToNextTrick <= 0.0f)
        {
            mAIEng.ai.mTrickTime = PblRandom::GetGlobalFloatRange(2.25f, 1.5f);
            mAIEng.ai.mTimeToNextTrick = 5.0f;
        }
        EntityPathFollower::Reset(params.mPathClass);
        ResetSquadronTime();
    }

    if (mbLandNow)
    {
        mAIEng.ai.mFreeFlyTime = 0.5f;
        Land();
    }
}

void EntityFlyer::SideRollStop()
{
    mSideRoll.x = 0.0f;
    mSideRoll.y = 0.0f;
    mSideRoll.z = 0.0f;
    RollStop();
}

void EntityFlyer::SideRollUpdate(float fDeltaTime)
{
    if (mState != FLYING && mState != CRASHING && mState != CRASHED)
    {
        SideRollStop();
        return;
    }
    if ((mSideRoll.x != 0.0f || mSideRoll.y != 0.0f) && mRoll == mRollTarget &&
        0.8f > fabsf(mBankRollAngleDelta))
    {
        mSideRoll.x = 0.0f;
        mSideRoll.y = 0.0f;
        mSideRoll.z = 0.0f;
    }
}

void EntityFlyer::RollUpdate(float fDeltaTime)
{
    if (mState == CRASHING)
    {
        if (mRollTarget > 0.0f && PblMath::fTwoPi * 2.0f > mRollTarget)
        {
            mRollTarget = PblMath::fTwoPi * 2.0f;
        }
        else if (0.0f > mRollTarget && mRollTarget > PblMath::fTwoPi * -2.0f)
        {
            mRollTarget = PblMath::fTwoPi * -2.0f;
        }
        else if (mRollTarget == 0.0f)
        {
            mRollTarget = ((PblRandom::GetSim().GetInt() & 1) ? 1.0f : -1.0f) * PblMath::fTwoPi * 2.0f;
        }
    }
    else if (mState != FLYING)
    {
        RollStop();
        return;
    }

    float fRollSpeed = mClass->mTrickRollSpeed;
    if (mRoll != mRollTarget)
    {
        mInRoll = true;
        if (mRollTarget >= mRoll)
        {
            mRoll += fRollSpeed * fDeltaTime;
            if (mRoll > 3.1415927f)
            {
                mRoll -= PblMath::fTwoPi;
                mRollTarget -= PblMath::fTwoPi;
                mBankRollAngle -= PblMath::fTwoPi;
            }
            if (!(mRoll >= mRollTarget))
            {
                return;
            }
        }
        else
        {
            mRoll -= fRollSpeed * fDeltaTime;
            if (-3.1415927f > mRoll)
            {
                mRoll += PblMath::fTwoPi;
                mRollTarget += PblMath::fTwoPi;
                mBankRollAngle += PblMath::fTwoPi;
            }
            if (!(mRollTarget >= mRoll))
            {
                return;
            }
        }
        if (0.001f > (float)fabs((double)mRollTarget))
        {
            RollStop();
            return;
        }
        mRoll = mRollTarget;
        return;
    }

    if (0.25f > fabsf(mBankRollAngleDelta))
    {
        float fAbsTarget = fabsf(mRollTarget);
        if (0.001f > fabsf(fAbsTarget - 3.1415927f))
        {
            if (mGetSpeedSpeed > GetFlyerMinSpeed() * 0.9f)
            {
                RollAdd((0.0f > mBankRollAngleDelta ? -1.0f : 1.0f) * 10.210176f);
            }
            else
            {
                RollAdd((0.0f > mBankRollAngleDelta ? -1.0f : 1.0f) * 3.926991f);
            }
            return;
        }
        if (1.5707964f >= fabsf(fAbsTarget))
        {
            mRollTarget = 0.0f;
        }
        else if (mInRoll)
        {
            mInRoll = false;
        }
    }
}

void EntityFlyer::RollStop()
{
    mRoll = 0.0f;
    mRollTarget = 0.0f;
    while (mBankRollAngle > 3.1415927f)
    {
        mBankRollAngle -= PblMath::fTwoPi;
    }
    while (-3.1415927f > mBankRollAngle)
    {
        mBankRollAngle += PblMath::fTwoPi;
    }
    mInRoll = false;
}

extern bool netIsLocalTurn;
extern bool netIsLateTurn;
extern PblVector3 gVectorZero;

void EntityFlyer::FlipUpdate(float fDeltaTime, PblMatrix& rMatrix)
{
    if (mState != FLYING)
    {
        FlipStop();
        return;
    }
    {
        float fFlipSpeed = mClass->mTrickFlipSpeed;
        if (mFlip != mFlipTarget)
        {
            mInFlip = true;
            if (mFlipTarget >= mFlip)
            {
                mFlip += fFlipSpeed * fDeltaTime;
                if (mFlip > 3.1415927f)
                {
                    mFlip -= PblMath::fTwoPi;
                    mFlipTarget -= PblMath::fTwoPi;
                    mBankPitchAngle -= PblMath::fTwoPi;
                }
                if (mFlip >= mFlipTarget)
                {
                    if (0.001f > fabsf(mFlipTarget))
                    {
                        FlipStop();
                        return;
                    }
                    mFlip = mFlipTarget;
                }
            }
            else
            {
                mFlip -= fFlipSpeed * fDeltaTime;
                if (-3.1415927f > mFlip)
                {
                    mFlip += PblMath::fTwoPi;
                    mFlipTarget += PblMath::fTwoPi;
                    mBankPitchAngle += PblMath::fTwoPi;
                }
                if (mFlipTarget >= mFlip)
                {
                    if (0.001f > fabsf(mFlipTarget))
                    {
                        FlipStop();
                        return;
                    }
                    mFlip = mFlipTarget;
                }
            }
            return;
        }

        if (mFlip == -3.1415927f || mFlip == 3.1415927f)
        {
            mInFlip = true;
            rMatrix[0] = -rMatrix[0];
            rMatrix.m[0][3] = 0.0f;
            rMatrix[2] = -rMatrix[2];
            rMatrix.m[2][3] = 0.0f;
            mFlip = 0.0f;
            mFlipTarget = 0.0f;
            mBankPitchAngle += 3.1415927f;
            while (mBankPitchAngle > 3.1415927f)
            {
                mBankPitchAngle -= PblMath::fTwoPi;
            }
            if (0.0f > mRollTarget)
            {
                mBankRollAngle = -(mBankRollAngle + 3.1415927f);
                mRoll = -(mRoll + 3.1415927f);
                mRollTarget = -(mRollTarget + 3.1415927f);
            }
            else
            {
                mBankRollAngle = -(mBankRollAngle - 3.1415927f);
                mRoll = -(mRoll - 3.1415927f);
                mRollTarget = -(mRollTarget - 3.1415927f);
            }
        }
        else if (mInFlip && 0.01f > fabsf(mBankPitchAngleDelta))
        {
            mInFlip = false;
        }
    }
}

void EntityFlyer::FlipStop()
{
    mFlip = 0.0f;
    mFlipTarget = 0.0f;
    while (mBankPitchAngle > 3.1415927f)
    {
        mBankPitchAngle -= PblMath::fTwoPi;
    }
    while (-3.1415927f > mBankPitchAngle)
    {
        mBankPitchAngle += PblMath::fTwoPi;
    }
    mInFlip = false;
}

int EntityFlyer::GetFirstPersonIndex()
{
    if (mPlayerId < 0)
    {
        return -1;
    }
    if (!mTracker || !mTracker->IsFirstPersonView())
    {
        return -1;
    }
    if (!NetGame::IsEnabled() || NetGame::IsClient() ||
        (NetGame::IsHost() && NetGame::IsOneWorld() && !NetGame::IsDedicated()))
    {
        return NetGame::GetJoystickIndex(mPlayerId);
    }
    return -1;
}

int EntityFlyer::GetJoystickIndex()
{
    if (mPlayerId < 0)
    {
        return -1;
    }
    if (!NetGame::IsEnabled() || NetGame::IsClient() ||
        (NetGame::IsHost() && NetGame::IsOneWorld() && !NetGame::IsDedicated()))
    {
        return NetGame::GetJoystickIndex(mPlayerId);
    }
    return -1;
}

bool EntityFlyer::PostCollisionUpdate(float fDeltaTime)
{
    S4P_SCOPE(s4p_postflyer, PF_POSTFLYER);
    if (NetGame::IsSkipped(this, fDeltaTime))
    {
        return true;
    }

    PblVector3 vPos = mMatrix.GetTranslation();
    float fWaterHeight;
    if (RedWater::GetWaterHeight(vPos, fWaterHeight) && fWaterHeight > vPos.y)
    {
        vPos.y = fWaterHeight;
        SetPosition(vPos);
        float fApproach = mVelocity.y;
        if (0.0f > fApproach)
        {
            float fUp = mMatrix.m[1][1];
            float fFront = mMatrix.m[2][1];
            float fThreshold = mClass->mCollisionThreshold[1] * fUp + mClass->mCollisionThreshold[0] +
                               mClass->mCollisionThreshold[2] * fFront;
            if (mState != LANDING)
            {
                FoleyFXCollider::CollisionCallback(COLL_WATER, 0, &GetPosition());
                PlayImpactEffects(&mMatrix.GetTranslation(), &mVelocity);
                VehicleEngine::Collision(mClass, PblVector3(&mMatrix.GetTranslation()), PblVector3(&mVelocity));

                GetControllableList();
            }

            if (-fThreshold > fApproach)
            {
                float fExcess = fThreshold + fApproach;
                float fDamage = (mClass->mCollisionScale[1] * fUp + mClass->mCollisionScale[0] +
                                 mClass->mCollisionScale[2] * fFront) *
                                fExcess * fExcess;
                if (fDamage > 0.0f)
                {
                    Damageable::ApplyDamage(DamageDesc(DamageOwner(0, 0, 0, 0, 0, 1.0f), fDamage), 0xffffffff);
                }
            }

            if (!IsAlive() || mState == CRASHING)
            {
                mState = CRASHED;
                GetControllableList();
                InstantDeath(DamageOwner(0, 0, 0, 0, 0, 1.0f), false);
            }
            else
            {
                mVelocity -= gVectorUnitY * fApproach;
                float fBounce = fApproach * -1.125f;
                float fDrag = Min(fBounce * 0.25f / Length(mVelocity), 1.0f);
                mVelocity -= mVelocity * fDrag;
                mVelocity += (fBounce + fApproach) * gVectorUnitY;

                if (mState != LANDING)
                {
                    float fSplash = Min(Length(mVelocity) / 40.0f + 0.01f, 1.0f);
                    if (fSplash > 0.0f)
                    {
                        float fBlend = fSplash * 0.3f;
                        const PblVector3& vNose = mMatrix.GetZAxis();
                        PblVector3 vDir = vNose * (1.0f - fBlend) + fBlend * gVectorUnitY;
                        if (mVelocity.x != 0.0f || mVelocity.y != 0.0f || mVelocity.z != 0.0f)
                        {
                            PblVector3 vHeading = Normalize(mVelocity);
                            vDir = vDir + vHeading * 0.3f;
                        }
                        mMatrix = DirectionMatrix(vDir, mMatrix.GetYAxis(), mMatrix.GetTranslation());
                        mSetSpeed = DotProduct(mVelocity, mMatrix.GetZAxis());
                        mSetStrafe = DotProduct(mVelocity, mMatrix.GetXAxis());
                        mSetStrafeVertical = DotProduct(mVelocity, mMatrix.GetYAxis());

                        CameraManager* pManager = CameraManager::sInstance;
                        if (pManager->GetChaseCameraTarget(0) &&
                            pManager->GetChaseCameraTarget(0)->GetGameObject() == this)
                        {
                            CameraManager::sInstance->ApplyShake(fSplash * 0.8f, fSplash * 0.7f);
                            if (fSplash > 0.5f)
                            {
                                CameraManager::sInstance->mChaseCamera[0]->mTimer = 0.1f;
                            }
                        }
                    }
                }
            }
        }
        if (mState == LANDING)
        {
            mState = TAKEOFF;
        }
    }

    PblMatrix mUnbank;
    mUnbank.SetRotateZ(-mBankRollAngle);
    mUnbank.RotateX(-mBankPitchAngle);
    PblMatrix mBody = mUnbank * mMatrix;
    mEyeDir = mBody.GetZAxis();
    mEyePoint = mClass->mCameraSettings.CalcEyePoint(mMatrix);

    if (IsPlayer() && mTracker)
    {
        if (mTargetInfo.mIsAiming || mTracker->IsFirstPersonView())
        {
            mTargetInfo.mAimStart = mEyePoint;
        }
        else
        {

            PblQuaternion targetRot(DirectionMatrix(-mEyeDir, mMatrix.GetYAxis(), gVectorZero));
            PblQuaternion tiltRot(gVectorUnitX, -mClass->mCameraSettings.GetCameraTiltValue());
            PblMatrix mCamera(targetRot * tiltRot, gVectorZero);

            mTargetInfo.mAimStart = mClass->mCameraSettings.CalcCameraPoint(mMatrix, mCamera);
            float fAlong = DotProduct(mEyeDir, mEyePoint - mTargetInfo.mAimStart);
            mTargetInfo.mAimStart += mEyeDir * fAlong;
        }
        const GameObject* pIgnore = this;
        CollisionObject* pHit;
        float fDist =
            CollisionManager::RayHit(mTargetInfo.mAimStart, mEyeDir, 1024.0f, pHit, 0, &pIgnore, 1, 0x9a, true) *
            1024.0f;
        mTargetInfo.mAimPoint = mTargetInfo.mAimStart + mEyeDir * fDist;
    }
    else
    {
        mTargetInfo.mAimStart = mEyePoint;
        int iIndex = mWeaponIndex[0];
        if (iIndex >= 0 && mWeapon[iIndex] && mWeapon[iIndex]->mTarget)
        {

            const GameObject* pTarget = mWeapon[iIndex]->mTarget;
            PblVector3 vTarget = pTarget->GetTargetPoint(mEyePoint, mEyeDir, -1);
            float fBubble = 0.0f;
            if (pTarget->GetControllable() && pTarget->GetControllable()->mCtrl)
            {
                fBubble = pTarget->GetControllable()->mCtrl->mTargetBubbleSize_Cached;
            }
            float fLead = pTarget->IsRtti(EntityFlyer::rttiHashEntityFlyer) ? fBubble * 0.6f : 0.0f;
            mTargetInfo.mAimPoint = vTarget + fLead * (mCtrl ? mCtrl->mTargetBubbleOffset : gVectorZero);
        }
        else
        {
            mTargetInfo.mAimPoint = mEyePoint + mEyeDir * 1024.0f;
        }
    }

    if (!mClass->IsGuidedMissile())
    {
        mClass->UpdatePilotAnimation(mPilot, &mPose, mMatrix, mVelocity, fDeltaTime, -1.0f, -1.0f, -1.0f);
    }

    if (Smooth(fDeltaTime))
    {
        const PblVector3& vCenter = GetCollisionCenter();
        const PblVector3& vPosition = GetPosition();
        const PblVector3& vSmoothed = GetSmoothedMatrix().GetTranslation();
        SetRenderPos(vSmoothed + vCenter - vPosition);
    }

    if (!netFrameLock && NetGame::IsEnabled())
    {
        bool bFeed = true;
        if (!(NetGame::OnClient() && netIsLocalTurn))
        {
            if (!NetGame::IsHost() || !NetGame::IsOneWorld() || netIsLateTurn)
            {
                bFeed = false;
            }
            else if (mNetUniqueId >= 0)
            {
                SetNetUniqueId(NetGame::GetHostWorldUniqueId(mNetUniqueId, this));
            }
        }
        if (bFeed)
        {
            gameObjectInterpolator.SetNext(mNetUniqueId, &GetSmoothedMatrix());
        }
    }

    if (mPilot && mPilot->GetGameObject()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        EntitySoldier* pSoldier = (EntitySoldier*)mPilot->GetGameObject();
        PblMatrix localSoldierMat = pSoldier->GetMatrix() * GetMatrix().GetInverseFast();
        PblMatrix vehSmoothMat = GetSmoothedMatrix();
        PblMatrix smoothedSoldierMat = localSoldierMat * vehSmoothMat;
        pSoldier->SetRenderPos(smoothedSoldierMat.GetTranslation());
    }
    return true;
}

bool EntityFlyer::ApplyDamage(const DamageDesc& damage, const PblVector3& vDir, const PblVector3& vPos,
                              int iBodyPart, unsigned int uFlags)
{
    if (NetGame::IsPreGame())
    {
        return true;
    }
    if (mPlayerId < 0)
    {

        if (!mbQueuePoint && !mbGoMinSpeed && mProcedurallyAnimated == 0 &&
            mAIEng.ai.mFreeFlyTime <= 0.0001f && PblRandom::GetGlobalFloat() < AIDifficulty::GetFlyerFreeFlyOnDamage() &&
            mClass->mbFlyerVsFlyer)
        {
            if (GetFollowingPath())
            {
                EntityPathFollower::Reset(mClass);
            }
            mAIEng.ai.mFreeFlyTime = 2.0f;
            if (!mInRoll && !mInFlip && mAIEng.ai.mTimeToNextTrick <= 0.0f)
            {
                mAIEng.ai.mTrickTime = PblRandom::GetGlobalFloatRange(2.25f, AIDifficulty::GetFlyerTrickOnDamage());
                mAIEng.ai.mTimeToNextTrick = 10.0f;
            }
        }
    }
    if (mPlayerId >= 0 && (mInRoll || mInFlip))
    {
        return true;
    }
    return Damageable::ApplyDamage(damage, vDir, vPos, iBodyPart, uFlags);
}

void EntityFlyer::TakeOff()
{
    if (mState == LANDED)
    {
        PlayDustEffect();
    }
    if (mState == LANDED || mState == LANDING)
    {
        if (mFollowingPath)
        {
            EntityPathFollower::Reset(mClass);
            float fMid = GetFlyerMidSpeed();
            mCurSpeed = fMid != 0.0f ? GetFlyerMinSpeed() / fMid : 0.0f;
        }
        TurnOnThrustEffects();
        mState = TAKEOFF;
        if (mProcedurallyAnimated == 0)
        {
            mAIEng.ai.mFreeFlyTime = 0.0f;
            mAIEng.ai.mTrickTime = 0.0f;
        }
        RemoveFromCollisionManager();
        AddSoftToCollisionManager();
    }
    GetPosition();
    if (!IsWindingUp() || IsWindingDown())
    {
        WindUp(mClass, mMatrix.GetTranslation(), mVelocity);
    }
}

const EntitySquadronClass* EntityFlyer::GetEntitySquadronClass() const
{
    return mClass;
}

EntityPathFollower::BranchParams EntityFlyer::GetBranchParams()
{
    UnitController* pController = UnitControllerPtr(mCtrl);
    float fBoost = mClass->mBoostFlyerSpeed;
    if (!(fBoost > 0.0f))
    {
        fBoost = GetFlyerMaxSpeed();
    }
    float fLow;
    float fHigh;
    AIDifficulty::GetFlyerSpeedRange(pController, GetFlyerMinSpeed(), GetFlyerMidSpeed(), GetFlyerMaxSpeed(), fBoost, fLow,
                             fHigh);
    float fBase = (mCharacter && mCharacter->mCarriedFlagPtr) ? (fHigh - fLow) * 0.5f + fLow : fLow;

    float fTime = GameLoop::GetMissionTime() + (float)(((unsigned int)this >> 2) & 0xf);
    float fSin = PblMath::Sin(fTime * 1.17f);
    float fWave = PblMath::Cos(fTime * 2.33f) * fSin;
    float fBeat = PblMath::Sin(fTime * 0.43f) * fWave * 0.5f + 0.5f;
    float fSpeed = (fHigh - fBase) * (fBeat * fBeat) + fBase;

    return BranchParams(mClass, mMatrix, mClass->GetModel()->_mModel->_BoundingSphere.GetRadius(), this, fSpeed,
                        FLT_MAX, 0, -1.0f, false, false);
}

namespace SquadCommands
{
void VehicleCommand(GameObject* pObject, Character* pCharacter);
}

bool EntityFlyer::Update(float fDeltaTime)
{
    S4P_SCOPE(s4p_flyer, PF_FLYER);
    if (NetGame::IsSkipped(this, fDeltaTime))
    {
        return true;
    }

    Controllable::Update(fDeltaTime);

    if (mInLandingRegionFlag)
    {
        mInLandingRegionFlag = false;
    }
    else
    {
        mInLandingRegionFactor = 0.0f;
    }
    mFlyerAutoCorrectingToStayInBattlefield = false;

    if (NetGame::IsEnabled() && NetGame::JustEndedPreGame() && !NetGame::IsClient())
    {
        Kill();
        return false;
    }

    mCollisionModel = mState == FLYING ? &mClass->mFlyingCollisionModel : &mClass->mCollisionModel;

    if (mClass->mGuidedMissile && (!mPilot || mEnergyBar.GetEnergy() <= 0.0f || mCrashTimer != 0.0f))
    {
        ExplosionClass* pExplosion;
        if (mClass->mBoostFlyerSpeed > 0.0f && mPilot && mClass->mExplosionCritical &&
            mGetSpeedSpeed >= mClass->mGuidedMissileBoostExplosionSpeedThreshold * mClass->mBoostFlyerSpeed)
        {
            pExplosion = mClass->mExplosionCritical;
        }
        else
        {
            pExplosion = mClass->mExplosionDestruct;
        }

        if (!(NetGame::IsEnabled() && NetGame::IsClient()) && !pExplosion && mCrashTimer == 0.0f)
        {
            Kill();
            return false;
        }
        if (mCrashTimer == 0.0f)
        {
            TurnOffThrustEffects();
            TurnOffContrailEffects();
            DeactivateEngine();
            Deactivate();
            RemoveFromCollisionManager();
            mCrashTimer += fDeltaTime;
            if (pExplosion)
            {
                DamageOwner owner(mCharacter, this, GetTeam(), mClass, 0, 1.0f);
                pExplosion->CreateExplosion(mMatrix.GetTranslation(), owner, true, COLL_UNKNOWN);
            }
            return true;
        }
        mCrashTimer += fDeltaTime;
        if (!(NetGame::IsEnabled() && (netEnabledNext && netClientActive)) &&
            (mCrashTimer > mClass->mGuidedMissileDeathCamPause || !mPilot))
        {
            Kill();
            return false;
        }
        return true;
    }

    if (netIsLocalTurn)
    {
        if (mJustRendered)
        {
            mTotalUpdateDt = fDeltaTime;
            mJustRendered = false;
        }
        else
        {
            mTotalUpdateDt += fDeltaTime;
        }
    }

    if (!(NetGame::IsEnabled() && NetGame::IsClient()) && -5000.0f > mMatrix.GetTranslation().y)
    {
        Kill();
        return false;
    }

    if (mPlayerId >= 0)
    {
        NetGame::IsMouseMode(mPlayerId);
    }

    int iJoystick = GetJoystickIndex();
    bool bTargetHandled = false;
    if (iJoystick >= 0 &&
        (!NetGame::IsEnabled() || ((netEnabledNext && netClientActive) && netIsLocalTurn) ||
         (NetGame::IsHost() && NetGame::IsOneWorld() && netIsLocalTurn)))
    {
        LockOnManager* pManager = LockOnManager::GetByPlayerIndex(iJoystick);
        int iTypes = 0;
        float fLockDist = 2000.0f;
        float fLoseDist = 2500.0f;
        for (int i = 0; i < kNumWeaponChannels; ++i)
        {
            int iIndex = mWeaponIndex[i];
            if (iIndex != -1)
            {
                const WeaponClass* pClass = mWeapon[iIndex]->mClass;
                iTypes = pClass->mTargetTypes;
                fLockDist = pClass->mTargetLockMaxDistance;
                fLoseDist = pClass->mTargetLockMaxDistanceLose;
                break;
            }
        }
        pManager->SetAllowedTypes(iTypes);
        mAllowedLockTypes = iTypes;
        pManager->SetAutoLose(2.0f, true, 0.4f, fLoseDist);
        pManager->SetAutoLoseLocked(10.0f, true, -1.0f, fLoseDist);
        pManager->SetTarget(0.5f, -1.0f, fLockDist, true);
        pManager->SetAuto(true, false);
        pManager->SetNumAttackerTargets(0);
        pManager->SetNumNearestTargets(64);

        if (mControlLockTarget.IsPressed())
        {
            pManager->ForceNewTargetLock(0);
            ToolTipsDisplay::sInstance->CancelTimeoutTip(TTT_FlyerTargetLock, 0);
            bTargetHandled = true;
        }
        else if (mControlLockTarget.Held())
        {
            pManager->RemoveTargetLock();
            ToolTipsDisplay::sInstance->CancelTimeoutTip(TTT_FlyerTargetClear, 0);
            bTargetHandled = true;
        }
    }
    else if (mPlayerId >= 0 && iJoystick < 0 && NetGame::IsEnabled() && !(netEnabledNext && netClientActive))
    {

        int iTypes = 0;
        for (int i = 0; i < kNumWeaponChannels; ++i)
        {
            int iIndex = mWeaponIndex[i];
            if (iIndex != -1)
            {
                iTypes = mWeapon[iIndex]->mClass->mTargetTypes;
                break;
            }
        }
        mAllowedLockTypes = iTypes;
    }

    if (mPlayerId >= 0 && !(NetGame::IsEnabled() && NetGame::IsClient()) && !bTargetHandled)
    {
        GameObject* pTarget = GetTargetLockedObj();
        if (pTarget &&
            !LockOnManager::IsTargetObjectTypeAllowed(pTarget, GetGameObject(), false, mAllowedLockTypes, 0, false))
        {
            pTarget = GetVehicleIfAttached(pTarget);
            if (pTarget &&
                LockOnManager::IsTargetObjectTypeAllowed(pTarget, GetGameObject(), false, mAllowedLockTypes, 0, false))
            {
                SetTargetLockedObj(pTarget);
            }
            else
            {
                SetTargetLockedObj(0);
            }
        }
    }

    RecalculateSpeed();

    if (mState == LANDED)
    {
        if (GetCollisionType() != COLL_RIGID)
        {
            RemoveFromCollisionManager();
            AddRigidToCollisionManager();
        }
    }
    else if (mState == FLYING && GetCollisionType() != COLL_SOFT)
    {
        RemoveFromCollisionManager();
        AddSoftToCollisionManager();
    }

    if (mState == TAKEOFF || mState == FLYING || (mState == CRASHING && IsAlive()))
    {
        int iPilots = 0;
        int iPlayerPilots = 0;
        for (PblList<Controllable>::Itor it(GetControllableList()); it; ++it)
        {
            Controllable* pControllable = it;
            if (pControllable->mPilot)
            {
                ++iPilots;
                if (pControllable->mPilot->mPlayerId >= 0)
                {
                    ++iPlayerPilots;
                }
            }
        }
        bool bNeverCrash = mClass && mClass->mNeverCrashWhenUnpiloted;
        if (mState != CRASHING && !bNeverCrash && (!iPilots || (!mPilot && !iPlayerPilots)))
        {
            SetCurHealth(0.0f, true, 0);
            mState = CRASHING;
            mCrashTimer = 0.5f;
        }
        else if (mState == CRASHING && IsAlive() && iPilots)
        {
            mState = TAKEOFF;
        }
    }

    if (!CameraManager::sInstance->IsChaseMode(iJoystick))
    {
        SpaceDustEffect::Stop(iJoystick);
        if (iJoystick < 0)
        {
            for (int i = 0; i < 2; ++i)
            {
                int iSpectator = NetGame::GetSpectator(NetGame::GetLocalIndex(i));
                if (iSpectator != -1 && iSpectator == mPlayerId)
                {
                    SpaceDustEffect::Start(i);
                }
            }
        }
    }
    else if (mPlayerId >= 0 && mGetSpeedSpeed + 0.0001f >= mClass->mMinFlyerSpeed)
    {
        SpaceDustEffect::Start(iJoystick);
    }

    if (!mInRoll && !mInFlip && mClass->mMaxFlyerSpeed >= mGetSpeedSpeed - 0.0001f)
    {
        float fRestore = mClass->mEnergyAutoRestore;
        if (fRestore >= 0.0f)
        {
            float fMultiplier = mCharacter && mCharacter->mMedalsMgr &&
                                        mCharacter->mMedalsMgr->IsAwardAvailable(MedalsMgr::ENDURANCE)
                                    ? 1.5f
                                    : 1.0f;
            mEnergyBar.AddEnergy(fRestore * fMultiplier * fDeltaTime);
        }
        else
        {
            mEnergyBar.SpendEnergy(-(fRestore * fDeltaTime));
        }
    }

    float fThrust = mControlMove;
    float fRollInput;
    if (mInLandingRegionFactor == 0.0f)
    {
        fRollInput = mControlZoom.IsDown() ? mControlTurn : mControlStrafe;
    }
    else
    {
        fRollInput = 0.0f;
    }
    float fRoll;
    if (0.3f > (float)fabs((double)fRollInput))
    {
        fRoll = 0.0f;
    }
    else
    {
        fRoll = (fRollInput > 0.0f ? fRollInput - 0.3f : fRollInput + 0.3f) / 0.7f;
        if (-1.0f > fRoll)
        {
            fRoll = -1.0f;
        }
        else if (fRoll > 1.0f)
        {
            fRoll = 1.0f;
        }
    }
    float fPitch = mControlPitch;
    float fTurn = mControlZoom.IsDown() ? 0.0f : mControlTurn;
    float fAbsPitch = (float)fabs((double)fPitch);
    float fAbsTurn = (float)fabs((double)fTurn);

    if (GetFollowingPath())
    {
        mBoost = mClass->mBoostFlyerSpeed > 0.0f && mGetSpeedSpeed > mClass->mMaxFlyerSpeed &&
                 mEnergyBar.SpendEnergy(mClass->mEnergyBoostDrain * fDeltaTime);
    }
    else if (!(mClass->mBoostFlyerSpeed > 0.0f))
    {
        mBoost = false;
    }
    else if (mBoost)
    {
        if (mControlSprint.Tapped() || mControlSprint.HeldAndReleased() || 0.2f > fThrust)
        {
            mBoost = false;
        }
        else
        {
            mBoost = mEnergyBar.SpendEnergy(mClass->mEnergyBoostDrain * fDeltaTime);
        }
    }
    else
    {
        mBoost = (mControlThrustFwd.TappedAndPressed() ||
                  ((mControlSprint.Tapped() || mControlSprint.Held()) &&
                   mGetSpeedSpeed >= mClass->mMinFlyerSpeed * 0.3f)) &&
                 fThrust >= 0.2f && mEnergyBar.SpendEnergy(mClass->mEnergyBoostDrain * fDeltaTime);
    }
    if (mPlayerId >= 0 && mBoost)
    {
        ToolTipsDisplay::sInstance->CancelTimeoutTip(TTT_FlyerBoost, 0);
    }

    UpdateContrailEffects();

    if (mInRoll || mInFlip)
    {
        if (mControlCrouch.IsPressed())
        {
            mControlCrouch.ClearUntilPressed();
        }
        if (mControlSpecialMove.IsPressed())
        {
            mControlSpecialMove.ClearUntilPressed();
        }
        mTrickDoubleclick = 0.0f;
        mTrick -= fDeltaTime;
    }
    else if (mClass->mEnergyTrickDrainDoubleTap != 0.0f && mControlSpecialMove.IsPressed())
    {
        mTrick = 1.0f;
        mTrickDoubleclick = 1.0f;
    }
    else if (g_r0FlyTest && mPlayerId >= 0 && mControlCrouch.IsPressed() &&
             mClass->mEnergyTrickDrainSingleTap == 0.0f)
    {
        Stage4Log("R0TRICK press: class has EnergyTrickDrainSingleTap 0");
    }
    else if (mControlCrouch.IsPressed() && mClass->mEnergyTrickDrainSingleTap != 0.0f)
    {
        if (g_r0FlyTest && mPlayerId >= 0 && !(mTrick > 0.0f)) Stage4Log("R0TRICK press");
        mTrick = 1.0f;
        mTrickDoubleclick = mControlCrouch.TappedAndPressed() && mClass->mEnergyTrickDrainDoubleTap != 0.0f;
    }
    else
    {
        mTrick -= fDeltaTime;
    }
    if (-1.0f > mTrick)
    {
        mTrick = -1.0f;
    }

    float fTopSpeed = mClass->mMaxFlyerSpeed > mClass->mBoostFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                       : mClass->mBoostFlyerSpeed;
    float fPitchRate = mClass->mPitchRate;
    float fTurnRate = mClass->mTurnRate;
    float fMinRate = fPitchRate > fTurnRate ? fTurnRate : fPitchRate;
    float fTurnRateNow;
    if (0.7f > fAbsTurn)
    {
        fTurnRateNow = fMinRate;
    }
    else
    {
        float fT = (fAbsTurn - 0.7f) / 0.3f;
        if (0.0f > fT)
        {
            fT = 0.0f;
        }
        else if (fT > 1.0f)
        {
            fT = 1.0f;
        }
        fTurnRateNow = (1.0f - fT) * fMinRate + fTurnRate * fT;
    }
    float fPitchRateNow;
    if (0.7f > fAbsPitch)
    {
        fPitchRateNow = fMinRate;
    }
    else
    {
        float fT = (fAbsPitch - 0.7f) / 0.3f;
        if (0.0f > fT)
        {
            fT = 0.0f;
        }
        else if (fT > 1.0f)
        {
            fT = 1.0f;
        }
        fPitchRateNow = (1.0f - fT) * fMinRate + fPitchRate * fT;
    }

    float fPitchScale;
    float fTurnScale;
    if (mPlayerId >= 0 && !mInRoll && !mInFlip &&
        (mClass->mBoostFlyerSpeed == 0.0f || GetFlyerMaxSpeed() >= mGetSpeedSpeed - 0.0001f))
    {
        fPitchScale = mPitchBuildup > 0.5f
                          ? (mClass->mPitchBuildupMultiplier - 1.0f) * (mPitchBuildup - 0.5f) * 2.0f + 1.0f
                          : 1.0f;
        fTurnScale = mTurnBuildup > 0.5f ? (mClass->mTurnBuildupMultiplier - 1.0f) * (mTurnBuildup - 0.5f) * 2.0f + 1.0f
                                         : 1.0f;
    }
    else if (mClass->mBoostFlyerSpeed != 0.0f && mGetSpeedSpeed > GetFlyerMaxSpeed())
    {
        float fMinScale = IsRtti(CommandFlyer::rttiHashCommandFlyer) ? 0.5f : 0.7f;
        float fT = (mGetSpeedSpeed - GetFlyerMaxSpeed()) / (mClass->mBoostFlyerSpeed - GetFlyerMaxSpeed());
        if (0.0f > fT)
        {
            fT = 0.0f;
        }
        else if (fT > 1.0f)
        {
            fT = 1.0f;
        }
        mPitchBuildup = 0.0f;
        mTurnBuildup = 0.0f;
        fPitchScale = 1.0f - (1.0f - fMinScale) * fT;
        fTurnScale = fPitchScale;
    }
    else
    {
        fPitchScale = 1.0f;
        mPitchBuildup = 0.0f;
        mTurnBuildup = 0.0f;
        fTurnScale = 1.0f;
    }

    if (!mProcedurallyAnimated)
    {
        if (mAIEng.ai.mTimeSinceLastHack > -0.0001f)
        {
            mAIEng.ai.mTimeSinceLastHack += fDeltaTime;
        }
        if (mAIEng.ai.mTimeSinceLastHack > 1.0f)
        {
            mAIEng.ai.mEjectTimer -= (0.04f - mClass->mEjectResist) * 50.0f * fDeltaTime;
        }
        if (0.0001f > mAIEng.ai.mEjectTimer)
        {
            mAIEng.ai.mTimeSinceLastHack = -1.0f;
        }
    }

    Controllable* pControllable = GetControllable();
    if (!mProcedurallyAnimated)
    {
        if (mAIEng.ai.mReactionThinkTime > 0.0f)
        {
            mAIEng.ai.mReactionThinkTime -= fDeltaTime;
        }
        if (mAIEng.ai.mReactionTime > 0.0f)
        {
            mAIEng.ai.mReactionTime -= fDeltaTime;
        }
    }

    if (pControllable && pControllable->mControlFire[0].IsDown())
    {
        EntityFlyer* pFlyer = 0;
        PblHandle<const GameObject> aiTarget = pControllable->mAIReticuleTarget[0];
        if (aiTarget && aiTarget->GetGameObject()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
        {
            pFlyer = (EntityFlyer*)pControllable->mAIReticuleTarget[0]->GetEntity();
        }
        else
        {
            PblHandle<const GameObject> target = pControllable->mReticuleTarget[0];
            if (target && target->GetGameObject()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
            {
                pFlyer = (EntityFlyer*)pControllable->mReticuleTarget[0]->GetEntity();
            }
        }

        if (pFlyer && pFlyer->mPlayerId < 0 &&
            !(pFlyer->mPilotType == PILOT_SELF ||
              (pFlyer->mPilotType == PILOT_VEHICLESELF && pFlyer->mPilot == pFlyer)) &&
            pFlyer->mPilot && pFlyer->mClass->mbFlyerVsFlyer && pFlyer->mFollowingPath && pFlyer->mState == FLYING &&
            pFlyer->IsAlive() && !pFlyer->mInRoll && !pFlyer->mInFlip &&
            !pFlyer->mbQueuePoint && !pFlyer->mbGoMinSpeed && !mProcedurallyAnimated)
        {
            if (0.0001f > mAIEng.ai.mReactionThinkTime)
            {
                mAIEng.ai.mReactionThinkTime = 2.0f;
                if (0.0001f > mAIEng.ai.mReactionTime)
                {
                    mAIEng.ai.mReactionTime = AIDifficulty::GetFlyerReactionTime();
                }
            }
            if (0.0001f >= mAIEng.ai.mReactionTime)
            {
                pFlyer->TargetReact(pControllable);
                mAIEng.ai.mReactionThinkTime = 2.0f;
            }
        }
    }
    if (!mProcedurallyAnimated && mAIEng.ai.mTimeToNextTrick > 0.0f)
    {
        mAIEng.ai.mTimeToNextTrick -= fDeltaTime;
    }

    PblMatrix matrix;
    if (GetFollowingPath())
    {
        UpdatePathFollower(fDeltaTime, matrix);
    }
    if (!GetFollowingPath())
    {
        EntityPathFollower::Reset(mClass);
        PblMatrix mUnbank;
        mUnbank.SetRotateZ(-mBankRollAngle);
        mUnbank.RotateX(-mBankPitchAngle);
        matrix = mUnbank * mMatrix;
        RollUpdate(fDeltaTime);
        FlipUpdate(fDeltaTime, matrix);
        SideRollUpdate(fDeltaTime);

        if (mInFlip)
        {
            fPitch = 0.0f;
            fAbsPitch = 0.0f;
            fTurn = 0.0f;
            fAbsTurn = 0.0f;
            fRoll = 0.0f;
        }
        else if (mSideRoll.x == 0.0f && mSideRoll.y == 0.0f)
        {
            if (fAbsTurn > 0.3f && mAutoLevelingAllowed == 0.0f)
            {
                mAutoLevelingAllowed = 0.01f;
            }
        }
        else
        {
            fRoll = 0.0f;
        }

        if (!mProcedurallyAnimated && mAIEng.ai.mFreeFlyTime > 0.0f)
        {
            if (mAIEng.ai.mTrickTime > 0.0f)
            {
                mAIEng.ai.mTrickTime -= fDeltaTime;
                if (0.0f >= mAIEng.ai.mTrickTime)
                {
                    float fTrick = PblRandom::GetGlobalFloat() * 7.0f;
                    if (0.0f > fTrick)
                    {
                        fTrick = 0.0f;
                    }
                    else if (fTrick > 6.0f)
                    {
                        fTrick = 6.0f;
                    }
                    Trick eTrick = (Trick)(int)fTrick;
                    if (eTrick == SIDE_ROLL)
                    {
                        mSideRoll.x = PblRandom::GetGlobalFloat() - 0.5f;
                        if (mSideRoll.x == 0.0f)
                        {
                            mSideRoll.x = 0.01f;
                        }
                        mSideRoll.y = PblRandom::GetGlobalFloat() - 0.5f;
                        mSideRoll = Normalize(mSideRoll);
                    }
                    DoTrick(eTrick);
                }
            }
            mAIEng.ai.mFreeFlyTime -= fDeltaTime;
        }
    }

    if (!IsAlive())
    {
        if (mState == CRASHED || mState == LANDED)
        {

            if (!(NetGame::IsEnabled() && NetGame::IsClient()) && mDamageOwner.mCharacter)
            {
                AwardVehicleKillPoints(mClass->GetVehicleType(), GetPilot() == 0);
            }
            if (!(NetGame::IsEnabled() && NetGame::IsClient()))
            {
                CreateChunkCluster(1.0f);
                Kill();
                if (mClass->mExplosionDestruct)
                {
                    DamageOwner owner(mCharacter, this, GetTeam(), mClass, 0, 1.0f);
                    mClass->mExplosionDestruct->CreateExplosion(mMatrix.GetTranslation(), owner, false, COLL_UNKNOWN);
                }
                return false;
            }
        }
        else if (mState != CRASHING)
        {

            if (mClass->mExplosionCritical)
            {
                DamageOwner owner(mCharacter, this, GetTeam(), mClass, 0, 1.0f);
                mClass->mExplosionCritical->CreateExplosion(mMatrix.GetTranslation(), owner, true, COLL_UNKNOWN);
            }
            SetCurHealth(0.0f, true, 0);
            mState = CRASHING;
            if (mClass->GetNumChunks() > 0)
            {
                mCrashTimer = PblRandom::GetSim().GetFloat() * 2.0f + 0.2f;
            }
            else
            {
                mCrashTimer = 600.0f;
            }
        }
    }

    UpdateStatus(fDeltaTime);
    TriggerDisabledEffect();
    if (mState != LANDED && !IsOn())
    {
        TurnOn(mClass, mMatrix.GetTranslation(), mVelocity, mMaxHealth != 0.0f ? mCurHealth / mMaxHealth : 0.0f);
    }

    if (!(mPilotType == PILOT_SELF || (mPilotType == PILOT_VEHICLESELF && mPilot == this)) && mPilot)
    {
        Controllable* pPilot = mPilot;
        if (mControlView.IsPressed() && netIsLocalTurn && !IsForcedThirdPerson() && !IsForcedFirstPerson() &&
            mClass->mForceMode != 1 && mClass->mForceMode != 2 && mTracker)
        {
            SwitchControlView(mPlayerId);
        }
        if (!(NetGame::IsEnabled() && NetGame::IsClient()))
        {
            if ((mState == LANDED || mClass->mGuidedMissile) && (mControlUse.IsPressed() || IsDisabled()))
            {
                SpaceDustEffect::Stop(GetJoystickIndex());
                if (IsRemoteVehicle() || mClass->mGuidedMissile)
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
            else if (GetControllableList().GetCount() > 1 && mControlSwitch[0] != 0.0f)
            {
                pPilot->CyclePosition(mControlSwitch[0] > 0.0f);
            }
        }
    }

    if (mState == LANDED && mControlSquadCommand.IsPressed())
    {
        SquadCommands::VehicleCommand(this, mCharacter);
    }

    if (IsAlive() && mPlayerId >= 0)
    {
        if (mState == LANDED)
        {
            ToolTipsDisplay::sInstance->ShowTip(TTT_AfterBoardFlyer, 0);
        }
        if (mState == FLYING)
        {
            ToolTipsDisplay::sInstance->ShowTip(TTT_FlyerControls, 0);
            ToolTipsDisplay::sInstance->ShowTip(TTT_FlyerFirePrim, 0);
            ToolTipsDisplay::sInstance->ShowTip(TTT_FlyerFireSec, 0);
            ToolTipsDisplay::sInstance->ShowTip(TTT_FlyerStunt, 0);
            ToolTipsDisplay::sInstance->ShowTip(TTT_FlyerBoost, 0);
            ToolTipsDisplay::sInstance->ShowTip(TTT_FlyerTargetLock, 0);
            ToolTipsDisplay::sInstance->ShowTip(TTT_FlyerTargetClear, 0);
            if (mControlFire[0].IsPressed())
            {
                ToolTipsDisplay::sInstance->CancelTimeoutTip(TTT_FlyerFirePrim, 0);
            }
            if (mControlFire[1].IsPressed())
            {
                ToolTipsDisplay::sInstance->CancelTimeoutTip(TTT_FlyerFireSec, 0);
            }
            if (!mInLandingRegionFlag_ToolTip && mInLandingRegionFactor > 0.0f)
            {
                ToolTipsDisplay::sInstance->ShowTip(TTT_FlyerLandingZone, 0);
            }
            mInLandingRegionFlag_ToolTip = mInLandingRegionFactor > 0.0f;
        }
    }

    if (GetControllableList().GetCount() == 1)
    {
        for (int iChannel = 0; iChannel < kNumWeaponChannels; ++iChannel)
        {
            int iIndex = mWeaponIndex[iChannel];
            if (iIndex < 0 || mControlSwitch[iChannel] == 0.0f)
            {
                continue;
            }

            int iNew = iIndex;
            do
            {
                if (0.0f > mControlSwitch[iChannel])
                {
                    if (--iNew < 0)
                    {
                        iNew = mClass->mWeaponCount - 1;
                    }
                }
                else
                {
                    if (++iNew > mClass->mWeaponCount - 1)
                    {
                        iNew = 0;
                    }
                }
            } while (iNew != mWeaponIndex[iChannel] && mClass->mWeaponChannel[iNew] != iChannel);

            if (iNew != iIndex)
            {
                mWeapon[iIndex]->Deselect(iChannel, false);
                mWeaponIndex[iChannel] = iNew;
                mWeapon[iNew]->Select(iChannel, false);
                mTargetInfo.mIsAiming = false;
            }
            else if (GetJoystickIndex() >= 0)
            {
                WeaponClass::sWeaponChangeUnableSound.Play(&mMatrix.GetTranslation(), 0, false, true);
            }
        }
    }

    if (mPlayerId >= 0)
    {
        int iIndex = mWeaponIndex[0];
        if (iIndex >= 0 && mWeapon[iIndex] && mWeapon[iIndex]->mClass->mZoomMax > 1.0f && mControlZoom.Tapped())
        {
            mTargetInfo.mIsAiming = mWeapon[iIndex]->CycleZoom(mTargetInfo.mIsAiming);
        }
    }

    float fGroundDist = FLT_MAX;
    PblVector3 vNormal = gVectorUnitY;
    switch (mState)
    {
    case LANDED:
        mFlightRatio = 0.0f;
        if (mControlJump.IsPressed())
        {
            TakeOff();
            ToolTipsDisplay::sInstance->CancelTimeoutTip(TTT_AfterBoardFlyer, 0);
        }
        break;

    case TAKEOFF:
        if (mControlJump.IsPressed() && mFlightRatio > 0.75f)
        {

            GetPosition();
            mState = LANDING;
            WindDown(mClass, mMatrix.GetTranslation(), mVelocity);
        }
        else
        {
            PblVector3 vDown(0.0f, -1.0f, 0.0f);
            CollisionObject* pHit = 0;
            const GameObject* pIgnore = this;
            float fDist = CollisionManager::RayHit(mMatrix.GetTranslation(), vDown, 1024.0f, pHit, &vNormal, &pIgnore,
                                                   1, 400, false) *
                          1024.0f;
            mLastAltitude = fDist;
            fGroundDist = fDist;
            if (fDist > mClass->mTakeoffHeight + mLandedHeight)
            {
                mFlightRatio += fDeltaTime / mClass->mTakeoffTime;
                if (mFlightRatio >= 1.0f)
                {
                    mFlightRatio = 1.0f;
                    mWorldRoll = 0.0f;
                    mState = FLYING;
                }
            }
        }
        break;

    case FLYING:
        mFlightRatio = 1.0f;
        if (mControlJump.IsPressed() && !mClass->mGuidedMissile &&
            (mInLandingRegionFactor > 0.99f || !TriggerRegionManager::sInstance->mLandingRegionsExist))
        {
            GetPosition();
            mState = LANDING;
            mLastAltitude = FLT_MAX;
            WindDown(mClass, mMatrix.GetTranslation(), mVelocity);
            ToolTipsDisplay::sInstance->CancelTimeoutTip(TTT_FlyerLandingZone, 0);
        }
        break;

    case LANDING:
        if (mControlJump.IsPressed() && 0.05f > mFlightRatio)
        {
            mState = TAKEOFF;
        }
        else
        {
            mFlightRatio -= fDeltaTime / mClass->mLandingTime;
            if (0.0f > mFlightRatio)
            {
                mFlightRatio = 0.0f;
            }

            const PblVector3& vCenter = GetCollisionCenter();
            PblVector3 vDown(0.0f, -1.0f, 0.0f);
            CollisionObject* pHit = 0;
            const GameObject* pIgnore = this;
            float fCenterY = vCenter.y;
            float fBodyY = matrix.m[3][1];
            float fDist = CollisionManager::RayHit(vCenter, vDown, 1024.0f, pHit, &vNormal, &pIgnore, 1, 400, false) *
                              1024.0f -
                          (fCenterY - fBodyY);
            fGroundDist = fDist;
            if (mLandedHeight + GetCollisionRadius() >= fDist && mLastAltitude > mLandedHeight + GetCollisionRadius())
            {
                PlayDustEffect();
            }
            if (netIsLocalTurn)
            {
                mLastAltitude = fDist;
            }
            if (mLandedHeight > fDist &&
                matrix.m[1][1] * vNormal.y + matrix.m[1][0] * vNormal.x + matrix.m[1][2] * vNormal.z > 0.9375f)
            {

                bool bDeny = false;
                if (pHit)
                {
                    bDeny = pHit->GetCollisionType() == COLL_WATER;
                    if (pHit->mCollisionModel)
                    {
                        bDeny |= pHit->mCollisionModel->mDenyFlyerLand;
                    }
                }
                if (bDeny)
                {
                    mState = TAKEOFF;
                }
                else
                {
                    mState = LANDED;
                    SendLandedEvent();
                    TurnOffThrustEffects();
                    AIUtil::TellAIToExit(this);
                }
            }
        }
        break;

    case CRASHING:
        mFlightRatio -= fDeltaTime * 0.2f;
        if (0.0f > mFlightRatio)
        {
            mFlightRatio = 0.0f;
        }
        break;
    }

    float fAcceleration =
        mClass->mBoostFlyerSpeed > 0.0f && (mBoost || mGetSpeedSpeed > GetFlyerMaxSpeed()) ? mClass->mBoostAcceleration
                                                                                           : mClass->mAcceleration;
    float fAccelStep = fAcceleration * fDeltaTime;
    if (!GetFollowingPath())
    {
        if (mBoost && mClass->mBoostFlyerSpeed != 0.0f)
        {
            mSetSpeed = mClass->mBoostFlyerSpeed;
        }
        else
        {
            if (0.0f > fThrust)
            {
                mSetSpeed = GetFlyerMidSpeed() - (GetFlyerMinSpeed() - GetFlyerMidSpeed()) * fThrust;
            }
            else
            {
                mSetSpeed = (GetFlyerMaxSpeed() - GetFlyerMidSpeed()) * fThrust + GetFlyerMidSpeed();
            }
            float fSpeed = mSetSpeed;
            float fMin = GetFlyerMinSpeed();
            float fMax = GetFlyerMaxSpeed();
            mSetSpeed = Clamp(fSpeed, fMin, fMax);
        }
        float fDecel = mInLandingRegionFactor != 0.0f ? 3.0f : 1.0f;
        float fSetSpeed = mSetSpeed;
        float fLow = mGetSpeedSpeed - fDecel * fAccelStep;
        float fHigh = mGetSpeedSpeed + fAccelStep;
        mSetSpeed = Clamp(fSetSpeed, fLow, fHigh);

        float fStepX = mSideRoll.x == 0.0f ? 0.033333335f : 1.0f;
        float fStepY = mSideRoll.y == 0.0f ? 0.033333335f : 1.0f;
        float fStrafe = mClass->mStrafeSpeed * 0.0f + mSideRoll.x * mClass->mTrickSideRollStrafeSpeed;
        fLow = mSetStrafe - mClass->mAcceleration * fStepX;
        fHigh = mClass->mAcceleration * fStepX + mSetStrafe;
        mSetStrafe = Clamp(fStrafe, fLow, fHigh);
        float fStrafeVertical = mSideRoll.y * mClass->mTrickSideRollStrafeSpeed;
        fLow = mSetStrafeVertical - mClass->mAcceleration * fStepY;
        fHigh = mClass->mAcceleration * fStepX + mSetStrafeVertical;
        mSetStrafeVertical = Clamp(fStrafeVertical, fLow, fHigh);
    }

    const PblVector3& vX = matrix.GetXAxis();
    const PblVector3& vY = matrix.GetYAxis();
    const PblVector3& vZ = matrix.GetZAxis();
    switch (mState)
    {
    case LANDED:
        mVelocity = gVectorZero;
        mOmega = gVectorZero;
        mBankPitchAngle = 0.0f;
        mBankPitchAngleDelta = 0.0f;
        mBankRollAngle = 0.0f;
        mBankRollAngleDelta = 0.0f;
        break;

    case TAKEOFF:
    {

        float fHeight = fGroundDist / mClass->mTakeoffHeight;
        if (fHeight >= 1.0f)
        {
            fHeight = 1.0f;
        }
        float fLevel = 1.0f - (1.0f - mFlightRatio) * mClass->mLevelFilterLanding * fDeltaTime;
        if (0.0f > fLevel)
        {
            fLevel = 0.0f;
        }
        mOmega.x = fLevel * mOmega.x;
        mOmega.x = (vZ.y * vNormal.y + vNormal.x * vZ.x + vNormal.z * vZ.z) * (mClass->mLevelFilterLanding * 0.5f) *
                       (1.0f - mFlightRatio) +
                   mOmega.x;
        float fPitchFilter = mClass->mPitchFilter * fDeltaTime;
        if (fPitchFilter > 1.0f)
        {
            fPitchFilter = 1.0f;
        }
        mOmega.x = (-(fPitchRateNow * fPitch * mFlightRatio) - mOmega.x) * fPitchFilter + mOmega.x;
        float fTurnFilter = mClass->mTurnFilter * fDeltaTime;
        if (fTurnFilter > 1.0f)
        {
            fTurnFilter = 1.0f;
        }
        mOmega.y = (-(fTurnRateNow * fTurn * fHeight) - mOmega.y) * fTurnFilter + mOmega.y;
        mOmega.z = -((vX.y * vNormal.y + vNormal.x * vX.x + vNormal.z * vX.z) * mClass->mLevelFilterLanding);

        PblVector3 vDrive = vZ * mSetSpeed - vX * mSetStrafe - vY * mSetStrafeVertical;
        float fClimb = (fHeight * 0.875f + 0.125f) * mClass->mTakeoffSpeed;
        mVelocity = Interpolate(PblVector3(0.0f, fClimb, 0.0f), vDrive, mFlightRatio);

        PblVector3 vLocal = matrix.GetInverseFast().ApplyRotation(mVelocity);

        PblVector3 vSlip = CrossProduct(mOmega, vLocal) / (mClass->mTurnRate * fTopSpeed);
        float fPitchTarget = mClass->mThrustPitchAngle * fThrust * mFlightRatio + vSlip.z * mClass->mBankAngle;
        mBankPitchAngle = (fPitchTarget - mBankPitchAngle) * (mClass->mBankFilter * fDeltaTime) + mBankPitchAngle;
        mBankPitchAngleDelta = fPitchTarget - mBankPitchAngle;
        float fRollTarget = mClass->mStrafeRollAngle * 0.0f * mFlightRatio - vSlip.x * mClass->mBankAngle;
        mBankRollAngle = (fRollTarget - mBankRollAngle) * (mClass->mBankFilter * fDeltaTime) + mBankRollAngle;
        mBankRollAngleDelta = fRollTarget - mBankRollAngle;
        break;
    }

    case FLYING:
    {

        mWorldRoll = mClass->mRollRateAccel * fDeltaTime * (fRoll - mWorldRoll) + mWorldRoll;
        if ((float)fabs((double)mWorldRoll) > 0.0001f)
        {
            PblMatrix mRoll;
            PblMatrix mRolled;
            mRoll.SetRotateZ(mClass->mRollRate * mWorldRoll * fDeltaTime);
            mRolled = mRoll * matrix;
            matrix = mRolled;
            if (fRoll != 0.0f)
            {
                mAutoLevelingAllowed = 0.0f;
            }
        }
        else
        {
            mWorldRoll = 0.0f;
        }
        if (GetFollowingPath())
        {
            break;
        }

        if (mInLandingRegionFactor == 0.0f)
        {

            if (mControlStrafeLeft.DoubleTapped())
            {
                mSideRoll.x = -1.0f;
                mSideRoll.y = 0.0f;
                DoTrick(SIDE_ROLL);
            }
            else if (mControlStrafeRight.DoubleTapped())
            {
                mSideRoll.x = 1.0f;
                mSideRoll.y = 0.0f;
                DoTrick(SIDE_ROLL);
            }
            else if (mControlThrustBack.DoubleTapped())
            {
                DoTrick(FLIP_UP);
            }
            else if (mTrick > 0.0f)
            {
                if (mTrickDoubleclick != 0.0f)
                {
                    if (fAbsPitch > 0.2f || fAbsTurn > 0.2f)
                    {
                        if (fAbsPitch > fAbsTurn)
                        {
                            DoTrick(0.0f > fPitch ? FLIP_DOWN : FLIP_UP);
                        }
                        else
                        {
                            DoTrick(0.0f > fTurn ? FLIP_UP_LEFT : FLIP_UP_RIGHT);
                        }
                    }
                }
                else if (fAbsPitch > 0.2f || fAbsTurn > 0.2f)
                {
                    mSideRoll.x = fTurn;
                    mSideRoll.y = -fPitch;
                    mSideRoll = Normalize(mSideRoll);
                    DoTrick(SIDE_ROLL);
                }
            }

            if (mTrick > -0.2f)
            {
                if (fAbsPitch > (float)fabs((double)mPitchControllerPrevUpdate))
                {
                    fPitch = mPitchControllerPrevUpdate;
                    fAbsPitch = (float)fabs((double)fPitch);
                }
                if (fAbsTurn > (float)fabs((double)mTurnControllerPrevUpdate))
                {
                    fTurn = mTurnControllerPrevUpdate;
                    fAbsTurn = (float)fabs((double)fTurn);
                }
            }
        }

        if (mPlayerId >= 0 || !mCtrl)
        {
            float fY = mMatrix.GetTranslation().y;
            float fMinY = AIUtil::gMinPlayerFlyHeight;
            float fMaxY = AIUtil::gMaxPlayerFlyHeight;
            if (fMinY > fY || fY > fMaxY)
            {
                mFlyerAutoCorrectingToStayInBattlefield = true;
            }
            float fT = 1.0f;
            PblVector3 vUp = gVectorUnitY;
            if (0.0f > mVelocity.y)
            {
                fT = (fMinY - fY) * 0.5f / mVelocity.y;
                if (0.0f > fT)
                {
                    fT = 0.0f;
                }
                else if (fT > 1.0f)
                {
                    fT = 1.0f;
                }
            }
            else if (mVelocity.y > 0.0f)
            {
                float fTime = (fMaxY - fY) * 0.5f / mVelocity.y;
                if (0.0f > fTime)
                {
                    fT = 0.0f;
                }
                else if (!(fTime > 1.0f))
                {
                    fT = fTime;
                }
                vUp = -gVectorUnitY;
            }
            if (1.0f > fT)
            {
                float fDot = DotProduct(vZ, vUp);
                if (DotProduct(mVelocity, vZ) * fDot <= 0.0f)
                {
                    if (DotProduct(vY, vUp) > 0.0f)
                    {
                        fDot = -fDot;
                    }
                    float fCorrect = fDot / (mClass->mPitchRate * fDeltaTime);
                    if (-1.0f > fCorrect)
                    {
                        fCorrect = -1.0f;
                    }
                    else if (fCorrect > 1.0f)
                    {
                        fCorrect = 1.0f;
                    }
                    fPitch = (fPitch - fCorrect) * (fT * fT) + fCorrect;
                    fAbsPitch = (float)fabs((double)fPitch);
                }
            }
        }

        float fPitchCommand = -(fPitchRateNow * fPitch * fPitchScale);
        float fPitchFilter = (mOmega.x >= 0.0f && fPitchCommand >= mOmega.x) ||
                                     (mOmega.x <= 0.0f && fPitchCommand <= mOmega.x)
                                 ? mClass->mPitchFilter
                                 : mClass->mPitchFilterDecel;
        float fTurnCommand = -(fTurnRateNow * fTurn * fTurnScale);
        float fTurnFilter = (mOmega.y > 0.0f && fTurnCommand > mOmega.y) || (mOmega.y < 0.0f && fTurnCommand < mOmega.y)
                                ? mClass->mTurnFilter
                                : mClass->mTurnFilterDecel;
        float fOmegaX = mOmega.x;
        if (fPitchCommand > fOmegaX)
        {
            fOmegaX += fPitchFilter * fDeltaTime;
            if (fOmegaX > fPitchCommand)
            {
                fOmegaX = fPitchCommand;
            }
        }
        else if (fOmegaX > fPitchCommand)
        {
            fOmegaX -= fPitchFilter * fDeltaTime;
            if (fPitchCommand > fOmegaX)
            {
                fOmegaX = fPitchCommand;
            }
        }
        float fOmegaY = mOmega.y;
        if (fTurnCommand > fOmegaY)
        {
            fOmegaY += fTurnFilter * fDeltaTime;
            if (fOmegaY > fTurnCommand)
            {
                fOmegaY = fTurnCommand;
            }
        }
        else if (fOmegaY > fTurnCommand)
        {
            fOmegaY -= fTurnFilter * fDeltaTime;
            if (fTurnCommand > fOmegaY)
            {
                fOmegaY = fTurnCommand;
            }
        }
        mOmega.x = fOmegaX;
        mOmega.y = fOmegaY;

        if (mInLandingRegionFactor != 0.0f)
        {
            mAutoLevelingAllowed = 15.0f;
        }
        if (mAutoLevelingAllowed != 0.0f && !mInRoll && !mInFlip)
        {
            mAutoLevelingAllowed += fDeltaTime;
            if (mAutoLevelingAllowed > 15.0f)
            {
                mAutoLevelingAllowed = 15.0f;
            }
            if (14.0f > mAutoLevelingAllowed && (fAbsPitch > 0.1f || fAbsTurn > 0.1f))
            {
                mAutoLevelingAllowed = 0.01f;
            }
        }
        if (!mInRoll && !mInFlip && mAutoLevelingAllowed >= 14.0f)
        {
            mWorldRoll = 0.0f;
            mOmega.z = -(mClass->mLevelFilter * vX.y);
        }
        else
        {
            mOmega.z = 0.0f;
        }

        const PblVector3& vForward = mMatrix.GetZAxis();
        PblVector3 vDrive = vForward * mSetSpeed - vX * mSetStrafe - vY * mSetStrafeVertical;
        float fMomentum = mClass->mMomentumFilter * fDeltaTime;
        if (fMomentum >= 0.0f)
        {
            if (fMomentum > 1.0f)
            {
                fMomentum = 1.0f;
            }
        }
        else
        {
            fMomentum = 0.0f;
        }
        mVelocity = mVelocity * (1.0f - fMomentum) + vDrive * fMomentum;
        float fSpeed = mSetSpeed;
        float fForwardSpeed = mVelocity.y * vForward.y + mVelocity.x * vForward.x + mVelocity.z * vForward.z;
        if (fForwardSpeed > fSpeed || (fSpeed > fForwardSpeed && fForwardSpeed > 0.0f))
        {
            mVelocity *= fSpeed / fForwardSpeed;
        }

        PblVector3 vLocal = matrix.GetInverseFast().ApplyRotation(mVelocity);
        PblVector3 vSlip = CrossProduct(mOmega, vLocal) / fTopSpeed;
        float fPitchTarget = mClass->mThrustPitchAngle * fThrust + mFlip + vSlip.z * mClass->mBankAngle;
        mBankPitchAngle = (fPitchTarget - mBankPitchAngle) * (mClass->mBankFilter * fDeltaTime) + mBankPitchAngle;
        mBankPitchAngleDelta = fPitchTarget - mBankPitchAngle;
        float fRollTarget = mClass->mStrafeRollAngle * 0.0f + mRoll - mClass->mBankAngle * vSlip.x;
        mBankRollAngle = (fRollTarget - mBankRollAngle) * (mClass->mBankFilter * fDeltaTime) + mBankRollAngle;
        mBankRollAngleDelta = fRollTarget - mBankRollAngle;
        break;
    }

    case LANDING:
    {

        float fHeight = fGroundDist / mClass->mTakeoffHeight;
        if (fHeight >= 1.0f)
        {
            fHeight = 1.0f;
        }
        float fLevel = 1.0f - (1.0f - mFlightRatio) * mClass->mLevelFilterLanding * fDeltaTime;
        if (0.0f > fLevel)
        {
            fLevel = 0.0f;
        }
        mOmega.x = fLevel * mOmega.x;
        mOmega.x = (vZ.y * vNormal.y + vNormal.x * vZ.x + vNormal.z * vZ.z) * (mClass->mLevelFilterLanding * 0.5f) *
                       (1.0f - mFlightRatio) +
                   mOmega.x;
        float fPitchFilter = mClass->mPitchFilter * fDeltaTime;
        if (fPitchFilter > 1.0f)
        {
            fPitchFilter = 1.0f;
        }
        mOmega.x = (-(fPitchRateNow * fPitch * mFlightRatio) - mOmega.x) * fPitchFilter + mOmega.x;
        float fTurnFilter = mClass->mTurnFilter * fDeltaTime;
        if (fTurnFilter > 1.0f)
        {
            fTurnFilter = 1.0f;
        }
        mOmega.y = (-(fTurnRateNow * fTurn * fHeight) - mOmega.y) * fTurnFilter + mOmega.y;
        mOmega.z = -((vX.y * vNormal.y + vNormal.x * vX.x + vNormal.z * vX.z) * mClass->mLevelFilterLanding);

        PblVector3 vDrive;
        vDrive.x = mSetSpeed * vZ.x - mSetStrafe * vX.x - mSetStrafeVertical * vY.x;
        vDrive.y = vZ.y * mSetSpeed - vX.y * mSetStrafe - vY.y * mSetStrafeVertical;
        vDrive.z = mSetSpeed * vZ.z - mSetStrafe * vX.z - vY.z * mSetStrafeVertical;
        float fClimb = -((fHeight * 0.875f + 0.125f) * mClass->mLandingSpeed);
        mVelocity = Interpolate(PblVector3(0.0f, fClimb, 0.0f), vDrive, mFlightRatio);

        PblVector3 vLocal = matrix.GetInverseFast().ApplyRotation(mVelocity);

        PblVector3 vSlip = CrossProduct(mOmega, vLocal) / fTopSpeed;
        float fPitchTarget = mClass->mThrustPitchAngle * fThrust * mFlightRatio + vSlip.z * mClass->mBankAngle;
        mBankPitchAngle = (fPitchTarget - mBankPitchAngle) * (mClass->mBankFilter * fDeltaTime) + mBankPitchAngle;
        mBankPitchAngleDelta = fPitchTarget - mBankPitchAngle;
        float fRollTarget = mClass->mStrafeRollAngle * 0.0f * mFlightRatio - vSlip.x * mClass->mBankAngle;
        mBankRollAngle = (fRollTarget - mBankRollAngle) * (mClass->mBankFilter * fDeltaTime) + mBankRollAngle;
        mBankRollAngleDelta = fRollTarget - mBankRollAngle;
        break;
    }

    case CRASHING:
    {

        if (SquaredLengthXZ(mVelocity) > 1.0f)
        {
            PblVector3 vDir;
            D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&mVelocity));
            mOmega.x = -(DotProduct(vY, vDir) * mClass->mLevelFilter * (1.0f - mFlightRatio)) + mOmega.x;
            float fPitchFilter = mClass->mPitchFilter * mFlightRatio * fDeltaTime;
            if (fPitchFilter > 1.0f)
            {
                fPitchFilter = 1.0f;
            }
            mOmega.x = (fPitchRateNow * fPitch * -0.5f - mOmega.x) * fPitchFilter + mOmega.x;
        }
        float fTurnFilter = mClass->mTurnFilter * mFlightRatio * fDeltaTime;
        if (fTurnFilter > 1.0f)
        {
            fTurnFilter = 1.0f;
        }
        mOmega.y = (fTurnRateNow * fTurn * -0.5f - mOmega.y) * fTurnFilter + mOmega.y;
        float fDrift = (mFlightRatio * 0.75f + 0.25f) * mClass->mLevelFilter * fDeltaTime;
        if (fDrift > 1.0f)
        {
            fDrift = 1.0f;
        }
        PblVector3 vDrive;
        vDrive.x = mSetSpeed * vZ.x - mSetStrafe * vX.x - mSetStrafeVertical * vY.x;
        vDrive.y = vZ.y * mSetSpeed - vX.y * mSetStrafe - mSetStrafeVertical * vY.y;
        vDrive.z = mSetSpeed * vZ.z - mSetStrafe * vX.z - mSetStrafeVertical * vY.z;
        mVelocity = Interpolate(mVelocity, vDrive, fDrift);
        mVelocity.y = (1.0f - mFlightRatio) * -9.8f * fDeltaTime + mVelocity.y;

        mOmega += CrossProduct(vZ, mVelocity) * 0.015625f * (1.0f - mFlightRatio) * fDeltaTime;
        mOmega.x = (PblRandom::GetSim().GetFloat() - 0.5f) * 0.25f + vZ.y * 0.0625f + 0.0625f + mOmega.x;
        mOmega.y = (PblRandom::GetSim().GetFloat() - 0.5f) * 0.25f + mOmega.y;
        mOmega.z = (PblRandom::GetSim().GetFloat() - 0.5f) * 0.5f + mOmega.z;

        PblVector3 vLocal = matrix.GetInverseFast().ApplyRotation(mVelocity);
        PblVector3 vSlip = CrossProduct(mOmega, vLocal) / fTopSpeed;
        float fPitchTarget = mClass->mThrustPitchAngle * fThrust * mFlightRatio + mFlip + vSlip.z * mClass->mBankAngle;
        mBankPitchAngle = (fPitchTarget - mBankPitchAngle) * (mClass->mBankFilter * fDeltaTime) + mBankPitchAngle;
        mBankPitchAngleDelta = fPitchTarget - mBankPitchAngle;
        float fRollTarget = mClass->mStrafeRollAngle * 0.0f * mFlightRatio + mRoll - mClass->mBankAngle * vSlip.x;
        mCrashTimer -= fDeltaTime;
        mBankRollAngle = (fRollTarget - mBankRollAngle) * (mClass->mBankFilter * fDeltaTime) + mBankRollAngle;
        mBankRollAngleDelta = fRollTarget - mBankRollAngle;
        if (0.0f > mCrashTimer)
        {
            mState = CRASHED;
        }
        break;
    }
    }

    if (mState != FLYING || mInLandingRegionFactor != 0.0f)
    {
        mControlFire[0].Clear();
        mControlFire[1].Clear();
        for (int i = 0; i < mNumTurrets; ++i)
        {
            if (mTurret[i])
            {
                mTurret[i]->mControlFire[0].Clear();
                mTurret[i]->mControlFire[1].Clear();
            }
        }
    }

    if (!GetFollowingPath())
    {
        PblQuaternion qBody(matrix);
        PblVector3 vPos = matrix.GetTranslation();
        float fSpin = PblMath::Sqrt(SquaredLength(mOmega));
        if (fSpin > 0.0001f)
        {
            qBody = qBody * PblQuaternion(mOmega / fSpin, fSpin * fDeltaTime);
        }
        vPos.x += mVelocity.x * fDeltaTime;
        vPos.y += mVelocity.y * fDeltaTime;
        vPos.z += mVelocity.z * fDeltaTime;
        float fMinY = mPlayerId >= 0 ? AIUtil::gMinPlayerFlyHeight : AIUtil::gMinFlyHeight;
        float fMaxY = mPlayerId >= 0 ? AIUtil::gMaxPlayerFlyHeight : AIUtil::gMaxFlyHeight;
        if (vPos.y > fMaxY + 0.2f)
        {
            vPos.y = fMaxY + 0.2f;
        }
        else if (fMinY - 0.2f > vPos.y)
        {
            vPos.y = fMinY - 0.2f;
        }

        {
            PblMatrix mFrame(qBody, vPos);
            matrix = mFrame;
        }
        PblMatrix mBank;
        mBank.SetRotateX(mBankPitchAngle);
        mBank.RotateZ(mBankRollAngle);
        SetMatrix(mBank * matrix);
    }

    for (int i = 0; i < kMaxThrustEffects; ++i)
    {
        if (!mClass->mThrustEffectName[i])
        {
            break;
        }
        ParticleEmitterObject* pEffect = mThrustEffect[i];
        if (!pEffect)
        {
            continue;
        }
        float fMaxSpeed = mClass->mMaxFlyerSpeed;
        if (fMaxSpeed == 0.0f)
        {
            fMaxSpeed = 1.0f;
        }
        float fMinBase = mClass->mMinFlyerSpeed != 0.0f ? mClass->mMinFlyerSpeed : 0.0f;
        float fMinSpeed = mClass->mMinFlyerSpeed;
        if (fMinSpeed == 0.0f)
        {
            fMinSpeed = 0.0f;
        }
        float fStart = (fMaxSpeed - fMinSpeed) * mClass->mThrustEffectScaleStart[i] + fMinBase;
        float fTop = fMaxSpeed;
        if (mClass->mBoostFlyerSpeed > fTop)
        {
            fTop = mClass->mBoostFlyerSpeed;
        }
        float fT = (mGetSpeedSpeed - fStart) / (fTop - fStart);
        if (0.0f > fT)
        {
            fT = 0.0f;
        }
        pEffect->ScaleSet((mClass->mThrustEffectMaxScale[i] - mClass->mThrustEffectMinScale[i]) * fT +
                          mClass->mThrustEffectMinScale[i]);
    }

    int iFirstPerson = GetFirstPersonIndex();
    if (IsAlive() && iFirstPerson >= 0)
    {
        FirstPerson::Update(iFirstPerson, TYPE_COCKPIT, mClass->mCockpitModelHandle, this, 0);
    }

    if (fDeltaTime > 0.0f)
    {
        float fHealth = mMaxHealth != 0.0f ? mCurHealth / mMaxHealth : 0.0f;
        if (mPilot || mProcedurallyAnimated)
        {
            if (!IsOn())
            {
                TurnOn(mClass, mMatrix.GetTranslation(), mVelocity, fHealth);
            }
        }
        else if (IsOn() && mState == LANDED)
        {
            TurnOff(mClass, mMatrix.GetTranslation(), mVelocity);
        }

        if (mSoundTrick.GetPlaying())
        {
            const GameSound* pSound =
                mSideRoll.x == 0.0f && mSideRoll.y == 0.0f ? &mClass->mSoundFlip : &mClass->mSoundTrick;
            mSoundTrick.Update(pSound, &GetMatrix().GetTranslation(), &GetVelocity());
        }

        if (!IsOn())
        {
            VehicleMusic::Update(mClass, fDeltaTime, false, 0.0f, 0);
        }
        else
        {

            bool bFirstFrame = false;
            const PblVector3* pVelocity;
            if (mProcedurallyAnimated)
            {
                PblVector3& vEngineVelocity = *(PblVector3*)mAIEng.eng.velocity;
                PblVector3& vPrevPos = *reinterpret_cast<PblVector3*>(mAIEng.eng.prevPos.mPosition);
                float& fPrevPosValid = mAIEng.eng.prevPos.mValid;
                if (fPrevPosValid != 0.0f)
                {
                    vEngineVelocity = mMatrix.GetTranslation() - vPrevPos;
                }
                else
                {
                    fPrevPosValid = 1.0f;
                    bFirstFrame = true;
                }
                PblVector3 vDir = NormalizeEst(vEngineVelocity);
                float fClimb = mMatrix.m[1][0] * vDir.x + mMatrix.m[1][1] * vDir.y + mMatrix.m[1][2] * vDir.z;
                if (fClimb > 0.8f)
                {
                    if (!IsOn())
                    {
                        PblVector3 vVel = vEngineVelocity;
                        PblVector3 vPos = mMatrix.GetTranslation();
                        TurnOn(mClass, vPos, vVel, fHealth);
                    }
                }
                else if (-0.8f > fClimb && IsOn() && !IsWindingDown())
                {
                    PblVector3 vVel = vEngineVelocity;
                    PblVector3 vPos = mMatrix.GetTranslation();
                    WindDown(mClass, vPos, vVel);
                }
                vPrevPos.x = mMatrix.GetTranslation().x;
                vPrevPos.y = mMatrix.GetTranslation().y;
                vPrevPos.z = mMatrix.GetTranslation().z;
                pVelocity = &vEngineVelocity;
            }
            else
            {
                pVelocity = &mVelocity;
            }

            float fSpeed = LengthEst(*pVelocity);
            float fTop = mClass->mBoostFlyerSpeed;
            if (!(fTop > 0.0f))
            {
                fTop = GetFlyerMaxSpeed() == 0.0f ? 1.0f : GetFlyerMaxSpeed();
            }
            float fSpeedRatio = fSpeed / fTop;
            if (0.0f > fSpeedRatio)
            {
                fSpeedRatio = 0.0f;
            }
            else if (fSpeedRatio > 1.0f)
            {
                fSpeedRatio = 1.0f;
            }

            if (mProcedurallyAnimated)
            {
                if (0.05f > fSpeed)
                {
                    if (!bFirstFrame && IsOn() && IsWindingDown())
                    {
                        PblVector3 vVel = *pVelocity;
                        PblVector3 vPos = mMatrix.GetTranslation();
                        TurnOff(mClass, vPos, vVel);
                    }
                }
                else if (IsOn() && !IsWindingUp() && !IsWindingDown() && !IsTurningOff())
                {
                    PblVector3 vVel = *pVelocity;
                    PblVector3 vPos = mMatrix.GetTranslation();
                    WindUp(mClass, vPos, vVel);
                }
            }

            float fAccelRatio = (fSpeedRatio - mSpeedPrev) / fDeltaTime;
            if (!mInRoll && !mInFlip)
            {
                if (mTrickEngineValue > 0.0f)
                {
                    float fValue = mTrickEngineValue - fDeltaTime * 0.5f;
                    if (0.0f > fValue)
                    {
                        fValue = 0.0f;
                    }
                    else if (fValue > 1.0f)
                    {
                        fValue = 1.0f;
                    }
                    mTrickEngineValue = fValue;
                }
            }
            else if (0.0f > mTrickEngineValue)
            {
                float fValue = fDeltaTime * 2.0f + mTrickEngineValue;
                if (0.0f > fValue)
                {
                    fValue = 0.0f;
                }
                else if (fValue > 1.0f)
                {
                    fValue = 1.0f;
                }
                mTrickEngineValue = fValue;
            }
            if (fAccelStep == 0.0f)
            {
                fAccelStep = 1.0f;
            }
            fAccelRatio /= fAccelStep;

            Weapon* pWeapon = mWeapon[0];
            PblHandle<const GameObject> target = pWeapon && pWeapon->mTarget ? pWeapon->mTarget : mReticuleTarget[0];
            float fDistance;
            const GameObject* pTarget = target;
            if (pTarget)
            {
                const PblVector3& vTarget = pTarget->GetMatrix().GetTranslation();
                fDistance = PblMath::Length3Est(vTarget.x - mMatrix.GetTranslation().x,
                                                vTarget.y - mMatrix.GetTranslation().y,
                                                vTarget.z - mMatrix.GetTranslation().z);
            }
            else
            {
                fDistance = mClass->mProximityMax;
            }
            mLastDistanceToTarget = (fDistance - mLastDistanceToTarget) * (fDeltaTime * 6.0f) + mLastDistanceToTarget;

            bool bFirstPerson = mTracker && mTracker->IsFirstPersonView();
            bool bCockpit = mPlayerId >= 0 &&
                            (NetGame::GetLocalPlayer(0) == mCharacter || NetGame::GetLocalPlayer(1) == mCharacter);
            float fBoost = mInRoll || mInFlip ? 0.0f : mTurbulance;
            VehicleEngine::Update(mClass, fDeltaTime, mMatrix.GetTranslation(), *pVelocity, fSpeedRatio, fAccelRatio,
                                  fHealth, fBoost, 0.0f, 0.0f, mTrickEngineValue, bCockpit, bFirstPerson,
                                  mLastDistanceToTarget);
            mSpeedPrev = fSpeedRatio;

            int iSide = 0;
            if (mPilot && mPilot->mCharacter)
            {
                iSide = mPilot->mCharacter->GetTeamPtr()->GetSide();
            }
            VehicleMusic::Update(mClass, fDeltaTime, mPilot && mPilot->mPlayerId >= 0 && NetGame::GetNumLocalPlayers() == 1,
                                 fSpeedRatio, iSide);
        }
    }

    if (mObstacle)
    {
        mObstacle->UpdatePosition(GetMatrix(), mClass->mBarrierOX, mClass->mBarrierOZ, GetVelocity());
    }

    mPitchControllerPrevUpdate = fPitch;
    mTurnControllerPrevUpdate = fTurn;
    return true;
}

bool EntityFlyer::CollisionCallback(const CollisionResult* pResult, CollisionObject* pOther,
                                    Restrictor* pRestrictor)
{
    if (mClass->mGuidedMissile)
    {
        mMatrix[3] = mMatrix.GetTranslation() + pResult->mSeparationNormal * pResult->mOverlap;
        mMatrix.m[3][3] = 1.0f;
        if (mEnergyBar.GetEnergy() > 0.0f)
        {
            GameObject* pObject = pOther->GetGameObject();
            if (pObject)
            {
                DamageOwner owner(mCharacter, this, GetTeam(), mClass, 0, 1.0f);
                float fDamage;
                if (mClass->mBoostFlyerSpeed > 0.0f)
                {
                    float fBoost = (mGetSpeedSpeed - mClass->mMaxFlyerSpeed) /
                                   (mClass->mBoostFlyerSpeed - mClass->mMaxFlyerSpeed);
                    if (0.0f > fBoost)
                    {
                        fBoost = 0.0f;
                    }
                    else if (fBoost > 1.0f)
                    {
                        fBoost = 1.0f;
                    }
                    fDamage = (1.0f - fBoost) * mClass->mGuidedMissileDamage +
                              mClass->mGuidedMissileDamageBoost * fBoost;
                }
                else
                {
                    fDamage = mClass->mGuidedMissileDamage;
                }
                DamageDesc damage(owner, fDamage);
                damage.mShieldScale = mClass->mGuidedMissileShieldScale;
                for (int i = 0; i < 8; ++i)
                {
                    damage.mHealthScale[i] = mClass->mGuidedMissileHealthScale[i];
                }
                PblVector3 vDir(-pResult->mSeparationNormal.x, -pResult->mSeparationNormal.y, -pResult->mSeparationNormal.z);
                pObject->ApplyDamage(damage, vDir, pResult->mCollisionPosition, pResult->mReceiverId, 0xffffffff);
            }
            mEnergyBar.SetEnergy(0.0f);
        }
        return true;
    }

    if (mState == LANDING)
    {
        const CollisionModel* pModel = pOther->mCollisionModel;
        if (pModel)
        {
            if (pModel->mDenyFlyerLand)
            {
                mState = TAKEOFF;
            }
            else if (pModel->mDeathOnFlyerLand && pResult->mSeparationNormal.y > 0.6f)
            {
                GameObject* pObject = pOther->GetGameObject();
                if (pObject)
                {
                    pObject->InstantDeath(DamageOwner(mCharacter, this, GetTeam(), 0, 0, 1.0f), true);
                }
            }
        }
    }
    else if (mState == TAKEOFF)
    {
        if (pOther->GetCollisionType() == COLL_SOFT)
        {
            return true;
        }
        if (pOther->GetCollisionType() == COLL_ITEM)
        {
            return true;
        }
        if (pOther->GetGameObject() &&
            pOther->GetGameObject()->IsRtti(EntityPortableTurret::rttiHashEntityPortableTurret))
        {
            pOther->GetGameObject()->InstantDeath(DamageOwner(mCharacter, this, GetTeam(), 0, 0, 1.0f), false);
            return true;
        }
        if (((CollisionObject*)pOther)->GetCollisionType() >= GetCollisionType() && -0.7f > pResult->mSeparationNormal.y)
        {
            mState = LANDING;
        }
    }

    if (mState == LANDED && pOther->GetGameObject() &&
        pOther->GetGameObject()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
    {
        EntityFlyer* pFlyer = (EntityFlyer*)pOther->GetGameObject();
        if (pFlyer->mState != LANDED)
        {
            Damageable::ApplyDamage(DamageDesc(DamageOwner(0, 0, 0, 0, 0, 1.0f), mMaxHealth * 0.2f), 0xffffffff);
        }
        else
        {
            float fDamage = mMaxHealth > pFlyer->mMaxHealth ? mMaxHealth : pFlyer->mMaxHealth;
            Damageable::ApplyDamage(DamageDesc(DamageOwner(0, 0, 0, 0, 0, 1.0f), fDamage), 0xffffffff);
        }
    }
    else if (pOther->GetCollisionType() >= GetCollisionType())
    {
        PblVector3 vRelVel = mVelocity;
        if (pOther->GetGameObject())
        {
            const PblVector3& vOtherVel = pOther->GetGameObject()->GetVelocity();
            vRelVel.x -= vOtherVel.x;
            vRelVel.y -= vOtherVel.y;
            vRelVel.z -= vOtherVel.z;
        }
        float fApproach = pResult->mSeparationNormal.y * vRelVel.y + vRelVel.x * pResult->mSeparationNormal.x + pResult->mSeparationNormal.z * vRelVel.z;
        if (0.0f > fApproach)
        {
            float fUp = mMatrix.m[1][1] * pResult->mSeparationNormal.y + mMatrix.m[1][0] * pResult->mSeparationNormal.x + mMatrix.m[1][2] * pResult->mSeparationNormal.z;
            float fFront = mMatrix.m[2][1] * pResult->mSeparationNormal.y + mMatrix.m[2][0] * pResult->mSeparationNormal.x + mMatrix.m[2][2] * pResult->mSeparationNormal.z;
            float fThreshold = mClass->mCollisionThreshold[1] * fUp + mClass->mCollisionThreshold[0] +
                               mClass->mCollisionThreshold[2] * fFront;
            if (mState != LANDING)
            {
                FoleyFXCollider::CollisionCallback(pOther->GetCollisionType(), pOther, &GetPosition());
                PlayImpactEffects(&mMatrix.GetTranslation(), &mVelocity);
                PblVector3 vVel = mVelocity;
                PblVector3 vEngine = mMatrix.GetTranslation();
                VehicleEngine::Collision(mClass, vEngine, vVel);
                GetControllableList();
            }

            float fExcess = fThreshold + fApproach;
            if (fExcess > 0.0f)
            {
                fExcess = 0.0f;
            }
            float fDamage = (mClass->mCollisionScale[1] * fUp + mClass->mCollisionScale[0] +
                             mClass->mCollisionScale[2] * fFront) *
                            fExcess * fExcess;
            if (pOther->GetGameObject())
            {
                fDamage = pOther->GetGameObject()->GetGameObjectClass()->GetCollisionInflict() * fDamage;
            }
            if (mState == FLYING)
            {
                float fHeadOn = mMatrix.m[2][1] * -pResult->mSeparationNormal.y + -pResult->mSeparationNormal.x * mMatrix.m[2][0] +
                                mMatrix.m[2][2] * -pResult->mSeparationNormal.z;
                if (!(fHeadOn > 0.0f))
                {
                    fHeadOn = 0.0f;
                }
                fDamage = mMaxHealth * 0.5f * fHeadOn + fDamage;
            }

            float fApplied;
            if (!IsRtti(CommandFlyer::rttiHashCommandFlyer) && pOther->GetGameObject() &&
                pOther->GetGameObject()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
            {
                fApplied = mMaxHealth * 0.2f;
            }
            else if (pOther->GetGameObject())
            {
                float fCap = pOther->GetGameObject()->mMaxHealth * 0.5f;
                fApplied = fCap > fDamage ? fDamage : fCap;
            }
            else
            {
                fApplied = fDamage;
            }
            if (fApplied > 0.0f)
            {
                Damageable::ApplyDamage(DamageDesc(DamageOwner(0, 0, 0, 0, 0, 1.0f), fApplied), 0xffffffff);
            }

            if (!IsAlive() || mState == CRASHING)
            {
                mState = CRASHED;
                GetControllableList();
                InstantDeath(DamageOwner(0, 0, 0, 0, 0, 1.0f), false);
            }
            else
            {
                float fBounce = fApproach * -1.4f;
                if (pOther->GetCollisionType() == GetCollisionType())
                {
                    float fInvMass = 1.0f / mMass;
                    fBounce = fInvMass / (1.0f / pOther->mMass + fInvMass) * fBounce;
                }

                mVelocity = vRelVel;
                mVelocity -= pResult->mSeparationNormal * fApproach;
                float fDrag = fBounce * 0.125f /
                              PblMath::Sqrt(mVelocity.x * mVelocity.x + mVelocity.y * mVelocity.y + mVelocity.z * mVelocity.z);
                if (!(1.0f > fDrag))
                {
                    fDrag = 1.0f;
                }
                mVelocity -= mVelocity * fDrag;
                mVelocity += (fBounce + fApproach) * pResult->mSeparationNormal;
                if (pOther->GetGameObject())
                {
                    const PblVector3& vOtherVel = pOther->GetGameObject()->GetVelocity();
                    mVelocity.x += vOtherVel.x;
                    mVelocity.y = vOtherVel.y + mVelocity.y;
                    mVelocity.z = vOtherVel.z + mVelocity.z;
                }

                if (mState == LANDING)
                {
                    if (pResult->mSeparationNormal.y > 0.7f &&
                        mMatrix.m[1][1] * pResult->mSeparationNormal.y + mMatrix.m[1][0] * pResult->mSeparationNormal.x + pResult->mSeparationNormal.z * mMatrix.m[1][2] >
                            0.9375f &&
                        0.0001f > mFlightRatio)
                    {
                        TurnOffThrustEffects();
                        SendLandedEvent();
                        mState = LANDED;
                        AIUtil::TellAIToExit(this);
                    }
                }
                else
                {
                    float fImpact =
                        PblMath::Sqrt(mVelocity.x * mVelocity.x + mVelocity.y * mVelocity.y + mVelocity.z * mVelocity.z) /
                            40.0f +
                        0.01f;
                    if (!(1.0f > fImpact))
                    {
                        fImpact = 1.0f;
                    }
                    if (fImpact > 0.0f)
                    {
                        float fBlend = fImpact * 0.3f;
                        const PblVector3& vNose = mMatrix.GetZAxis();
                        PblVector3 vDir(vNose.x * (1.0f - fBlend) + fBlend * pResult->mSeparationNormal.x,
                                        vNose.y * (1.0f - fBlend) + pResult->mSeparationNormal.y * fBlend,
                                        vNose.z * (1.0f - fBlend) + pResult->mSeparationNormal.z * fBlend);
                        if (mVelocity.x != 0.0f || mVelocity.y != 0.0f || mVelocity.z != 0.0f)
                        {
                            PblVector3 vHeading;
                            D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vHeading), reinterpret_cast<const D3DXVECTOR3*>(&mVelocity));
                            vDir = vDir + vHeading * 0.3f;
                        }
                        mMatrix = DirectionMatrix(vDir, mMatrix.GetYAxis(), mMatrix.GetTranslation());
                        mSetSpeed = DotProduct(mVelocity, mMatrix.GetZAxis());
                        mSetStrafe = DotProduct(mVelocity, mMatrix.GetXAxis());
                        mSetStrafeVertical = DotProduct(mVelocity, mMatrix.GetYAxis());

                        if (CameraManager::sInstance->GetChaseCameraTarget(0) &&
                            CameraManager::sInstance->GetChaseCameraTarget(0)->GetGameObject() == this)
                        {
                            CameraManager::sInstance->ApplyShake(fImpact * 0.8f, fImpact * 0.7f);
                            if (fImpact > 0.5f)
                            {
                                CameraManager::sInstance->mChaseCamera[0]->mTimer = 0.1f;
                            }
                        }
                    }
                }
            }
        }
    }

    bool bResult = CollisionObject::CollisionCallback(pResult, pOther, pRestrictor);
    if (bResult && pRestrictor)
    {
        pRestrictor->AddRestriction(pResult->mSeparationNormal);
        if (mState != LANDING && mState != TAKEOFF && mState != LANDED)
        {
            FoleyFXCollider::CollisionCallback(pOther->GetCollisionType(), pOther, &GetPosition());
            PlayImpactEffects(&mMatrix.GetTranslation(), &mVelocity);
            PblVector3 vVel = mVelocity;
            PblVector3 vEngine = mMatrix.GetTranslation();
            VehicleEngine::Collision(mClass, vEngine, vVel);
        }
    }
    return bResult;
}

float EntityFlyer::GetSoundRadius() const
{
    if (mSoundEngine.GetPlayState() == Snd::SourceTransport::playState_playing && mSoundEngine.mProperties)
    {
        return mClass->mNoiseFactor;
    }
    return 0.0f;
}

void EntityFlyer::InitAsFlying()
{
    mOmega = gVectorZero;
    mControlMove = -1.0f;
    const PblVector3& vNose = mMatrix.GetZAxis();
    float fMin = GetFlyerMinSpeed();
    mVelocity = PblVector3(vNose.x * fMin, vNose.y * fMin, vNose.z * fMin);
    mSetSpeed = GetFlyerMinSpeed();
    mSetStrafe = 0.0f;
    mSetStrafeVertical = 0.0f;
    TurnOnThrustEffects();
    mState = FLYING;
    mWorldRoll = 0.0f;
    mAutoLevelingAllowed = 15.0f;
    mFlightRatio = 1.0f;
    mCrashTimer = 0.0f;
}

void EntityFlyer::TurnOffThrustEffects()
{
    for (int i = 0; i < kMaxThrustEffects; ++i)
    {
        if (!mClass->mThrustEffectName[i])
        {
            return;
        }
        if (mThrustEffect[i])
        {
            mThrustEffect[i]->DeactivateEffect();
            mThrustEffect[i] = 0;
        }
    }
}

void EntityFlyer::SideRoll()
{
    if (0.0f > mSideRoll.x)
    {
        RollAdd(PblMath::fTwoPi * -1.1f);
    }
    else
    {
        RollAdd(PblMath::fTwoPi * 1.1f);
    }
}

void EntityFlyer::RollAdd(float fRoll)
{
    mRollTarget += fRoll;
    mInRoll = true;
}

void EntityFlyer::FlipAdd(float fFlip)
{
    mFlipTarget += fFlip;
    mInFlip = true;
}

void EntityFlyer::DoTrick(Trick eTrick)
{
    if (g_r0FlyTest && mPlayerId >= 0)
        Stage4Log("R0TRICK e=%d single=%.1f double=%.1f inRoll=%d inFlip=%d side=%.2f,%.2f energy=%.1f", (int)eTrick,
                  mClass->mEnergyTrickDrainSingleTap, mClass->mEnergyTrickDrainDoubleTap, (int)mInRoll, (int)mInFlip,
                  mSideRoll.x, mSideRoll.y, mEnergyBar.GetEnergy());
    if (mClass->mEnergyTrickDrainSingleTap == 0.0f)
    {
        return;
    }
    if (mClass->mEnergyTrickDrainDoubleTap == 0.0f)
    {
        eTrick = SIDE_ROLL;
    }
    ToolTipsDisplay::sInstance->CancelTimeoutTip(TTT_FlyerStunt, 0);
    mTrick = 0.0f;
    mControlCrouch.ClearUntilPressed();
    mControlSpecialMove.ClearUntilPressed();
    float fEnergy = eTrick == SIDE_ROLL ? mClass->mEnergyTrickDrainSingleTap : mClass->mEnergyTrickDrainDoubleTap;
    mTrickDoubleclick = 0.0f;
    if (!mInRoll && !mInFlip && mEnergyBar.SpendEnergy(fEnergy))
    {
        mSoundTrick.Stop(true);
        switch (eTrick)
        {
        case SIDE_ROLL:
            SideRoll();
            break;
        case FLIP_UP:
            FlipAdd(-3.1415927f);
            break;
        case FLIP_DOWN:
            FlipAdd(3.1415927f);
            break;
        case FLIP_UP_RIGHT:
            FlipAdd(-3.1415927f);
            if (mGetSpeedSpeed >= (GetFlyerMinSpeed() + GetFlyerMidSpeed()) * 0.5f)
            {
                RollAdd(10.210176f);
            }
            else
            {
                RollAdd(3.926991f);
            }
            break;
        case FLIP_DOWN_RIGHT:
            FlipAdd(3.1415927f);
            if (mGetSpeedSpeed >= (GetFlyerMinSpeed() + GetFlyerMidSpeed()) * 0.5f)
            {
                RollAdd(-10.210176f);
            }
            else
            {
                RollAdd(-3.926991f);
            }
            break;
        case FLIP_UP_LEFT:
            FlipAdd(-3.1415927f);
            if (mGetSpeedSpeed >= (GetFlyerMinSpeed() + GetFlyerMidSpeed()) * 0.5f)
            {
                RollAdd(-10.210176f);
            }
            else
            {
                RollAdd(-3.926991f);
            }
            break;
        case FLIP_DOWN_LEFT:
            FlipAdd(3.1415927f);
            if (mGetSpeedSpeed >= (GetFlyerMinSpeed() + GetFlyerMidSpeed()) * 0.5f)
            {
                RollAdd(10.210176f);
            }
            else
            {
                RollAdd(3.926991f);
            }
            break;
        default:
            break;
        }
        const GameSound* pSound = eTrick == SIDE_ROLL ? &mClass->mSoundTrick : &mClass->mSoundFlip;
        const PblMatrix& mMine = GetMatrix();
        mSoundTrick.Play(pSound, &mMine.GetTranslation(), &GetVelocity(), true);
        mLastTrickPerformed = eTrick;
        if (mCtrl)
        {
            mCtrl->IncreaseTargetBubbleSize(AI::TBI_FLYERTRICK);
        }
        return;
    }
    mTrick = -1.0f;
    mSideRoll.x = 0.0f;
    mSideRoll.y = 0.0f;
    mSideRoll.z = 0.0f;
    if (mPlayerId >= 0)
    {
        ToolTipsDisplay::sInstance->ShowTip(TTT_FlyerNoEnergy, 0);
    }
}

void EntityFlyer::TargetReact(Controllable* pAttacker)
{
    unsigned int uTeam = GetAllegiance();
    if (!pAttacker || !pAttacker->mCharacter || uTeam == (unsigned int)pAttacker->mCharacter->mTeamNumber ||
        mbQueuePoint || mbGoMinSpeed)
    {
        return;
    }
    const PblVector3& vTheirs = pAttacker->GetMatrix().GetTranslation();
    const PblVector3& vMine = mMatrix.GetTranslation();
    float fDx = vTheirs.x - vMine.x;
    float fDy = vTheirs.y - vMine.y;
    float fDz = vTheirs.z - vMine.z;
    float fDistSq = fDy * fDy + fDx * fDx + fDz * fDz;
    if (fDistSq > 490000.0f)
    {
        return;
    }
    if (mCharacter && mCharacter->mCarriedFlagPtr)
    {
        return;
    }
    int iRoll = PblRandom::GetGlobalInt() % 100;
    if (fDistSq > 90000.0f)
    {
        int iTurn = (int)(AIDifficulty::GetFlyerTurnAndAttackFrequency() * 100.0f);
        int iEvade = (int)(AIDifficulty::GetFlyerEvasiveFrequency() * 100.0f);
        if (iRoll < iTurn)
        {
            if (mProcedurallyAnimated == 0)
            {
                mAIEng.ai.mFreeFlyTime = 0.0f;
                mAIEng.ai.mTrickTime = 0.0f;
            }
            mAttacker = pAttacker->mCharacter;
            if (UnitControllerPtr(mCtrl))
            {
                UnitController* pController = UnitControllerPtr(mCtrl);
                pController->mThreatManager.AddThreat(
                           ((Trackable*)pAttacker)->GetGameObject());
            }
            return;
        }
        if (iRoll >= iTurn + iEvade)
        {
            return;
        }
    }
    else if ((float)iRoll >= (float)(int)AIDifficulty::GetFlyerEvasiveFrequency() * 100.0f)
    {
        return;
    }
    if (mProcedurallyAnimated == 0)
    {
        mAIEng.ai.mFreeFlyTime = 0.0f;
        mAIEng.ai.mTrickTime = 0.0f;
    }
    if (0.0001f > mStrafeTimer)
    {
        mStrafeTimer = PblMath::fTwoPi * 2.0f;
    }
}

static float sGetHeight(const PblVector3& vPos, const PblVector3& vDir, float fDist, float fAngle)
{
    if (!RedTerrain::_bEnable)
    {
        return AIUtil::gMinFlyHeight;
    }
    float fSin, fCos;
    PblMath::SinCos(&fSin, &fCos, fAngle);
    PblVector3 vOffset(vDir.x * fCos - vDir.z * fSin, 0.0f, vDir.z * fCos + vDir.x * fSin);
    PblVector3 vPoint = vPos + vOffset * fDist;
    float fHeight = RedTerrain::GetInterpolatedHeight(vPoint.x, vPoint.z);
    return fHeight > AIUtil::gMinFlyHeight ? fHeight : AIUtil::gMinFlyHeight;
}

void EntityFlyer::RaiseHeight(const PblVector3& vPos, bool bTaper, PblVector3* pDest, float* pfSpeedScale,
                              float fTaperFactor)
{
    PblVector3 vNose = GetMatrix().GetZAxis();
    float fDx = pDest->x - vPos.x;
    float fDy = pDest->y - vPos.y;
    float fDz = pDest->z - vPos.z;
    float fDist = PblMath::Sqrt(fDy * fDy + fDx * fDx + fDz * fDz);
    float fLook = mSetSpeed * 1.5f;
    if (!(fLook > 1.0f))
    {
        fLook = 1.0f;
    }

    float fHeight = sGetHeight(vPos, vNose, fLook, 0.0f);
    float fH1 = sGetHeight(vPos, vNose, fLook * 0.7f, 0.7853982f);
    float fH2 = sGetHeight(vPos, vNose, fLook * 0.7f, -0.7853982f);
    float fH3 = sGetHeight(vPos, vNose, fLook * 0.5f, 1.5707964f);
    float fH4 = sGetHeight(vPos, vNose, fLook * 0.5f, -1.5707964f);
    if (!(fH3 > fH4))
    {
        fH3 = fH4;
    }
    if (!(fH2 > fH3))
    {
        fH2 = fH3;
    }
    if (!(fH1 > fH2))
    {
        fH1 = fH2;
    }
    if (!(fHeight > fH1))
    {
        fHeight = fH1;
    }

    CollisionObject* pHit = 0;
    const GameObject* pIgnore = this;
    PblVector3 vStart = GetMatrix().GetTranslation();
    vStart.y -= GetCollisionRadius() * 1.5f;
    float fHit = CollisionManager::RayHit(vStart, vNose, fLook, pHit, 0, &pIgnore, 1, 0x18, false);
    if (1.0f > fHit)
    {
        const PblVector3& vHitCenter = pHit->GetCollisionCenter();
        float fTop = pHit->GetCollisionRadius() + vHitCenter.y;
        float fMyY = GetMatrix().GetTranslation().y;
        if (fTop - fMyY > 0.0f)
        {
            fTop = (fTop - fMyY) * fLook / (fHit * fLook) + fMyY;
        }
        if (!(fHeight > fTop))
        {
            fHeight = fTop;
        }
        *pfSpeedScale = AIUtil::GetTargetSpeedForRealSpeed(20.0f, GetFlyerMinSpeed(),
                                                        GetFlyerMidSpeed(), GetFlyerMaxSpeed());
    }

    float fGround = RedTerrain::_bEnable ? RedTerrain::GetInterpolatedHeight(vPos.x, vPos.z) : -FLT_MAX;
    float fWater;
    if (RedWater::GetWaterHeight(vPos, fWater) && fWater > fGround)
    {
        fGround = fWater;
    }
    if (!(fGround > fHeight))
    {
        fGround = fHeight;
    }

    float fHx = pDest->x - vPos.x;
    float fHz = pDest->z - vPos.z;
    float fHoriz = PblMath::Sqrt(fHx * fHx + fHz * fHz);
    float fY = fHoriz * (fGround + 25.0f - vPos.y) / fLook + vPos.y;
    if (bTaper)
    {
        float fT = fTaperFactor;
        if (!(fTaperFactor >= 0.0f))
        {
            float fRange = mSetSpeed / mClass->mTurnRate * 2.0f;
            if (!(fRange > 2.0f))
            {
                fRange = 2.0f;
            }
            float fR = fDist;
            if (1.0f > fR)
            {
                fR = 1.0f;
            }
            else if (fR > fRange)
            {
                fR = fRange;
            }
            fT = (fR - 1.0f) / (fRange - 1.0f);
        }
        fY = (fY - pDest->y) * fT + pDest->y;
    }
    if (fY > pDest->y)
    {
        pDest->y = fY;
    }
}

bool EntityFlyer::AtSlideDest() const
{
    PblVector3 vDir(mSlidePos.x - mSlideBeginPos.x, 0.0f, mSlidePos.z - mSlideBeginPos.z);
    const PblVector3& vPos = GetMatrix().GetTranslation();
    PblVector3 vOffset(vPos.x - mSlidePos.x, 0.0f, vPos.z - mSlidePos.z);
    return DotProduct(vOffset, vDir) > 0.0f;
}

bool EntityFlyer::CalculateDest(float fDeltaTime, ControllableDestination* pDest, PblVector3* pPos,
                                float* pfSpeedScale, PblVector3* pDir)
{
    AILowLevel& lowLevel = UnitControllerPtr(mCtrl)->GetLowLevel();
    *pfSpeedScale = lowLevel.mDest.mMaxSpeed;
    PblVector3* pPosition = pDir;
    *pPosition = GetMatrix().GetTranslation();
    PblVector3 vDelta;

    if (GameLoop::GetMissionTime() > mNextBarrierCheck + 1.0f || lowLevel.mFlyerIgnoreBarriers)
    {
        mSliding = false;
    }
    if (mSliding)
    {
        if (AtSlideDest())
        {
            mSliding = false;
        }
        else
        {
            pDest->mHasDest = true;
            pDest->mPos = mSlidePos;
            pDest->mOriginalPos = mSlidePos;
            vDelta.x = mSlidePos.x - pPosition->x;
            vDelta.y = mSlidePos.y - pPosition->y;
            vDelta.z = mSlidePos.z - pPosition->z;
            pDest->mDirection = AIUtil::GetSafeNormal(vDelta);
            pDest->mSafeHeightEnforce = SH_FULL;
        }
    }
    if (!mSliding)
    {
        if (lowLevel.IsAtDest() && lowLevel.mLandAtDest)
        {
            Land();
            return false;
        }
        *pDest = lowLevel.mDest;
    }
    *pPos = pDest->mPos;

    if (!lowLevel.HasPath() || !lowLevel.mFlyerIgnoreBarriers)
    {
        float fTime = GameLoop::GetMissionTime();
        if (fTime > mNextBarrierCheck)
        {
            mNextBarrierCheck = fTime + 0.1f;
            if (AIUtil::AvoidBarriers(this, *pPos, pPos))
            {
                mSliding = true;
                mSlidePos = *pPos;
                mSlideBeginPos = *pPosition;
            }
        }
    }

    if (!lowLevel.HasPath() || !lowLevel.mFlyerIgnoreSafeHeight || pDest->mSafeHeightEnforce == SH_FULL ||
        pDest->mSafeHeightEnforce == SH_TAPER || pDest->mSafeHeightEnforce == SH_TAPER_FACTOR)
    {
        float fTaperFactor = pDest->mSafeHeightEnforce == SH_TAPER_FACTOR ? pDest->mTaperFactor : -1.0f;
        RaiseHeight(*pPosition, pDest->mSafeHeightEnforce == SH_TAPER || pDest->mSafeHeightEnforce == SH_TAPER_FACTOR,
                    pPos, pfSpeedScale, fTaperFactor);
        if (pPos->y > AIUtil::gMaxFlyHeight)
        {
            pPos->y = AIUtil::gMaxFlyHeight;
        }
    }

    vDelta.x = pPos->x - pPosition->x;
    vDelta.y = pPos->y - pPosition->y;
    vDelta.z = pPos->z - pPosition->z;
    PblVector3 vToDest;
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vToDest), reinterpret_cast<const D3DXVECTOR3*>(&vDelta));
    float fScale = *pfSpeedScale;
    const PblVector3& vNose = GetMatrix().GetZAxis();
    float fAhead = vNose.x * vToDest.x + vNose.y * vToDest.y + vNose.z * vToDest.z;
    if (!(fAhead > 0.9f))
    {
        fAhead = 0.9f;
    }
    *pfSpeedScale = (fAhead - 0.9f) / (1.0f - 0.9f) * *pfSpeedScale;

    float fDx = pPos->x - pPosition->x;
    float fDy = pPos->y - pPosition->y;
    float fDz = pPos->z - pPosition->z;
    float fDist = PblMath::Sqrt(fDy * fDy + fDx * fDx + fDz * fDz);
    float fMax = GetFlyerMaxSpeed();
    float fFar = fMax * 3.0f;
    if (fMax > fDist)
    {
        fDist = fMax;
    }
    else if (fDist > fFar)
    {
        fDist = fFar;
    }
    float fNear = (fDist - fMax) / (fFar - fMax) * 0.7f + 0.3f;

    float fAlign = DotProduct(GetMatrix().GetZAxis(), pDest->mDirection);
    if (!(fAlign > 0.5f))
    {
        fAlign = 0.5f;
    }
    float fSpeed = ((fAlign * 2.0f - 1.0f) * (1.0f - fNear) + fNear) * *pfSpeedScale;
    *pfSpeedScale = fSpeed;
    float fFloor = AIUtil::GetTargetSpeedForRealSpeed(20.0f, GetFlyerMinSpeed(),
                                                        GetFlyerMidSpeed(), GetFlyerMaxSpeed());
    if (fScale > fSpeed)
    {
        *pfSpeedScale = fSpeed > fFloor ? fSpeed : fFloor;
    }
    return true;
}

void EntityFlyer::Land()
{
    if (mState == FLYING || mState == TAKEOFF || mState == LANDING)
    {
        mState = LANDING;
    }
    if (!IsWindingDown() || IsWindingUp())
    {
        WindDown(mClass, mMatrix.GetTranslation(), mVelocity);
    }
    mLastAltitude = 0.0f;
    GetPosition();
}

CameraTrackSetting* EntityFlyer::GetCameraTrackSettings()
{
    return &mClass->mCameraSettings;
}

void EntityFlyer::SetupInterpolatedCameraTrackMatrix(PblMatrix& rMatrix)
{
    if (NetGame::IsEnabled())
    {
        const unsigned int iCameraId = CameraManager::Instance()->mUpdatedCameraId;
        const float fBlurStartV = mClass->mBlurStartV;
        float fMaxSpeed = mClass->mBoostFlyerSpeed < mClass->mMaxFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                            : mClass->mBoostFlyerSpeed;
        const float fSpeed = mGetSpeedSpeed;
        if (mPlayerId >= 0 && fSpeed > fBlurStartV)
        {
            const float fRatio = (fSpeed - fBlurStartV) / (fMaxSpeed - fBlurStartV);
            const float fClamped = fRatio < 0.0f ? 0.0f : (fRatio > 1.0f ? 1.0f : fRatio);
            const float fBlur = mClass->mBlurEffect * fClamped;
            if (fBlur > 0.0f)
            {
                MotionBlurEffect::Start(0, fBlur, iCameraId);
            }
        }
    }
    if (IsAlive() && (mTargetInfo.mIsAiming || (mTracker && mTracker->IsFirstPersonView())))
    {
        const int iFirstPerson = GetFirstPersonIndex();
        if (iFirstPerson >= 0 && !mTargetInfo.mIsAiming)
        {
            FirstPerson::UpdateAimer(iFirstPerson, rMatrix);
        }
    }
}

#ifdef GetObject
#undef GetObject
#endif
template ParticleEmitterObject* PblHandle<ParticleEmitterObject>::GetObjectA() const;

bool bRenderContrails = true;

RedCommandConsole cvRenderContrails("flyer.contrailsActive", MultiVar(&bRenderContrails));

void EntityFlyer::SetupCameraFOV(float& rFOV)
{
    if (IsAlive())
    {
        if (mTargetInfo.mIsAiming || (mTracker && mTracker->IsFirstPersonView()))
        {
            const float fSpeed = mGetSpeedSpeed;
            const float fEffectFOV = mClass->mFOVEffect1st;
            if (fSpeed > 0.0f && fEffectFOV != 0.0f)
            {
                const float fMinSpeed = 0.0f;
                const float fBoostSpeed = mClass->mBoostFlyerSpeed;
                const float fMaxSpeed = Max(GetFlyerMaxSpeed(), fBoostSpeed);
                const float fBlend = Clamp((fSpeed - fMinSpeed) / (fMaxSpeed - fMinSpeed), 0.0f, 1.0f);
                rFOV = GetControllableClass()->mFirstPersonFOV * (1.0f - fBlend) + fEffectFOV * fBlend;
            }
            else
            {
                rFOV = GetControllableClass()->mFirstPersonFOV;
            }
        }
        else
        {
            const float fSpeed = mGetSpeedSpeed;
            const float fEffectFOV = mClass->mFOVEffect3rd;
            if (fSpeed > 0.0f && fEffectFOV != 0.0f)
            {
                const float fMinSpeed = 0.0f;
                const float fBoostSpeed = mClass->mBoostFlyerSpeed;
                const float fMaxSpeed = Max(GetFlyerMaxSpeed(), fBoostSpeed);
                const float fBlend = Clamp((fSpeed - fMinSpeed) / (fMaxSpeed - fMinSpeed), 0.0f, 1.0f);
                rFOV = GetControllableClass()->mThirdPersonFOV * (1.0f - fBlend) + fEffectFOV * fBlend;
                const PblVector3 vOffset = mClass->mFOVEFFectMinCamOffset3rd * (1.0f - fBlend) +
                                          mClass->mFOVEFFectMaxCamOffset3rd * fBlend;
                if (vOffset != PblVector3(0.0f, 0.0f, 0.0f))
                {
                    mClass->mCameraSettings.mCameraTrackOffset = vOffset;
                }
            }
            else
            {
                rFOV = GetControllableClass()->mThirdPersonFOV;
                const PblVector3 vOffset = mClass->mFOVEFFectMinCamOffset3rd;
                if (vOffset != PblVector3(0.0f, 0.0f, 0.0f))
                {
                    mClass->mCameraSettings.mCameraTrackOffset = vOffset;
                }
            }
        }
    }
    else
    {
        rFOV = GetDefaultFOV();
    }
}

void EntityFlyer::SetupCameraZoomFactor(float& rZoom)
{
    if (mTargetInfo.mIsAiming && mWeaponIndex[0] >= 0)
    {
        Weapon* pWeapon = mWeapon[mWeaponIndex[0]];
        if (pWeapon)
        {
            rZoom = pWeapon->mZoomTurnScale;
            return;
        }
    }
    rZoom = 1.0f;
}
