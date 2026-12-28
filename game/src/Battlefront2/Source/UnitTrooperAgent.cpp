#include "UnitTrooperAgent.h"

#include "AILowLevel.h"
#include "AIUtil.h"
#include "AttackHelper.h"
#include "CommandPost.h"
#include "Controllable.h"
#include "Entity.h"
#include "EntityHover.h"
#include "EntitySoldier.h"
#include "EntityWalker.h"
#include "EventInfo.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "PathFinder.h"
#include "SquadCommands.h"
#include "UnitController.h"
#include "VehicleManager.h"

const char* UnitTrooperAgent::NFINAL_GetStateString(int) const
{
    return 0;
}

extern PblVector3 gVectorZero;

enum FormationType
{
    FT_RANDOM = 0,
    FT_SINGLEFILE = 1,
    FT_DOUBLEFILE = 2,
    FT_DOUBLEFILE_RAND = 3,
    FT_CIRCLE = 4,
    FT_CONVOY = 5,
    FT_FLYINGV = 6
};

namespace ReserveManager
{
    void UnreserveReserver(const GameObject* pReserver, ReserveType eType);
    int GetOpenReservableSlots(const GameObject* pObj, int iTeam, ReserveType eType);
    PblVector3 ReserveOffset(const GameObject* pTarget, const GameObject* pSelf, FormationType eFormation);
}

namespace CombatUtil
{
    float GetWeaponOptimalRange(const Controllable* pMe);
}

namespace VehicleManager
{
int RequestVehiclesInRange(const PblVector3& vPos, float fRadius, GameObject** ppOut, int iMax);
}

namespace
{

}

PblHash UnitTrooperAgent::rttiHashUnitTrooperAgent("UnitTrooperAgent");

const char UnitTrooperAgent::rttiNameUnitTrooperAgent[] = "UnitTrooperAgent";

UnitTrooperAgent::UnitTrooperAgent(UnitController* pCtrl, const CommandPost* pPost)
    : UnitAgent(pCtrl)
    , mPost(pPost)
    , mSnipeHelper(this)
    , mPatrolHelper(this)
    , mRepairHelper(this)
    , mMineHelper(this)
{
    mCurState = 1;
    mNextState = 1;
}

void UnitTrooperAgent::Kill()
{
    mSnipeHelper.Kill();
    mPatrolHelper.Kill();
    mMineHelper.Kill();
    UnitAgent::Kill();
}

float UnitTrooperAgent::GetUpdateRate() const
{
    return 2.0f;
}

void UnitTrooperAgent::EnterState()
{
    if (!(const CommandPost*)mPost)
    {
        if (mCurState != 100)
        {
            SetNextState(100);
        }
        return;
    }

    switch (mCurState)
    {
    case STATE_START:
    {
        auto pOwner = mCtrl->mOwner;
        if (AIUtil::IsNearPost(pOwner, mPost, gVectorZero))
        {
            SetNextState(STATE_Patrol);
        }
        else
        {
            SetNextState(STATE_Goto);
            SquadCommands::SquadCommandOrder order(
                SquadCommands::SC_FOLLOW, mCtrl->mOwner->mCharacter,
                mCtrl->mOwner->GetGameObject());
            SquadCommands::AIShoutOrder(order, 0.0f);
        }
        break;
    }

    case STATE_Goto:
        if (mRepairHelper.CheckForRecipientAndInit())
        {
            SetNextState(STATE_Aid);
            break;
        }
        mSnipeHelper.ResetHintCheckTime();
        mSrcPos = mCtrl->mOwner->GetMatrix().GetTranslation();
        mCPPos = AIUtil::GetCommandPostPos(mPost);
        mCPOffset = AIUtil::GetCommandPostOffset(mPost);
        mCPTime = GameLoop::GetMissionTime();
        GetLowLevel().SetNavigator_Goto(
            mCPPos + mCPOffset, 0, false,
            false);
        break;

    case STATE_Patrol:
        if (mRepairHelper.CheckForRecipientAndInit() == true)
        {
            SetNextState(STATE_Aid);
        }
        else
        {
            mPatrolHelper.HELPERInit(mPost);
        }
        break;
    }
}

void UnitTrooperAgent::ExitState()
{
    switch (mCurState)
    {
    case STATE_Convoy:
        ReserveManager::UnreserveReserver(mCtrl->mOwner->GetGameObject(), RT_FORMATION);
        break;
    case STATE_Patrol:
        mPatrolHelper.HELPERClean();
        break;
    case STATE_MineLaying:
        mMineHelper.HELPERClean();
        break;
    case STATE_Snipe:
        mSnipeHelper.HELPERClean();
        break;
    }
}

bool UnitTrooperAgent::CheckForVehicleConvoy()
{
    GameObject* pMe = mCtrl->mOwner->GetGameObject();
    if (!pMe->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        return false;
    }

    const PblVector3& myPos = mCtrl->mOwner->GetMatrix().GetTranslation();
    PblVector3 myDest = GetLowLevel().GetGlobalDest();
    float dx = myPos.x - myDest.x;
    float dy = myPos.y - myDest.y;
    float dz = myPos.z - myDest.z;
    if (dx * dx + dy * dy + dz * dz < 150.0f * 150.0f)
    {
        return false;
    }

    GameObject* nearby[10];
    int iCount = VehicleManager::RequestVehiclesInRange(myPos, 50.0f, nearby, 10);
    for (int i = 0; i < iCount; ++i)
    {
        GameObject* pObj = nearby[i];
        if (pMe == pObj)
        {
            continue;
        }
        if (!pObj->IsRtti(EntityHover::rttiHashEntityHover)
            && !pObj->IsRtti(EntityWalker::rttiHashEntityWalker))
        {
            continue;
        }
        if (pObj->GetMaxSpeed() > pMe->GetMaxSpeed())
        {
            continue;
        }
        if (!pObj->GetControllable())
        {
            continue;
        }
        UnitController* pCtrl = UnitControllerPtr(pObj->GetControllable()->mCtrl);
        if (!pCtrl)
        {
            continue;
        }

        PblVector3 vDest = pCtrl->mLowLevel.GetGlobalDest();
        float ex = vDest.x - myDest.x;
        float ey = vDest.y - myDest.y;
        float ez = vDest.z - myDest.z;
        if (ex * ex + ey * ey + ez * ez > 50.0f * 50.0f)
        {
            continue;
        }
        if (ReserveManager::GetOpenReservableSlots(pObj, pMe->GetTeam(), RT_FORMATION) > 0)
        {
            mConvoyParent = pObj;
            SetNextState(STATE_Convoy);
            return true;
        }
    }
    return false;
}

void UnitTrooperAgent::UpdateStatePostVision(float dt)
{
    if (!(const CommandPost*)mPost)
    {
        if (mCurState != 100)
        {
            SetNextState(100);
        }
        return;
    }

    AttackHelper& attack = mAttackHelper;
    switch (mCurState)
    {
    case STATE_START:
    case STATE_Goto:
    case STATE_Convoy:
    case STATE_Patrol:
    case 100:
        attack.Update();
        break;
    case STATE_Snipe:
        attack.UpdateTarget();
        attack.Aim();
        break;
    }

    switch (mCurState)
    {
    case STATE_Patrol:
    {
        if (mCtrl->mOwner->GetEntity()->IsRtti(EntityWalker::rttiHashEntityWalker)
            && mCtrl->mOwner->GetEntity()->GetEntityClass()->mId == 0x6fbcdecc  )
        {
            GetLowLevel().SetNavigator_Stationary();
            break;
        }
        if (mRepairHelper.CheckForRecipientAndInit())
        {
            SetNextState(STATE_Aid);
            break;
        }
        mPatrolHelper.FSMUpdate(dt, false);
        if (mPatrolHelper.IsDone())
        {
            SetNextState(100);
            break;
        }
        ControllableHeight eHeight = mPatrolHelper.HELPERGetHeight();
        if (mPatrolHelper.HELPERGetOverrideDefaultFacePos())
        {
            FaceTarget(eHeight, mPatrolHelper.HELPERGetDefaultFacePos());
        }
        else
        {
            FaceTarget(eHeight);
        }
        break;
    }

    case STATE_Goto:
    {
        if (CheckForVehicleConvoy())
        {
            break;
        }
        if (mSnipeHelper.LookForSnipeHintAndInit() == true)
        {
            SetNextState(STATE_Snipe);
            break;
        }
        if (mRepairHelper.CheckForRecipientAndInit())
        {
            SetNextState(STATE_Aid);
            break;
        }
        if (GetLowLevel().IsAtDest() && GetLowLevel().IsNavigatorFailedPath())
        {
            SetNextState(100);
            break;
        }
        auto pOwner = mCtrl->mOwner;
        if (AIUtil::IsNearPost(pOwner, mPost, mCPOffset) || GetLowLevel().IsAtDest())
        {
            SetNextState(STATE_Patrol);
            break;
        }

        if (AIUtil::IsVehicle(mCtrl->mOwner->GetGameObject()))
        {
            Controllable* pSelf = mCtrl->mOwner;
            AILowLevel& lowLevel = GetLowLevel();
            const PblVector3& pos = pSelf->GetMatrix().GetTranslation();
            PblVector3 vDelta = pos - lowLevel.GetGlobalDest();
            if (mCtrl->mOwner->GetCurWpn())
            {
                float fRange = CombatUtil::GetWeaponOptimalRange(mCtrl->mOwner);
                if (fRange * fRange > SquaredLength(vDelta))
                {
                    AILowLevel& pathLowLevel = GetLowLevel();
                    Controllable* pVehicle = mCtrl->mOwner;
                    const PblVector3& from = pVehicle->GetMatrix().GetTranslation();
                    if (!PathFinder::TestTrivialStraightLineHit(
                            from, pathLowLevel.GetGlobalDest(),
                            pVehicle->GetGameObject()))
                    {
                        GetLowLevel().Navigator_Wait(5.0f);
                    }
                }
            }
        }

        auto pMover = mCtrl->mOwner;
        if (AIUtil::HasCPMoved(mPost, pMover, mCPPos, mCPTime, mSrcPos))
        {
            SetNextState(STATE_Goto);
        }
        else if (mMineHelper.CheckForHintsAndInit())
        {
            SetNextState(STATE_MineLaying);
        }
        else
        {
            FaceTarget(HEIGHT_STAND);
        }
        break;
    }

    case STATE_Convoy:
    {
        if (!(GameObject*)mConvoyParent || !mConvoyParent->GetControllable()
            || !mConvoyParent->GetControllable()->mCtrl)
        {
            SetNextState(STATE_Goto);
            break;
        }
        float fDist = (AIUtil::GetCollisionRadius(mCtrl->mOwner->GetGameObject())
                       + AIUtil::GetCollisionRadius((GameObject*)mConvoyParent))
                      * 2.5f;
        PblVector3 vFollow = ReserveManager::ReserveOffset(
            (GameObject*)mConvoyParent, mCtrl->mOwner->GetGameObject(),
            FT_CONVOY) * fDist;
        vFollow.MulZ(0.3f);
        GetLowLevel().SetNavigator_FollowTarget((GameObject*)mConvoyParent, vFollow);
        break;
    }

    case STATE_MineLaying:
        mMineHelper.FSMUpdate(dt, false);
        if (mRepairHelper.CheckForRecipientAndInit())
        {
            SetNextState(STATE_Aid);
        }
        else if (mMineHelper.IsDone())
        {
            SetNextState(STATE_Goto);
        }
        else
        {
            GetLowLevel().SetHeadingDefault();
            GetLowLevel().SetHeight(HEIGHT_STAND);
        }
        break;

    case STATE_Snipe:
        mSnipeHelper.FSMUpdate(dt, false);
        if (mSnipeHelper.IsDone())
        {
            SetNextState(STATE_Goto);
        }
        else
        {
            attack.Fire();
        }
        break;

    case STATE_Aid:
        if (!mRepairHelper.Update(dt))
        {
            SetNextState(STATE_Goto);
        }
        break;
    }
}

int UnitTrooperAgent::EventHandler(AI::EventInfo* pInfo)
{
    bool bInterrupt;

    switch (pInfo->mType)
    {
    case AI::EVT_EmptyVehicle:
        if (mCurState == STATE_Patrol)
        {
            bInterrupt = mPatrolHelper.HELPERVehicleNearbyInterrupt((GameObject*)pInfo->mGameObject);
        }
        else if (mCurState == STATE_MineLaying)
        {
            bInterrupt = mMineHelper.HELPERVehicleNearbyInterrupt((GameObject*)pInfo->mGameObject);
        }
        else if (mCurState == STATE_Snipe)
        {
            bInterrupt = mSnipeHelper.HELPERVehicleNearbyInterrupt((GameObject*)pInfo->mGameObject);
        }
        else
        {
            return UnitAgent::EventHandler(pInfo);
        }
        if (bInterrupt)
        {
            return UnitAgent::EventHandler(pInfo);
        }
        return 0;

    case AI::EVT_Grenade:
        if (mCurState == STATE_Patrol)
        {
            bInterrupt = mPatrolHelper.HELPERGrenadeEventInterrupt();
        }
        else if (mCurState == STATE_MineLaying)
        {
            bInterrupt = mMineHelper.HELPERGrenadeEventInterrupt();
        }
        else if (mCurState == STATE_Snipe)
        {
            bInterrupt = mSnipeHelper.HELPERGrenadeEventInterrupt();
        }
        else if (mCurState == STATE_Goto)
        {
            if (AreNearbyUnitsInCombat())
            {
                return 0;
            }
            return UnitAgent::EventHandler(pInfo);
        }
        else
        {
            return UnitAgent::EventHandler(pInfo);
        }
        if (bInterrupt)
        {
            return UnitAgent::EventHandler(pInfo);
        }

    case AI::EVT_Damaged:
    {
        const AI::EventInfo_Damaged* pDamaged = (const AI::EventInfo_Damaged*)pInfo;
        if (mCurState == STATE_Patrol)
        {
            bInterrupt = mPatrolHelper.HELPERDamagedInterrupt(pDamaged->mIsShot, pInfo->mPos);
        }
        else if (mCurState == STATE_MineLaying)
        {
            bInterrupt = mMineHelper.HELPERDamagedInterrupt(pDamaged->mIsShot, pInfo->mPos);
        }
        else if (mCurState == STATE_Snipe)
        {
            bInterrupt = mSnipeHelper.HELPERDamagedInterrupt(pDamaged->mIsShot, pInfo->mPos);
        }
        else if (mCurState == STATE_Goto)
        {
            if (!AreNearbyUnitsInCombat())
            {
                return UnitAgent::EventHandler(pInfo);
            }
            bInterrupt = false;
        }
        else
        {
            return UnitAgent::EventHandler(pInfo);
        }
        if (bInterrupt)
        {
            return UnitAgent::EventHandler(pInfo);
        }
        DamagedEventPlayerCentricness(pInfo);
        PlayDamageEventVO(pInfo);
        return 0;
    }

    case AI::EVT_Vision_CanSeeEnemy:
        if (mCurState == STATE_Patrol)
        {
            bInterrupt = mPatrolHelper.HELPERSeeEnemyInterrupt((GameObject*)pInfo->mGameObject);
        }
        else if (mCurState == STATE_MineLaying)
        {
            bInterrupt = mMineHelper.HELPERSeeEnemyInterrupt((GameObject*)pInfo->mGameObject);
        }
        else if (mCurState == STATE_Snipe)
        {
            bInterrupt = mSnipeHelper.HELPERSeeEnemyInterrupt((GameObject*)pInfo->mGameObject);
        }
        else if (mCurState == STATE_Goto)
        {
            if (AreNearbyUnitsInCombat())
            {
                return 0;
            }
            return UnitAgent::EventHandler(pInfo);
        }
        else
        {
            return UnitAgent::EventHandler(pInfo);
        }
        if (bInterrupt)
        {
            return UnitAgent::EventHandler(pInfo);
        }

    case AI::EVT_Audible_CanHearEnemy:
        if (mCurState == STATE_Patrol)
        {
            bInterrupt = mPatrolHelper.HELPERHearEnemyInterrupt((GameObject*)pInfo->mGameObject);
        }
        else if (mCurState == STATE_MineLaying)
        {
            bInterrupt = mMineHelper.HELPERHearEnemyInterrupt((GameObject*)pInfo->mGameObject);
        }
        else if (mCurState == STATE_Snipe)
        {
            bInterrupt = mSnipeHelper.HELPERHearEnemyInterrupt((GameObject*)pInfo->mGameObject);
        }
        else if (mCurState == STATE_Goto)
        {
            if (AreNearbyUnitsInCombat())
            {
                return 0;
            }
            return UnitAgent::EventHandler(pInfo);
        }
        else
        {
            return UnitAgent::EventHandler(pInfo);
        }
        if (bInterrupt)
        {
            return UnitAgent::EventHandler(pInfo);
        }
        return 0;

    default:
        return UnitAgent::EventHandler(pInfo);
    }
}
