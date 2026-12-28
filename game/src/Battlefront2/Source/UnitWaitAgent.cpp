#include "UnitWaitAgent.h"
#include "AILowLevel.h"
#include "AIUtil.h"
#include "AttackHelper.h"
#include "Controllable.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblMatrix.h"

PblHash UnitWaitAgent::rttiHashUnitWaitAgent("UnitWaitAgent");

const char UnitWaitAgent::rttiNameUnitWaitAgent[] = "UnitWaitAgent";

UnitWaitAgent::UnitWaitAgent(UnitController* pCtrl)
    : UnitAgent(pCtrl)
{
    mCurState = 1;
    mNextState = 2;
}

void UnitWaitAgent::EnterState()
{
    switch (mCurState)
    {
    case 2:
        mTargetTimer = GameLoop::GetMissionTime();
        SetNewSearchHeading();
        break;
    }
}

void UnitWaitAgent::ExitState()
{
}

void UnitWaitAgent::SetNewSearchHeading()
{
    float fRange = 1.3089969f;
    if (mCtrl->IsLookAheadOnly())
    {
        fRange = 0.52359879f;
    }
    float fAngle = AIUtil::GetRandomFloat(-fRange, fRange);

    PblVector3 vRotated = RotateY(mCtrl->GetOriginalAheadDir(), fAngle);

    mSearchPos = GetMe()->GetMatrix().GetTranslation() + vRotated * 1000.0f;
}

void UnitWaitAgent::UpdateStatePostVision(float dt)
{
    AttackHelper& attack = mAttackHelper;
    attack.Update();
    switch (mCurState)
    {
    case 2:
    {
        if (AIUtil::GetRandomIntPerSecond(1, 9) == 2)
        {
            SetNewSearchHeading();
        }

        GameObject* pObj = GetMe()->GetGameObject();
        if (pObj && pObj->GetMaxSpeed() == 0.0f)
        {
            if (attack.HasTarget())
            {
                mTargetTimer = GameLoop::GetMissionTime();
            }
            else if (GameLoop::GetMissionTime() > mTargetTimer + AIUtil::gStationaryWaitTime)
            {
                GetLowLevel().SetExitVehicle(0);
                return;
            }
        }

        if (attack.GetVisibleTarget())
        {
            GetLowLevel().SetHeading(attack.GetVisibleTarget());
        }
        else if (attack.HasTarget())
        {
            const PblVector3& vLastSeen = attack.GetLastSeenTargetPos();
            GetLowLevel().SetHeading(PblVector3(vLastSeen.x + 0.0f, vLastSeen.y + 1.6f, vLastSeen.z + 0.0f), 0.0f);
        }
        else
        {
            GetLowLevel().SetHeading(PblVector3(mSearchPos.x + 0.0f, mSearchPos.y + 1.6f, mSearchPos.z + 0.0f), 0.0f);
        }
        break;
    }
    }
}

const char* UnitWaitAgent::NFINAL_GetStateString(int iState) const
{
    return 0;
}
