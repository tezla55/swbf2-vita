#include <new>

#include "UnitCmdInfo.h"
#include "AIGoal.h"
#include "AIUtil.h"
#include "GameObject.h"

DroidRepairInfo::DroidRepairInfo(PblHandle<const GameObject> who,
                                 PblHandle<const GameObject> owner)
    : UnitCmdInfo(CMD_REPAIR, 0, PblVector3(0, 0, 0), 0)
{
    mWho = const_cast<GameObject*>((const GameObject*)who);
    mOwner = const_cast<GameObject*>((const GameObject*)owner);
}

UnitCmdInfo::UnitCmdInfo(UnitControllerCommand eCmd, PblHandle<GameObject> who,
                         const PblVector3& pos, PblHandle<GameObject> owner)
    : CmdInfo(eCmd, who, pos, owner)
{
}

UnitCmdInfo::UnitCmdInfo(UnitControllerCommand eCmd, ConstCommandPostHandle post)
    : CmdInfo(eCmd, post)
{
}

UnitControllerCommand UnitCmdInfo::GetCommand() const
{
    return (UnitControllerCommand)mWhat;
}

UnitFollowInfo::UnitFollowInfo(PblHandle<GameObject> who, PblHandle<GameObject> owner, bool bParam)
    : UnitCmdInfo(CMD_SC_FOLLOW, who, PblVector3(0, 0, 0), owner)
{
    mParam = bParam;
}

UnitCombatInfo::UnitCombatInfo(State eState, PblHandle<const GameObject> who)
    : UnitCmdInfo(CMD_COMBAT, 0, PblVector3(0, 0, 0), 0)
{
    SetState(eState);
    mWho = PblHandle<GameObject>(const_cast<GameObject*>((const GameObject*)who));
}

UnitCombatInfo::UnitCombatInfo(State eState, const PblVector3& targetPos, bool bAllowRoll)
    : UnitCmdInfo(CMD_COMBAT, 0, PblVector3(0, 0, 0), 0)
{
    SetState(eState);
    mPos = targetPos;
    mChr = (Character*)(unsigned int)bAllowRoll;
}

UnitCombatInfo::UnitCombatInfo(State eState)
    : UnitCmdInfo(CMD_COMBAT, 0, PblVector3(0, 0, 0), 0)
{
    SetState(eState);
}

UnitRandomInfo::UnitRandomInfo()
    : UnitCmdInfo(CMD_RANDOM, 0, PblVector3(0, 0, 0), 0)
{
}

void UnitCombatInfo::SetState(State eState)
{
    mParam = eState;
}

UnitCombatInfo::State UnitCombatInfo::GetState() const
{
    return (State)mParam;
}

const PblVector3& UnitCombatInfo::GetTargetPos() const
{
    return mPos;
}

const GameObject* UnitCombatInfo::GetWho() const
{
    return AIUtil::GetAlivePtr(mWho, false);
}

bool UnitCombatInfo::GetAllowRoll() const
{
    return mChr != 0;
}

UnitBoardInfo::UnitBoardInfo(PblHandle<GameObject> who, int iParam)
    : UnitCmdInfo(CMD_BOARD, who, PblVector3(0, 0, 0), 0)
{
    mParam = iParam;
}

GameObject* UnitBoardInfo::GetVehicle() const
{
    return AIUtil::GetAlivePtr(mWho, false);
}

int UnitBoardInfo::GetVOResponseHandle() const
{
    return mParam;
}

UnitUnBoardInfo::UnitUnBoardInfo()
    : UnitCmdInfo(CMD_UNBOARD, 0, PblVector3(0, 0, 0), 0)
{
}

UnitWaitSecondaryInfo::UnitWaitSecondaryInfo(float fTime, bool bParam)
    : UnitCmdInfo(CMD_WAIT_SECONDARY, 0, PblVector3(0, 0, 0), 0)
{
    mParam = (int)(fTime * 1000.0f) | 1;
}

UnitCaptureCPInfo::UnitCaptureCPInfo(ConstCommandPostHandle post)
    : UnitCmdInfo(CMD_CAPTURECP, post)
{
}

ConstCommandPostHandle UnitCaptureCPInfo::GetCommandPost() const
{
    return ConstCommandPostHandle(mWhoCommandPost);
}

UnitGoalAgentInfo::UnitGoalAgentInfo(UnitControllerCommand eCmd, const AI::GoalTarget* pTarget)
    : UnitCmdInfo(eCmd, 0, PblVector3(0, 0, 0), 0)
{
    mPos = pTarget->mPos;
    mParam = pTarget->mType;
    mChr = const_cast<Character*>(pTarget->mChr);
    mWho = const_cast<GameObject*>((const GameObject*)pTarget->mGameObj);
}

UnitGoalAgentInfo::UnitGoalAgentInfo(UnitControllerCommand eCmd, const FlagItem* pFlag, const PblVector3& vPos)
    : UnitCmdInfo(eCmd, 0, PblVector3(0, 0, 0), 0)
{
    mPos = vPos;
    mFlag = reinterpret_cast<const GameObject*>(pFlag);
    mParam = 4;
}

const PblVector3 UnitGoalAgentInfo::GetPos() const
{
    return (mParam == AI::GTT_POS || mParam == AI::GTT_FLAG) ? mPos : PblVector3(0.0f, 0.0f, 0.0f);
}

const FlagItem* UnitGoalAgentInfo::GetFlag() const
{
    return reinterpret_cast<const FlagItem*>((const GameObject*)mFlag);
}

void UnitGoalAgentInfo::GetGoalTarget(AI::GoalTarget& target) const
{
    target.mType = (AI::GoalTargetType)mParam;
    target.mPos = mPos;
    target.mChr = mChr;
    target.mGameObj = (GameObject*)mWho;
}
