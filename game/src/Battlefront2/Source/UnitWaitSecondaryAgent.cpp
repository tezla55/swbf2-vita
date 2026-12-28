#include <d3dx9math.h>
#include "UnitWaitSecondaryAgent.h"
#include "AILowLevel.h"
#include "AIUtil.h"
#include "AttackHelper.h"
#include "Character.h"
#include "Controllable.h"
#include "Entity.h"
#include "EntityCarrier.h"
#include "EventInfo.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblVector.h"

namespace ReserveManager
{
int GetReservationCountForObject(const GameObject* pObj, int iTeam, ReserveType eType);
}

namespace AIUtil
{
GameObject* FindFirstAIInVehicle(GameObject* pVehicle);
}

namespace AI
{
enum VOType
{
    VOT_VehicleWaitingImpatiently = 39
};
namespace VOHelper
{

int Play(VOType eType, const GameObject* pSpeaker, const GameObject* pTarget,
         const GameObject* pOther, float fDelay);
}
}

PblHash UnitWaitSecondaryAgent::rttiHashUnitWaitSecondaryAgent("UnitWaitSecondaryAgent");

const char UnitWaitSecondaryAgent::rttiNameUnitWaitSecondaryAgent[] = "UnitWaitSecondaryAgent";

bool UnitWaitSecondaryAgent::ShouldQueueCurCmd(const UnitCmdInfo& cmd) const
{
    return false;
}

UnitWaitSecondaryAgent::UnitWaitSecondaryAgent(UnitController* pCtrl, float fWaitTime, bool bArg)
    : UnitAgent(pCtrl)
{
    mCurState = 1;
    mWaitUntilMissionTime = GameLoop::GetMissionTime() + fWaitTime;
    mPlayerWaitTimeout = GameLoop::GetMissionTime() + 15.0f;
    mImpatientSoundTime = GameLoop::GetMissionTime() + AIUtil::GetRandomFloat(7.0f, 10.0f);
    mNextState = 2;
}

void UnitWaitSecondaryAgent::EnterState()
{
    switch (mCurState)
    {
    case 2:
        mCtrl->mLowLevel.SetNavigator_Stationary();
        break;
    }
}

void UnitWaitSecondaryAgent::ExitState()
{
}

GameObject* UnitWaitSecondaryAgent::IsPlayerLookingAtVehicle()
{
    const PblMatrix& mMe = mCtrl->mOwner->GetMatrix();
    const PblVector3& vMyPos = mMe.GetTranslation();
    int iTeam = mCtrl->mOwner->mCharacter->mTeamNumber;

    for (int i = 0; i < Character::sCharacterLimit; ++i)
    {
        Character* pCharacter = Character::GetPtr(i);
        if (!pCharacter || pCharacter->mPlayerId < 0 || !pCharacter->GetControllable())
        {
            continue;
        }
        if (pCharacter->mTeamNumber != iTeam || pCharacter->mVehicle || pCharacter->mRemote)
        {
            continue;
        }

        const PblMatrix& mHim = pCharacter->mUnit->GetMatrix();
        PblVector3 vDelta = vMyPos - mHim.GetTranslation();
        float fDistSq = SquaredLength(vDelta);
        if (fDistSq > 150.0f * 150.0f)
        {
            continue;
        }
        if (fDistSq < 12.0f * 12.0f)
        {
            return pCharacter->mUnit->GetGameObject();
        }

        PblVector3 vDir;
        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vDelta));
        if (mHim.m[2][0] * vDir.x + mHim.m[2][1] * vDir.y + mHim.m[2][2] * vDir.z > 0.866f)
        {
            return pCharacter->mUnit->GetGameObject();
        }
    }
    return 0;
}

int UnitWaitSecondaryAgent::EventHandler(AI::EventInfo* pInfo)
{
    switch (pInfo->mType)
    {
    case AI::EVT_EmptyVehicle:
    case AI::EVT_EndInvisibility:
        return AI::EVT_NotHandled;

    case AI::EVT_Grenade:
        if (!mCtrl->mOwner->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
        {
            return UnitAgent::EventHandler(pInfo);
        }
        TakeoffNow();
        return AI::EVT_NotHandled;

    case AI::EVT_Damaged:
        if (!mCtrl->mOwner->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
        {
            return UnitAgent::EventHandler(pInfo);
        }
        TakeoffNow();
        PlayDamageEventVO(pInfo);
        return AI::EVT_NotHandled;

    case AI::EVT_Vision_CanSeeEnemy:
        if (!mCtrl->mOwner->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
        {
            return UnitAgent::EventHandler(pInfo);
        }
        return AI::EVT_NotHandled;

    case AI::EVT_Audible_CanHearEnemy:
        if (!mCtrl->mOwner->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
        {
            return UnitAgent::EventHandler(pInfo);
        }
        TakeoffNow();
        return AI::EVT_Handled;

    default:
        return UnitAgent::EventHandler(pInfo);
    }
}

const char* UnitWaitSecondaryAgent::NFINAL_GetStateString(int iState) const
{
    return 0;
}

void UnitWaitSecondaryAgent::UpdateStatePostVision(float dt)
{
    mAttackHelper.Update();
    switch (mCurState)
    {
    case 2:
    {
        Character* pCharacter = mCtrl->mOwner->mCharacter;
        if (!pCharacter)
        {
            SetNextState(100);
            return;
        }
        Controllable* pVehicle = pCharacter->mVehicle;
        if (!pVehicle)
        {
            SetNextState(100);
            return;
        }

        GameObject* pVehicleObj = pVehicle->GetGameObject();
        GameObject* pPlayer = IsPlayerLookingAtVehicle();
        if (pPlayer)
        {
            if (mImpatientSoundTime > 0.0f && GameLoop::GetMissionTime() > mImpatientSoundTime)
            {
                mImpatientSoundTime = 0.0f;
                AI::VOHelper::Play(AI::VOT_VehicleWaitingImpatiently, AIUtil::FindFirstAIInVehicle(pVehicleObj), pPlayer, pPlayer, 0.0f);
            }
            if (mPlayerWaitTimeout > GameLoop::GetMissionTime())
            {
                return;
            }
        }

        if (AIUtil::CountUnitsInVehicle(pVehicle) == pVehicleObj->GetControllableList().GetCount() ||
            (GameLoop::GetMissionTime() > mWaitUntilMissionTime &&
             !ReserveManager::GetReservationCountForObject(pVehicleObj, mCtrl->mOwner->mCharacter->mTeamNumber, RT_BOARD)))
        {
            SetNextState(100);
        }
        break;
    }
    }
}
