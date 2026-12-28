#include "AmmoCounter.h"
#include "WeaponDispenser.h"
#include <d3dx9math.h>
#include <float.h>
#include <math.h>
#include <stddef.h>

#include "AILowLevel.h"
#include "AIDifficulty.h"
#include "AIUtil.h"
#include "Character.h"
#include "Controllable.h"
#include "CollisionObject.h"
#include "ConnectivityGraph.h"
#include "Entity.h"
#include "EntityCarrier.h"
#include "EntityDroideka.h"
#include "EntitySoldier.h"
#include "EnergyBar.h"
#include "GameObject.h"
#include "GameLoop.h"
#include "Navigator.h"
#include "NavigatorFollowTarget.h"
#include "NavigatorGraphFollower.h"
#include "NavigatorPathFollower.h"
#include "NavigatorSlide.h"
#include "PathFinder.h"
#include "PathFollower.h"
#include "PathManager.h"
#include "SquadCommands.h"
#include "Team.h"
#include "Thread.h"
#include "UnitController.h"
#include "Weapon.h"
#include "WeaponCannon.h"
#include "WeaponCannonInstance.h"
#include "WeaponGrenade.h"
#include "WeaponLauncher.h"
#include "WeaponMeleeInstance.h"
#include "WeaponRepair.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblQuaternion.h"

namespace
{
    inline unsigned int GameObjectHandleId(const GameObject* pObject)
    {
        return pObject->GetHandleId();
    }
}

inline float Weapon::GetHeat() const
{
    return 1.0f - m_pEnergyBar->GetEnergy() / m_pEnergyBar->GetEnergyMax();
}

namespace CombatUtil
{
    bool IsSniperWpn(const Weapon* pWpn);
    bool TestWpnConstraintsObj(Controllable* pMe, const GameObject* pTarget);
}

namespace
{

    void AI_ForceDeflectState(WeaponMelee* pMelee, bool bDeflect)
    {
        pMelee->m_bAI_Deflect = bDeflect;
    }

    inline int GetTeam(const GameObject* pObject)
    {
        return pObject->GetTeam();
    }

    inline unsigned int GetHealthType(const GameObject* pObject)
    {
        return pObject->mHealthType;
    }

    inline const CollisionObject* GetCollisionObject(const GameObject* pObject)
    {
        return pObject->GetCollisionObject();
    }
}

inline void* Navigator::operator new(unsigned int uiSize)
{
    return sMemoryPool.Allocate(uiSize);
}

void* AIPath::operator new(unsigned int uiSize)
{
    return sMemoryPool.Allocate(uiSize);
}

AILowLevel::AILowLevel(UnitController* pOwner)
    : mRoll(false),
      mRolling(false),
      mDoJetJump(false),
      mDoJump(false),
      mJumping(false),
      mJetJumpStop(false),
      mDoIdle(SoldierAnimType::IDLE),
      mOwner(pOwner),
      mNavigator(0),
      mHeight(HEIGHT_STAND),
      mInCombat(false),
      mAllowHoverStrafe(false),
      mLandAtDest(false),
      mImmediateFire(false),
      mFireUponAim(false),
      mExitCP(0),
      mAIJetJumpDir(0.0f, 0.0f, 0.0f),
      mMinControlSpeed(0.0f),
      mFoldStatus(FOLD_FOLD)
{
    ClearControllable();
}

AILowLevel::~AILowLevel()
{
    DeleteNavigator();
}

void AILowLevel::ClearControllable()
{
    DeleteNavigator();
    mOwner->mOwner->mTargetInfo.mIsAiming = false;
    mLandAtDest = false;
    mFireUponAim = false;
    mInCombat = false;
    mAllowHoverStrafe = false;
    mRoll = false;
    mDoJetJump = false;
    mDoJump = false;
    mJetJumpStop = false;
    mImmediateFire = false;
    mRollDir = PblVector3(0.0f, 0.0f, 0.0f);
    mExitVehicle = false;
    mFlyerIgnoreBarriers = true;
    mAIJetJumpDir = PblVector3(0.0f, 0.0f, 0.0f);
    mFlyerIgnoreSafeHeight = false;
    mDoIdle = SoldierAnimType::IDLE;
    mFoldStatus = FOLD_FOLD;
    mMinControlSpeed = 0.0f;
    mTarget = 0;
    mIsCharging = false;
    mIsAlert = false;
    mFastTurn = false;
    mNextSniperFireTime = 0.0f;
    mGrenadeOffTimer = -1.0f;
    mNextWeaponIndex = -1;
    mTriggerSingleWaitUntil = 0.0f;
    mDest.mHasDest = false;
    mHeight = HEIGHT_STAND;
    mDesiredHoverHeight = FLT_MAX;
    mHeadLookState = AI::HEAD_LOOK_OFF;
    mHeadLook_TurnToTime = 0.0f;
    mHeadLook_StayTime = 0.0f;
    mHeadLook_TurnBackTime = 0.0f;
    mHeading.mObj = 0;
    SetHeadingDefault();
}

void AILowLevel::ResetControls()
{
    mRoll = false;
    mDoJetJump = false;
    mDoJump = false;
    mJetJumpStop = false;
    mInCombat = false;
    mAllowHoverStrafe = false;
    mImmediateFire = false;
    mFireUponAim = false;
    mRollDir = PblVector3(0.0f, 0.0f, 0.0f);
    mAIJetJumpDir = PblVector3(0.0f, 0.0f, 0.0f);
    mDoIdle = SoldierAnimType::IDLE;
    mMinControlSpeed = 0.0f;
    mTarget = 0;
    mIsAlert = false;
    mFastTurn = false;
    mNextWeaponIndex = -1;
    mDesiredHoverHeight = FLT_MAX;
}

void AILowLevel::Initialize()
{
    DeleteNavigator();
    mHeading.mObj.mObject = 0;
    mHeading.mObj.mSavedHandleId = 0;
    SetHeadingDefault();
    mRolling = false;
    mJumping = false;
    mJetJumping = false;
    mJetJumpStop = false;
    mHeight = HEIGHT_STAND;
    mFoldStatus = FOLD_FOLD;
    mDest.mHasDest = false;
    mMinControlSpeed = 0.0f;
    mFlyerIgnoreBarriers = true;
    mFlyerIgnoreSafeHeight = false;
    mBoardVehicle = false;
    mExitVehicle = false;
    mLandAtDest = false;
    mExitCP = 0;
    mTriggerSingleWaitUntil = 0.0f;
    mHeadLookState = AI::HEAD_LOOK_OFF;
    mHeadLook_TurnToTime = 0.0f;
    mHeadLook_StayTime = 0.0f;
    mHeadLook_TurnBackTime = 0.0f;
    mDesiredHoverHeight = FLT_MAX;
}

void AILowLevel::SetDest(const PblVector3& pos, const PblVector3& originalPos,
                         const PblVector3& direction, SafeHeight safeHeight,
                         float fTaperFactor, float fMaxSpeed)
{
    mDest.mHasDest = true;
    mDest.mPos = pos;
    mDest.mOriginalPos = originalPos;
    mDest.mDirection = direction;
    mDest.mSafeHeightEnforce = safeHeight;
    mDest.mTaperFactor = fTaperFactor;
    mDest.mMaxSpeed = fMaxSpeed;
}

void AILowLevel::SetDestCurrent()
{
    SetDest(GetMatrix().GetTranslation(),
            GetMatrix().GetTranslation(),
            GetMatrix().GetZAxis(),
            SH_FULL, -1.0f, 1.0f);
    mAllowHoverStrafe = true;
}

unsigned char AILowLevel::GetPathQueueDepth()
{
    if (mNavigator)
    {
        PathFollower* pFollower = mNavigator->GetPathFollower();
        if (pFollower)
        {
            return pFollower->GetPathQueueDepth();
        }
    }
    return 0;
}

bool AILowLevel::HasPath() const
{
    return mNavigator && mNavigator->GetPathFollower();
}

bool AILowLevel::IsAtDest() const
{
    if (!mNavigator)
    {
        return true;
    }
    return mNavigator->IsDone();
}

int AILowLevel::IsStuck() const
{
    return mNavigator && mNavigator->IsStuck();
}

void AILowLevel::SetHeight(ControllableHeight eHeight)
{
    mHeight = eHeight;
}

const PblMatrix& AILowLevel::GetMatrix() const
{
    return mOwner->mOwner->GetMatrix();
}

void AILowLevel::SetHeading(const GameObject* pObj)
{
    mHeading.mType = ControllableHeading::HEADING_OBJ;
    mHeading.mObj = pObj;
}

void AILowLevel::SetHeading(const PblVector3& dest, float fWander)
{
    mHeading.mType = ControllableHeading::HEADING_POS;
    mHeading.mDest = dest;
    mHeading.mDestWander = fWander;
}

void AILowLevel::SetHeadingDefault()
{
    mHeading.mType = ControllableHeading::HEADING_DEFAULT;
}

void AILowLevel::SetBoardVehicle(GameObject* pVehicle)
{
    mVehicle = pVehicle;
    mBoardVehicle = true;
}

void AILowLevel::SetExitVehicle(const CommandPost* pCP)
{
    mExitVehicle = true;
    mExitCP = pCP;
}

void AILowLevel::ProcessSniperWeapon(float dt, ControllableHeading* pHeading, bool* pFire)
{
    if (*pFire)
    {
        float fTime = GameLoop::GetMissionTime();
        if (mNextSniperFireTime > fTime)
        {
            *pFire = false;
        }
        else
        {
            mNextSniperFireTime = fTime + AIUtil::GetRandomFloat(2.0f, 3.0f);
        }
    }
}

void AILowLevel::ProcessChargeWpn(const Weapon* pWpn, bool* pFire)
{
    bool bLobbed = pWpn->GetOrdnanceGravity() != 0.0f;
    if (*pFire)
    {
        if (bLobbed && GameLoop::GetMissionTime() < mGrenadeOffTimer + 4.0f)
        {
            *pFire = false;
        }
        else if (!mIsCharging)
        {
            mIsCharging = true;
            mChargeLimit = pWpn->mStateLimit;
            if (mOwner->mOwner->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier)
                && !pWpn->IsRtti(WeaponRepair::rttiHashWeaponRepair))
            {
                float fTop = AIDifficulty::GetChargeWeaponTop(mOwner);
                float fLimit = pWpn->mStateLimit;
                mChargeLimit = AIUtil::GetRandomFloat(AIDifficulty::GetChargeWeaponBot(mOwner) * fLimit,
                                                      fLimit * fTop);
            }
            *pFire = false;
            return;
        }
    }

    if (mIsCharging)
    {
        if (pWpn->mState == Weapon::CHARGE && pWpn->GetStateTimer() >= mChargeLimit)
        {
            *pFire = false;
            mGrenadeOffTimer = GameLoop::GetMissionTime();
            mIsCharging = false;
        }
        else
        {
            *pFire = true;
        }
    }
}

void AILowLevel::ProcessBarrageWpn(const Weapon* pWpn, bool* pFire)
{
    if (*pFire)
    {
        float fHeat = pWpn->GetHeat();
        int iAmmo = pWpn->m_pAmmoCounter->GetNumRounds();

        if (mBarrageState == STATE_UNDEFINED)
        {
            mBarrageHeat = 0.0f;
            mBarrageBeginDelay = -100.0f;
            mBarrageBeginAmmo = 0;
            mBarrageTotal = 0;
            mBarrageState = STATE_SETUP;
        }

        if (mBarrageState == STATE_SETUP)
        {
            int iMin = pWpn->mClass->GetBarrageMin();
            int iMax = pWpn->mClass->GetBarrageMax();
            UnitController* pOwner = mOwner;
            int iTotal = (int)(AIUtil::GetRandomFloat(0.0f, (float)(iMax - iMin))
                               * AIDifficulty::GetBarrageCountMultiplier(pOwner) + (float)iMin);
            if (iTotal < 2)
            {
                iTotal = 2;
            }
            mBarrageTotal = iTotal;
            mBarrageState = STATE_WAITING;
        }

        if (mBarrageState == STATE_WAITING)
        {
            float fWait = 1.6f - AIDifficulty::GetBarrageWaitMultiplier(mOwner);
            if (GameLoop::GetMissionTime() > pWpn->mClass->GetBarrageDelay() * fWait + mBarrageBeginDelay)
            {
                float fSalvos = (float)mBarrageTotal / pWpn->mClass->GetShotsPerSalvo();
                float fHeatPerSalvo = pWpn->mClass->GetHeatPerSalvo();
                float fHeatNeeded = (float)ceil(fSalvos) * fHeatPerSalvo;
                if (fHeatNeeded > 1.0f)
                {
                    fHeatNeeded = 0.99f;
                }
                if (1.0f - fHeat > fHeatNeeded)
                {
                    if (fHeatPerSalvo >= 1.0f)
                    {
                        fHeatPerSalvo = 0.99f;
                    }
                    mBarrageBeginAmmo = iAmmo;
                    mBarrageState = STATE_FIRING;
                    mBarrageHeat = 1.0f - fHeatPerSalvo - 0.0001f;
                }
            }
        }

        if (mBarrageState == STATE_FIRING)
        {
            if (fHeat >= mBarrageHeat || mBarrageBeginAmmo - iAmmo >= mBarrageTotal)
            {
                mBarrageBeginDelay = GameLoop::GetMissionTime();
                mBarrageState = STATE_SETUP;
            }
        }

        if (mBarrageState != STATE_FIRING)
        {
            *pFire = false;
        }
    }
    else
    {
        mBarrageState = STATE_UNDEFINED;
    }
}

void AILowLevel::ProcessTriggerSingle(float dt, ControllableHeading* pHeading,
                                      Weapon* pWpn, bool* pFire)
{
    if (CombatUtil::IsSniperWpn(pWpn))
    {
        ProcessSniperWeapon(dt, pHeading, pFire);
        return;
    }

    if (*pFire)
    {
        if (mTriggerSingleState == STATE_TRIGGER_DOWN)
        {
            *pFire = true;
            mTriggerSingleState = STATE_TRIGGER_UP;
            float fScale = Max(0.0f, 1.0f - AIDifficulty::GetTriggerSingleWaitDelayMultiplier(mOwner));
            mTriggerSingleWaitUntil = AIUtil::GetRandomFloat(fScale * 0.2f, fScale * 2.0f)
                                      + GameLoop::GetMissionTime();
        }
        else
        {
            *pFire = false;
            if (GameLoop::GetMissionTime() > mTriggerSingleWaitUntil)
            {
                mTriggerSingleState = STATE_TRIGGER_DOWN;
            }
        }

        if (pWpn->IsRtti(WeaponMelee::rttiHashWeaponMelee))
        {
            ((WeaponMelee*)pWpn)->m_bAI_Deflect = false;
        }
    }
    else
    {
        mTriggerSingleState = STATE_TRIGGER_UP;
        mTriggerSingleWaitUntil = 0.0f;
    }
}

static bool sIsChargeWpn(const Weapon* pWpn)
{
    bool bCannon = pWpn
        && pWpn->mClass->IsRtti(WeaponCannonClass::rttiHashWeaponCannonClass)
        && ((WeaponCannonClass*)pWpn->mClass)->mMaxPressedTime > 0.0f;
    bool bGrenade = pWpn
        && pWpn->mClass->IsRtti(WeaponGrenadeClass::rttiHashWeaponGrenadeClass)
        && ((WeaponGrenadeClass*)pWpn->mClass)->mMaxPressedTime > 0.0f;
    bool bCharge = bCannon || bGrenade;
    if (pWpn->mClass->IsRtti(WeaponLauncherClass::rttiHashWeaponLauncherClass))
    {
        return false;
    }
    return bCharge;
}

void AILowLevel::ProcessFire(float dt, ControllableHeading* pHeading)
{
    Weapon* pWpn = mOwner->mOwner->GetCurWpn();
    bool bFire = mImmediateFire;
    if (!bFire && mFireUponAim && pWpn)
    {
        const GameObject* pTarget = AIUtil::GetAlivePtr(mTarget, false);
        if (pTarget)
        {
            bFire = CombatUtil::TestWpnConstraintsObj(mOwner->mOwner, pTarget) != false;
        }
    }

    if (pWpn)
    {
        if (sIsChargeWpn(pWpn))
        {
            ProcessChargeWpn(pWpn, &bFire);
        }
        else if (pWpn->mClass->mTriggerSingle)
        {
            ProcessTriggerSingle(dt, pHeading, pWpn, &bFire);
        }
        else if (pWpn->mClass->IsRtti(WeaponCannonClass::rttiHashWeaponCannonClass))
        {
            ProcessBarrageWpn(pWpn, &bFire);
        }
    }

    if (bFire)
    {
        bFire = !AvoidPlayer(dt, pWpn);
        if (bFire && mOwner->IsTargetLOSPossiblyBlocked())
        {
            bFire = false;
        }
    }

    Controllable* pMe = mOwner->mOwner;
    Trigger* pFireTrigger = &pMe->mControlFire[pMe->mWpnChannel];
    Trigger* pOtherTrigger = &pMe->mControlFire[1 - pMe->mWpnChannel];
    Trigger* pReleaseTrigger = 0;
    if (pMe->mWpnChannel == 1
        && pMe->GetWeaponPtr(0)->IsRtti(WeaponMelee::rttiHashWeaponMelee))
    {
        pReleaseTrigger = pFireTrigger;
        pFireTrigger = &mOwner->mOwner->mControlReload;
    }

    pFireTrigger->Update(dt, bFire);
    pOtherTrigger->Update(dt, false);
    if (pReleaseTrigger)
    {
        pReleaseTrigger->Update(dt, false);
    }

    if (pFireTrigger->IsDown())
    {
        mOwner->mForceAudible = true;
    }
}

bool AILowLevel::AvoidPlayer(float dt, const Weapon* pWpn)
{
    if (!pWpn || pWpn->IsRtti(WeaponRepair::rttiHashWeaponRepair)
        || pWpn->IsRtti(WeaponDispenser::rttiHashWeaponDispenser))
    {
        return false;
    }

    if (UnitControllerPtr(mOwner->mOwner->mCtrl))
    {
        UnitController* pController = UnitControllerPtr(mOwner->mOwner->mCtrl);
        for (int i = 0; i < pController->GetFriendlyFireCount(); ++i)
        {
            const GameObject* pFriend = pController->GetFriendlyFire(i);
            if (!pFriend || !GetCollisionObject(pFriend))
            {
                continue;
            }

            const Controllable* pMe = mOwner->mOwner;
            const PblVector3& center = GetCollisionObject(pFriend)->GetCollisionCenter();
            const float tx = center.x - pMe->mEyePoint.x;
            const float ty = center.y - pMe->mEyePoint.y;
            const float tz = center.z - pMe->mEyePoint.z;
            float fRadius = GetCollisionObject(pFriend)->GetCollisionRadius();

            const PblVector3& dir = mOwner->mOwner->mEyeDir;
            const float dx = dir.x;
            const float dy = dir.y;
            const float dz = dir.z;
            float fCrossX = dy * tz - dz * ty;
            float fCrossY = dz * tx - dx * tz;
            float fCrossZ = dx * ty - dy * tx;
            if (fRadius * fRadius > fCrossY * fCrossY + fCrossX * fCrossX + fCrossZ * fCrossZ
                && dir.x * tx + dir.y * ty + dir.z * tz > 0.0f)
            {
                return true;
            }
        }
    }
    return false;
}

void AILowLevel::SetAimPoint(const PblVector3& aimPoint)
{
    mOwner->mOwner->mTargetInfo.SetAimPoint(aimPoint);
}

void AILowLevel::SetFireRequest(bool bImmediate, bool bUponAim)
{
    mImmediateFire = bImmediate;
    mFireUponAim = bUponAim;
}

void AILowLevel::SetTarget(const GameObject* pTarget)
{
    Weapon* pWpn = mOwner->mOwner->GetCurWpn();
    mTarget = pTarget;

    Controllable* pMe = mOwner->mOwner;
    PblHandle<const GameObject>& reticule = pMe->mReticuleTarget[pMe->mWpnChannel];
    reticule = pTarget;

    if (pWpn)
    {
        if (pTarget)
        {
            UnitController* pOwner = mOwner;
            int iTargetTeam = GetTeam(pTarget);
            int iMyTeam = GetTeam(pOwner->mOwner->GetGameObject());
            int iAffiliation = Team::sTeams[iMyTeam]->GetAffiliation(iTargetTeam);
            const WeaponClass* pClass = pWpn->mClass;
            if (!(pClass->mTargetSides & (1 << (iAffiliation + 1)))
                || !(pClass->mAITargetTypes & (1 << GetHealthType(pTarget))))
            {
                pTarget = 0;
            }
        }
        pWpn->mTarget = pTarget;
        pWpn->mTargetBodyID = -1;
    }
}

const GameObject* AILowLevel::GetTarget() const
{
    return mTarget;
}

bool AILowLevel::GetAlert()
{
    return mIsAlert;
}

void AILowLevel::SetAlert()
{
    mIsAlert = true;
}

void AILowLevel::SetFastTurn()
{
    if (mOwner->mOwner->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier)
        || mOwner->mOwner->GetEntity()->IsRtti(EntityDroideka::rttiHashEntityDroideka))
    {
        mFastTurn = true;
    }
}

bool AILowLevel::UseFastTurn() const
{
    return mFastTurn;
}

bool AILowLevel::IsSafeToRoll(const PblVector3& dir)
{
    Controllable* pControllable = mOwner->mOwner;
    if (!pControllable || !pControllable->GetGameObject())
    {
        return false;
    }

    PblVector3 dirXZ = AIUtil::GetSafeNormalXZ(dir);
    const PblVector3& pos = GetMatrix().GetTranslation();
    PblVector3 dest = pos + dirXZ * 4.0f;
    return !PathFinder::TestTrivialStraightLineHit(pos, dest,
                                                   mOwner->mOwner->GetGameObject());
}

void AILowLevel::SetNextWeapon(int iIndex)
{
    mIsCharging = false;
    mNextWeaponIndex = iIndex;
    mNextSniperFireTime = 0.0f;
    mGrenadeOffTimer = -1.0f;
    mBarrageState = STATE_UNDEFINED;
}

bool AILowLevel::UpdateIndirect(float fDeltaTime)
{

    Controllable* pMe = mOwner->mOwner;
    if (pMe)
    {
        pMe->GetEntity();
    }

    if (mBoardVehicle)
    {
        mBoardVehicle = false;
        GameObject* pVehicle = AIUtil::GetAlivePtr(mVehicle, false);
        if (pVehicle && mOwner->mOwner->EnterVehicle(pVehicle))
        {
            return false;
        }
    }

    if (mExitVehicle)
    {
        mExitVehicle = false;
        Controllable* pOwner = mOwner->mOwner;
        if (pOwner->mCharacter && pOwner->mCharacter->mVehicle)
        {
            bool bForce = true;
            if (mOwner && mOwner->GetLastSquadCommand().mWhatOrder == SquadCommands::SC_EXITVEHICLE)
            {
                bForce = false;
            }
            if (pOwner->GetPilot()->ExitVehicle(bForce, true))
            {
                return false;
            }
        }
    }

    if (mNextWeaponIndex >= 0)
    {
        Weapon* pNextWpn = mOwner->mOwner->GetWeaponPtr(mNextWeaponIndex);
        Controllable* pOwner = mOwner->mOwner;
        pOwner->mWpnChannel = pNextWpn->GetTrigger() != &pOwner->mControlFire[0];
        int iCurIndex = mOwner->mOwner->GetWeaponIndex(mOwner->mOwner->mWpnChannel);
        if (iCurIndex != mNextWeaponIndex)
        {
            Weapon* pCurWpn = mOwner->mOwner->GetWeaponPtr(iCurIndex);
            if (pCurWpn->IsSelected())
            {
                pCurWpn->Deselect(0, pNextWpn->mClass->mIsOffhand);
            }
            mOwner->mOwner->SetWeaponIndex(mNextWeaponIndex, mOwner->mOwner->mWpnChannel);
            if (!pNextWpn->IsSelected())
            {
                pNextWpn->Select(0, pCurWpn->mClass->mIsOffhand);
            }
            mOwner->mOwner->mTargetInfo.mIsAiming = false;
        }
        mNextWeaponIndex = -1;
    }
    return true;
}

void AILowLevel::Update(float dt)
{
    if (mNavigator)
    {
        mNavigator->Update(dt);
    }
    else
    {
        SetDestCurrent();
    }

    if (mHeadLookState)
    {
        UpdateHeadLook(dt);
    }
}

void AILowLevel::UpdateSkip()
{
    if (mNavigator)
    {
        mNavigator->UpdateSkip();
    }
    else
    {
        SetDestCurrent();
    }
}

void AILowLevel::DeleteNavigator()
{
    PathManager::RemovePathRequest(mOwner);
    if (mNavigator)
    {
        mNavigator->Kill();
        delete mNavigator;
        mNavigator = 0;
    }
}

bool AILowLevel::IsNavigatorInProgress()
{
    return mNavigator && !mNavigator->IsDone();
}

bool AILowLevel::IsNavigatorFailedPath()
{
    return mNavigator && mNavigator->IsFailedPathSearch();
}

void AILowLevel::Navigator_Wait(float fTime)
{
    if (mNavigator && mNavigator->GetPathFollower())
    {
        mNavigator->GetPathFollower()->Wait(fTime);
    }
}

void AILowLevel::SetNavigator_GotoDirect(const PblVector3& dest,
                                         bool bFlyerIgnoreBarriers, bool bUnused)
{
    AIPath* pPath = new AIPath();
    if (pPath)
    {
        const PblVector3& vStart = mOwner->mOwner->GetMatrix().GetTranslation();
        pPath->Append(vStart, 0);
        pPath->Append(dest, 0);
        SetNavigator_FollowPath(pPath, false, bFlyerIgnoreBarriers, false);
        pPath->Release();
    }
}

void AILowLevel::SetNavigator_Goto(const PblVector3& dest, const Obstacle* pIgnore,
                                   bool bFlyerIgnoreBarriers, bool bRollIntoDest)
{
    DeleteNavigator();
    const GameObject* pObj = mOwner->mOwner->GetGameObject();
    const PblVector3& pos = mOwner->mOwner->GetMatrix().GetTranslation();
    PblVector3 vDest = dest;

    const Obstacle* ignore[2];
    ignore[0] = AIUtil::GetGameObjectBarrier(pObj);
    ignore[1] = pIgnore;
    PathFinder::GetClosestValidPoint(vDest, vDest, AIUtil::GetCollisionRadius(pObj),
                                     AIUtil::GetAIType(pObj), ignore, 2);

    unsigned char priority = 1;
    if (!bFlyerIgnoreBarriers)
    {
        priority = PathManager::GetPathPriority(pos, vDest);
    }

    if (!mOwner->mOwner->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer) && priority)
    {
        if (ConnectivityGraphManager::GetWorldGraph((ConnectivityGraph::ProhibitFlag)-1))
        {
            unsigned int uAllowTypes =
                ConnectivityGraphManager::GetWorldGraph((ConnectivityGraph::ProhibitFlag)-1)->mAllowTypes;
            if (uAllowTypes & AIUtil::GetAIType(pObj))
            {
                mNavigator = new NavigatorGraphFollower(this, vDest, ignore, 2, bRollIntoDest);
                return;
            }
        }
        if (ConnectivityGraphManager::GetWorldGraph((ConnectivityGraph::ProhibitFlag)-1))
        {
            AIUtil::GetAIType(pObj);
        }
    }

    mNavigator = new NavigatorPathFollower(this, false, ignore, 2, bRollIntoDest);
    PblVector3 vStart = pos;
    PathFinder::GetClosestValidPoint(vStart, vStart, AIUtil::GetCollisionRadius(pObj),
                                     AIUtil::GetAIType(pObj), ignore, 2);
    UnitController* pOwner = mOwner;
    PathManager::RequestPath(pOwner, vStart, vDest, AIUtil::GetCollisionRadius(pObj),
                             AIUtil::GetAIType(pObj), 0, 0, ignore, 2);
}

void AILowLevel::SetNavigator_FollowPath(AIPath* pPath, bool bDoCallbacksOnPts,
                                         bool bFlyerIgnoreBarriers,
                                         bool bFlyerIgnoreSafeHeight)
{
    DeleteNavigator();
    mFlyerIgnoreBarriers = bFlyerIgnoreBarriers;
    mFlyerIgnoreSafeHeight = bFlyerIgnoreSafeHeight;
    const Obstacle* pIgnore = AIUtil::GetGameObjectBarrier(mOwner->mOwner->GetGameObject());
    mNavigator = new NavigatorPathFollower(this, bDoCallbacksOnPts, &pIgnore, 1,
                                           false, pPath);
}

void AILowLevel::SetNavigator_FollowTarget(const GameObject* pTarget,
                                           const PblVector3& followOffset)
{
    if (NavigatorFollowTargetPtr(mNavigator)
        && NavigatorFollowTargetPtr(mNavigator)->IsEqual(this, pTarget, followOffset))
    {
        return;
    }

    DeleteNavigator();
    const Obstacle* ignore[2];
    ignore[0] = AIUtil::GetGameObjectBarrier(mOwner->mOwner->GetGameObject());
    ignore[1] = AIUtil::GetGameObjectBarrier(pTarget);
    mNavigator = new NavigatorFollowTarget(this, pTarget, ignore, 2, followOffset);
}

void AILowLevel::SetNavigator_Slide(const PblVector3& dest, const Obstacle* pIgnore)
{
    if (NavigatorSlidePtr(mNavigator) && NavigatorSlidePtr(mNavigator)->IsEqual(this, dest))
    {
        return;
    }

    DeleteNavigator();
    const Obstacle* ignore[2];
    ignore[0] = AIUtil::GetGameObjectBarrier(mOwner->mOwner->GetGameObject());
    ignore[1] = pIgnore;
    mNavigator = new NavigatorSlide(this, dest, ignore, 2);
}

void AILowLevel::SetNavigator_Slide(const GameObject* pSlideObj, float fOffset,
                                    bool bUseAttackHelper, const Obstacle* pIgnore)
{
    if (NavigatorSlidePtr(mNavigator)
        && NavigatorSlidePtr(mNavigator)->IsEqual(this, pSlideObj, fOffset, bUseAttackHelper))
    {
        return;
    }

    DeleteNavigator();
    const Obstacle* ignore[2];
    ignore[0] = AIUtil::GetGameObjectBarrier(mOwner->mOwner->GetGameObject());
    ignore[1] = pIgnore;
    mNavigator = new NavigatorSlide(this, pSlideObj, fOffset, bUseAttackHelper,
                                    ignore, 2);
}

void AILowLevel::SetNavigator_Stationary()
{
    DeleteNavigator();
}

void AILowLevel::ReceivePathResult(AIPath* pPath)
{
    if (mNavigator)
    {
        mNavigator->ReceivePathResult(pPath);
    }
    else if (pPath)
    {
        SetNavigator_FollowPath(pPath, false, true, false);
    }

    if (!pPath && mNavigator)
    {
        mNavigator->SetFailedPathSearch();
    }
}

PblVector3 AILowLevel::GetGlobalDest()
{
    if (mNavigator)
    {
        return mNavigator->GetGlobalDest();
    }
    return GetLocalDest();
}

PblVector3 AILowLevel::GetLocalDest()
{
    if (mDest.mHasDest)
    {
        return mDest.mPos;
    }
    return GetMatrix().GetTranslation();
}

AI::HeadLookState AILowLevel::GetHeadLookState() const
{
    return mHeadLookState;
}

void AILowLevel::UpdateHeadLook(float dt)
{
    if (mHeadLookState != AI::HEAD_LOOK_RIGHT && mHeadLookState != AI::HEAD_LOOK_LEFT &&
        mHeadLookState != AI::HEAD_LOOK_OBJECT)
    {
        return;
    }

    mHeadLook_Time -= dt;
    if (mHeadLook_Time < 0.0f)
    {
        if (mHeadLook_TurnToTime > 0.0f)
        {
            mHeadLook_TurnToTime = 0.0f;
            mHeadLook_Time = mHeadLook_StayTime;
        }
        else if (mHeadLook_StayTime > 0.0f)
        {
            mHeadLook_StayTime = 0.0f;
            mHeadLook_Time = mHeadLook_TurnBackTime;
        }
        else if (mHeadLook_TurnBackTime > 0.0f)
        {
            mHeadLook_TurnBackTime = 0.0f;
            mHeadLook_Time = 0.0f;
            mHeadLookState = AI::HEAD_LOOK_OFF;
        }
    }
}

bool AILowLevel::CalcHeadLookMatrix(const PblMatrix* pHead, PblMatrix* pOut)
{
    const float kHalfPi = 1.5707964f;
    float fBlend = 0.0f;
    if (mHeadLook_TurnToTime > 0.0f)
    {
        fBlend = PblMath::Cos(mHeadLook_Time / mHeadLook_TurnToTime * kHalfPi);
    }
    else if (mHeadLook_StayTime > 0.0f)
    {
        fBlend = 1.0f;
    }
    else if (mHeadLook_TurnBackTime > 0.0f)
    {
        fBlend = PblMath::Cos(kHalfPi - mHeadLook_Time / mHeadLook_TurnBackTime * kHalfPi);
    }

    if (mHeadLookState == AI::HEAD_LOOK_OBJECT)
    {
        const GameObject* pObj = mHeadLook_Object;
        if (!pObj || !pObj->GetControllable())
        {
            return false;
        }

        const PblMatrix mHead = *pHead * GetMatrix();
        PblVector3 vFwd;
        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vFwd), reinterpret_cast<const D3DXVECTOR3*>(&mHead.GetYAxis()));
        const PblVector3& vEye = pObj->GetControllable()->mEyePoint;
        const PblVector3 vTo = vEye - mHead.GetTranslation();
        PblVector3 vDir;
        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vTo));

        const float fDot = vFwd.y * vDir.y + vDir.x * vFwd.x + vFwd.z * vDir.z;
        if (fDot < -0.7f)
        {
            return false;
        }
        float fTurn = fBlend * 1.3694384f;
        if (fDot >= 0.2f)
        {
            fTurn = (float)acos((double)fDot) * fBlend;
        }

        const PblQuaternion q(Normalize(CrossProduct(vFwd, vDir)), fTurn);

        vDir = Normalize(q.RotateVector(vFwd));
        const PblVector3 vSide = Normalize(CrossProduct(gVectorUnitY, vDir));

        *pOut = PblMatrix(CrossProduct(vDir, vSide), vDir, vSide, mHead.GetTranslation());
        *pOut *= GetMatrix().GetInverseFast();
        return true;
    }

    if (mHeadLookState != AI::HEAD_LOOK_RIGHT && mHeadLookState != AI::HEAD_LOOK_LEFT)
    {
        return false;
    }
    if (mHeadLookState == AI::HEAD_LOOK_RIGHT)
    {
        fBlend = -fBlend;
    }
    const PblQuaternion q(PblVector3(1.0f, 0.0f, 0.0f), fBlend);
    *pOut = PblMatrix(q, PblVector3(0.0f, 0.0f, 0.0f));
    *pOut *= PblMatrix(*pHead);
    return true;
}

void AILowLevel::HeadLook_Glance(bool bRight, float fTurnToTime, float fStayTime, float fTurnBackTime)
{
    if (mHeadLookState == AI::HEAD_LOOK_RIGHT || mHeadLookState == AI::HEAD_LOOK_LEFT)
    {
        return;
    }
    mHeadLook_TurnToTime = fTurnToTime;
    mHeadLook_StayTime = fStayTime;
    mHeadLook_TurnBackTime = fTurnBackTime;
    mHeadLookState = bRight ? AI::HEAD_LOOK_RIGHT : AI::HEAD_LOOK_LEFT;
    mHeadLook_Time = fTurnToTime;
}

void AILowLevel::HeadLook_Object(const GameObject* pObj, float fTurnToTime, float fStayTime, float fTurnBackTime)
{
    if (mOwner->mLodState < 3)
    {
        return;
    }

    if (mHeadLookState == AI::HEAD_LOOK_OBJECT && mHeadLook_Object == pObj)
    {
        if (mHeadLook_TurnToTime > 0.0f)
        {
        }
        else if (mHeadLook_StayTime > 0.0f)
        {
            mHeadLook_Time = fStayTime;
        }
        else if (mHeadLook_TurnBackTime > 0.0f)
        {
            mHeadLook_Time = (mHeadLook_TurnToTime - mHeadLook_Time) / mHeadLook_TurnToTime * fTurnToTime;
            mHeadLook_TurnToTime = fTurnToTime;
        }
        else
        {
            return;
        }
    }
    else
    {
        mHeadLook_Object = pObj;
        mHeadLookState = AI::HEAD_LOOK_OBJECT;
        mHeadLook_Time = fTurnToTime;
        mHeadLook_TurnToTime = fTurnToTime;
    }
    mHeadLook_TurnBackTime = fTurnBackTime;
    mHeadLook_StayTime = fStayTime;
}
