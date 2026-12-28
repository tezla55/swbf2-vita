#include "DestroyGoal.h"
#include "Character.h"
#include "Controllable.h"
#include "Damageable.h"
#include "GameObject.h"
#include "UnitCmdInfo.h"
#include "UnitController.h"

PblHash AI::DestroyGoal::rttiHashDestroyGoal("DestroyGoal");

const char AI::DestroyGoal::rttiNameDestroyGoal[] = "DestroyGoal";

AI::DestroyGoal::DestroyGoal(unsigned char uTeam, float fWeight, const GoalTarget& target)
    : AIGoal(AIGOAL_DESTROY, uTeam, fWeight)
{
    mTarget = target;
}

void AI::DestroyGoal::Assign(Character* pChr)
{
    if (!pChr || !pChr->GetControllable())
    {
        return;
    }
    UnitController* pController = UnitControllerPtr(pChr->GetControllable()->mCtrl);
    if (pController)
    {
        UnitGoalAgentInfo info(CMD_DESTROY, &mTarget);
        pController->ForceCommand(info);
    }
}

void AI::DestroyGoal::Update()
{
    if (mEnabled)
    {
        if (mTarget.mType == GTT_GAMEOBJECT && mTarget.mGameObj && !mTarget.mGameObj->IsAlive())
        {
            SetEnabled(false);
            return;
        }
        AIGoal::Update();
    }
    else if (mTarget.mType == GTT_GAMEOBJECT && mTarget.mGameObj && mTarget.mGameObj->IsAlive())
    {
        SetEnabled(true);
    }
}
