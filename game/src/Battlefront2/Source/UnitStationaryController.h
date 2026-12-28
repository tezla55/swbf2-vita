#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include "UnitController.h"

class UnitStationaryController : public UnitController
{
public:
    UnitStationaryController(Controllable* pOwner);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    static PblHash rttiHashUnitStationaryController;
    static const char rttiNameUnitStationaryController[];

protected:
    virtual void ApplyNextState();
};

inline bool UnitStationaryController::IsRtti(unsigned int uRtti) const
{
    if (rttiHashUnitStationaryController == uRtti)
    {
        return true;
    }
    return UnitController::IsRtti(uRtti);
}

inline unsigned int UnitStationaryController::GetDerivedRtti() const
{
    return rttiHashUnitStationaryController;
}

inline const char* UnitStationaryController::GetDerivedRttiName() const
{
    return rttiNameUnitStationaryController;
}
