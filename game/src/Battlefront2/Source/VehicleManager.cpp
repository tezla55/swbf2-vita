#include "VehicleManager.h"
#include "Controllable.h"
#include "AIUtil.h"
#include "Character.h"
#include "CommandFlyer.h"
#include "EntityBuildingArmed.h"
#include "EventInfo.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "PathFinder.h"
#include "Team.h"
#include "UnitController.h"
#include <stdlib.h>
#include "PebbleFL/Common/PblList.h"
#include "PebbleFL/Common/PblVector.h"

class Character;
class FlagItem;

namespace
{
    inline const Controllable* GetControllable(const GameObject* pObject)
    {
        return pObject->GetControllable();
    }

    const FlagItem* CarriedFlag(const Character* pCharacter)
    {
        return pCharacter->mCarriedFlagPtr;
    }

    inline const PblVector3& GameObjectPosition(const GameObject* pObject)
    {
        return ((const CollisionObject*)pObject)->GetPosition();
    }
}

ListPool<PblHandle<GameObject>, int> sHostVehicles(1200);

ListPool<PblHandle<GameObject>, int> sClientVehicles(1200);

ListPool<PblHandle<GameObject>, int>* VehicleManager::sVehicles;

float sNotifyRadius;

bool sGameObjSortFlagPriority;

PblVector3 sGameObjSortFrom;

void VehicleManager::Initialize()
{
    sHostVehicles.Clear();
    sClientVehicles.Clear();
    sVehicles = &sHostVehicles;
    sNotifyRadius = 50.0f;
}

void VehicleManager::EnterClient()
{
    sVehicles = &sClientVehicles;
}

void VehicleManager::LeaveClient()
{
    sVehicles = &sHostVehicles;
}

void VehicleManager::Add(GameObject* pObject)
{
    if (!pObject)
    {
        return;
    }

    PblHandle<GameObject> handle(pObject);
    for (int i = 0; i < sVehicles->GetLength(); ++i)
    {
        if ((*sVehicles)[i] == handle)
        {
            return;
        }
    }
    sVehicles->Append(pObject);
}

void VehicleManager::Remove(GameObject* pObject)
{
    if (!pObject)
    {
        return;
    }

    sVehicles->RemoveObject(PblHandle<GameObject>(pObject));
}

template void ListPool<PblHandle<GameObject>, int>::RemoveObject(const PblHandle<GameObject>&);

bool VehicleManager::sIsFull(const GameObject* pObject)
{
    for (PblList<Controllable>::Itor it(pObject->GetControllableList()); (Controllable*)it; ++it)
    {
        const Controllable* pSeat = it;
        PilotType type = pSeat->mPilotType;
        if (type != PILOT_VEHICLE && type != PILOT_VEHICLESELF)
        {
            continue;
        }
        if (type == PILOT_SELF || (type == PILOT_VEHICLESELF && pSeat->mPilot == pSeat) || !pSeat->mPilot)
        {
            if (type != PILOT_SELF && type != PILOT_VEHICLESELF)
            {
                return false;
            }
        }
    }
    return true;
}

int VehicleManager::sGameObjSortByDistance(const void* pA, const void* pB)
{
    const GameObject* pObjectA = *(const GameObject* const*)pA;
    const GameObject* pObjectB = *(const GameObject* const*)pB;
    if (!pObjectA)
    {
        return 1;
    }
    if (!pObjectB)
    {
        return -1;
    }

    if (sGameObjSortFlagPriority)
    {
        if (pObjectA->GetControllable() && pObjectA->GetControllable()->mCharacter &&
            pObjectA->GetControllable()->mCharacter->mCarriedFlagPtr)
        {
            return 1;
        }
        if (pObjectB->GetControllable() && pObjectB->GetControllable()->mCharacter &&
            pObjectB->GetControllable()->mCharacter->mCarriedFlagPtr)
        {
            return -1;
        }
    }

    const PblVector3 vDeltaA = GameObjectPosition(pObjectA) - sGameObjSortFrom;
    float fDistA = SquaredLength(vDeltaA);
    const PblVector3 vDeltaB = GameObjectPosition(pObjectB) - sGameObjSortFrom;
    float fDistB = SquaredLength(vDeltaB);
    if (fDistB > fDistA)
    {
        return -1;
    }
    return fDistA > fDistB;
}

namespace AI
{

enum AIAffil
{
    AFFIL_ENEMY = 1,
    AFFIL_NEUTRAL = 2,
    AFFIL_ALLY = 4,
    AFFIL_ALLYNEUTRAL = 6,
    AFFIL_ALL = 7
};
}

namespace TeamManager
{

int GetObjectsInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                      int iMax, const GameObject* pIgnore, AI::AIAffil eAffil);
}

int sVehicleUpdateBucket = 30;

void VehicleManager::Update()
{
    if (sVehicleUpdateBucket == 30)
    {
        sVehicleUpdateBucket = 0;
    }
    else
    {
        ++sVehicleUpdateBucket;
    }

    for (int i = 0; i < sVehicles->GetLength(); ++i)
    {
        if ((int)(*sVehicles)[i].GetHandleId() % 30 != sVehicleUpdateBucket)
        {
            continue;
        }

        GameObject* pObject = (*sVehicles)[i];
        if (pObject->IsRtti(EntityBuildingArmed::rttiHashEntityBuildingArmed) &&
            ((EntityBuildingArmed*)pObject)->mNoAIBoard)
        {
            continue;
        }
        if (pObject->IsRtti(CommandFlyer::rttiHashCommandFlyer) &&
            ((CommandFlyer*)pObject)->mbHasTakenOffBefore)
        {
            continue;
        }
        if (sIsFull(pObject))
        {
            continue;
        }

        const PblVector3& vVelocity = pObject->GetVelocity();
        if (vVelocity.x * vVelocity.x + vVelocity.y * vVelocity.y + vVelocity.z * vVelocity.z > 9.0f)
        {
            continue;
        }

        if (!pObject->GetEntity()->IsRtti(EntityBuilding::rttiHashEntityBuilding))
        {
            const Obstacle* pBarrier = AIUtil::GetGameObjectBarrier(pObject);
            if (!PathFinder::IsPointValid(pObject->GetMatrix().GetTranslation(), 2.0f, 1, 0,
                                          &pBarrier, 1))
            {
                continue;
            }
        }
        if (pObject->GetGameObjectClass()->GetVehicleType() != GameObjectClass::VEHICLE_UNKNOWN)
        {
            const Obstacle* pBarrier = AIUtil::GetGameObjectBarrier(pObject);
            int eProhibit = pObject->GetGameObjectClass()->mAIType;
            if (!PathFinder::IsPointValid(pObject->GetMatrix().GetTranslation(),
                                          AIUtil::GetCollisionRadius(pObject), eProhibit, 0, &pBarrier, 1))
            {
                continue;
            }
        }

        GameObject* apObjects[30];
        int iCount = TeamManager::GetObjectsInRange(pObject->GetMatrix().GetTranslation(),
                                                    sNotifyRadius, apObjects, 30, pObject,
                                                    AI::AFFIL_ALLYNEUTRAL);
        if (iCount > 1)
        {
            sGameObjSortFlagPriority = pObject->IsRtti(EntityFlyer::rttiHashEntityFlyer);
            sGameObjSortFrom = pObject->GetMatrix().GetTranslation();
            qsort(apObjects, iCount, sizeof(GameObject*), sGameObjSortByDistance);
        }

        for (int j = 0; j < iCount; ++j)
        {
            GameObject* pOther = apObjects[j];
            if (pObject->IsReservedForPlayer() &&
                Team::GetPtr(pOther->GetTeam())->GetAffiliation(AIUtil::IsPlayerTeam(1) ? 1 : 2) >= 0)
            {
                continue;
            }

            const PblList<Controllable>& seats = pOther->GetControllableList();
            for (PblList<Controllable>::Itor it(seats); (Controllable*)it != (Controllable*)seats.End(); ++it)
            {
                Controllable* pSeat = it;
                const ControllableClass* pClass = pSeat->GetControllableClass();
                Controller* pController = pSeat->mCtrl;
                Character* pCharacter = pSeat->mCharacter;
                if (pCharacter && GameLoop::GetMissionTime() < pCharacter->GetVehicleBlockTime())
                {
                    continue;
                }
                if (!pController || !pClass || !pClass->mCanEnterVehicles)
                {
                    continue;
                }

                if (pObject->mOwningTeam &&
                    Team::GetPtr(pObject->mOwningTeam)->GetAffiliation(pOther->GetTeam()) <= 0)
                {
                    if (!pObject->GetControllable()->GetPilot())
                    {
                        continue;
                    }
                    if (pObject->GetControllable()->GetPilot()->GetPlayerId() < 0)
                    {
                        continue;
                    }
                }

                if (!AIUtil::IsEndGame(0) && pController->IsRtti(UnitController::rttiHashUnitController))
                {
                    AI::EventInfo info(AI::EVT_EmptyVehicle, pObject);
                    ((UnitController*)pController)->SendEvent(&info);
                }
            }
        }
    }
}

int VehicleManager::RequestVehiclesInRange(const PblVector3& vPos, float fRadius, GameObject** ppOut, int iMax)
{
    const float fRadiusSq = fRadius * fRadius;
    int iCount = 0;
    for (int i = 0; i < VehicleManager::sVehicles->GetLength(); ++i)
    {
        GameObject* pObj = static_cast<GameObject*>((*VehicleManager::sVehicles)[i]);
        const CollisionObject* pCollisionObject = pObj;
        const PblMatrix& m = pCollisionObject->GetMatrix();
        const float dx = m.m[3][0] - vPos.x;
        const float dy = m.m[3][1] - vPos.y;
        const float dz = m.m[3][2] - vPos.z;
        if (dx * dx + dy * dy + dz * dz < fRadiusSq)
        {
            ppOut[iCount++] = pObj;
            if (iCount >= iMax)
            {
                break;
            }
        }
    }
    return iCount;
}
