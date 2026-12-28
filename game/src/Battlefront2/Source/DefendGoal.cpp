#include "DefendGoal.h"
#include "Character.h"
#include "Controllable.h"
#include "UnitCmdInfo.h"
#include "UnitController.h"

PblHash AI::DefendGoal::rttiHashDefendGoal("DefendGoal");

const char AI::DefendGoal::rttiNameDefendGoal[] = "DefendGoal";

AI::DefendGoal::DefendGoal(unsigned char uTeam, float fWeight, const GoalTarget& target)
    : AIGoal(AIGOAL_DEFEND, uTeam, fWeight)
{
    mTarget = target;
}

void AI::DefendGoal::Assign(Character* pChr)
{
    if (!pChr || !pChr->GetControllable())
    {
        return;
    }
    UnitController* pController = UnitControllerPtr(pChr->GetControllable()->mCtrl);
    if (pController)
    {
        UnitGoalAgentInfo info(CMD_DEFEND, &mTarget);
        pController->ForceCommand(info);
    }
}
