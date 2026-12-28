#include "UnitHoldAgent.h"
#include "AILowLevel.h"
#include "AIUtil.h"
#include "AttackHelper.h"
#include "Character.h"
#include "Controllable.h"
#include "EventInfo.h"
#include "SquadCommands.h"
#include "UnitCmdInfo.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblRandom.h"

PblHash UnitHoldAgent::rttiHashUnitHoldAgent("UnitHoldAgent");

const char UnitHoldAgent::rttiNameUnitHoldAgent[] = "UnitHoldAgent";

UnitHoldAgent::UnitHoldAgent(UnitController* pCtrl)
    : UnitAgent(pCtrl)
{
    mCurState = 1;
    mInsubValue = 1.0f;
    mNextState = 2;
}

void UnitHoldAgent::EnterState()
{
    switch (mCurState)
    {
    case 2:
        SetNewSearchHeading();
        break;
    }
}

void UnitHoldAgent::ExitState()
{
}

void UnitHoldAgent::SetNewSearchHeading()
{
    if (mCtrl->IsLookAheadOnly())
    {
        float fAngle = AIUtil::GetRandomFloat(-0.52359879f, 0.52359879f);
        PblVector3 vRotated = RotateY(mCtrl->GetOriginalAheadDir(), fAngle);

        mSearchPos = GetMe()->GetMatrix().GetTranslation() + vRotated * 10.0f;
    }
    else
    {
        PblVector3 vOffset = PblRandom::GetSim().GetVector3() * 10.0f;
        vOffset.y = 0.0f;

        mSearchPos = GetMe()->GetMatrix().GetTranslation() + vOffset;
    }
}

void UnitHoldAgent::UpdateStatePostVision(float dt)
{
    if (mCurState == 100)
    {
        return;
    }

    mAttackHelper.Update();

    const Character* pLeader = mCtrl->GetLastSquadCommand().mWhoGaveIt;
    if (!pLeader || !pLeader->GetControllable())
    {
        SetNextState(100);
        return;
    }

    const Controllable* pMe = GetMe();
    const Controllable* pLeaderControllable = pLeader->GetControllable();
    const PblMatrix& mine = pMe->GetMatrix();
    const PblMatrix& theirs = pLeaderControllable->GetMatrix();
    PblVector3 vDelta = theirs.GetTranslation() - mine.GetTranslation();
    if (SquaredLength(vDelta) > 400.0f)
    {
        mInsubValue -= 0.05f;
        if (mInsubValue <= 0.0f)
        {
            SetNextState(100);
            return;
        }
    }

    switch (mCurState)
    {
    case 2:
    {
        if (AIUtil::GetRandomIntPerSecond(1, 9) == 2)
        {
            SetNewSearchHeading();
        }

        if (mAttackHelper.GetVisibleTarget())
        {
            GetLowLevel().SetHeading(mAttackHelper.GetVisibleTarget());
        }
        else if (mAttackHelper.HasTarget())
        {
            const PblVector3& vLastSeen = mAttackHelper.GetLastSeenTargetPos();
            GetLowLevel().SetHeading(PblVector3(vLastSeen.x + 0.0f, vLastSeen.y + 1.6f, vLastSeen.z + 0.0f), 0.0f);
        }
        else
        {
            GetLowLevel().SetHeading(mSearchPos, 0.0f);
        }
        break;
    }
    }
}

bool UnitHoldAgent::ShouldQueueCurCmd(const UnitCmdInfo& cmd) const
{
    return !SquadCommands::IsSquadCommand(cmd.GetCommand());
}

int UnitHoldAgent::EventHandler(AI::EventInfo* pInfo)
{
    switch (pInfo->mType)
    {
    case AI::EVT_EmptyVehicle:
        return 0;
    default:
        return UnitAgent::EventHandler(pInfo);
    }
}

const char* UnitHoldAgent::NFINAL_GetStateString(int iState) const
{
    return 0;
}
