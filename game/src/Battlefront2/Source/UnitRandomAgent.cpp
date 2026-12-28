#include "UnitRandomAgent.h"
#include "AILowLevel.h"
#include "AIUtil.h"
#include "AttackHelper.h"
#include "CollisionObject.h"
#include "Controllable.h"
#include "Entity.h"
#include "EntityDroideka.h"
#include "EntitySoldier.h"
#include "EventInfo.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "PathFinder.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblRandom.h"

namespace
{

    inline const PblMatrix& GameObjectGetMatrix(const GameObject* pObj)
    {
        return ((const CollisionObject*)pObj)->GetMatrix();
    }

    char EntitySoldierAiGetLastCollisionDirection(const Entity* p)
    {
        return ((const EntitySoldier*)p)->mAILastCollisionDirection;
    }

    char EntityDroidekaAiGetLastCollisionDirection(const Entity* p)
    {
        return ((const EntityDroideka*)p)->mAILastCollisionDirection;
    }
}

PblHash UnitRandomAgent::rttiHashUnitRandomAgent("UnitRandomAgent");

const char UnitRandomAgent::rttiNameUnitRandomAgent[] = "UnitRandomAgent";

bool UnitRandomAgent::ShouldQueueCurCmd(const UnitCmdInfo& cmd) const
{
    return false;
}

UnitRandomAgent::UnitRandomAgent(UnitController* pCtrl)
    : UnitAgent(pCtrl)
{
    mStartPos = pCtrl->mOwner->GetMatrix().GetTranslation();
    mCurState = 1;
    mNextState = 2;
}

bool UnitRandomAgent::IsPointValid(const PblVector3& vPoint)
{
    const GameObject* pObj = GetMe()->GetGameObject();
    PblVector3 vPos = pObj->GetMatrix().GetTranslation();
    return PathFinder::IsPointValid(vPos, AIUtil::GetCollisionRadius(pObj), AIUtil::GetAIType(pObj), 0, 0, 0);
}

void UnitRandomAgent::PickRandomDest()
{
    PblVector3 vPos = GetMe()->GetMatrix().GetTranslation();
    PblVector3 vRand = PblRandom::GetGlobalVector3();
    PblVector3 vDest = vPos + vRand * 10.0f;
    GetLowLevel().SetNavigator_GotoDirect(vDest, true, false);
    mRandTime = GameLoop::GetMissionTime();
}

void UnitRandomAgent::EnterState()
{
    switch (mCurState)
    {
    case 2:
        PickRandomDest();
        break;
    }
}

void UnitRandomAgent::ExitState()
{
    mCtrl->mLowLevel.mFoldStatus = FOLD_FOLD;
}

void UnitRandomAgent::UpdateStatePostVision(float dt)
{
    mAttackHelper.Update();
    switch (mCurState)
    {
    case 2:
    {
        float fRange = 6.0f;
        GetLowLevel().mFoldStatus = FOLD_UNFOLD;
        if (AIUtil::GetEntityType(GetMe()->GetEntity()) == AIUtil::ENTITY_DROIDEKA)
        {
            fRange = 2.0f;
        }

        PblVector3 vPos = GetMe()->GetGameObject()->GetMatrix().GetTranslation();
        float fX = vPos.x - mStartPos.x;
        float fY = vPos.y - mStartPos.y;
        float fZ = vPos.z - mStartPos.z;
        if (fY * fY + fX * fX + fZ * fZ > fRange * fRange && IsPointValid(vPos))
        {
            SetNextState(100);
            FaceTarget(HEIGHT_STAND);
            return;
        }

        bool bCollided = false;
        if (GetMe()->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
        {
            bCollided = ((EntitySoldier*)GetMe()->GetEntity())->mAILastCollisionDirection != 0;
        }
        if (GetMe()->GetEntity()->IsRtti(EntityDroideka::rttiHashEntityDroideka))
        {
            bCollided = ((EntityDroideka*)GetMe()->GetEntity())->mAILastCollisionDirection != 0;
        }

        if (bCollided || GameLoop::GetMissionTime() > mRandTime + 3.0f || GetLowLevel().IsAtDest())
        {
            PickRandomDest();
        }
        break;
    }
    }
    FaceTarget(HEIGHT_STAND);
}

int UnitRandomAgent::EventHandler(AI::EventInfo* pInfo)
{
    if (pInfo->mType != AI::EVT_Path_PathFollowerStuck)
    {
        return UnitAgent::EventHandler(pInfo);
    }
    return 0;
}

const char* UnitRandomAgent::NFINAL_GetStateString(int iState) const
{
    return 0;
}
