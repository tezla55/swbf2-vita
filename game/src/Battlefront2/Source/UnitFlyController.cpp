#include "UnitFlyController.h"
#include "UnitFlyAgent.h"

PblHash UnitFlyController::rttiHashUnitFlyController("UnitFlyController");

const char UnitFlyController::rttiNameUnitFlyController[] = "UnitFlyController";

UnitFlyController::UnitFlyController(Controllable* pOwner)
    : UnitController(pOwner)
{
}

void UnitFlyController::ApplyNextState()
{
    const UnitCmdInfo* pCmd = GetCurCmd();
    switch (pCmd->GetCommand())
    {
    case CMD_WAIT_SECONDARY:
        SetNextState(STATE_WAIT_SECONDARY);
        break;
    case CMD_COMBAT:
        SetNextState(STATE_COMBAT);
        break;
    case CMD_CAPTURECP:
    case CMD_CTFOFFENSE:
    case CMD_DEATHMATCH:
    case CMD_DEFEND:
    case CMD_DESTROY:
        if (mCurState != STATE_FLY)
        {
            if (mJustEnteredVehicleGoToPickupAgent)
            {
                mJustEnteredVehicleGoToPickupAgent = false;
                PrependQueueCommands(*pCmd, UnitWaitSecondaryInfo(4.0f, false));
                ApplyNextCommand();
                mForceCommand = false;
                ApplyNextState();
            }
            else
            {
                SetNextState(STATE_FLY);
            }
        }
        break;
    case CMD_SC_HOLD:
        SetNextState(STATE_SC_HOLD);
        break;
    }
}

void UnitFlyController::EnterState()
{
    if (mCurState != STATE_FLY)
    {
        UnitController::EnterState();
    }
    else
    {
        mAgent = new UnitFlyAgent(this);
    }
}

void UnitFlyController::ExitState()
{
    UnitController::ExitState();
}

void UnitFlyController::UpdateState(float dt)
{
    UnitController::UpdateState(dt);
}
