#include <string.h>

#include "NavigatorPathFollower.h"
#include "AILowLevel.h"
#include "EventInfo.h"
#include "PathFollower.h"
#include "UnitController.h"

PblHash NavigatorPathFollower::rttiHashNavigatorPathFollower("NavigatorPathFollower");

const char NavigatorPathFollower::rttiNameNavigatorPathFollower[] = "NavigatorPathFollower";

NavigatorPathFollower::NavigatorPathFollower(AILowLevel* pOwner, bool bDoCallbacksOnPts,
                                             const Obstacle** ppIgnore, int iIgnoreCnt,
                                             bool bRollIntoDest)
    : Navigator(pOwner)
{
    mRollIntoDest = bRollIntoDest;
    mDoCallbacksOnPts = bDoCallbacksOnPts;
    mCurState = STATE_WAITFORPATH;
    mIgnoreCnt = iIgnoreCnt;
    memcpy(mIgnore, ppIgnore, iIgnoreCnt * sizeof(Obstacle*));
}

NavigatorPathFollower::NavigatorPathFollower(AILowLevel* pOwner, bool bDoCallbacksOnPts,
                                             const Obstacle** ppIgnore, int iIgnoreCnt,
                                             bool bRollIntoDest, AIPath* pPath)
    : Navigator(pOwner)
{
    mRollIntoDest = bRollIntoDest;
    mDoCallbacksOnPts = bDoCallbacksOnPts;
    mCurState = STATE_START;
    mNextState = STATE_FOLLOWPATH;
    mIgnoreCnt = iIgnoreCnt;
    memcpy(mIgnore, ppIgnore, iIgnoreCnt * sizeof(Obstacle*));
    mPathFollower = new PathFollower(mOwner->mOwner, pPath, mIgnore,
                                     mIgnoreCnt, bDoCallbacksOnPts);
}

NavigatorPathFollower::~NavigatorPathFollower()
{
}

void NavigatorPathFollower::EnterState()
{
}

void NavigatorPathFollower::ExitState()
{
}

void NavigatorPathFollower::UpdateState(float dt)
{
    if (mCurState == STATE_FOLLOWPATH)
    {
        mPathFollower->Update(dt);
        if (mPathFollower->mDone)
        {
            delete mPathFollower;
            mPathFollower = 0;
            SetNextState(100);

            AI::EventInfo info(AI::EVT_Nav_NavigatorFinished);
            mOwner->mOwner->SendEvent(&info);
        }
    }
}

void NavigatorPathFollower::ReceivePathResult(AIPath* pPath)
{
    if (!pPath)
    {
        mFailedPathSearch = true;
        SetNextState(100);
        return;
    }

    if (mRollIntoDest)
    {
        pPath->GetNodeList().GetLast()->_pObject->mFlags |= AIPathNode::AIPN_ROLLIN;
    }

    if (mCurState == STATE_WAITFORPATH)
    {
        mPathFollower = new PathFollower(mOwner->mOwner, pPath, mIgnore,
                                         mIgnoreCnt, mDoCallbacksOnPts);
        SetNextState(STATE_FOLLOWPATH);
    }
    else if (mPathFollower)
    {
        mPathFollower->AppendPath(pPath, false);
    }
}
