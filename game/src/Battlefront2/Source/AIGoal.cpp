#include "AIGoal.h"
#include "AIGoalManager.h"
#include "AIUtil.h"
#include "Character.h"
#include "CommandPost.h"
#include "CommandPostManager.h"
#include "Controllable.h"
#include "GameObject.h"
#include "NetGame.h"
#include "Team.h"
#include "UnitCmdInfo.h"
#include "UnitController.h"

PblHash AI::AIGoal::rttiHashAIGoal("AIGoal");

const char AI::AIGoal::rttiNameAIGoal[] = "AIGoal";

MemoryPool AI::AIGoal::sMemoryPool("AIGoal", sizeof(AI::AIGoal));

bool AI::GoalTarget::GetLocation(PblVector3& vPos)
{
    if (mType == GTT_GAMEOBJECT)
    {
        if (!mGameObj)
        {
            return false;
        }
        vPos = mGameObj->GetTargetPoint(PblVector3(0.0f, 0.0f, 0.0f), PblVector3(0.0f, 1.0f, 0.0f), -1);
        return true;
    }
    if (mType == GTT_CHARACTER)
    {
        if (!mChr->GetControllable())
        {
            return false;
        }
        vPos = *(const PblVector3*)&mChr->GetControllable()->GetMatrix().m[3][0];
        return true;
    }
    if (mType == GTT_POS)
    {
        vPos = mPos;
        return true;
    }
    return false;
}

AI::AIGoal::AIGoal(AIGoalType eType, unsigned char uTeam, float fWeight)
    : mWeight(fWeight), mEnabled(true), mTeam(uTeam)
{
}

AI::AIGoal::~AIGoal()
{
    mUnitList.Clear();
}

void AI::AIGoal::UnAssignAll()
{
    for (PblList<Character>::Itor itor(mUnitList); itor; ++itor)
    {
        UnitController* pController = !itor->GetControllable() ? 0 : UnitControllerPtr(itor->GetControllable()->mCtrl);
        if (pController)
        {
            UnitCmdInfo cmd = UnitCmdInfo(CMD_WAIT, 0, PblVector3(0.0f, 0.0f, 0.0f), 0);
            pController->ForceCommand(cmd);
        }
    }
    mUnitList.Clear();
}

void AI::AIGoal::AddUnit(Character* pChr)
{
    PblList<Character>::Node* pNode = pChr->GetGoalNode();
    if (pNode->GetList() != &mUnitList)
    {
        if (pNode->GetList())
        {
            pNode->GetList()->Remove(pNode);
        }
        mUnitList.Add(pNode, pChr);
    }
}

void AI::AIGoal::Update()
{
    for (PblList<Character>::Itor itor(mUnitList); itor; ++itor)
    {
        if (!itor->GetControllable())
        {
            continue;
        }
        UnitController* pController = UnitControllerPtr(itor->GetControllable()->mCtrl);
        if (!pController)
        {
            continue;
        }
        int iCmd = pController->GetCurCmdType();
        if (iCmd == CMD_NONE || iCmd == CMD_WAIT || pController->IsAgentDone())
        {
            Assign(itor);
        }
    }
}

void AI::AIGoal::Assign(Character* pChr)
{
}

void AI::AIGoal::SetEnabled(bool bEnabled)
{
    if (mEnabled == true && !bEnabled)
    {
        UnAssignAll();
    }
    mEnabled = bEnabled;
}

CommandPost* AI::AIGoal::GetSpawnLocation(const Character* pChr) const
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return 0;
    }

    CommandPostItor itor = CommandPostManager::Instance()->GetItor();
    int iTeam = pChr->mTeamNumber;
    float fTotalWeight = 0.0f;
    for (; itor; ++itor)
    {
        CommandPost* pPost = *itor;
        if (pPost->CanTeamSpawnHere(iTeam))
        {
            fTotalWeight += pPost->mAISpawnWeight;
        }
    }
    if (!(fTotalWeight > 0.0f))
    {
        return 0;
    }

    float fPick = AIUtil::GetRandomFloat(0.0f, fTotalWeight - 1.0f);
    for (itor = CommandPostManager::Instance()->GetItor(); itor; ++itor)
    {
        CommandPost* pPost = *itor;
        if (pPost->CanTeamSpawnHere(iTeam))
        {
            fPick -= pPost->mAISpawnWeight;
            if (fPick <= 0.0f)
            {
                return pPost;
            }
        }
    }
    return 0;
}
