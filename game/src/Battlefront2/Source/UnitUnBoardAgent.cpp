#include "UnitUnBoardAgent.h"
#include "AILowLevel.h"
#include "AttackHelper.h"

PblHash UnitUnBoardAgent::rttiHashUnitUnBoardAgent("UnitUnBoardAgent");

const char UnitUnBoardAgent::rttiNameUnitUnBoardAgent[] = "UnitUnBoardAgent";

bool UnitUnBoardAgent::ShouldQueueCurCmd(const UnitCmdInfo& cmd) const
{
    return false;
}

UnitUnBoardAgent::UnitUnBoardAgent(UnitController* pCtrl)
    : UnitAgent(pCtrl)
{
    mCurState = 1;
    mNextState = 1;
}

void UnitUnBoardAgent::EnterState()
{
    switch (mCurState)
    {
    case 1:
        GetLowLevel().SetExitVehicle(0);
        break;
    }
}

void UnitUnBoardAgent::ExitState()
{
}

void UnitUnBoardAgent::UpdateStatePostVision(float dt)
{
    if (mCurState != 100)
    {
        mAttackHelper.Update();
    }
}

int UnitUnBoardAgent::EventHandler(AI::EventInfo* pInfo)
{
    switch (pInfo->mType)
    {
    case AI::EVT_Damaged:
        PlayDamageEventVO(pInfo);

    case AI::EVT_EmptyVehicle:
    case AI::EVT_Grenade:
    case AI::EVT_Audible_CanHearEnemy:
    case AI::EVT_EndInvisibility:
        return 0;

    default:
        return UnitAgent::EventHandler(pInfo);
    }
}

const char* UnitUnBoardAgent::NFINAL_GetStateString(int iState) const
{
    return 0;
}
