#include "FollowGoal.h"
#include "Character.h"
#include "Controllable.h"
#include "Damageable.h"
#include "GameObject.h"
#include "UnitCmdInfo.h"
#include "UnitController.h"

namespace
{

inline bool IsAlive(const GameObject* pObject)
{
    return ((const Damageable*)pObject)->mIsAlive;
}
}

PblHash AI::FollowGoal::rttiHashFollowGoal("FollowGoal");

const char AI::FollowGoal::rttiNameFollowGoal[] = "FollowGoal";

AI::FollowGoal::FollowGoal(unsigned char uTeam, float fWeight, const GoalTarget& target)
    : AIGoal(AIGOAL_FOLLOW, uTeam, fWeight)
{
    mTarget = target;
}

void AI::FollowGoal::Update()
{
    if (mEnabled)
    {
        if (mTarget.mType == GTT_GAMEOBJECT && (const GameObject*)mTarget.mGameObj &&
            !((const GameObject*)mTarget.mGameObj)->IsAlive())
        {
            SetEnabled(false);
            return;
        }
        AIGoal::Update();
    }
    else if (mTarget.mType == GTT_GAMEOBJECT && (const GameObject*)mTarget.mGameObj &&
             ((const GameObject*)mTarget.mGameObj)->IsAlive())
    {
        SetEnabled(true);
    }
}

void AI::FollowGoal::Assign(Character* pChr)
{
    if (!pChr || !pChr->GetControllable())
    {
        return;
    }

    UnitController* pCtrl = UnitControllerPtr(pChr->GetControllable()->mCtrl);
    if (!pCtrl)
    {
        return;
    }

    const GameObject* pObject = mTarget.GetGameObject();
    if (pObject)
    {
        pCtrl->ForceCommand(UnitFollowInfo(PblHandle<GameObject>(const_cast<GameObject*>(pObject)), PblHandle<GameObject>(), true));
    }
}
