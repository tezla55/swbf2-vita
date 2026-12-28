#include "CTFGoal.h"
#include "Character.h"
#include "Controllable.h"
#include "FlagItem.h"
#include "GameObject.h"
#include "UnitCmdInfo.h"
#include "UnitController.h"

namespace
{

inline int GameObjectTeam(const GameObject* pObject)
{
    return pObject->mTeam;
}

inline Character* ItemOwner(const GameObject* pItem)
{
    return ((const FlagItem*)pItem)->mOwner;
}

}

PblHash AI::CTFGoal::rttiHashCTFGoal("CTFGoal");

const char AI::CTFGoal::rttiNameCTFGoal[] = "CTFGoal";

AI::CTFGoal::CTFGoal(unsigned char uTeam, float fWeight, const GoalTarget& target)
    : AIGoal(AIGOAL_CTFOFFENSE, uTeam, fWeight)
{
    mCapturePos = target.mPos;
    mFlag = (const GameObject*)target.mGameObj;
    if (!(const GameObject*)mFlag)
    {
        for (PblList<FlagItem>::Itor it = FlagItem::sList->Begin(); it; ++it)
        {
            const GameObject* pFlag = reinterpret_cast<const GameObject*>((FlagItem*)it);
            if (GameObjectTeam(pFlag) != uTeam)
            {
                mFlag = pFlag;
                break;
            }
        }
    }
}

void AI::CTFGoal::Assign(Character* pChr)
{
    if (!(const GameObject*)mFlag || !pChr || !pChr->GetControllable())
    {
        return;
    }

    UnitController* pCtrl = UnitControllerPtr(pChr->GetControllable()->mCtrl);
    if (pCtrl)
    {
        UnitGoalAgentInfo info(
            CMD_CTFOFFENSE, reinterpret_cast<const FlagItem*>((const GameObject*)mFlag), mCapturePos);
        pCtrl->ForceCommand(info);
    }
}

void AI::CTFGoal::Update()
{
    for (int i = 0; i < Character::sCharacterLimit; ++i)
    {
        Character* pChr = Character::GetPtr(i);
        if (!pChr || pChr->mTeamNumber != mTeam)
        {
            continue;
        }
        const GameObject* pFlag = (const GameObject*)mFlag;
        if (!pFlag || ItemOwner(pFlag) != pChr)
        {
            continue;
        }
        if (!pChr->GetControllable())
        {
            continue;
        }
        UnitController* pCtrl = UnitControllerPtr(pChr->GetControllable()->mCtrl);
        if (pCtrl && (pCtrl->GetCurCmdType() != CMD_CTFOFFENSE || pCtrl->IsAgentDone()) &&
            !pCtrl->IsNewCommand())
        {
            AddUnit(pChr);
            Assign(pChr);
        }
    }
    AIGoal::Update();
}
