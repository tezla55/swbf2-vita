#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "AIGoal.h"
#include "PebbleFL/Common/PblHandle.h"

class GameObject;

namespace AI
{

struct GoalTarget;

class CTFGoalD : public AIGoal
{
public:

    CTFGoalD(unsigned char uTeam, float fWeight, const GoalTarget& target);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

protected:

    virtual void Assign(Character* pChr);

public:
    static PblHash rttiHashCTFGoalD;
    static const char rttiNameCTFGoalD[];

    PblHandle<const GameObject> mFlag;
};

}

inline bool AI::CTFGoalD::IsRtti(unsigned int uRtti) const
{
    if (rttiHashCTFGoalD == uRtti)
    {
        return true;
    }
    return AIGoal::IsRtti(uRtti);
}

inline unsigned int AI::CTFGoalD::GetDerivedRtti() const
{
    return rttiHashCTFGoalD;
}

inline const char* AI::CTFGoalD::GetDerivedRttiName() const
{
    return rttiNameCTFGoalD;
}
