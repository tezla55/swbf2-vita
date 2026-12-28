#include "stage4_prof.h"
#include "AmmoCounter.h"
#include "WeaponInvisibility.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblVector.h"

#include <float.h>
#include <new>

#include "AIGoal.h"
#include "AILowLevel.h"
#include "AIUtil.h"
#include "AttackHelper.h"
#include "Character.h"
#include "CollisionObject.h"
#include "CommandPost.h"
#include "Controllable.h"
#include "ControllerManager.h"
#include "Damageable.h"
#include "Entity.h"
#include "EntityCarrier.h"
#include "EntityHover.h"
#include "EntitySoldier.h"
#include "EntityWalker.h"
#include "EventInfo.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "CameraManager.h"
#include "SquadCommands.h"
#include "Team.h"
#include "Thread.h"
#include "RedEngineFL/Portals/Portal.h"
#include "UnitBoardAgent.h"
#include "UnitCTFOffenseAgent.h"
#include "UnitCombatAgent.h"
#include "UnitDeathmatchAgent.h"
#include "UnitDefendAgent.h"
#include "UnitDestroyAgent.h"
#include "UnitFollowAgent.h"
#include "UnitHoldAgent.h"
#include "UnitRandomAgent.h"
#include "UnitTrooperAgent.h"
#include "UnitUnBoardAgent.h"
#include "UnitWaitAgent.h"
#include "UnitWaitSecondaryAgent.h"
#include "EntityBuildingArmed.h"
#include "OrdnanceEmitter.h"
#include "WeaponDispenser.h"

namespace AudibleManager
{
void UpdateAudience(Controller* pCtrl);
}
namespace VisionManager
{
void RemoveRequests(UnitController* pCtrl);
void UpdatePotentiallyVisible(UnitController* pCtrl);
}

namespace AI
{
enum AIAffil
{
    AFFIL_ENEMY = 1,
    AFFIL_NEUTRAL = 2,
    AFFIL_ALLY = 4,
    AFFIL_ALLYNEUTRAL = 6,
    AFFIL_ALL = 7
};
}

namespace ControllerManager
{

int GetUnitsInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                    int iMax, const Team* pTeam, AI::AIAffil eAffil);
}

namespace AIUtil
{
bool __fastcall ShouldStayInVehicle(const Controllable* pMe);
}

namespace AIUtil
{
bool __cdecl CanPotentiallySee(const Controllable* pMe, const GameObject* pObject, float* pOut);
}

namespace AIDebug
{
bool SkipCameraForLODs();
}

bool AIDebug::SkipCameraForLODs()
{
    return false;
}

void UnitController::ResetFriendlyList()
{
    mFriendlyCount = 0;
}

namespace
{

    inline const PblVector3& GetPosition(const GameObject* pObject)
    {
    return ((const CollisionObject*)pObject)->GetPosition();
    }

    GameObject* Resolve(PblHandle<GameObject>& h)
    {
        GameObject* pObject = h.mObject;
        if (pObject)
        {
        if (pObject->GetHandleId() == h.mSavedHandleId)
        {
                return pObject;
        }
            h.mObject = 0;
            h.mSavedHandleId = 0;
        }
        return 0;
    }

}

PblHash UnitController::rttiHashUnitController("UnitController");

const char UnitController::rttiNameUnitController[] = "UnitController";

MemoryPool UnitController::sMemoryPool("UnitController", sizeof(UnitController));

static int GetLODDistHigh()
{
    return AIUtil::IsUberMode() ? 5 : 25;
}

static int GetLODDistLow()
{
    return AIUtil::IsUberMode() ? 20 : 100;
}

UnitController* UnitControllerPtr(Controller* pController)
{
    if (pController && pController->IsRtti(UnitController::rttiHashUnitController))
    {
        return (UnitController*)pController;
    }
    return 0;
}

const UnitController* UnitControllerPtr(const Controller* pController)
{
    if (pController && pController->IsRtti(UnitController::rttiHashUnitController))
    {
        return (const UnitController*)pController;
    }
    return 0;
}

UnitController* UnitControllerPtr(Controllable* pControllable)
{
    if (pControllable && pControllable->mCtrl &&
        pControllable->mCtrl->IsRtti(UnitController::rttiHashUnitController))
    {
        return (UnitController*)pControllable->mCtrl;
    }
    return 0;
}

const UnitController* UnitControllerPtr(const Controllable* pControllable)
{
    if (pControllable && pControllable->mCtrl &&
        pControllable->mCtrl->IsRtti(UnitController::rttiHashUnitController))
    {
        return (const UnitController*)pControllable->mCtrl;
    }
    return 0;
}

UnitController::UnitController(Controllable* pOwner)
    : Controller(pOwner), mLowLevel(this)
{

    mOwner = pOwner;
    mAgent = 0;
    mLodHumanPlayer = 0;
    mCrowdCheckTime = -100.0f;
    if (mOwner->GetEntity()->IsRtti(EntityWalker::rttiHashEntityWalker) ||
        mOwner->GetEntity()->IsRtti(EntityHover::rttiHashEntityHover) ||
        mOwner->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
    {
        mJustEnteredVehicleGoToPickupAgent = true;
    }
    else
    {
        mJustEnteredVehicleGoToPickupAgent = false;
    }
    mLookAheadOnly = false;
    SetRandomSeed(AIUtil::GetRandomInt(0, 100));
    const PblMatrix& rOwnerMatrix = mOwner->GetMatrix();
    mOriginalAheadDir = rOwnerMatrix.GetZAxis();
    mSkip = false;
    mFriendlyCount = 0;
    mUpdateRate = 0.5f;
    mLodState = AILOD_NORMAL;
    mLowLevelUpdateSkips = 0;
    mLowLevelUpdateSkipDt = 0.0f;
    mVisionSkip = 0;
    mLastUpdateTime = GameLoop::GetMissionTime();
    mNextUpdateTime = GameLoop::GetMissionTime();
}

UnitController::~UnitController()
{
    DeleteAgent();
}

void UnitController::KillController()
{
    if (mAgent)
    {
        mAgent->Kill();
    }
    Fsm::Kill();
}

void UnitController::DeleteAgent()
{
    if (mAgent)
    {
        delete mAgent;
        mAgent = 0;
    }
}

float UnitController::GetUpdateRate() const
{
    float fAgentRate = 1.0f;
    if (mAgent)
    {
        fAgentRate = mAgent->GetUpdateRate();
    }
    float fIntervals[5] = { 4.0f, 3.0f, 2.0f, 1.0f, 0.25f };
    return fIntervals[mLodState] * fAgentRate;
}

void UnitController::EnterCombat()
{
    mAgent = new UnitCombatAgent(this, *(const UnitCombatInfo*)GetCurCmd());
}

PblHandle<GameObject> UnitFollowInfo::GetWho() const
{
    return mWho;
}

void UnitController::EnterState()
{
    switch (mCurState)
    {
    case STATE_WAIT:
        mAgent = new UnitWaitAgent(this);
        break;
    case STATE_COMBAT:
        EnterCombat();
        return;
    case STATE_CAPTURECP:
    {
        const CommandPost* pPost =
            ((const UnitCaptureCPInfo*)GetCurCmd())->GetCommandPost();
        if (!pPost)
        {
            return;
        }
        mAgent = new UnitTrooperAgent(this, pPost);
        break;
    }
    case STATE_WAIT_SECONDARY:
    {

        mAgent = new UnitWaitSecondaryAgent(this, GetCurCmd()->GetParam() / 1000.0f,
                                            (GetCurCmd()->GetParam() & 1) != 0);
        break;
    }
    case STATE_BOARD:
    {
        const UnitBoardInfo* pInfo = (const UnitBoardInfo*)GetCurCmd();
        GameObject* pVehicle = pInfo->GetVehicle();
        mAgent = new UnitBoardAgent(this, pVehicle, pInfo->GetVOResponseHandle());
        break;
    }
    case STATE_UNBOARD:
        mAgent = new UnitUnBoardAgent(this);
        break;
    case STATE_SC_HOLD:
        mAgent = new UnitHoldAgent(this);
        break;
    case STATE_SC_FOLLOW:
    {
        const UnitFollowInfo* pInfo = (const UnitFollowInfo*)GetCurCmd();
        mAgent = new UnitFollowAgent(this, (GameObject*)pInfo->GetWho(),
                                     pInfo->GetParam() != 0);
        break;
    }
    case STATE_RANDOM:
        mAgent = new UnitRandomAgent(this);
        break;
    case STATE_CTFOFFENSE:
    {
        const UnitGoalAgentInfo* pInfo = (const UnitGoalAgentInfo*)GetCurCmd();
        mAgent = new UnitCTFOffenseAgent(this, pInfo->GetFlag(), pInfo->GetPos());
        break;
    }
    case STATE_DEATHMATCH:
        mAgent = new UnitDeathmatchAgent(this);
        break;
    case STATE_DEFEND:
    {
        AI::GoalTarget target(AI::GTT_NONE);
        ((const UnitGoalAgentInfo*)GetCurCmd())->GetGoalTarget(target);
        mAgent = new UnitDefendAgent(this, target);
        break;
    }
    case STATE_DESTROY:
    {
        AI::GoalTarget target(AI::GTT_NONE);
        ((const UnitGoalAgentInfo*)GetCurCmd())->GetGoalTarget(target);
        mAgent = new UnitDestroyAgent(this, target);
        break;
    }
    }
}

void UnitController::ExitState()
{
    if (mAgent)
    {
        mAgent->Kill();
    }
    DeleteAgent();
}

void UnitController::UpdateState(float dt)
{
    if (mAgent)
    {
        mCommandDone = mAgent->Update(dt, false);
    }
}

void UnitController::UpdateHighLevel()
{
    S4P_SCOPE(s4p_aih, PF_AIHIGH);
    float fTime = GameLoop::GetMissionTime();
    float dt = fTime - mLastUpdateTime;
    mLastUpdateTime = fTime;

    mOwner->GetGameObject();
    const GameObject* pObj = mOwner->GetGameObject();
    if (!pObj->IsAlive())
    {
        mNextUpdateTime = fTime + 100000.0f;
        return;
    }

    mOwner->ResetControls();

    if (mJustEnteredVehicleGoToPickupAgent)
    {
        AI::EventInfo info(AI::EVT_Vehicle_WaitForPickUp, 4.0f, 0);
        if (SendEvent(&info))
        {
            mJustEnteredVehicleGoToPickupAgent = false;
        }
    }

    UpdateLodState();
    UpdateFreeSpace();
    AudibleManager::UpdateAudience(this);

    if (Character* pCharacter = mOwner->mCharacter)
    {
        pCharacter->mAdrenaline.Update(dt, mOwner->GetGameObject());
    }

    mThreatManager.Update(dt, this);
    CommandFsm::FSMUpdate(dt, false);
    UpdateInvisibility();
    UseBuffs();
    UseAutoTurrets();
    mOwner->SetCurrentCollision(0);

    if (mOwner->GetGameObject() && AIUtil::IsEndGame(0) &&
        !AIUtil::ShouldStayInVehicle(mOwner))
    {
        mLowLevel.SetExitVehicle(0);
    }

    VisionManager::RemoveRequests(this);
    VisionManager::UpdatePotentiallyVisible(this);
    mNextUpdateTime = GetUpdateRate() + fTime;
}

void UnitController::UpdateLowLevel(float dt)
{
    S4P_SCOPE(s4p_ail, PF_AILOW);
    mLowLevelUpdateSkipDt = dt + mLowLevelUpdateSkipDt;
    if (--mLowLevelUpdateSkips >= 0)
    {
        mLowLevel.UpdateSkip();
        return;
    }

    switch (mLodState)
    {
    case AILOD_WICKED_LOW:
    case AILOD_LOWER:
        mLowLevelUpdateSkips = 4;
        break;
    case AILOD_LOW:
        mLowLevelUpdateSkips = 2;
        break;
    default:
        mLowLevelUpdateSkips = 0;
        break;
    }

    mOwner->GetGameObject();
    UpdateTargetBubbleSize(mLowLevelUpdateSkipDt);
    UpdateTotalVisFactor();
    mLowLevel.Update(mLowLevelUpdateSkipDt);
    mLowLevelUpdateSkipDt = 0.0f;
}

bool UnitController::IsInCombat() const
{
    return mCurState == STATE_COMBAT;
}

bool UnitController::IsAgentDone()
{
    return mAgent && mAgent->IsDone();
}

CmdInfo UnitController::CopyCurCmd() const
{
    CmdInfo cmd;
    if ((unsigned int)GetCurCmd()->GetCommand() <= CMD_SC_END)
    {
        cmd = *GetCurCmd();
    }
    return cmd;
}

const UnitCmdInfo* UnitController::GetCurCmd() const
{
    return (const UnitCmdInfo*)(&mCurCmd);
}

const SquadCommands::SquadCommandOrder& UnitController::GetLastSquadCommand()
{
    return mLastSquadCommand;
}

const GameObject* UnitController::GetAttackHelperTarget() const
{
    if (!mAgent)
    {
        return 0;
    }
    const GameObject* obj = mAgent->mAttackHelper.GetTarget();
    return AIUtil::GetAlivePtr(obj, false);
}

const GameObject* UnitController::GetAttackHelperVisibleTarget() const
{
    if (!mAgent)
    {
        return 0;
    }
    const GameObject* obj = mAgent->mAttackHelper.GetVisibleTarget();
    return AIUtil::GetAlivePtr(obj, false);
}

const PblVector3& UnitController::GetAttackHelperTargetLastSeenPosition() const
{
    if (!mAgent)
    {
        return gMatrixIdentity.GetTranslation();
    }
    return mAgent->mAttackHelper.GetLastSeenTargetPos();
}

void UnitController::ForceSetAttackHelperTarget(const GameObject* pTarget)
{
    if (mAgent)
    {
        mAgent->mAttackHelper.SetVisibleTarget(pTarget);
    }
}

void UnitController::UpdateLodState()
{
    if (GameLoop::GetMissionTime() < mLodStateUpdateTime + 0.5f)
    {
        return;
    }
    mLodStateUpdateTime = GameLoop::GetMissionTime();

    AILodState iLod = AILOD_WICKED_LOW;
    const PblMatrix& mMyMatrix = mOwner->GetMatrix();
    const PblVector3& vMyPos = mMyMatrix.GetTranslation();
    float fClosestDistSq = FLT_MAX;
    mLodHumanPlayer = 0;

    for (int i = 0; i < Character::sCharacterLimit; i++)
    {
        const Character* pCharacter = Character::GetPtr(i);
        if (pCharacter->mPlayerId < 0 || !pCharacter->GetControllable())
        {
            continue;
        }

        int iCharLod = AILOD_NORMAL;
        const PblVector3& vPos = pCharacter->GetControllable()->GetMatrix().GetTranslation();
        float dx = vPos.x - vMyPos.x;
        float dy = vPos.y - vMyPos.y;
        float dz = vPos.z - vMyPos.z;
        float fDistSq = dx * dx + dy * dy + dz * dz;
        int iHigh = GetLODDistHigh();
        if ((float)(iHigh * iHigh) > fDistSq)
        {
            iCharLod = AILOD_HIGH;
        }
        else
        {
            int iLow = GetLODDistLow();
            if (fDistSq > (float)(iLow * iLow))
            {
                iCharLod = AILOD_LOW;
            }
        }

        if (!AIUtil::CanPotentiallySee(mOwner, pCharacter->GetControllable()->GetGameObject(), 0))
        {
            iCharLod--;
        }

        const GameObject* pSceneObj = pCharacter->GetControllable()->GetGameObject();
        if (pSceneObj->PortalActive() && !pSceneObj->IsActive(pvs::GetCurrentFrame_()))
        {
            iCharLod--;
        }

        if (iLod > iCharLod)
        {
            iCharLod = iLod;
        }
        iLod = (AILodState)iCharLod;
        if (fClosestDistSq > fDistSq)
        {
            fClosestDistSq = fDistSq;
            mLodHumanPlayer = pCharacter;
        }
        if (iLod == AILOD_HIGH)
        {
            break;
        }
    }

    if (!AIDebug::SkipCameraForLODs() && iLod != AILOD_HIGH)
    {
        float fRadius = AIUtil::GetCollisionRadius(mOwner->GetGameObject()) * 3.0f;
        if (CameraManager::sInstance->IsInsideAnyCamera(vMyPos, fRadius, (float)GetLODDistLow()))
        {
            iLod = AILOD_NORMAL;
            if (CameraManager::sInstance->IsInsideAnyCamera(vMyPos, fRadius, (float)GetLODDistHigh()))
            {
                iLod = AILOD_HIGH;
            }
        }
    }

    mLodState = iLod;
}

int UnitController::GetRandomSeed() const
{
    return mSeed;
}

void UnitController::SetRandomSeed(int iSeed)
{
    mSeed = iSeed;
}

int UnitController::SendEvent(AI::EventInfo* pInfo)
{
    int iResult = 0;
    if (mAgent)
    {
        iResult = mAgent->EventHandler(pInfo);
        if (pInfo->mNextCmd.GetCmdType() != CMD_NONE)
        {
            if (mAgent->ShouldQueueCurCmd(pInfo->mNextCmd))
            {
                CmdInfo curCmd = mAgent->mCtrl->CopyCurCmd();
                mAgent->mCtrl->PrependQueueCommands(curCmd, pInfo->mNextCmd);
            }
            else
            {
                mAgent->mCtrl->PrependQueueCommand(pInfo->mNextCmd);
            }

            if (mLodState >= 3)
            {
                ControllerManager::RequestControllerUpdateASAP(this);
            }
        }
    }
    return iResult;
}

int UnitController::SendEvent(AI::EventInfo* pInfo) const
{
    if (mAgent)
    {
        return mAgent->EventHandler(pInfo);
    }
    return 0;
}

void UnitController::SetLastShotDist(float fDistSq)
{
    mLastShotDistSq = fDistSq;
    mLastShotDistPos = mOwner ? mOwner->GetMatrix().GetTranslation() : gMatrixIdentity.GetTranslation();
    mLastShotDistTime = GameLoop::GetMissionTime();
}

bool UnitController::IsTargetLOSPossiblyBlocked()
{
    if (GameLoop::GetMissionTime() - 2.0f > mLastShotDistTime)
    {
        return false;
    }

    const GameObject* pTarget = GetAttackHelperTarget();
    if (!pTarget || !mOwner)
    {
        return false;
    }

    const PblVector3& vMyPos = mOwner->GetMatrix().GetTranslation();
    if (SquaredLength(vMyPos - mLastShotDistPos) > 1.0f)
    {
        return false;
    }

    float fDistSq = SquaredLength(GetPosition(pTarget) - vMyPos);
    if (fDistSq < 4.0f)
    {
        return false;
    }
    if (fDistSq > mLastShotDistSq * 4.0f)
    {
        return true;
    }
    return false;
}

void UnitController::UpdateInvisibility()
{
    if (!mOwner || !mOwner->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        return;
    }
    if (mThreatManager.GetVisibleObject())
    {
        return;
    }

    for (int i = 0; i < mOwner->GetWeaponCount(); ++i)
    {
        if (mOwner->GetWeaponPtr(i)->IsRtti(WeaponInvisibility::rttiHashWeaponInvisibility))
        {
            GetLowLevel().SetNextWeapon(i);
            GetLowLevel().SetFireRequest(true, false);
        }
    }
}

void UnitController::UseBuffs()
{
    if (!mOwner || !mOwner->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        return;
    }
    if (!mThreatManager.GetVisibleObject())
    {
        return;
    }

    for (int i = 0; i < mOwner->GetWeaponCount(); ++i)
    {
        Weapon* pWeapon = mOwner->GetWeaponPtr(i);
        const WeaponClass* pClass = pWeapon->mClass;
        if (pWeapon->CheckOverheat())
        {
            continue;
        }
        if (pClass->mOrdnanceClass &&
            pClass->mOrdnanceClass->IsRtti(OrdnanceEmitterClass::rttiHashOrdnanceEmitterClass) &&
            (pClass->mTargetSides & 4) && (pClass->mAITargetTypes & 1))
        {
            GameObject* apUnits[3];
            Controllable* pOwner = mOwner;
            const Team* pTeam = Team::GetPtr(pOwner->GetGameObject()->GetTeam());
            if (ControllerManager::GetUnitsInRange(pOwner->GetMatrix().GetTranslation(), pClass->mMaxRange, apUnits, 3,
                                                   pTeam, AI::AFFIL_ALLYNEUTRAL) < 3)
            {
                return;
            }
            mLowLevel.SetNextWeapon(i);
            mLowLevel.SetFireRequest(true, false);
        }
    }
}

void UnitController::UseAutoTurrets()
{
    if (!mOwner || !mOwner->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        return;
    }

    const GameObject* pTarget = mThreatManager.GetVisibleObject();
    const Controllable* pTargetCtl = pTarget ? pTarget->GetControllable() : 0;
    const Controller* pTargetCtrl = pTargetCtl ? pTargetCtl->mCtrl : 0;
    if (!pTargetCtrl || !pTargetCtrl->IsInCrowd())
    {
        return;
    }
    if (!pTarget->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        return;
    }

    for (int i = 0; i < mOwner->GetWeaponCount(); ++i)
    {
        const Weapon* pWeapon = mOwner->GetWeaponPtr(i);
        const WeaponClass* pClass = pWeapon->mClass;
        if (!pClass || pWeapon->CheckOverheat())
        {
            continue;
        }
        const AmmoCounter* pAmmo = pWeapon->m_pAmmoCounter;
        float fAmmoPerRound = pAmmo->m_pClass->mAmmoPerRound;
        if (fAmmoPerRound > pAmmo->mCurClip && fAmmoPerRound > pAmmo->mNumClips)
        {
            continue;
        }
        if (pClass->IsRtti(WeaponDispenserClass::rttiHashWeaponDispenserClass))
        {
            EntityClass* pDispense = ((const WeaponDispenserClass*)pClass)->mDispenseClass;
            if (pDispense && pDispense->IsRtti(EntityBuildingArmedClass::GetRtti()) &&
                (pClass->mAITargetTypes & 1))
            {
                AILowLevel* pLowLevel = &mLowLevel;
                pLowLevel->SetNextWeapon(i);
                pLowLevel->SetFireRequest(true, false);
            }
        }
    }
}

int UnitController::GetFriendlyFireCount() const
{
    return mFriendlyCount;
}

void UnitController::AddFriendlyFire(const GameObject* pObject)
{
    if (mFriendlyCount < 8)
    {
        mFriendly[mFriendlyCount++] = pObject;
    }
}

const GameObject* UnitController::GetFriendlyFire(int iIndex)
{
    if (iIndex < mFriendlyCount)
    {
        return ((PblHandle<const GameObject>*)mFriendly)[iIndex];
    }
    return 0;
}

bool UnitController::IsLookAheadOnly() const
{
    return mLookAheadOnly;
}

const PblVector3& UnitController::GetOriginalAheadDir() const
{
    return mOriginalAheadDir;
}
