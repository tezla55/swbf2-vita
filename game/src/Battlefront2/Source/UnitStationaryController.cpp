#include "UnitStationaryController.h"
#include "Controllable.h"
#include "Entity.h"
#include "EntityBuilding.h"

namespace
{

    inline Entity* AsEntity(GameObject* pObj)
    {
        return reinterpret_cast<Entity*>(pObj);
    }
}

PblHash UnitStationaryController::rttiHashUnitStationaryController("UnitStationaryController");

const char UnitStationaryController::rttiNameUnitStationaryController[] = "UnitStationaryController";

UnitStationaryController::UnitStationaryController(Controllable* pOwner)
    : UnitController(pOwner)
{
    if (AsEntity(pOwner->GetGameObject())->GetEntity()->IsRtti(EntityBuilding::rttiHashEntityBuilding))
    {
        mLookAheadOnly = true;
    }
}

void UnitStationaryController::ApplyNextState()
{
    switch (GetCurCmd()->GetCommand())
    {
    case CMD_COMBAT:
        SetNextState(STATE_COMBAT);
        break;
    case CMD_UNBOARD:
        SetNextState(STATE_UNBOARD);
        break;
    case CMD_WAIT:
    case CMD_CAPTURECP:
    case CMD_CTFOFFENSE:
    case CMD_DEATHMATCH:
    case CMD_DEFEND:
    case CMD_DESTROY:
        SetNextState(STATE_WAIT);
        break;
    }
}
