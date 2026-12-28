#include "PatrolHelper.h"

#include "AIGoal.h"
#include "AILowLevel.h"
#include "AIUtil.h"
#include "Character.h"
#include "Entity.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "HintManager.h"
#include "UnitAgent.h"
#include "UnitCmdInfo.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblRandom.h"

class EntitySoldier
{
public:
    static PblHash rttiHashEntitySoldier;
};

class EntityDroid
{
public:
    static PblHash rttiHashEntityDroid;
};

extern PblVector3 gVectorZero;

namespace
{

    inline AILowLevel& LowLevel(UnitController* pCtrl)
    {
        return pCtrl->mLowLevel;
    }
}

PatrolHelper::PatrolHelper(UnitAgent* pAgent)
    : HelperFsm(STATE_START, STATE_START), mPost(0)
{
    mAgent = pAgent;
    mHint = 0;
}

void PatrolHelper::HELPERInit(const ConstCommandPostHandle& post)
{
    mPost = post;
    mOverrideDefaultFacePos = false;
    mHeight = HEIGHT_STAND;
    mHint = 0;
    mBeginTime = GameLoop::GetMissionTime();
    SetNextState(STATE_START);
    FSMChangeState();
}

void PatrolHelper::ExitState()
{
    mOverrideDefaultFacePos = false;
    mHeight = HEIGHT_STAND;
}

void PatrolHelper::EnterState()
{
    const CommandPost* pPost = mPost;

    switch (mCurState)
    {
    case STATE_START:
    {
        Controllable* pVehicle = GetMe()->mCharacter->mVehicle;
        if (pVehicle)
        {
            if (pVehicle->GetGameObject()->GetMaxSpeed() < 12.5f)
            {
                const PblMatrix& mVehicle = pVehicle->GetMatrix();
                if (AIUtil::AreEnemiesInRange(pVehicle->GetGameObject()->GetTeam(),
                                              mVehicle.GetTranslation(), 20.0f) == true)
                {
                    AI::GoalTarget target(AIUtil::GetCommandPostPos(pPost));
                    UnitGoalAgentInfo cmd(CMD_DEFEND, &target);
                    GetCtrl()->ForceCommand(cmd);
                    SetNextState(100);
                    return;
                }
            }
            LowLevel(GetCtrl()).SetExitVehicle(NULL);
            GetMe()->mCharacter->SetVehicleBlockTime(GameLoop::GetMissionTime() + 5.0f);
            SetNextState(100);
            return;
        }

        if (!GetMe()->GetGameObject()->IsMyFriend(pPost->GetGameObject()))
        {
            SetNextState(STATE_ACQUIRE);
            return;
        }

        bool bTryHint = AIUtil::GetRandomInt(1, 4) != 1;
        bool bSoldier = GetMe()->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier);
        if (bTryHint & bSoldier)
        {
            const BaseHint* hints[10];
            int iCount = HintManager::RequestPatrolHints(GetCtrl(), mPost, 10, hints);
            mHint = const_cast<PatrolHint*>(SelectHint(iCount, hints));
            if (mHint)
            {
                SetNextState(STATE_GOTO_HINT);
            }
            else
            {
                SetNextState(STATE_GOTO_BASE);
            }
        }
        else
        {
            SetNextState(STATE_GOTO_BASE);
        }
        break;
    }

    case STATE_ACQUIRE:
    {
        PblVector3 vPos = AIUtil::GetCommandPostPos(pPost);
        PblVector3 vOffset = AIUtil::GetCommandPostOffset(pPost);
        PblVector3 vDest = vPos + vOffset;
        LowLevel(GetCtrl()).SetNavigator_Goto(vDest, NULL, false, false);
        break;
    }

    case STATE_GOTO_BASE:
    {
        mNextPatrolTime = AIUtil::GetRandomInt(20, 30) + GameLoop::GetMissionTime();
        if (!GetMe()->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier) &&
            !GetMe()->GetEntity()->IsRtti(EntityDroid::rttiHashEntityDroid) &&
            AIUtil::IsNearPost(GetMe(), pPost, gVectorZero))
        {
            LowLevel(GetCtrl()).SetNavigator_Stationary();
            SetNextState(STATE_GUARD_BASE);
            return;
        }
        PblVector3 vPos = AIUtil::GetCommandPostPos(pPost);
        PblVector3 vDir = PblRandom::_Sim.GetVector3();
        vDir.y = 0.0f;
        float fDist = AIUtil::GetRandomFloat(8.0f, 14.0f);
        vPos += vDir * fDist;
        LowLevel(GetCtrl()).SetNavigator_Slide(vPos, NULL);
        break;
    }

    case STATE_GOTO_HINT:
        mHint->Reserve(GetMe()->GetGameObject());
        LowLevel(GetCtrl()).SetNavigator_Goto(mHint->GetCollisionCenter(), NULL, false, false);
        mNextPatrolTime = AIUtil::GetRandomInt(30, 45) + GameLoop::GetMissionTime();
        break;

    case STATE_GUARD_HINT:
    {
        GetMe()->GetGameObject();
        mOverrideDefaultFacePos = true;
        const PblVector3& vForward = mHint->GetZAxis();
        PblVector3 vLook(vForward.x * 10.0f, vForward.y * 10.0f, vForward.z * 10.0f);
        mDefaultFacePos = LowLevel(GetCtrl()).GetGlobalDest() + vLook;
        mHeight = mHint->GetRandomPrimaryStance();
        break;
    }

    case STATE_GUARD_BASE:
        mHeight = HEIGHT_STAND;
        break;
    }
}

void PatrolHelper::UpdateState(float dt)
{
    if (mCurState == 100)
    {
        return;
    }

    const CommandPost* pPost = mPost;

    if (GameLoop::GetMissionTime() > mBeginTime + 5.0f)
    {
        mBeginTime = 1.0e8f;
        if (!pPost->mCaptureRegion || pPost->CanTeamSpawnHere(GetMe()->mCharacter->mTeamNumber))
        {
            SetNextState(100);
            return;
        }
    }

    switch (mCurState)
    {
    case STATE_ACQUIRE:
        if (GetMe()->GetGameObject()->IsMyFriend(pPost->GetGameObject()))
        {
            SetNextState(STATE_START);
        }
        break;

    case STATE_GOTO_HINT:
        if (LowLevel(GetCtrl()).IsAtDest())
        {
            SetNextState(STATE_GUARD_HINT);
            break;
        }
        GetMe()->GetGameObject();
        mHint->Reserve(GetMe()->GetGameObject());
        if (GameLoop::GetMissionTime() > mNextPatrolTime)
        {
            SetNextState(STATE_START);
        }
        break;

    case STATE_GOTO_BASE:
        if (LowLevel(GetCtrl()).IsAtDest())
        {
            SetNextState(STATE_GUARD_BASE);
            break;
        }
        if (GameLoop::GetMissionTime() > mNextPatrolTime)
        {
            SetNextState(STATE_START);
        }
        break;

    case STATE_GUARD_HINT:
        if (GameLoop::GetMissionTime() > mNextPatrolTime)
        {
            SetNextState(STATE_START);
            break;
        }
        GetMe()->GetGameObject();
        mHint->Reserve(GetMe()->GetGameObject());
        break;

    case STATE_GUARD_BASE:
        if (GameLoop::GetMissionTime() > mNextPatrolTime)
        {
            SetNextState(STATE_START);
        }
        break;
    }
}

const PatrolHint* PatrolHelper::SelectHint(int i, const BaseHint** ppHint)
{
    const GameObject* pMe = GetMe()->GetGameObject();
    if (i > 0)
    {
        const BaseHint** ppLast = ppHint + (i - 1);
        do
        {
            --i;
            const BaseHint** ppPick = &ppHint[AIUtil::GetRandomInt(0, i)];
            const BaseHint* pHint = *ppPick;
            if (AIUtil::IsHintAvailable(pMe, pHint) && pHint != mHint)
            {
                return (const PatrolHint*)pHint;
            }
            *ppPick = *ppLast;
            --ppLast;
        } while (i > 0);
    }
    return NULL;
}

Controllable* PatrolHelper::GetMe()
{
    return mAgent->mCtrl->mOwner;
}

const Controllable* PatrolHelper::GetMe() const
{
    return mAgent->mCtrl->mOwner;
}

UnitController* PatrolHelper::GetCtrl()
{
    return mAgent->mCtrl;
}

const UnitController* PatrolHelper::GetCtrl() const
{
    return mAgent->mCtrl;
}

bool PatrolHelper::HELPERGetOverrideDefaultFacePos() const
{
    return mOverrideDefaultFacePos;
}

const PblVector3& PatrolHelper::HELPERGetDefaultFacePos() const
{
    return mDefaultFacePos;
}

ControllableHeight PatrolHelper::HELPERGetHeight() const
{
    return mHeight;
}

bool PatrolHelper::HELPERGrenadeEventInterrupt() const
{
    return true;
}

bool PatrolHelper::HELPERDamagedInterrupt(bool b, const PblVector3& vPos) const
{
    return true;
}

bool PatrolHelper::HELPERSeeEnemyInterrupt(const GameObject* pEnemy) const
{
    return true;
}

bool PatrolHelper::HELPERHearEnemyInterrupt(const GameObject* pEnemy) const
{
    return true;
}

bool PatrolHelper::HELPERVehicleNearbyInterrupt(const GameObject* pVehicle) const
{
    return true;
}

void PatrolHelper::HELPERClean()
{
    ExitState();
}
