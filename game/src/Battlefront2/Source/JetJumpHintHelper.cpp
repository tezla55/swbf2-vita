#include "JetJumpHintHelper.h"

#include <float.h>
#include <stddef.h>

#include "AILowLevel.h"
#include "AIUtil.h"
#include "Controllable.h"
#include "GameLoop.h"
#include "HintManager.h"
#include "Trackable.h"
#include "UnitAgent.h"
#include "UnitAttackPatterns.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblMatrix.h"

JetJumpHintHelper::JetJumpHintHelper(AttackPatterns* pOwner)
    : HelperFsm(STATE_START, STATE_START)
{
    mOwner = pOwner;
    mHint = NULL;
}

void JetJumpHintHelper::HELPERInit(const JetJumpHint* pHint)
{
    mHint = const_cast<JetJumpHint*>(pHint);
    SetNextState(STATE_GOTO);
    FSMChangeState();
}

void JetJumpHintHelper::ExitState()
{
}

void JetJumpHintHelper::HELPERClean()
{
    ExitState();
}

void JetJumpHintHelper::EnterState()
{
    switch (mCurState)
    {
    case STATE_GOTO:
        GetCtrl()->mLowLevel
            .SetNavigator_Goto(mHint->GetCollisionCenter(), NULL, false, false);
        break;

    case STATE_JUMPING:
    {
        const PblVector3& vDir = mHint->GetZAxis();
        const Controllable* pMe = GetMe();
        PblVector3 vOffset(vDir.x * 80.0f, vDir.y * 80.0f, vDir.z * 80.0f);
        const PblMatrix& mMe = pMe->GetMatrix();
        PblVector3 vDest(mMe.m[3][0] + vOffset.x, mMe.m[3][1] + vOffset.y,
                         mMe.m[3][2] + vOffset.z);
        GetCtrl()->mLowLevel
            .SetNavigator_Goto(vDest, NULL, false, false);
        GetCtrl()->mLowLevel.SetJetJump(vDir);
        mJumpTime = GameLoop::GetMissionTime();
        break;
    }
    }
}

void JetJumpHintHelper::UpdateState(float dt)
{
    if (mCurState == 100)
    {
        return;
    }
    switch (mCurState)
    {
    case STATE_GOTO:
        if (GetCtrl()->mLowLevel.IsAtDest())
        {
            SetNextState(STATE_JUMPING);
        }
        break;

    case STATE_JUMPING:
        if (GameLoop::GetMissionTime() > mJumpTime + 1.0f &&
            !GetCtrl()->mLowLevel.mJetJumping)
        {
            SetNextState(100);
        }
        break;
    }
}

Controllable* JetJumpHintHelper::GetMe()
{
    return mOwner->mOwner->mCtrl->mOwner;
}

UnitController* JetJumpHintHelper::GetCtrl()
{
    return mOwner->mOwner->mCtrl;
}

const Controllable* JetJumpHintHelper::GetMe() const
{
    return mOwner->mOwner->mCtrl->mOwner;
}

const UnitController* JetJumpHintHelper::GetCtrl() const
{
    return mOwner->mOwner->mCtrl;
}

const JetJumpHint* JetJumpHintHelper::FindHint() const
{
    const BaseHint* pHints[30];
    int iCount = HintManager::RequestJetJumpHints(GetCtrl(), GetMe()->GetMatrix().GetTranslation(), 40, 30,
                                                  pHints);
    return SelectHint(iCount, pHints);
}

const JetJumpHint* JetJumpHintHelper::HELPERFindHint() const
{
    return FindHint();
}

const JetJumpHint* JetJumpHintHelper::SelectHint(int iCount, const BaseHint** ppHints) const
{
    GetMe()->GetGameObject();

    const JetJumpHint* pBest = NULL;
    float fBest = FLT_MAX;
    while (iCount > 0)
    {
        --iCount;
        const int i = AIUtil::GetRandomInt(0, iCount);
        const JetJumpHint* pHint = (const JetJumpHint*)ppHints[i];
        const float fRating = IsHintSuitable(pHint);
        if (fRating < fBest)
        {
            pBest = pHint;
            fBest = fRating;
        }
        ppHints[i] = ppHints[iCount];
    }
    return pBest;
}

float JetJumpHintHelper::IsHintSuitable(const JetJumpHint* pHint) const
{
    const PblVector3 vMe = GetMe()->GetMatrix().GetTranslation();
    const PblVector3 vHint = pHint->GetCollisionCenter();
    const float fZ = vHint.z - vMe.z;
    const float fX = vHint.x - vMe.x;
    return fX * fX * 2.25f + fZ * fZ * 2.25f;
}
