#include <d3dx9math.h>
#include "NavigatorFollowTarget.h"
#include "AILowLevel.h"
#include "CollisionObject.h"
#include "Controllable.h"
#include "ConnectivityGraph.h"
#include "ConnectivityGraphFollower.h"
#include "EntitySoldier.h"
#include "GameLoop.h"
#include "PathFinder.h"
#include "PathFollower.h"
#include "PathManager.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblRandom.h"

namespace ReserveManager
{
    int GetReserveOrder(const GameObject* pObj, const GameObject* pReserver, ReserveType eType);
}

namespace
{
    inline unsigned int GameObjectHandleId(const GameObject* pObject)
    {
        return pObject->GetHandleId();
    }

    inline const GameObject* HandleObject(PblHandle<const GameObject>& handle)
    {
        if (handle.mObject && GameObjectHandleId(handle.mObject) != handle.mSavedHandleId)
        {
            handle.mObject = 0;
            handle.mSavedHandleId = 0;
        }
        return handle.mObject;
    }

    inline const PblVector3& GameObjectPosition(const GameObject* pObject)
    {
        return ((const CollisionObject&)(*pObject)).GetPosition();
    }

    const PblMatrix& GameObjectMatrix(const GameObject* pObject)
    {
        return ((const CollisionObject&)(*pObject)).GetMatrix();
    }

}

PblVector3 GetSineRandomOffsetXZ(const GameObject* pObj, const int i)
{
    const PblVector3& pos = pObj->GetPosition();
    const float fPhase = pos.x * 0.2f + pos.y * 0.2f + pos.z * 0.2f;

    PblRandom rand(((unsigned int)pObj + i * 1009) ^ 0xC71C2830);

    const float fFreqX = rand.GetFloat() + 0.5f;
    const float fX = PblMath::Sin(fFreqX * fPhase + rand.GetFloat() * 6.2831855f);
    const float fFreqZ = rand.GetFloat() + 0.5f;
    const float fZ = PblMath::Cos(fFreqZ * fPhase + rand.GetFloat() * 6.2831855f);
    return PblVector3(fX, 0.0f, fZ * 0.5f);
}

PblHash NavigatorFollowTarget::rttiHashNavigatorFollowTarget("NavigatorFollowTarget");

const char NavigatorFollowTarget::rttiNameNavigatorFollowTarget[] = "NavigatorFollowTarget";

NavigatorFollowTarget* NavigatorFollowTargetPtr(Navigator* pNavigator)
{
    if (pNavigator && pNavigator->IsRtti(NavigatorFollowTarget::rttiHashNavigatorFollowTarget))
    {
        return (NavigatorFollowTarget*)pNavigator;
    }
    return 0;
}

NavigatorFollowTarget::NavigatorFollowTarget(AILowLevel* pOwner, const GameObject* pTarget,
                                             const Obstacle** ppIgnore, int iIgnoreCnt,
                                             const PblVector3& followOffset)
    : NavigatorGraphFollower(pOwner, pTarget->GetPosition(), ppIgnore, iIgnoreCnt, false)
    , mFollowTarget(pTarget)
{
    mFollowOffset = followOffset;
    mGraphFollower = 0;
    mCrumbHead = 0;
    mCrumbTail = 0;
    mLastShortcutCheck = 0;
}

NavigatorFollowTarget::~NavigatorFollowTarget()
{
}

bool NavigatorFollowTarget::IsEqual(AILowLevel* pOwner, const GameObject* pTarget,
                                    const PblVector3& followOffset)
{
    return mOwner == pOwner && mFollowTarget == pTarget &&
           !(mFollowOffset != followOffset) && mCurState != 100;
}

void NavigatorFollowTarget::EnterState()
{
    if (mCurState == 100)
    {
        return;
    }

    if (!mFollowTarget)
    {
        SetNextState(100);
        return;
    }

    switch (mCurState)
    {
    case STATE_PATHING:
    {
        mCrumbHead = 1;
        mCrumbTail = 0;
        const PblVector3& vTarget = mFollowTarget->GetPosition();
        mCrumbBuffer[0] = vTarget;
        mCrumbBuffer[1] = vTarget;
        mGlobalDest = mCrumbBuffer[0];

        if (LookForCrumbs())
        {
            return;
        }

        const PblVector3& vMyPos = GetGameObject()->GetPosition();
        if (!ConnectivityGraphManager::GetWorldGraph((ConnectivityGraph::ProhibitFlag)-1) ||
            (SquaredLength(vMyPos - mGlobalDest) < 10000.0f &&
             !PathFinder::TestTrivialStraightLineHit(vMyPos, mGlobalDest, GetMyRadius(), GetMyProhibit(),
                                                     mIgnore, mIgnoreCnt, false)))
        {
            if (mGraphFollower)
            {
                delete mGraphFollower;
                mGraphFollower = 0;
            }
            delete mPathFollower;
            mPathFollower = new PathFollower(mOwner->mOwner, vMyPos, mGlobalDest,
                                             (const Obstacle**)mIgnore, mIgnoreCnt, false);
            return;
        }
        break;
    }
    }

    if (mCurState < STATE_FOLLOWCRUMBS)
    {
        NavigatorGraphFollower::EnterState();
    }
}

void NavigatorFollowTarget::ExitState()
{
    switch (mCurState)
    {
    case STATE_PATHING:
        PathManager::RemovePathRequest(mOwner->mOwner);
        if (mGraphFollower)
        {
            delete mGraphFollower;
        }
        mGraphFollower = 0;
        break;
    }
}

void NavigatorFollowTarget::UpdateState(float dt)
{
    if (mCurState == 100)
    {
        return;
    }

    if (!HandleObject(mFollowTarget))
    {
        SetNextState(100);
        return;
    }

    UpdateTarget();

    switch (mCurState)
    {
    case STATE_PATHING:
        mOwner->SetHeight(HEIGHT_STAND);
        LookForCrumbs();
        break;
    case STATE_FOLLOWCRUMBS:
        UpdateFollowCrumbs();
        break;
    }

    if (mPathFollower)
    {
        mPathFollower->Update(dt);
        if (mPathFollower->mDone && mPathFollower->mDoneReason == PF_PATHBLOCKED)
        {
            SetNextState(100);
        }
    }
}

void NavigatorFollowTarget::UpdateTarget()
{
    if (!mFollowTarget)
    {
        SetNextState(100);
        return;
    }

    const int iHead = mCrumbHead;
    const int iPrev = (iHead > 0) ? iHead - 1 : NUM_CRUMBS - 1;
    const int iNext = (iHead < NUM_CRUMBS - 1) ? iHead + 1 : 0;

    Controllable* pMe = mOwner->mOwner->mOwner;
    PblVector3 vOffset = GetSineRandomOffsetXZ(
        mFollowTarget,
        ReserveManager::GetReserveOrder(mFollowTarget,
                                        pMe->GetGameObject(), RT_FORMATION)) * 0.3f;
    mCrumbBuffer[iHead] = mFollowTarget->GetMatrix().ApplyTransform(mFollowOffset) + vOffset;
    PblVector3& vHead = mCrumbBuffer[iHead];

    PblVector3 vNormal;
    PathFinder::PushValidPoint(mFollowTarget->GetPosition(), vHead, vNormal,
                               GetMyRadius(), GetMyProhibit(), (const Obstacle**)mIgnore, mIgnoreCnt);

    const PblVector3& vPrev = mCrumbBuffer[iPrev];
    const float dx = vHead.x - vPrev.x;
    const float dy = vHead.y - vPrev.y;
    const float dz = vHead.z - vPrev.z;
    if (dy * dy + dx * dx + dz * dz < 4.0f)
    {
        return;
    }

    if (iNext == mCrumbTail)
    {
        SetNextState(STATE_PATHING);
        return;
    }
    mCrumbBuffer[iNext] = mCrumbBuffer[mCrumbHead];
    mCrumbHead = iNext;
}

bool NavigatorFollowTarget::LookForCrumbs()
{
    const PblVector3& vMyPos = GetMatrix().GetTranslation();
    bool bCheckLOS = false;
    const float fTime = GameLoop::GetMissionTime();
    if (fTime > mLastShortcutCheck + 2.0f)
    {
        bCheckLOS = true;
        mLastShortcutCheck = fTime;
    }

    int i = mCrumbHead;
    do
    {
        const PblVector3& vCrumb = mCrumbBuffer[i];
        const float fDistSq = SquaredLengthXZ(vCrumb - vMyPos);
        if (fDistSq < 4.0f ||
            (bCheckLOS && fDistSq < 900.0f &&
             !PathFinder::TestTrivialStraightLineHit(vMyPos, vCrumb, GetMyRadius(), GetMyProhibit(),
                                                     mIgnore, mIgnoreCnt, false)))
        {
            if (i == mCrumbHead)
            {
                i = (i > 0) ? i - 1 : NUM_CRUMBS - 1;
            }
            mCrumbTail = i;
            if (mCurState != STATE_FOLLOWCRUMBS)
            {
                SetNextState(STATE_FOLLOWCRUMBS);
            }
            return true;
        }

        i = (i > 0) ? i - 1 : NUM_CRUMBS - 1;
    } while (i != mCrumbTail);
    return false;
}

void NavigatorFollowTarget::UpdateFollowCrumbs()
{
    LookForCrumbs();

    const PblVector3& vMyPos = GetMatrix().GetTranslation();
    const PblVector3& vHead = mCrumbBuffer[mCrumbHead];
    const float dx = vHead.x - vMyPos.x;
    const float dz = vHead.z - vMyPos.z;
    mOwner->SetHeight(dz * dz + dx * dx > 1.0f ? HEIGHT_SPRINT : HEIGHT_STAND);

    const int iNext = (mCrumbTail < NUM_CRUMBS - 1) ? mCrumbTail + 1 : 0;
    const PblVector3& vCrumb = mCrumbBuffer[iNext];

    EntitySoldier* pMe = mOwner->mOwner->mOwner->GetGameObject()->IsRtti(EntitySoldier::rttiHashEntitySoldier)
                             ? (EntitySoldier*)mOwner->mOwner->mOwner->GetGameObject()
                             : 0;
    const EntitySoldier* pHim = mFollowTarget->IsRtti(EntitySoldier::rttiHashEntitySoldier)
                                    ? (const EntitySoldier*)(const GameObject*)mFollowTarget
                                    : 0;

    if (iNext == mCrumbHead && pMe && pHim && pMe->mClass->mJetFuelRechargeRate > 0.0f)
    {
        if (pHim->mState == SoldierState::JET_HOVER)
        {
            if ((bool)(pMe->mClass->mJetTypeHover))
            {
                mOwner->SetJetJump(PblVector3(0.0f, 0.0f, 0.0f));
            }
        }
        if (pHim->mState == SoldierState::JET_JUMP)
        {
            if (!(bool)(pMe->mClass->mJetTypeHover))
            {
                mOwner->SetJetJump(PblVector3(0.0f, 0.0f, 0.0f));
            }
        }
    }

    if (pMe && pHim && pMe->mState == SoldierState::JET_HOVER)
    {
        const float fHoverHeight = GameObjectPosition(pHim).y;
        mOwner->mDesiredHoverHeight = fHoverHeight;
        if (pHim->mState == SoldierState::STAND || pHim->mState == SoldierState::CROUCH)
        {
            mOwner->mJetJumpStop = true;
        }
    }

    if (mPathFollower)
    {
        const PblVector3& vEnd = mPathFollower->mFinalPoint;
        const float ex = vEnd.x - vCrumb.x;
        const float ez = vEnd.z - vCrumb.z;
        if (ez * ez + ex * ex < 0.0001f)
        {
            return;
        }
    }

    delete mPathFollower;
    mPathFollower = 0;
    const PblVector3& vStart = GetMatrix().GetTranslation();
    mPathFollower = new PathFollower(mOwner->mOwner, vStart, vCrumb,
                                     (const Obstacle**)mIgnore, mIgnoreCnt, false);
}

const PblVector3& NavigatorFollowTarget::GetGlobalDest() const
{
    return mCrumbBuffer[mCrumbHead];
}

void NavigatorFollowTarget::ReceivePathResult(AIPath* pPath)
{
    if (mCurState == STATE_PATHING)
    {
        if (pPath)
        {
            NavigatorGraphFollower::ReceivePathResult(pPath);
        }
        else
        {
            mFailedPathSearch = true;
            SetNextState(100);
        }
    }
}
