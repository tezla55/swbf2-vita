#include "AIGoalManager.h"

#include <string.h>

#include "GameLoop.h"
#include "Character.h"
#include "ConquestGoal.h"
#include "DestroyGoal.h"
#include "DefendGoal.h"
#include "DeathmatchGoal.h"
#include "CTFGoal.h"
#include "CTFGoalD.h"
#include "FollowGoal.h"

#include "ListPool.h"
#include "TreeGrid.h"
#include "PebbleFL/Common/PblHeap.h"
#include "NetGame.h"
#include "TeamManager.h"

namespace AI
{

void AIGoalManager::Create()
{
    mInstance = new AIGoalManager();
}

void AIGoalManager::ReassignIfNeeded(Character* pChr)
{
    RemoveUnit(pChr);
    AssignUnit(pChr);
}

void AIGoalManager::RemoveUnit(Character* pChr)
{
    PblList<Character>* pList = pChr->GetGoalNode()->GetList();
    if (pList)
    {
        pList->Remove(pChr->GetGoalNode());
    }
}

AIGoal* AIGoalManager::FindGoal(Character* pChr)
{
    for (int i = 0; i < MAX_GOALS; i++)
    {
        if (mGoals[i])
        {
            for (PblList<Character>::Itor it(mGoals[i]->mUnitList); (Character*)it; ++it)
            {
                if ((Character*)it == pChr)
                {
                    return mGoals[i];
                }
            }
        }
    }
    return 0;
}

void AIGoalManager::MakeSureUnitHasGoal(Character* pChr)
{
    if (pChr->GetPlayerId() >= 0)
    {
        return;
    }
    if (pChr->GetGoalNode()->GetList())
    {
        AIGoal* pGoal = FindGoal(pChr);
        if (pChr->mTeamNumber != pGoal->GetTeam())
        {
            pGoal->mUnitList.Remove(pChr->GetGoalNode());
        }
    }
    if (!pChr->GetGoalNode()->GetList())
    {
        AssignUnit(pChr);
    }
}

CommandPost* AIGoalManager::GetSpawnLocation(Character* pChr)
{
    MakeSureUnitHasGoal(pChr);
    AIGoal* pGoal = FindGoal(pChr);
    if (!pGoal)
    {
        return 0;
    }
    return pGoal->GetSpawnLocation(pChr);
}

AIGoalManager::AIGoalManager()
{
    ActivateThread(0, PER_LOCAL_TURN);
    memset(mGoals, 0, sizeof(mGoals));
}

AIGoalManager::~AIGoalManager()
{
}

AIGoal* AIGoalManager::AddGoal(unsigned char uTeam, AIGoalType eType, float fWeight,
                               const GoalTarget* pTarget)
{
    if (fWeight <= 0.0f)
    {
        return 0;
    }

    for (int i = 0; i < MAX_GOALS; ++i)
    {
        if (mGoals[i])
        {
            continue;
        }
        switch (eType)
        {
        case AIGOAL_CONQUEST:
            mGoals[i] = new ConquestGoal(uTeam, fWeight);
            break;
        case AIGOAL_DEATHMATCH:
            mGoals[i] = new DeathmatchGoal(uTeam, fWeight);
            break;
        case AIGOAL_DEFEND:
            if (pTarget && pTarget->mType != GTT_NONE)
            {
                mGoals[i] = new DefendGoal(uTeam, fWeight, *pTarget);
            }
            break;
        case AIGOAL_DESTROY:
            if (pTarget && pTarget->mType != GTT_NONE)
            {
                mGoals[i] = new DestroyGoal(uTeam, fWeight, *pTarget);
            }
            break;
        case AIGOAL_CTFOFFENSE:
            mGoals[i] = new CTFGoal(uTeam, fWeight, *pTarget);
            break;
        case AIGOAL_CTFDEFENSE:
            mGoals[i] = new CTFGoalD(uTeam, fWeight, *pTarget);
            break;
        case AIGOAL_FOLLOW:
            if (pTarget && (pTarget->mType == GTT_CHARACTER || pTarget->mType == GTT_GAMEOBJECT))
            {
                mGoals[i] = new FollowGoal(uTeam, fWeight, *pTarget);
            }
            break;
        }
        return mGoals[i];
    }
    return 0;
}

void AIGoalManager::DeleteGoal(AIGoal* pGoal)
{
    for (int i = 0; i < MAX_GOALS; i++)
    {
        if (mGoals[i] == pGoal)
        {
            delete mGoals[i];
            mGoals[i] = 0;
            return;
        }
    }
}

void AIGoalManager::ClearAllGoals(int iTeam)
{
    for (int i = 0; i < MAX_GOALS; i++)
    {
        if (mGoals[i] && mGoals[i]->GetTeam() == iTeam)
        {
            mGoals[i]->UnAssignAll();
            delete mGoals[i];
            mGoals[i] = 0;
        }
    }
}

bool AIGoalManager::Update(float)
{
    if (mNextUpdateTime > GameLoop::GetMissionTime())
    {
        return true;
    }

    mNextUpdateTime = GameLoop::GetMissionTime() + 1.0f;

    for (int i = 0; i < Character::sCharacterLimit; i++)
    {
        MakeSureUnitHasGoal(Character::GetPtr(i));
    }

    for (int i = 0; i < MAX_GOALS; i++)
    {
        if (mGoals[i])
        {
            mGoals[i]->Update();
        }
    }
    return true;
}

}

void AI::AIGoalManager::Destroy()
{
    delete mInstance;
    mInstance = 0;
}

void AI::AIGoalManager::AssignUnit(Character* pChr)
{
    float fWeights[MAX_GOALS];
    int iNumGoals = 0;
    float fTotalWeight = 0.0f;
    for (int i = 0; i < MAX_GOALS; i++)
    {
        AIGoal* pGoal = mGoals[i];
        if (pGoal && pGoal->GetTeam() == pChr->mTeamNumber && pGoal->mEnabled)
        {
            ++iNumGoals;
            fWeights[i] = pGoal->mWeight;
            fTotalWeight += pGoal->mWeight;
        }
        else
        {
            fWeights[i] = 0.0f;
        }
    }

    if (iNumGoals == 0 || fTotalWeight == 0.0f)
    {
        return;
    }
    if (fTotalWeight <= 0.0f)
    {
        fTotalWeight = 1.0f;
    }

    int iBest = -1;
    float fBestRatio = 1e11f;
    int iTeam = pChr->mTeamNumber;
    int iNumMembers = Team::GetPtr(iTeam)->mMemberCount;
    for (int i = 0; i < MAX_GOALS; i++)
    {
        AIGoal* pGoal = mGoals[i];
        if (pGoal && pGoal->GetTeam() == iTeam && pGoal->mEnabled)
        {
            float fRatio = (float)pGoal->mUnitList.GetCount() /
                           (fWeights[i] / fTotalWeight * (float)iNumMembers);
            if (fRatio < fBestRatio)
            {
                fBestRatio = fRatio;
                iBest = i;
            }
        }
    }
    if (iBest >= 0)
    {
        mGoals[iBest]->AddUnit(pChr);
    }
}

AI::AIGoalManager* AI::AIGoalManager::mInstance;
