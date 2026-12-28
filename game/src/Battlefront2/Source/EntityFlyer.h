#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "Aimer.h"
#include "CollisionModel.h"
#include "Controllable.h"
#include "EnergyBar.h"
#include "EntityPathFollower.h"
#include "GameObject.h"
#include "GameSound.h"
#include "Trackable.h"
#include "VehicleEngine.h"
#include "VehicleMusic.h"
#include "Weapon.h"

class ExplosionClass;
class MountedTurretClass;
class PassengerSlotClass;
class RedAnimation;
class ZephyrAnim;

class EntityFlyerClass : public GameObjectClass,
                        public ControllableClass,
                        public VehicleMusicClass,
                        public VehicleEngineClass,
                        public EntityPathFollowerClass
{
public:
    static const int kMaxTurrets = 8;
    static const int kMaxContrailEffects = 12;
    static const int kMaxThrustEffects = 8;
    EntityFlyerClass(unsigned int uHash);

    virtual ~EntityFlyerClass() {}

    EntityFlyerClass(EntityFlyerClass* pSrc, unsigned int uHash);

private:

    friend void test_sweep_entityflyer_animation();

    bool InitAnimations(const char* pszName);

public:

    float GetTurnRate() const { return mTurnRate; }

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
    virtual int GetVehicleType() const;
    virtual const ControllableClass* GetControllableClass() const;
    virtual int GetWeaponCount() const;
    virtual const WeaponClass* GetWeaponClass(int iIndex) const;
    virtual float GetTimeRequiredToEject() const;
    virtual float GetReboardTime() const;

    static PblHash rttiHashEntityFlyerClass;
    static const char rttiNameEntityFlyerClass[];

    CollisionModel mFlyingCollisionModel;
    bool mFlyingCollisionInited;
    RedAnimation* mAnimObj;
    ZephyrAnim* mAnimTakeoff;
    ZephyrAnim* mAnimFins;
    float mAcceleration;
    float mBoostAcceleration;
    float mMinFlyerSpeed;
    float mMidFlyerSpeed;
    float mMaxFlyerSpeed;
    float mBoostFlyerSpeed;
    float mStrafeSpeed;
    float mPitchRate;
    float mTurnRate;
    float mPitchFilter;
    float mPitchFilterDecel;
    float mTurnFilter;
    float mTurnFilterDecel;
    float mPitchBuildupMultiplier;
    float mTurnBuildupMultiplier;
    float mThrustPitchAngle;
    float mStrafeRollAngle;
    float mBankAngle;
    float mBankFilter;
    float mLevelFilter;
    float mLevelFilterLanding;
    float mRollRate;
    float mRollRateAccel;
    float mTakeoffHeight;
    float mTakeoffTime;
    float mTakeoffSpeed;
    float mLandingTime;
    float mLandingSpeed;
    float mLandedHeight;
    float mCollisionThreshold[3];
    float mCollisionScale[3];
    float mCollisionInflict;
    float mCrashShakeStart;
    float mCrashShakeEnd;
    float mCrashShakeLength;
    float mMinCrashRollRate;
    float mMaxCrashRollRate;
    AimerClass mAimerClass[4];
    WeaponClass* mWeaponClass[4];
    WeaponAmmoDesc mWeaponAmmo[kMaxWeapons];
    int mWeaponChannel[kMaxWeapons];
    int mWeaponCount;
    int mVehicleType;
    float mBlurEffect;
    float mBlurStartV;
    float mFOVEffect3rd;
    PblVector3 mFOVEFFectMinCamOffset3rd;
    PblVector3 mFOVEFFectMaxCamOffset3rd;
    float mFOVEffect1st;
    EnergyBarClass mEnergyBarClass;
    float mEnergyAutoRestore;
    float mEnergyBoostDrain;
    float mEnergyTrickDrainSingleTap;
    float mEnergyTrickDrainDoubleTap;
    float mTrickRollSpeed;
    float mTrickFlipSpeed;
    float mTrickFlipCameraDetach;
    float mTrickSideRollCameraDetach;
    float mTrickSideRollStrafeSpeed;
    float mMomentumFilter;
    float mNoiseFactor;
    float mBarrierX;
    float mBarrierZ;
    float mBarrierOX;
    float mBarrierOZ;
    CameraTrackSetting mCameraSettings;
    PassengerSlotClass* mPassengerSlotClass;
    unsigned char mNumPassengerSlots;
    MountedTurretClass* mTurretClass[kMaxTurrets];
    ExplosionClass* mExplosionCritical;
    ExplosionClass* mExplosionDestruct;
    unsigned int mThrustEffectName[kMaxThrustEffects];
    unsigned int mThrustEffectHardPoint[kMaxThrustEffects];
    PblVector3 mThrustEffectAttachOffset[kMaxThrustEffects];
    float mThrustEffectMinScale[kMaxThrustEffects];
    float mThrustEffectMaxScale[kMaxThrustEffects];
    float mThrustEffectScaleStart[kMaxThrustEffects];
    unsigned int mContrailEffectName[kMaxContrailEffects];
    unsigned int mContrailEffectHardPoint[kMaxContrailEffects];
    PblVector3 mContrailEffectAttachOffset[kMaxContrailEffects];
    float mContrailEffectMinScale[kMaxContrailEffects];
    float mContrailEffectMaxScale[kMaxContrailEffects];
    float mContrailEffectMinSpeed[kMaxContrailEffects];
    float mContrailEffectMaxSpeed[12];
    int mCockpitModelHandle;
    float mFreeFlyTime;
    float mTrickTimeMid;
    float mTrickTimeRange;
    float mCircleATATFrequency;
    float mSquadronMaxAngle;
    float mSquadronSquaredDist;
    float mTimeRequiredToEject;
    float mEjectResist;
    float mTimeTilReboard;

    bool IsGuidedMissile() const { return mGuidedMissile; }
    bool mNeverCrashWhenUnpiloted : 1;
    bool mGuidedMissile : 1;
    float mGuidedMissileDamage;
    float mGuidedMissileDamageBoost;
    float mGuidedMissileHealthScale[8];
    float mGuidedMissileShieldScale;
    float mGuidedMissileDeathCamPause;
    float mGuidedMissileDeathCamPullbackSpeed;
    float mGuidedMissileDeathCamMinDistance;
    float mGuidedMissileBoostExplosionSpeedThreshold;
    GameSound mSoundTrick;
    GameSound mSoundFlip;
};

inline bool EntityFlyerClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityFlyerClass == uRtti)
    {
        return true;
    }
    return GameObjectClass::IsRtti(uRtti);
}

inline unsigned int EntityFlyerClass::GetDerivedRtti() const
{
    return rttiHashEntityFlyerClass;
}

inline const char* EntityFlyerClass::GetDerivedRttiName() const
{
    return rttiNameEntityFlyerClass;
}
