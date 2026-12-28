#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "UnitAgent.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblVector.h"

class UnitHoldAgent : public UnitAgent
{
public:
    UnitHoldAgent(UnitController* pCtrl);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual bool ShouldQueueCurCmd(const UnitCmdInfo& cmd) const;
    virtual const char* NFINAL_GetStateString(int iState) const;
    virtual int EventHandler(AI::EventInfo* pInfo);

protected:
    virtual void EnterState();
    virtual void ExitState();
    virtual void UpdateStatePostVision(float dt);

    void SetNewSearchHeading();

public:
    float mInsubValue;
    PblVector3 mSearchPos;

    static PblHash rttiHashUnitHoldAgent;
    static const char rttiNameUnitHoldAgent[];
};

inline bool UnitHoldAgent::IsRtti(unsigned int uRtti) const
{
    if (rttiHashUnitHoldAgent == uRtti)
    {
        return true;
    }
    return UnitAgent::IsRtti(uRtti);
}

inline unsigned int UnitHoldAgent::GetDerivedRtti() const
{
    return rttiHashUnitHoldAgent;
}

inline const char* UnitHoldAgent::GetDerivedRttiName() const
{
    return rttiNameUnitHoldAgent;
}
