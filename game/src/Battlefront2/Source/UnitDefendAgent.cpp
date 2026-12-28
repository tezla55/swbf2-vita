#include "UnitDefendAgent.h"
#include "EventInfo.h"
#include "UnitCmdInfo.h"
#include "UnitController.h"
#include "AILowLevel.h"
#include "AttackHelper.h"

PblHash UnitDefendAgent::rttiHashUnitDefendAgent("UnitDefendAgent");

const char UnitDefendAgent::rttiNameUnitDefendAgent[] = "UnitDefendAgent";

UnitDefendAgent::UnitDefendAgent(UnitController* pCtrl, const AI::GoalTarget& target)
    : UnitAgent(pCtrl),
      mDefendHelper(this),
      mCombatHelper(this),
      mTarget(AI::GTT_NONE),
      mMaintainVisualContact(true)
{
    mTarget = target;
    mCurState = 1;
    mNextState = 2;
}

void UnitDefendAgent::Kill()
{
    mDefendHelper.Kill();
    mCombatHelper.Kill();
    UnitAgent::Kill();
}

float UnitDefendAgent::GetUpdateRate() const
{
    switch (mCurState)
    {
    case 2:
        return mDefendHelper.GetUpdateRate();
    case 3:
        return 0.8f;
    default:
        return 1.5f;
    }
}

void UnitDefendAgent::EnterState()
{
    switch (mCurState)
    {
    case 2:
        mDefendHelper.Init(mTarget);
        break;
    case 3:
        if (mCombatCmd.GetCmdType() == CMD_NONE)
        {
            mCombatCmd = UnitCombatInfo(UnitCombatInfo::ENGAGE);
        }
        mCombatHelper.Init((const UnitCombatInfo&)mCombatCmd);
        break;
    }
}

void UnitDefendAgent::ExitState()
{
    switch (mCurState)
    {
    case 2:
        mDefendHelper.Clean();
        break;
    case 3:
        mCombatHelper.Clean();
        break;
    }
}

void UnitDefendAgent::UpdateStatePostVision(float dt)
{
    if (mCurState != 3)
    {
        mAttackHelper.Update();
    }
    mCtrl->mLowLevel.SetHeight(HEIGHT_STAND);

    switch (mCurState)
    {
    case 2:
        mDefendHelper.FSMUpdate(dt, false);
        if (mDefendHelper.IsDone())
        {
            SetNextState(100);
        }
        break;
    case 3:
        mCombatHelper.FSMUpdate(dt, false);
        if (mCombatHelper.IsDone())
        {
            SetNextState(2);
        }
        break;
    }
}

int UnitDefendAgent::EventHandler(AI::EventInfo* pInfo)
{
    int iResult;
    switch (mCurState)
    {
    case 2:
        iResult = mDefendHelper.EventHandler(pInfo);
        if (iResult != AI::EVT_NotHandled)
        {
            return iResult;
        }
        break;
    case 3:
        iResult = mCombatHelper.EventHandler(pInfo);
        if (iResult != AI::EVT_NotHandled)
        {
            return iResult;
        }
        break;
    }

    switch (pInfo->mType)
    {
    case AI::EVT_Grenade:
    case AI::EVT_Damaged:
    case AI::EVT_Vision_CanSeeEnemy:
    case AI::EVT_Audible_CanHearEnemy:
    case AI::EVT_EndInvisibility:
        if (UnitAgent::EventHandler(pInfo) == AI::EVT_Handled)
        {
            pInfo->mNextCmd = UnitCmdInfo(CMD_NONE, NULL, PblVector3(0, 0, 0), NULL);
            if (mCurState != 3)
            {
                mCombatCmd = pInfo->mNextCmd;
                SetNextState(3);
                return AI::EVT_Handled;
            }
        }
        return AI::EVT_Ignored;

    default:
        return UnitAgent::EventHandler(pInfo);
    }
}

const char* UnitDefendAgent::NFINAL_GetStateString(int iState) const
{
    return 0;
}
