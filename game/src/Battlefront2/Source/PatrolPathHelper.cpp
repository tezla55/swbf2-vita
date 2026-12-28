#include "PatrolPathHelper.h"

#include <float.h>

#include "AILowLevel.h"
#include "AIUtil.h"
#include "Controllable.h"
#include "Controller.h"
#include "PathManager.h"
#include "PatrolPath.h"
#include "UnitAgent.h"
#include "UnitController.h"
#include "EventInfo.h"
#include "PebbleFL/Common/PblMatrix.h"

namespace
{

    inline AILowLevel& LowLevel(UnitController* pCtrl)
    {
        return pCtrl->mLowLevel;
    }

}

PatrolPathHelper::PatrolPathHelper(UnitAgent* pAgent)
    : HelperFsm(STATE_START, STATE_START)
{
    mAgent = pAgent;
    mPatrolPath = NULL;
}

void PatrolPathHelper::ExitState()
{
}

UnitController* PatrolPathHelper::GetCtrl()
{
    return mAgent->mCtrl;
}

bool PatrolPathHelper::CheckForPatrolPathsAndInit()
{
    AI::PatrolPath* paths[10];
    const PblVector3& vPos = GetMe()->GetMatrix().GetTranslation();
    int iCount = AI::PatrolPath::RequestPatrolPaths(GetMe()->GetMatrix().GetTranslation(), 50.0f, 10, paths);

    float fBestDistSq = FLT_MAX;
    for (int i = 0; i < iCount; ++i)
    {
        AI::PatrolPath* pPath = paths[i];
        if (pPath->GetReservingObject())
        {
            continue;
        }

        const PblVector3* pStart = pPath->GetPointPosition(0);
        float fDistSq = SquaredLength(*pStart - vPos);
        if (fDistSq < fBestDistSq)
        {
            paths[0] = pPath;
            fBestDistSq = fDistSq;
        }
    }

    if (fBestDistSq < FLT_MAX)
    {
        mPatrolPath = paths[0];
        mPatrolPath->SetReservingObject(GetMe()->GetGameObject());
        SetNextState(STATE_GotoStart);
        FSMChangeState();
        return true;
    }
    return false;
}

void PatrolPathHelper::HELPERClean()
{
    if (mPatrolPath)
    {
        mPatrolPath->SetReservingObject(0);
        mPatrolPath = 0;
    }
    ExitState();
}

Controllable* PatrolPathHelper::GetMe()
{
    return mAgent->mCtrl->mOwner;
}

void PatrolPathHelper::EnterState()
{
    switch (mCurState)
    {
    case STATE_GotoStart:
    {
        PblVector3 vStart = *mPatrolPath->GetPointPosition(0);
        LowLevel(GetCtrl()).SetNavigator_Goto(vStart, 0, false, false);
        break;
    }
    case STATE_RunPath:
    {
        AIPath* pPath = mPatrolPath->GetAIPath();
        LowLevel(GetCtrl()).SetNavigator_FollowPath(pPath, true, true, false);
        pPath->Release();
        break;
    }
    }
}

void PatrolPathHelper::UpdateState(float dt)
{
    if (mCurState == 100)
    {
        return;
    }

    switch (mCurState)
    {
    case STATE_GotoStart:
        mPatrolPath->SetReservingObject(GetMe()->GetGameObject());
        LowLevel(GetCtrl()).SetHeadingDefault();
        LowLevel(GetCtrl()).SetHeight(HEIGHT_WALK);
        if (!LowLevel(GetCtrl()).IsNavigatorInProgress())
        {
            const PblVector3& vPos = GetMe()->GetMatrix().GetTranslation();
            const PblVector3* pStart = mPatrolPath->GetPointPosition(0);
            if (SquaredLength(vPos - *pStart) < 1.0f)
            {
                SetNextState(STATE_RunPath);
            }
            else
            {
                SetNextState(100);
            }
        }
        break;

    case STATE_RunPath:
        mPatrolPath->SetReservingObject(GetMe()->GetGameObject());
        LowLevel(GetCtrl()).SetHeadingDefault();
        LowLevel(GetCtrl()).SetHeight(HEIGHT_WALK);
        if (!LowLevel(GetCtrl()).IsNavigatorInProgress())
        {
            SetNextState(100);
        }
        break;
    }
}

void PatrolPathHelper::DoNodeActions(const PblVector3& vPos)
{
    if (!mPatrolPath)
    {
        return;
    }
    int iNode = -1;
    for (int i = 0; i < mPatrolPath->GetNumPoints(); ++i)
    {
        const PblVector3* pPoint = mPatrolPath->GetPointPosition(i);
        if (0.0001f > SquaredLength(vPos - *pPoint))
        {
            iNode = i;
            break;
        }
    }
    if (iNode < 0)
    {
        return;
    }
    const AI::PatrolPath::NodeProperties& props = mPatrolPath->GetNodeProperties(iNode);
    float fWait = AIUtil::GetRandomFloat(props.mWaitMin, props.mWaitMax);
    if (fWait > 0.0f)
    {
        LowLevel(GetCtrl()).Navigator_Wait(fWait);
    }
}

int PatrolPathHelper::EventHandler(AI::EventInfo* pInfo)
{
    if (pInfo->mType != AI::EVT_Path_NextNode || mCurState != STATE_RunPath)
    {
        return AI::EVT_NotHandled;
    }
    DoNodeActions(pInfo->mPos);
    return AI::EVT_Handled;
}
