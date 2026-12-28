#include "DeathmatchGoal.h"
#include "Character.h"
#include "Controllable.h"
#include "UnitCmdInfo.h"
#include "UnitController.h"

PblHash AI::DeathmatchGoal::rttiHashDeathmatchGoal("DeathmatchGoal");

const char AI::DeathmatchGoal::rttiNameDeathmatchGoal[] = "DeathmatchGoal";

AI::DeathmatchGoal::DeathmatchGoal(unsigned char uTeam, float fWeight)
    : AIGoal(AIGOAL_DEATHMATCH, uTeam, fWeight)
{
}

void AI::DeathmatchGoal::Assign(Character* pChr)
{
    if (!pChr || !pChr->GetControllable())
    {
        return;
    }

    UnitController* pCtrl = UnitControllerPtr(pChr->GetControllable()->mCtrl);
    if (pCtrl)
    {
        CmdInfo cmd = UnitCmdInfo(CMD_DEATHMATCH, NULL, PblVector3(0.0f, 0.0f, 0.0f), NULL);
        pCtrl->ForceCommand(cmd);
    }
}
