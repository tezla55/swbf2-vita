#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include "UnitController.h"

class UnitMobileController : public UnitController
{
public:

    UnitMobileController(Controllable* pOwner);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    static PblHash rttiHashUnitMobileController;
    static const char rttiNameUnitMobileController[];

protected:

    virtual void ApplyNextState();
};

inline unsigned int UnitMobileController::GetDerivedRtti() const
{
    return rttiHashUnitMobileController;
}

inline const char* UnitMobileController::GetDerivedRttiName() const
{
    return rttiNameUnitMobileController;
}

inline bool UnitMobileController::IsRtti(unsigned int uRtti) const
{
    if (rttiHashUnitMobileController == uRtti)
    {
        return true;
    }
    return UnitController::IsRtti(uRtti);
}
