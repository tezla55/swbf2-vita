#include "stage4_prof.h"
#include <d3dx9math.h>
#include <float.h>
#include "PebbleFL/Common/PblVector.h"
#include <math.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "EntityDroid.h"
#include "Factory.h"
#include "PebbleFL/Common/PblList.h"
#include "EnergyBar.h"
#include "AILowLevel.h"
#include "AIUtil.h"
#include "Character.h"
#include "CollisionBody.h"
#include "CollisionManager.h"
#include "CollisionModel.h"
#include "CollisionPrimitive.h"
#include "Explosion.h"
#include "FirstPerson.h"
#include "GameLoop.h"
#include "GameModel.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "FLEffect.h"
#include "MedalsMgr.h"
#include "NetGame.h"
#include "NetPredict.h"
#include "PlayerController.h"
#include "Restrictor.h"
#include "TargetManager.h"
#include "Tracker.h"
#include "TriggerRegionManager.h"
#include "UnitController.h"
#include "UnitMobileController.h"
#include "WeaponCannonInstance.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblQuaternion.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"

EntityDroidClass::~EntityDroidClass()
{
}

template PblList<Factory<Weapon, WeaponClass, WeaponDesc> >::Itor&
PblList<Factory<Weapon, WeaponClass, WeaponDesc> >::Itor::operator++();

extern bool netFrameLock;
extern bool netIsLocalTurn;
extern bool netIsLateTurn;
extern PblVector3 gVectorZero;

PblMatrix NormalMatrix(const PblVector3& vDir, const PblVector3& vNormal, const PblVector3& vPos);

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

static int sWeaponSection;

EntityDroidClass::EntityDroidClass(unsigned int uHash)
    : GameObjectClass(uHash)
{
    m_bDynamicLighting = true;
    mHealthType = HEALTH_TYPE_DROID;
    mPilotType = PILOT_SELF;

    mSetAltitude = 0.0f;
    mGravityScale = 1.0f;
    mLiftSpring = 5.0f;
    mLiftDamp = 2.0f;
    mAcceleration = 70.0f;
    mMaxSpeed = 9.0f;
    mMaxStrafeSpeed = 7.0f;
    mMaxTurnSpeed = 2.0f;
    mMaxPitchSpeed = 0.5f;
    mMinPitch = -1.0f;
    mMaxPitch = 1.0f;
    mLevelSpring = 10.0f;
    mLevelDamp = 3.0f;
    mCollisionThreshold[0] = 7.5f;
    mCollisionThreshold[1] = 2.5f;
    mCollisionThreshold[2] = 0.0f;
    mCollisionScale[0] = 1.0f;
    mCollisionScale[1] = 0.0f;
    mCollisionScale[2] = 0.0f;
    mCollisionInflict = 1.0f;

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

    sWeaponSection = 0;

    mWeaponCount = 0;

    mCameraSettings.mCameraEyePointOffset.x = 0.0f;
    mCameraSettings.mCameraEyePointOffset.y = 2.3f;
    mCameraSettings.mCameraEyePointOffset.z = 0.0f;
    mCameraSettings.mCameraTrackCenter.x = 0.0f;
    mCameraSettings.mCameraTrackCenter.y = 2.3f;
    mCameraSettings.mCameraTrackCenter.z = 0.0f;
    mCameraSettings.mCameraTrackOffset.x = 0.0f;
    mCameraSettings.mCameraTrackOffset.y = 0.0f;
    mCameraSettings.mCameraTrackOffset.z = 4.5f;
    mCameraSettings.mCameraMoveTensionL = 12.0f;
    mCameraSettings.mCameraMoveTensionR = 12.0f;
    mCameraSettings.mCameraMoveTensionU = 12.0f;
    mCameraSettings.mCameraMoveTensionD = 12.0f;
    mCameraSettings.mCameraMoveTensionF = 12.0f;
    mCameraSettings.mCameraMoveTensionB = 12.0f;
    mCameraSettings.mCameraAimTension = FLT_MAX;
    mCameraSettings.mCameraSafePoint.x = 0.0f;
    mCameraSettings.mCameraSafePoint.y = 0.15f;
    mCameraSettings.mCameraSafePoint.z = -0.3f;

    mExplosion = 0;

    mEnergyBarClass.Init(100.0f, 20.0f);

    mEnergyAutoRestore = 0.0f;
    mCameraDestructTrackOffset.x = 0.0f;
    mCameraDestructTrackOffset.y = 0.0f;
    mCameraDestructTrackOffset.z = 0.0f;
    mCameraDestructTiltValue = 0.0f;
    mDestructChargeEffect = 0x23081C56u  ;
}

EntityDroidClass::EntityDroidClass(EntityDroidClass* pBase, unsigned int uHash)
    : GameObjectClass(pBase, uHash),
      ControllableClass(pBase)
{

    sWeaponSection = 0;

    mSetAltitude = pBase->mSetAltitude;
    mGravityScale = pBase->mGravityScale;
    mLiftSpring = pBase->mLiftSpring;
    mLiftDamp = pBase->mLiftDamp;
    mAcceleration = pBase->mAcceleration;
    mMaxSpeed = pBase->mMaxSpeed;
    mMaxStrafeSpeed = pBase->mMaxStrafeSpeed;
    mMaxTurnSpeed = pBase->mMaxTurnSpeed;
    mMaxPitchSpeed = pBase->mMaxPitchSpeed;
    mMinPitch = pBase->mMinPitch;
    mMaxPitch = pBase->mMaxPitch;
    mLevelSpring = pBase->mLevelSpring;
    mLevelDamp = pBase->mLevelDamp;
    memcpy(mCollisionThreshold, pBase->mCollisionThreshold, sizeof(mCollisionThreshold));
    memcpy(mCollisionScale, pBase->mCollisionScale, sizeof(mCollisionScale));
    mCollisionInflict = pBase->mCollisionInflict;

    memcpy(mWeaponClass, pBase->mWeaponClass, sizeof(mWeaponClass));
    memcpy(mWeaponAmmo, pBase->mWeaponAmmo, sizeof(mWeaponAmmo));
    memcpy(mWeaponChannel, pBase->mWeaponChannel, sizeof(mWeaponChannel));
    mWeaponCount = pBase->mWeaponCount;
    for (int i = 0; i < 4; ++i)
    {
        mAimerClass[i] = pBase->mAimerClass[i];
    }

    mCameraSettings = pBase->mCameraSettings;
    mExplosion = pBase->mExplosion;
    mEnergyBarClass = pBase->mEnergyBarClass;
    mEnergyAutoRestore = pBase->mEnergyAutoRestore;
    mCameraDestructTrackOffset = pBase->mCameraDestructTrackOffset;
    mCameraDestructTiltValue = pBase->mCameraDestructTiltValue;
    mDestructChargeEffect = pBase->mDestructChargeEffect;
    mNoiseFactor = 2.0f;
    mLODClass = 0;
    mAmbientSound = pBase->mAmbientSound;
    mAmbient2Sound = pBase->mAmbient2Sound;
}

void EntityDroidClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x4F358485:
        sscanf(pszValue, "%f", &mSetAltitude);
        break;
    case 0x97F2E0F1:
        sscanf(pszValue, "%f", &mGravityScale);
        break;
    case 0x1B5071F9:
        sscanf(pszValue, "%f", &mLiftSpring);
        break;
    case 0xA37B2EC6:
        sscanf(pszValue, "%f", &mLiftDamp);
        break;
    case 0x2FA0BA9D:
    case 0x9F8A0040:
        sscanf(pszValue, "%f", &mAcceleration);
        break;
    case 0x86DF0364:
        sscanf(pszValue, "%f", &mMaxSpeed);
        break;
    case 0x3437A33D:
        sscanf(pszValue, "%f", &mMaxStrafeSpeed);
        break;
    case 0x5433F589:
        sscanf(pszValue, "%f", &mMaxTurnSpeed);
        break;
    case 0xB5534BE0:
        sscanf(pszValue, "%f", &mMaxPitchSpeed);
        break;
    case 0x3403B139:
        sscanf(pszValue, "%f %f", &mMinPitch, &mMaxPitch);
        mMinPitch *= 0.017453292f;
        mMaxPitch *= 0.017453292f;
        break;
    case 0x02E46404:
        sscanf(pszValue, "%f", &mLevelSpring);
        break;
    case 0x252DFAAB:
        sscanf(pszValue, "%f", &mLevelDamp);
        break;
    case 0x2CDB588A:
        sscanf(pszValue, "%f %f %f", &mCollisionThreshold[0], &mCollisionThreshold[1], &mCollisionThreshold[2]);
        break;
    case 0x1A87BACF:
        sscanf(pszValue, "%f %f %f", &mCollisionScale[0], &mCollisionScale[1], &mCollisionScale[2]);
        break;
    case 0x2EF03732:
        sscanf(pszValue, "%f", &mCollisionInflict);
        break;
    case 0x28ADDA49:
        mCombatInterrupts = atoi(pszValue) == 0;
        break;
    case 0x4F9D8BB4:
        sscanf(pszValue, "%f", &mEnergyAutoRestore);
        break;
    case 0x65A920BA:
        mAmbientSound.SetID(pszValue, true, false);
        break;
    case 0x9A108B4A:
        mAmbient2Sound.SetID(pszValue, true, false);
        break;
    case 0x02BB1FE0:
    case 0x9B30E763:
        mExplosion = ExplosionClass::Find(PblHash(pszValue));
        break;
    case 0x83E12771:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mCameraDestructTrackOffset.x = x;
        mCameraDestructTrackOffset.y = y;
        mCameraDestructTrackOffset.z = z;
        break;
    }
    case 0xE11CE401:
        sscanf(pszValue, "%f", &mCameraDestructTiltValue);
        mCameraDestructTiltValue *= 0.017453292f;
        break;
    case 0xF9765272:
        mDestructChargeEffect = PblHash(pszValue);
        break;
    case 0xD0329E80:
        sWeaponSection = atoi(pszValue) - 1;
        break;
    case 0x6F332041:
    case 0xFBF47DBA:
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
    case 0xDC19BD13:
    {
        int iAmmo = 0;
        sscanf(pszValue, "%d", &iAmmo);
        mWeaponAmmo[sWeaponSection].bFlagShareAmmo = 0;
        mWeaponAmmo[sWeaponSection].bFlagAmmoInfinite = iAmmo <= 0;
        if (!mWeaponAmmo[sWeaponSection].bFlagAmmoInfinite)
        {
            mWeaponAmmo[sWeaponSection].uiAmmo = iAmmo;
        }
        break;
    }
    case 0x8585BB8A:
    {
        int iWeapon = 0;
        sscanf(pszValue, "%d", &iWeapon);
        if (iWeapon > 0 && iWeapon <= sWeaponSection)
        {
            mWeaponAmmo[sWeaponSection].bFlagAmmoInfinite = 0;
            mWeaponAmmo[sWeaponSection].bFlagShareAmmo = 1;
            mWeaponAmmo[sWeaponSection].uiAmmo = iWeapon - 1;
        }
        else
        {
            mWeaponAmmo[sWeaponSection].bFlagShareAmmo = 0;
            mWeaponAmmo[sWeaponSection].bFlagAmmoInfinite = 1;
        }
        break;
    }
    case 0x9455A446:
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
    case 0x47C86B4A:
        GameObjectClass::SetProperty(0x47C86B4A  , pszValue);
        if (mCollisionModel.GetNumBodies() == 0 && mModel)
        {
            const PblSphere& sphere = mModel->_mModel->_BoundingSphere;
            CollisionPrimitive primitive;
            primitive.SetSphere(sphere.GetRadius());
            PblMatrix matrix = gMatrixIdentity;
            matrix.SetTranslation(sphere);
            mCollisionModel.AddBody(new CollisionBodyPrimitive(primitive, "main_body", matrix, 0));
        }
        break;
    default:
    {
        const RedModel* pModel = mModel ? mModel->GetRedModel(0) : 0;

        if (!mEnergyBarClass.SetProperty(uProperty, pszValue) &&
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

EntityClass* EntityDroidClass::Derive(unsigned int uHash)
{
    return new EntityDroidClass(this, uHash);
}

GameObject* Controllable::GetGameObject()
{
    return 0;
}

const GameObject* Controllable::GetGameObject() const
{
    return 0;
}

Entity* Controllable::GetEntity()
{
    return 0;
}

const Entity* Controllable::GetEntity() const
{
    return 0;
}

const ControllableClass* Controllable::GetControllableClass() const
{
    return 0;
}

ControllableClass* Controllable::GetControllableClass()
{
    return 0;
}

PblHash EntityDroid::rttiHashEntityDroid("EntityDroid");

const char EntityDroid::rttiNameEntityDroid[] = "EntityDroid";

void GameObject::SetNetUniqueId(int iNetUniqueId)
{

    mNetUniqueId = iNetUniqueId;
}

MemoryPool EntityDroid::sMemoryPool("EntityDroid", sizeof(EntityDroid));

GameObject* EntityDroid::GetGameObject()
{
    return this;
}

const GameObject* EntityDroid::GetGameObject() const
{
    return this;
}

Entity* EntityDroid::GetEntity()
{
    return this;
}

const Entity* EntityDroid::GetEntity() const
{
    return this;
}

const PblMatrix& EntityDroid::GetMatrix() const
{
    return mMatrix;
}

const PblVector3& EntityDroid::GetVelocity() const
{
    return mVelocity;
}

void EntityDroid::SetVelocity(const PblVector3& vVelocity)
{
    mVelocity = vVelocity;
}

TargetInfo* EntityDroid::GetTargetInfo()
{
    return &mTargetInfo;
}

Trackable* EntityDroid::GetTrackable()
{
    return this;
}

const Controllable* EntityDroid::GetControllable() const
{
    return this;
}

Controllable* EntityDroid::GetControllable()
{
    return this;
}

int EntityDroid::GetWeaponIndex(int iChannel) const
{
    return mWeaponIndex[iChannel];
}

Weapon* EntityDroid::GetWeaponPtr(int iIndex) const
{
    return mWeapon[iIndex];
}

const Aimer* EntityDroid::GetAimer(int iIndex) const
{
    return mAimer[iIndex];
}

EnergyBar* EntityDroid::GetEnergyBar()
{
    return &mEnergyBar;
}

EntityType EntityDroid::GetEntityType() const
{
    return ENT_DROID;
}

float EntityDroid::GetSmallestCollisionDim() const
{
    return 0.3f;
}

bool EntityDroid::PostCollision::Update(float fDeltaTime)
{
    return mOwner->PostCollisionUpdate(fDeltaTime);
}

PblHash EntityDroidClass::rttiHashEntityDroidClass("EntityDroidClass");

const char EntityDroidClass::rttiNameEntityDroidClass[] = "EntityDroidClass";

int EntityDroidClass::GetWeaponCount() const
{
    return mWeaponCount;
}

const WeaponClass* EntityDroidClass::GetWeaponClass(int iIndex) const
{
    return mWeaponClass[iIndex];
}

const ControllableClass* EntityDroidClass::GetControllableClass() const
{
    return (const ControllableClass*)this;
}

bool EntityDroid::RenderTrackable(unsigned int uView) const
{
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

int EntityDroid::GetFirstPersonIndex()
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

int EntityDroid::GetJoystickIndex()
{
    if (!IsPlayer())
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

void EntityDroid::TriggerDestructChargeEffect()
{
    if (!mClass->mDestructChargeEffect)
    {
        return;
    }
    if (mDestructChargeEffectHandle)
    {
        return;
    }
    FLEffectClass* pClass = FLEffect::s_EffectClasses.Find(mClass->mDestructChargeEffect);
    if (!pClass)
    {
        return;
    }
    FLEffectObject* pEffect = pClass->BuildEffect();
    if (!pEffect)
    {
        return;
    }
    pEffect->AttachEffectToObject(this, true);
    mDestructChargeEffectHandle = pEffect;
}

void EntityDroid::KillDelay(float fDelay)
{
    if (mState != EXPLODE && mState != KILLTIMER)
    {
        mState = EXPLODE;
        mKillTimer = fDelay;
    }
}

bool EntityDroid::IsForcedThirdPerson() const
{
    return mState != NORMAL;
}

void EntityDroid::FreezeMovement()
{
    if (mState != EXPLODE && mState != KILLTIMER)
    {
        mState = FROZEN;
    }
}

template WeaponClass* Factory<Weapon, WeaponClass, WeaponDesc>::Find(unsigned int);

EntityDroid::EntityDroid(EntityDroidClass* pClass, const EntityDesc& desc)
    : GameObject(pClass, desc, COLL_SOFT, &pClass->mModel->_mLodData)
    , Controllable(pClass, desc.mPlayerId)
    , mEnergyBar(&pClass->mEnergyBarClass)
    , mPostCollision(this)
{
    mControllableList.AddLast(&this->Controllable::mNode, this);
    mMatrix = NormalMatrix(desc.mMatrix.GetZAxis(), PblVector3(0.0f, 1.0f, 0.0f), desc.mMatrix.GetTranslation());
    mClass = pClass;
    mEyeDir = mMatrix.GetZAxis();
    mEyePoint = pClass->mCameraSettings.CalcEyePoint(mMatrix);
    AddToScene();

    mVelocity.SetAll(0.0f);
    mPitchValue = 0.0f;
    mGroundRatio = 1.0f;
    memset(mAimer, 0, sizeof(mAimer));
    memset(mWeapon, 0, sizeof(mWeapon));
    for (int i = 0; i < mClass->mWeaponCount; ++i)
    {
        if (!mClass->mWeaponClass[i])
        {
            continue;
        }

        mAimer[i] = new Aimer(&pClass->mAimerClass[i], this, &mMatrix, 0, 0);

        WeaponDesc weaponDesc;
        weaponDesc.mOwner = this;
        weaponDesc.mAimer = mAimer[i];
        weaponDesc.mTrigger = &mControlFire[mClass->mWeaponChannel[i]];
        weaponDesc.mReload = &mControlReload;

        const WeaponAmmoDesc& ammo = mClass->mWeaponAmmo[i];
        if (ammo.bFlagShareAmmo)
        {
            weaponDesc.m_pAmmoCounter = mWeapon[ammo.uiAmmo]->m_pAmmoCounter;
        }
        else if (ammo.bFlagAmmoInfinite)
        {
            weaponDesc.mNumClips = 0x7fffffff;
        }
        else
        {
            weaponDesc.mNumClips = ammo.uiAmmo;
        }
        if (ammo.bFlagShareHeat)
        {
            weaponDesc.m_pEnergyBar = mWeapon[ammo.uiHeat]->m_pEnergyBar;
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
    NetGame::Created(this);
    mAmbientSound.Play(&pClass->mAmbientSound, &mMatrix.GetTranslation(), &mVelocity, true);
    mAmbient2Sound.Play(&pClass->mAmbient2Sound, &mMatrix.GetTranslation(), &mVelocity, true);
    mKillTimer = 0.0f;
    mState = NORMAL;
    mDestructChargeEffectHandle = NULL;
}

EntityDroid::~EntityDroid()
{
    if (mDestructChargeEffectHandle)
    {
        mDestructChargeEffectHandle->StopAndFinish();
        mDestructChargeEffectHandle = NULL;
    }
    NetGame::Destroyed(this);
    mControllableList.Remove(&this->Controllable::mNode);
    TargetManager::RemoveTarget(this);
    for (int i = 0; i < mClass->mWeaponCount; ++i)
    {
        delete mWeapon[i];
        delete mAimer[i];
    }
    mAmbientSound.Stop(true);
    mAmbient2Sound.Stop(true);
}

void EntityDroid::Init()
{
    GameObject::Init();
    for (int i = 0; i < mClass->mWeaponCount; ++i)
    {
        if (mWeapon[i])
        {
            mWeapon[i]->Init();
        }
    }
    for (int iChannel = 0; iChannel < kNumWeaponChannels; ++iChannel)
    {
        int iIndex = mWeaponIndex[iChannel];
        if (iIndex >= 0 && mWeapon[iIndex])
        {
            mWeapon[iIndex]->Select(iChannel, false);
        }
    }
    if (!(NetGame::IsEnabled() && NetGame::IsClient()))
    {
        for (PblList<Controllable>::Itor it(GetControllableList()); it; ++it)
        {
            it->SetupController();
        }
    }
    mKillTimer = 0.0f;
    mState = NORMAL;
    if (mDestructChargeEffectHandle)
    {
        mDestructChargeEffectHandle->StopAndFinish();
        mDestructChargeEffectHandle = NULL;
    }
}

void EntityDroid::Kill()
{
    mIsAlive = false;
    if (mDestructChargeEffectHandle)
    {
        mDestructChargeEffectHandle->StopAndFinish();
        mDestructChargeEffectHandle = NULL;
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
    GameObject::Kill();
    Controllable::Kill();
    mAmbientSound.Stop(true);
    mAmbient2Sound.Stop(true);
}

void EntityDroid::ApplyRadiusPush(const PblVector3& vPos, float fInnerRadius, float fOuterRadius, float fPush,
                                  bool bArg)
{
    const PblVector3& vCenter = GetCollisionCenter();
    PblVector3 vDiff = vCenter - vPos;
    float fDist = PblMath::Sqrt(SquaredLength(vDiff));
    if (fDist > 0.0001f)
    {
        float fEffect = CalcRadiusEffect(fDist, fInnerRadius, fOuterRadius);
        if (fEffect > 0.0f)
        {
            PblVector3 vDir;
            D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vDiff));
            mVelocity += vDir * fPush * fEffect;
        }
    }
}

void EntityDroid::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    PblMatrix mWorld = GetSmoothedMatrix();
    if (!netFrameLock && NetGame::IsEnabled())
    {
        gameObjectInterpolator.GetMatrix(mNetUniqueId, mWorld);
    }

    RedColor color;
    color.b = 0xff;
    color.g = 0xff;
    color.r = 0xff;
    color.a = (unsigned char)(int)(fDist * 255.0f);
    if (!mClass->m_bDynamicLighting)
    {
        uiFlags |= 0x80;
    }
    else
    {
        uiFlags &= ~0x80;
    }

    PblMatrix mReflection;
    bool bReflected = !(uiFlags & 0x200000) &&
                      FLRenderer::IsReflected(*(const PblVector3*)&_Sphere, _Sphere.w, mReflection, false);
    unsigned int uiReflectFlags = (uiFlags & ~0x10000) | 0x10000100;
    if (bReflected)
    {
        PblMatrix mTemp;
        mTemp = mWorld * mReflection;
        mReflection = mTemp;
    }

    static PblHash sPlayerShadow("player_shadow");
    unsigned int uShadow = sPlayerShadow;
    if (GetControllable() && GetControllable()->mPilotType == PILOT_REMOTE)
    {
        uShadow = 0;
    }
    SetupShadow(this, mModel, ucViewport, uiFlags, uShadow);

    mModel->Render(ucViewport, fDist, &mWorld, 0, color, uiFlags, 0);
    if (bReflected)
    {
        mModel->Render(ucViewport, fDist, &mReflection, 0, color, uiReflectFlags | 0x40000000, 0);
    }
}

bool EntityDroid::CollisionCallback(const CollisionResult* pResult, CollisionObject* pOther,
                                    Restrictor* pRestrictor)
{
    DamageOwner owner(0, 0, 0, 0, 0, 1.0f);
    if (pOther->GetGameObject() && pOther->GetGameObject()->GetControllable())
    {
        owner.mCharacter = pOther->GetGameObject()->GetControllable()->mCharacter;
        owner.mGameObject = pOther->GetGameObject();
        owner.mTeam = pOther->GetGameObject()->GetTeam();
        owner.mClass = pOther->GetGameObject()->GetGameObjectClass();
    }

    PblVector3 vRelVel = mVelocity;
    if (pOther->GetGameObject())
    {
        const PblVector3& vOtherVel = pOther->GetGameObject()->GetVelocity();
        vRelVel.x -= vOtherVel.x;
        vRelVel.y -= vOtherVel.y;
        vRelVel.z -= vOtherVel.z;
    }
    const PblVector3& vSeparation = pResult->mSeparationNormal;
    float fApproach = vSeparation.y * vRelVel.y + vRelVel.x * vSeparation.x + vSeparation.z * vRelVel.z;

    if (pOther->GetCollisionType() >= GetCollisionType() && fApproach < 0.0f)
    {
        float fUp =
            mMatrix.m[1][1] * vSeparation.y + vSeparation.x * mMatrix.m[1][0] + mMatrix.m[1][2] * vSeparation.z;
        float fFront =
            mMatrix.m[2][1] * vSeparation.y + vSeparation.x * mMatrix.m[2][0] + mMatrix.m[2][2] * vSeparation.z;
        float fThreshold = mClass->mCollisionThreshold[1] * fUp + mClass->mCollisionThreshold[0] +
                           mClass->mCollisionThreshold[2] * fFront;

        FoleyFXCollider::CollisionCallback(pOther->GetCollisionType(), pOther, &GetPosition());
        PlayImpactEffects(&mMatrix.GetTranslation(), &mVelocity);

        if (-fThreshold > fApproach)
        {
            float fExcess = fThreshold + fApproach;
            float fDamage = (mClass->mCollisionScale[1] * fUp + mClass->mCollisionScale[0] +
                             mClass->mCollisionScale[2] * fFront) *
                            fExcess * fExcess;
            if (pOther->GetGameObject())
            {
                fDamage = pOther->GetGameObject()->GetGameObjectClass()->GetCollisionInflict() * fDamage;
            }
            if (fDamage > 0.0f)
            {
                DamageDesc damage(owner, fDamage);
                Damageable::ApplyDamage(damage, 0xffffffff);
            }
        }
    }

    if (pOther->GetCollisionType() == COLL_SOFT || !pRestrictor)
    {
        bool bResult = CollisionObject::CollisionCallback(pResult, pOther, pRestrictor);
        if (bResult && pRestrictor)
        {
            pRestrictor->AddRestriction(vSeparation);
        }
        return bResult;
    }

    if (mClass->mSetAltitude <= 0.0f && pResult->mSeparationNormal.y > 0.5f)
    {
        mGroundNormal = vSeparation;
        mGroundRatio = 1.0f;
    }

    if (fApproach < 0.0f && IsAlive())
    {
        float fFriction = 0.25f;
        if (mClass->mSetAltitude == 0.0f)
        {
            float fUp =
                mMatrix.m[1][1] * vSeparation.y + mMatrix.m[1][0] * vSeparation.x + mMatrix.m[1][2] * vSeparation.z;
            if (fUp < 0.0f)
            {
                fUp = 0.0f;
            }
            fFriction = (1.0f - fUp * fUp * fUp * fUp) * 0.25f;
        }
        mVelocity -= vSeparation * fApproach;
        float fSlow = fFriction * fApproach * -1.125f / PblMath::Sqrt(SquaredLength(mVelocity));
        if (!(fSlow < 1.0f))
        {
            fSlow = 1.0f;
        }
        mVelocity -= fSlow * mVelocity;
        mVelocity -= vSeparation * (fApproach * 0.125f);
    }

    float fDist = pResult->mOverlap;
    PblVector3 vDir = pRestrictor->RestrictMovement(vSeparation, fDist);
    if (fDist > 5.0f)
    {
        fDist = 0.0f;
        Damageable::InstantDeath(owner, true);
    }
    PblVector3 vMove = pRestrictor->GetRestrictedMovement(vDir, fDist);
    SetPosition(mMatrix.GetTranslation() + vMove);
    pRestrictor->AddRestriction(vSeparation);
    return true;
}

bool EntityDroid::Update(float fDeltaTime)
{
    S4P_SCOPE(s4p_droid, PF_DROID);
    if (NetGame::IsSkipped(this, fDeltaTime))
    {
        return true;
    }

    Controllable::Update(fDeltaTime);

    if (!(NetGame::IsEnabled() && netEnabledNext && netClientActive))
    {
        float fHeight = mMatrix.m[3][1];
        if (-500.0f > fHeight)
        {
            Kill();
            return false;
        }
        if (TriggerRegionManager::sInstance->mSinkHeight > fHeight)
        {
            KillDelay(1.0f);
            return true;
        }
        if (mState == FROZEN)
        {
            TriggerDestructChargeEffect();
        }
        else if (mDestructChargeEffectHandle)
        {
            mDestructChargeEffectHandle->StopAndFinish();
            mDestructChargeEffectHandle = NULL;
        }
    }

    if (mState != NORMAL)
    {
        mControlFire[0].ClearUntilPressed();
        mControlFire[1].ClearUntilPressed();
    }

    if (mState == EXPLODE)
    {
        RemoveFromScene();
        RemoveFromCollisionManager();
        if (mClass->mExplosion)
        {
            GameObject* pOwnerObject = mDamageOwner.mGameObject;
            DamageOwner owner(mDamageOwner.mCharacter, pOwnerObject, mDamageOwner.mTeam, mClass, 0, 1.0f);
            mClass->mExplosion->CreateExplosion(mMatrix.GetTranslation(), owner, false, COLL_UNKNOWN);
        }
        mState = KILLTIMER;
        return true;
    }
    if (mState == KILLTIMER)
    {
        mKillTimer -= fDeltaTime;
        if (mKillTimer < 0.0f)
        {
            mKillTimer = 0.0f;
        }
        if (NetGame::IsEnabled() && netEnabledNext && netClientActive)
        {
            return true;
        }
        if (mKillTimer != 0.0f && mPlayerId >= 0)
        {
            return true;
        }
        Kill();
        mKillTimer = 0.0f;
        return false;
    }

    if (GetEnergyBar())
    {
        float fRestore = mClass->mEnergyAutoRestore;
        if (fRestore >= 0.0f)
        {
            float fMultiplier = mCharacter && mCharacter->mMedalsMgr &&
                                        mCharacter->mMedalsMgr->IsAwardAvailable(MedalsMgr::ENDURANCE)
                                    ? 1.5f
                                    : 1.0f;
            GetEnergyBar()->AddEnergy(fMultiplier * fRestore * fDeltaTime);
        }
        else
        {
            GetEnergyBar()->SpendEnergy(-(fRestore * fDeltaTime));
            if (GetEnergyBar()->m_fEnergy <= 0.0f)
            {
                KillDelay(1.0f);
                return true;
            }
        }
    }

    if (!IsAlive())
    {
        if (mClass->mExplosion && !(NetGame::IsEnabled() && netEnabledNext && netClientActive))
        {
            DamageOwner owner(mDamageOwner.mCharacter, mDamageOwner.mGameObject, mDamageOwner.mTeam, mClass, 0,
                              1.0f);
            mClass->mExplosion->CreateExplosion(mMatrix.GetTranslation(), owner, false, COLL_UNKNOWN);
        }
        RemoveFromCollisionManager();
        RemoveFromScene();
        Kill();
        if (!(NetGame::IsEnabled() && netEnabledNext && netClientActive))
        {
            return false;
        }
    }

    if (!(NetGame::IsEnabled() && netEnabledNext && netClientActive))
    {
        Controllable* pPilot = this->GetPilot();
        if (pPilot && mState == NORMAL)
        {
            if (mControlUse.IsPressed() || IsDisabled())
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
            if ((mControlSwitch[0] > 0.0f || mControlSwitch[1] > 0.0f) && IsRemoteVehicle())
            {
                pPilot->ExitRemote();
            }
        }
    }

    if (!IsAlive())
    {
        return true;
    }

    UpdateStatus(fDeltaTime);

    if (mState != FROZEN)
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
                if (mControlSwitch[iChannel] < 0.0f)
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
            else if (NetGame::GetJoystickIndex(mPlayerId) >= 0)
            {
                WeaponClass::sWeaponChangeUnableSound.Play(&mMatrix.GetTranslation(), 0, false, true);
            }
        }
    }

    if (mPlayerId >= 0)
    {
        if (GameLoop::FirstPersonEnabled() && netIsLocalTurn && mControlView.IsPressed() && !IsForcedThirdPerson() &&
            !IsForcedFirstPerson() && mClass->mForceMode != 1 && mClass->mForceMode != 2 && mTracker)
        {
            SwitchControlView(mPlayerId);
        }

        if (mState != FROZEN && mWeaponIndex[0] >= 0 && mWeapon[mWeaponIndex[0]] &&
            mWeapon[mWeaponIndex[0]]->mClass->mZoomMax > 1.0f)
        {
            if (mControlZoom.IsPressed())
            {
                mTargetInfo.mIsAiming = mWeapon[mWeaponIndex[0]]->CycleZoom(mTargetInfo.mIsAiming);
            }
            if (mWeapon[0]->mClass->mZoomRate != 0.0f)
            {
                mWeapon[0]->UpdateZoom(fDeltaTime, mControlMove);
            }
        }
        else
        {
            mTargetInfo.mIsAiming = false;
        }
    }

    float fMove;
    float fStrafe = 0.0f;
    if (mTargetInfo.mIsAiming && mWeaponIndex[0] >= 0 && mWeapon[mWeaponIndex[0]] &&
        mWeapon[mWeaponIndex[0]]->mClass->mZoomRate != 0.0f)
    {
        fMove = 0.0f;
    }
    else
    {
        fMove = mState != FROZEN ? mControlMove : 0.0f;
        if (mState != FROZEN)
        {
            fStrafe = mControlStrafe;
        }
    }
    float fTurn = mControlTurn;
    float fPitch = mControlPitch;

    float fPitchSpeed = (mPlayerId >= 0 && NetGame::IsMouseMode(mPlayerId)) ? mClass->mMaxTurnSpeed
                                                                            : mClass->mMaxPitchSpeed;
    if (mTargetInfo.mIsAiming && mWeaponIndex[0] >= 0 && mWeapon[mWeaponIndex[0]])
    {
        fPitchSpeed /= mWeapon[mWeaponIndex[0]]->mZoomTurnScale;
    }
    mPitchValue = Clamp(fPitchSpeed * fPitch * fDeltaTime + mPitchValue, mClass->mMinPitch, mClass->mMaxPitch);

    Move(fDeltaTime, fMove, fStrafe, fTurn);

    mEyePoint = mClass->mCameraSettings.CalcEyePoint(mMatrix);
    float fSin;
    float fCos;
    PblMath::SinCos(&fSin, &fCos, mPitchValue);
    PblVector3 vLocal;
    vLocal.x = 0.0f;
    vLocal.y = fSin;
    vLocal.z = fCos;
    PblVector3 vEyeDir = mMatrix.ApplyRotation(vLocal);
    mEyeDir = vEyeDir;

    if (mPlayerId >= 0 && mTracker)
    {
        if (mTargetInfo.mIsAiming || mTracker->IsFirstPersonView())
        {
            mTargetInfo.mAimStart = mEyePoint;
        }
        else
        {
            PblQuaternion qLook(
                DirectionMatrix(PblVector3(-mEyeDir.x, -mEyeDir.y, -mEyeDir.z), mMatrix.GetYAxis(), gVectorZero));
            PblQuaternion qTilt(gVectorUnitX, -mClass->mCameraSettings.GetCameraTiltValue());
            PblMatrix mCamera(qLook * qTilt, gVectorZero);

            PblVector3& vAimStart = mTargetInfo.mAimStart;
            vAimStart = mClass->mCameraSettings.CalcCameraPoint(mMatrix, mCamera);
            float fAlong = DotProduct(mEyeDir, mEyePoint - vAimStart);
            vAimStart = vAimStart + mEyeDir * fAlong;
        }
        const GameObject* pIgnore = this;
        CollisionObject* pHit;
        float fDist =
            CollisionManager::RayHit(mTargetInfo.mAimStart, mEyeDir, 512.0f, pHit, 0, &pIgnore, 1, 0x9a, true) *
            512.0f;
        mTargetInfo.mAimPoint = mTargetInfo.mAimStart + fDist * mEyeDir;
    }
    else
    {
        mTargetInfo.mAimStart = mEyePoint;
        float fDist = 512.0f;
        if (mWeaponIndex[0] >= 0 && mWeapon[mWeaponIndex[0]] && mWeapon[mWeaponIndex[0]]->mTarget)
        {
            PblVector3 vTarget = mWeapon[mWeaponIndex[0]]->mTarget->GetTargetPoint(mEyePoint, mEyeDir, -1);
            fDist = PblMath::Sqrt((vTarget.x - mEyePoint.x) * (vTarget.x - mEyePoint.x) +
                                  (vTarget.y - mEyePoint.y) * (vTarget.y - mEyePoint.y) +
                                  (vTarget.z - mEyePoint.z) * (vTarget.z - mEyePoint.z));
        }
        mTargetInfo.mAimPoint = mEyePoint + fDist * mEyeDir;
    }

    mGroundRatio = 0.0f;
    mAmbientSound.Update(&mClass->mAmbientSound, &mMatrix.GetTranslation(), &mVelocity);
    mAmbient2Sound.Update(&mClass->mAmbient2Sound, &mMatrix.GetTranslation(), &mVelocity);
    if (!mAmbientSound.GetPlaying())
    {
        mAmbientSound.Play(&mClass->mAmbientSound, &mMatrix.GetTranslation(), &mVelocity, true);
    }
    if (!mAmbient2Sound.GetPlaying())
    {
        mAmbient2Sound.Play(&mClass->mAmbient2Sound, &mMatrix.GetTranslation(), &mVelocity, true);
    }
    return true;
}

bool EntityDroid::PostCollisionUpdate(float fDeltaTime)
{
    S4P_SCOPE(s4p_postdroid, PF_POSTDROID);
    if (NetGame::IsSkipped(this, fDeltaTime))
    {
        return true;
    }

    Smooth(fDeltaTime);
    if (!netFrameLock && NetGame::IsEnabled())
    {
        if (!NetGame::IsClient() || !netIsLocalTurn)
        {
            if (!NetGame::IsHost() || !NetGame::IsOneWorld() || netIsLateTurn)
            {
                return true;
            }
            if (mNetUniqueId >= 0)
            {
                mNetUniqueId = NetGame::GetHostWorldUniqueId(mNetUniqueId, this);
            }
        }
        gameObjectInterpolator.SetNext(mNetUniqueId, &GetSmoothedMatrix());
    }
    return true;
}

void EntityDroid::Move(float fDeltaTime, float fMove, float fStrafe, float fTurn)
{
    PblVector3 vOmega = gVectorZero;
    const GameObject* pIgnore = this;
    CollisionObject* pHit;
    float fHeight = 0.0f;
    PblVector3 vUp;

    if (mClass->mSetAltitude > 0.0f)
    {
        PblVector3 vStart = GetCollisionCenter();
        PblVector3 vDown(0.0f, -1.0f, 0.0f);
        float fLength = mClass->mSetAltitude * 10.0f + GetCollisionRadius();
        PblVector3 vNormal = gVectorUnitY;
        float fHit = CollisionManager::RayHit(vStart, vDown, fLength, pHit, &vNormal, &pIgnore, 1, 0x190, false);
        mGroundNormal = vNormal;
        fHeight = fHit * fLength + mMatrix.m[3][1] - vStart.y;

        if (SquaredLengthXZ(mVelocity) > 25.0f)
        {
            PblVector3 vAhead = vDown * fLength + mVelocity;
            float fAheadLength = Length(vAhead);
            vAhead /= fAheadLength;
            float fAheadHit =
                CollisionManager::RayHit(vStart, vAhead, fAheadLength, pHit, &vNormal, &pIgnore, 1, 0x190, false);
            if (1.0f > fAheadHit)
            {
                float fAheadDist = fAheadHit * fAheadLength;
                fHeight = Min(fHeight, -DotProduct(fAheadDist * vAhead, vNormal));
                if (vNormal.y > 0.0f)
                {
                    float fBlend = (1.0f - fAheadHit) * vNormal.y;
                    mGroundNormal = Normalize(Interpolate(mGroundNormal, vNormal, fBlend));
                }
            }
        }

        mGroundRatio = Clamp(1.0f - (fHeight - mClass->mSetAltitude) / (mClass->mSetAltitude * 9.0f), 0.0f, 1.0f);
        float fLift = mClass->mSetAltitude > 0.0f ? 0.1f : 0.0f;
        PblVector3 vTilt(mGroundNormal.x * mGroundRatio, mGroundNormal.y + fLift, mGroundNormal.z * mGroundRatio);
        vUp = Normalize(vTilt);
    }
    else if (mGroundRatio == 1.0f)
    {
        PblVector3 vStart = mMatrix.GetTranslation() + PblVector3(0.0f, GetCollisionRadius(), 0.0f);
        PblVector3 vDown(0.0f, -1.0f, 0.0f);
        CollisionManager::RayHit(vStart, vDown, 32.0f, pHit, &mGroundNormal, &pIgnore, 1, 0x90, false);
        vUp = mGroundNormal;
    }
    else
    {
        vUp.x = 0.0f;
        vUp.y = 1.0f;
        vUp.z = 0.0f;
    }

    PblMatrix mGround = NormalMatrix(mMatrix.GetZAxis(), mGroundNormal, gVectorZero);
    mVelocity.AddY((-9.8f - (mClass->mGravityScale - 1.0f) * mGroundRatio * 9.8f) * fDeltaTime);
    if (mClass->mSetAltitude > 0.0f)
    {
        float fLift = (mClass->mSetAltitude - fHeight) * mClass->mLiftSpring + mGroundRatio * 9.8f -
                      DotProduct(mVelocity, mGroundNormal) * mClass->mLiftDamp;
        if (fLift > 0.0f)
        {
            fLift *= fDeltaTime;
            mVelocity += mGroundNormal * fLift;
        }
    }

    float fDamp = mClass->mLevelDamp * fDeltaTime;
    float fSpring = mClass->mLevelSpring * fDeltaTime;
    vOmega.x = DotProduct(mMatrix.GetZAxis(), vUp) * Min(1.0f, fSpring) +
               (1.0f - Min(1.0f, fDamp)) * vOmega.x;
    vOmega.z = (1.0f - Min(1.0f, fDamp)) * vOmega.z -
               DotProduct(mMatrix.GetXAxis(), vUp) * Min(1.0f, fSpring);

    float fClimb = Max(mGroundNormal.y, 0.0f);
    float fAccel = fClimb * mGroundRatio * fDeltaTime * mClass->mAcceleration;
    float fStrafeDelta =
        -mClass->mMaxStrafeSpeed * fStrafe -
        DotProduct(mVelocity, mGround.GetXAxis());
    float fForwardDelta =
        mClass->mMaxSpeed * fMove -
        DotProduct(mVelocity, mGround.GetZAxis());
    mVelocity += Clamp(fForwardDelta, -fAccel, fAccel) * mGround.GetZAxis();
    mVelocity += Clamp(fStrafeDelta, -fAccel, fAccel) * mGround.GetXAxis();

    bool bMouse = false;
    if (IsPlayer())
    {
        bMouse = NetGame::IsMouseMode(mPlayerId);
    }
    float fTurnSpeed;
    if (IsPlayer() && !bMouse)
    {
        fTurnSpeed = Interpolate(mClass->mMaxPitchSpeed, mClass->mMaxTurnSpeed, mTurnBuildup);
    }
    else
    {
        fTurnSpeed = mClass->mMaxTurnSpeed;
    }
    vOmega.y = -fTurnSpeed * fTurn;

    PblQuaternion qOrient(mMatrix);
    PblVector3 vPos = mMatrix.GetTranslation();
    float fRate = Length(vOmega);
    if (fRate > 0.0001f)
    {
        qOrient *= PblQuaternion(vOmega / fRate, fRate * fDeltaTime);
    }

    vPos += mVelocity * fDeltaTime;
    PblMatrix mNew(qOrient, vPos);
    SetMatrix(mNew);
    if (mClass->mSetAltitude <= 0.0f)
    {
        mGroundRatio = 0.0f;
    }
}

void EntityDroid::RecalculateAABB()
{
    SetCollisionRadius(1.5f);
    const PblVector3& vUpper = GetCollisionCenter();
    const PblVector3 vMax(vUpper.x + 2.5f, vUpper.y + 2.5f, vUpper.z + 2.5f);
    const PblVector3& vLower = GetCollisionCenter();
    const PblVector3 vMin(vLower.x - 2.5f, vLower.y - 2.5f, vLower.z - 2.5f);
    mAABB._vMin = vMin;
    mAABB._vMax = vMax;
}

bool EntityDroid::UpdateIndirect(float fDeltaTime)
{
    AILowLevel& lowLevel = UnitControllerPtr(mCtrl)->GetLowLevel();
    if (!lowLevel.UpdateIndirect(fDeltaTime) || !mCtrl)
    {
        return true;
    }

    ControllableHeading heading = lowLevel.mHeading;
    lowLevel.ProcessFire(fDeltaTime, &heading);
    float fPitch = mControlPitch;
    float fStrafe = mControlStrafe;
    float fThrust = mControlMove;
    float fTurn = mControlTurn;
    AIUtil::UpdatePhysics(this, fDeltaTime, lowLevel.mDest, heading, mClass->mMaxSpeed, mClass->mMaxStrafeSpeed,
               mClass->mMaxTurnSpeed, mClass->mMaxPitchSpeed, &fThrust, &fStrafe, &fTurn, &fPitch);
    mControlStrafe = fStrafe;
    mControlMove = fThrust;
    mControlTurn = fTurn;
    mControlPitch = fPitch;
    return true;
}

void EntityDroid::SetupController()
{
    Controller* pController = 0;
    if (mPlayerId >= 0)
    {
        if (!(NetGame::IsEnabled() && NetGame::IsClient()) || NetGame::GetJoystickIndex(mPlayerId) >= 0)
        {
            pController = new PlayerController(this);
        }
        Track(mPlayerId);
    }
    else
    {
        if (!mPilot)
        {
            return;
        }
        if (NetGame::IsEnabled() && NetGame::IsClient())
        {
            return;
        }
        pController = new UnitMobileController(this);
    }
    if (pController)
    {
        AddController(pController, mPlayerId < 0);
    }
}

const ControllableClass* EntityDroid::GetControllableClass() const
{
    return mClass;
}

ControllableClass* EntityDroid::GetControllableClass()
{
    return mClass;
}

int EntityDroid::GetWeaponCount() const
{
    return mClass->mWeaponCount;
}

float EntityDroid::GetSoundRadius() const
{
    const PblVector3& vVelocity = GetVelocity();
    float fRadius =
        PblMath::Sqrt(vVelocity.x * vVelocity.x + vVelocity.y * vVelocity.y + vVelocity.z * vVelocity.z) * mClass->mNoiseFactor;
    return Clamp(fRadius, 0.0f, 50.0f);
}

void EntityDroid::ActivatePhysics()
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
}

float EntityDroid::GetMaxSpeed() const
{
    return mClass->mMaxSpeed;
}

Entity* EntityDroidClass::Build(const EntityDesc& desc)
{
    if (EntityDroid::sMemoryPool.IsFull())
    {
        return 0;
    }
    EntityDroid* pDroid = new EntityDroid(this, desc);
    if (pDroid)
    {
        pDroid->AddSoftToCollisionManager();
        pDroid->ActivatePhysics();
        pDroid->BuildEffects();
        for (PblList<Controllable>::Itor it(pDroid->GetControllableList()); it; ++it)
        {
            it->SetupController();
        }
    }
    return pDroid;
}

const PblMatrix& EntityDroid::GetSmoothedMatrix() const
{
    if (NetGame::IsEnabled() && mNetUniqueId != -1 && NetGame::IsClient())
    {
        return NetPredict::GetSmoothInfo(mNetUniqueId).GetRenderMatrix();
    }
    return mMatrix;
}

bool EntityDroid::ShouldShowReticule() const
{
    if (mState != NORMAL)
    {
        return false;
    }
    return IsAlive();
}

float EntityDroid::GetAimTurnRate() const
{
    return mClass->mMaxPitchSpeed;
}

void EntityDroid::SetWeaponIndex(int iIndex, int iChannel)
{
    mWeaponIndex[iChannel] = iIndex;
}

void EntityDroid::DeactivatePhysics()
{
    mPostCollision.DeactivateThread();
    ((Thread*)(Controllable*)this)->DeactivateThread();
}

float EntityDroid::GetMaxStrafe() const
{
    return mClass->mMaxStrafeSpeed;
}

void EntityDroid::SetupCameraZoomFactor(float& rZoom)
{
    if (mTargetInfo.mIsAiming && mWeaponIndex[0] >= 0 && mWeapon[mWeaponIndex[0]])
    {
        rZoom = mWeapon[mWeaponIndex[0]]->mZoom;
    }
    else
    {
        rZoom = 1.0f;
    }
}

CameraTrackSetting::CameraTrackSetting(const CameraTrackSetting& other)
    : mCameraEyePointOffset(other.mCameraEyePointOffset),
      mCameraTrackCenter(other.mCameraTrackCenter),
      mCameraTrackOffset(other.mCameraTrackOffset),
      mCameraSafePoint(other.mCameraSafePoint),
      mCameraMoveTensionL(other.mCameraMoveTensionL),
      mCameraMoveTensionR(other.mCameraMoveTensionR),
      mCameraMoveTensionU(other.mCameraMoveTensionU),
      mCameraMoveTensionD(other.mCameraMoveTensionD),
      mCameraMoveTensionF(other.mCameraMoveTensionF),
      mCameraMoveTensionB(other.mCameraMoveTensionB),
      mCameraAimTension(other.mCameraAimTension),
      mCameraTiltValue(other.mCameraTiltValue)
{
}

void EntityDroid::ClientKill()
{
    if (mClass->mExplosion && mState != KILLTIMER)
    {
        DamageOwner owner(mDamageOwner.mCharacter, mDamageOwner.mGameObject, mDamageOwner.mTeam,
                          mClass, 0, 1.0f);
        mClass->mExplosion->CreateExplosion(mMatrix.GetTranslation(), owner, false, COLL_UNKNOWN);
    }
    if (mDestructChargeEffectHandle)
    {
        mDestructChargeEffectHandle->StopAndFinish();
        mDestructChargeEffectHandle = 0;
    }
}

void EntityDroid::SetupInterpolatedCameraTrackMatrix(PblMatrix& rMatrix, float)
{
    if (IsAlive() && mTracker && mTracker->IsFirstPersonView())
    {
        const int iFirstPerson = GetFirstPersonIndex();
        if (iFirstPerson >= 0 && !mTargetInfo.mIsAiming)
        {
            FirstPerson::UpdateAimer(iFirstPerson, rMatrix);
        }
    }
}

extern float GetDefaultFOV();

void EntityDroid::SetupCameraFOV(float& rFOV)
{
    if (IsAlive())
    {
        if (mTargetInfo.mIsAiming || (mTracker && mTracker->IsFirstPersonView()))
        {
            rFOV = GetControllableClass()->mFirstPersonFOV;
        }
        else
        {
            rFOV = GetControllableClass()->mThirdPersonFOV;
        }
    }
    else
    {
        rFOV = GetDefaultFOV();
    }
}

void EntityDroid::SetupCameraTrackMatrix(PblMatrix& rMatrix, float fDeltaTime)
{

    static PblVector3 vCameraOffset(0.0f, 0.0f, 8.5f);
    (void)&vCameraOffset;
    CameraTrackSetting settings = mClass->mCameraSettings;
    if (mState == KILLTIMER || mState == EXPLODE || mState == FROZEN)
    {
        settings.mCameraTrackOffset = mClass->mCameraDestructTrackOffset;
        settings.mCameraTiltValue = mClass->mCameraDestructTiltValue;
    }
    if (IsAlive() && (mTargetInfo.mIsAiming || (mTracker && mTracker->IsFirstPersonView())))
    {
        const float fEyeDist = mTargetInfo.mIsAiming ? 0.5f : 0.3f;
        rMatrix = DirectionMatrix(-mEyeDir, mMatrix.GetYAxis(), mEyePoint - mEyeDir * fEyeDist);
        const int iFirstPerson = GetFirstPersonIndex();
        if (iFirstPerson >= 0 && !mTargetInfo.mIsAiming)
        {
            FirstPerson::UpdateCamera(iFirstPerson, rMatrix);
        }
        return;
    }
    settings.SetupCameraTrackMatrix(this, rMatrix, fDeltaTime, mMatrix, mEyeDir,
                                    1.0f, 1.0f, this);
}
