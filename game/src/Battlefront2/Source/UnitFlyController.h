#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include "UnitController.h"

class UnitFlyController : public UnitController
{
public:
    UnitFlyController(Controllable* pOwner);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    static PblHash rttiHashUnitFlyController;
    static const char rttiNameUnitFlyController[];

protected:
    virtual void ApplyNextState();
    virtual void EnterState();
    virtual void ExitState();
    virtual void UpdateState(float dt);
};

inline bool UnitFlyController::IsRtti(unsigned int uRtti) const
{
    if (rttiHashUnitFlyController == uRtti)
    {
        return true;
    }
    return UnitController::IsRtti(uRtti);
}

inline unsigned int UnitFlyController::GetDerivedRtti() const
{
    return rttiHashUnitFlyController;
}

inline const char* UnitFlyController::GetDerivedRttiName() const
{
    return rttiNameUnitFlyController;
}
