#include "Reserve.h"

#include "GameLoop.h"

ReserveObject::ReserveObject() : mReserveTime(-10.0f)
{
}

void ReserveObject::Unreserve(const GameObject*  )
{
    mReserver = PblHandle<const GameObject>();
    mReserveTime = -10.0f;
}

void ReserveObject::SetReserveDelay(int  , float fDelay)
{
    mReserveTime = GameLoop::GetMissionTime() + fDelay;
}
