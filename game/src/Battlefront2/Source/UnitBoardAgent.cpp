#include "UnitBoardAgent.h"
#include "AILowLevel.h"
#include "AttackHelper.h"
#include "CollisionObject.h"
#include "ConnectivityGraph.h"
#include "Controllable.h"
#include "EntityCarrier.h"
#include "EventInfo.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "UnitController.h"
#include "VOHelper.h"
#include "PebbleFL/Common/PblMatrix.h"

class Obstacle;

namespace ReserveManager
{
bool IsReservedBy(const GameObject* pObj, const GameObject* pReserver, ReserveType eType);
int GetOpenReservableSlots(const GameObject* pObj, int iTeam, ReserveType eType);
void Reserve(const GameObject* pObj, const GameObject* pReserver, ReserveType eType);
void UnreserveReserver(const GameObject* pReserver, ReserveType eType);
}

namespace AIUtil
{
Obstacle* GetGameObjectBarrier(GameObject* pObj);
}

namespace AI
{
namespace VOHelper
{

int Play(VOType eType, const GameObject* pSpeaker, const GameObject* pTarget,
         const GameObject* pOther, float fDelay);
}
}

namespace AIUtil
{
GameObject* GetAlivePtr(PblHandle<GameObject> const& hObj, bool bIncludeBuildings);
}

namespace
{

inline unsigned int GetHandleId(const GameObject* pObj)
{
    return pObj->GetHandleId();
}

inline GameObject* ResolveHandle(PblHandle<GameObject>& handle)
{
    GameObject* pObj = handle.mObject;
    if (pObj)
    {
        if (GetHandleId(pObj) == handle.mSavedHandleId)
        {
            return pObj;
        }
        handle.mObject = 0;
        handle.mSavedHandleId = 0;
    }
    return 0;
}

inline const CollisionObject* GetCollisionObject(const GameObject* pObj)
{
    return (const CollisionObject*)pObj;
}

inline float DistSq(const PblVector3& a, const PblVector3& b)
{
    return SquaredLength(a - b);
}
}

PblHash UnitBoardAgent::rttiHashUnitBoardAgent("UnitBoardAgent");

const char UnitBoardAgent::rttiNameUnitBoardAgent[] = "UnitBoardAgent";

bool UnitBoardAgent::ShouldQueueCurCmd(const UnitCmdInfo& cmd) const
{
    return false;
}

UnitBoardAgent::UnitBoardAgent(UnitController* pCtrl, GameObject* pVehicle, int iVOResponseHandle)
    : UnitAgent(pCtrl)
{
    mVehicle = pVehicle;
    mVOResponseHandle = iVOResponseHandle;
    mCurState = 1;
    mNextState = 2;
}

const char* UnitBoardAgent::NFINAL_GetStateString(int iState) const
{
    return 0;
}

int UnitBoardAgent::EventHandler(AI::EventInfo* pInfo)
{
    switch (pInfo->mType)
    {
    case AI::EVT_EmptyVehicle:
    {
        GameObject* pEventObject = pInfo->mGameObject;
        GameObject* pCurrentVehicle = mVehicle;
        if (pEventObject == pCurrentVehicle || !GetMe() || !mVehicle)
        {
            return 0;
        }
        const float fVehicleDistSq = SquaredLength(mVehicle->GetPosition() - GetMe()->GetMatrix().GetTranslation());
        const float fEmptyDistSq = SquaredLength(pInfo->mGameObject->GetPosition() - GetMe()->GetMatrix().GetTranslation());
        if (fVehicleDistSq > fEmptyDistSq)
        {
            if (UnitAgent::EventHandler(pInfo) == 1)
            {
                return 1;
            }
        }
        return 0;
    }

    case AI::EVT_Grenade:
    case AI::EVT_Damaged:
    case AI::EVT_Vision_CanSeeEnemy:
    case AI::EVT_Audible_CanHearEnemy:
    {
        GameObject* pVehicle = AIUtil::GetAlivePtr(mVehicle, false);
        if (pVehicle && RunForVehicle(pVehicle))
        {
            return 0;
        }
        break;
    }
    }
    return UnitAgent::EventHandler(pInfo);
}

void UnitBoardAgent::EnterState()
{
    mStateEnterTime = GameLoop::GetMissionTime();
    switch (mCurState)
    {
    case 2:
    {
        GameObject* pVehicle = AIUtil::GetAlivePtr(mVehicle, false);
        if (pVehicle)
        {
            if (!ReserveManager::IsReservedBy(pVehicle, GetMe()->GetGameObject(), RT_BOARD))
            {
                if (ReserveManager::GetOpenReservableSlots(pVehicle, GetMe()->GetGameObject()->mTeam, RT_BOARD) <= 0)
                {
                    SetNextState(100);
                    return;
                }
                ReserveManager::Reserve(pVehicle, GetMe()->GetGameObject(), RT_BOARD);
            }
            if (ConnectivityGraphManager::GetWorldGraph((ConnectivityGraph::ProhibitFlag)-1) &&
                !pVehicle->IsRtti(EntityFlyer::rttiHashEntityFlyer) && !(pVehicle->GetMaxSpeed() < 0.1f))
            {
                GetLowLevel().SetNavigator_FollowTarget(pVehicle, PblVector3(0, 0, 0));
            }
            else
            {
                const PblMatrix& rMatrix = pVehicle->GetMatrix();
                GetLowLevel().SetNavigator_Goto(rMatrix.GetTranslation(), AIUtil::GetGameObjectBarrier(pVehicle),
                                                false, false);
            }
            return;
        }
        SetNextState(100);
        break;
    }
    case 3:
    {
        GameObject* pVehicle = AIUtil::GetAlivePtr(mVehicle, false);
        if (pVehicle)
        {
            ReserveManager::Reserve(pVehicle, GetMe()->GetGameObject(), RT_BOARD);
            GetLowLevel().SetNavigator_Stationary();
        }
        AI::VOHelper::CancelQueuedSound(mVOResponseHandle);
        if (pVehicle->GetFirstControllable()->GetPlayerId() >= 0)
        {
            const float fPlayTime = GameLoop::GetMissionTime() + 0.5f;
            AI::VOHelper::Play(AI::VOT_JustBoardedVehicle, GetMe()->GetGameObject(), 0, pVehicle, fPlayTime);
        }
        break;
    }
    }
}

void UnitBoardAgent::ExitState()
{
    switch (mCurState)
    {
    case 2:
    case 3:
        ReserveManager::UnreserveReserver(GetMe()->GetGameObject(), RT_BOARD);
        break;
    }
}

void UnitBoardAgent::UpdateStatePostVision(float dt)
{
    if (mCurState == 100)
    {
        return;
    }
    if ((mCurState == 2 && GameLoop::GetMissionTime() > mStateEnterTime + 30.0f) ||
        (mCurState == 3 && GameLoop::GetMissionTime() > mStateEnterTime + 10.0f))
    {
        SetNextState(100);
        return;
    }

    mAttackHelper.Update();
    GameObject* pVehicle = AIUtil::GetAlivePtr(mVehicle, false);
    if (pVehicle &&
        (!pVehicle->IsRtti(EntityFlyer::rttiHashEntityFlyer) ||
         reinterpret_cast<const EntityFlyer*>(pVehicle)->GetState() == EntityFlyer::LANDED) &&
        GetMe()->CanEnterVehicle(pVehicle) &&
        ReserveManager::IsReservedBy(pVehicle, GetMe()->GetGameObject(), RT_BOARD))
    {
        ReserveManager::Reserve(pVehicle, GetMe()->GetGameObject(), RT_BOARD);
        switch (mCurState)
        {
        case 2:
        {
            if (!GetLowLevel().IsNavigatorInProgress())
            {
                SetNextState(2);
                return;
            }
            const CollisionObject* pMe = GetMe()->GetGameObject()->GetCollisionObject();
            const CollisionObject* pVehicleCol = pVehicle->GetCollisionObject();
            float fRange = pMe->GetCollisionRadius() + pVehicleCol->GetCollisionRadius() + 1.5f;
            if (SquaredLength(pMe->GetCollisionCenter() - pVehicleCol->GetCollisionCenter()) < fRange * fRange)
            {
                SetNextState(3);
            }
            GetLowLevel().SetHeading(pVehicle);
            break;
        }
        case 3:
            GetLowLevel().SetBoardVehicle(mVehicle);
            GetLowLevel().SetHeading(pVehicle);
            break;
        }
        return;
    }

    ReserveManager::UnreserveReserver(GetMe()->GetGameObject(), RT_BOARD);
    SetNextState(100);
}
