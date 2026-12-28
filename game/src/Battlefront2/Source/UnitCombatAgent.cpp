#include "UnitCombatAgent.h"
#include "PebbleFL/Common/PblHashTable.h"

PblHash UnitCombatAgent::rttiHashUnitCombatAgent("UnitCombatAgent");

const char UnitCombatAgent::rttiNameUnitCombatAgent[] = "UnitCombatAgent";

const char* UnitCombatAgent::NFINAL_GetStateString(int) const
{
    return 0;
}

bool UnitCombatAgent::ShouldQueueCurCmd(const UnitCmdInfo& cmd) const
{
    return false;
}

UnitCombatAgent::UnitCombatAgent(UnitController* pCtrl, const UnitCombatInfo& info)
    : UnitAgent(pCtrl), mCombatInfo(info), mCombatHelper(this)
{
    mCurState = STATE_START;
    mNextState = STATE_Combat;
}

void UnitCombatAgent::Kill()
{
    mCombatHelper.Kill();
    UnitAgent::Kill();
}

float UnitCombatAgent::GetUpdateRate() const
{
    if (mCurState == STATE_Combat)
    {
        return mCombatHelper.GetUpdateRate();
    }
    return UnitAgent::GetUpdateRate();
}

void UnitCombatAgent::EnterState()
{
    switch (mCurState)
    {
    case STATE_Combat:
        mCombatHelper.Init(mCombatInfo);
        break;
    }
}

void UnitCombatAgent::ExitState()
{
    switch (mCurState)
    {
    case STATE_Combat:
        mCombatHelper.Clean();
        break;
    }
}

void UnitCombatAgent::UpdateStatePostVision(float dt)
{
    switch (mCurState)
    {
    case STATE_Combat:
        mCombatHelper.FSMUpdate(dt, false);
        if (mCombatHelper.IsDone())
        {
            SetNextState(100);
        }
        break;
    }
}

int UnitCombatAgent::EventHandler(AI::EventInfo* pInfo)
{
    if (mCurState == STATE_Combat)
    {
        int iResult = mCombatHelper.EventHandler(pInfo);
        if (iResult)
        {
            return iResult;
        }
    }
    return UnitAgent::EventHandler(pInfo);
}
