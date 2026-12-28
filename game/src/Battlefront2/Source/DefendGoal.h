#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include "AIGoal.h"

namespace AI
{

class DefendGoal : public AIGoal
{
public:
    DefendGoal(unsigned char uTeam, float fWeight, const GoalTarget& target);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

protected:

    virtual void Assign(Character* pChr);

public:
    static PblHash rttiHashDefendGoal;
    static const char rttiNameDefendGoal[];

    GoalTarget mTarget;
};

}

inline bool AI::DefendGoal::IsRtti(unsigned int uRtti) const
{
    if (rttiHashDefendGoal == uRtti)
    {
        return true;
    }
    return AIGoal::IsRtti(uRtti);
}

inline unsigned int AI::DefendGoal::GetDerivedRtti() const
{
    return rttiHashDefendGoal;
}

inline const char* AI::DefendGoal::GetDerivedRttiName() const
{
    return rttiNameDefendGoal;
}
