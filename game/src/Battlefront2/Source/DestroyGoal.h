#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include "AIGoal.h"

namespace AI
{

class DestroyGoal : public AIGoal
{
public:
    DestroyGoal(unsigned char uTeam, float fWeight, const GoalTarget& target);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    virtual void Update();

protected:

    virtual void Assign(Character* pChr);

public:
    static PblHash rttiHashDestroyGoal;
    static const char rttiNameDestroyGoal[];

    GoalTarget mTarget;
};

}

inline bool AI::DestroyGoal::IsRtti(unsigned int uRtti) const
{
    if (rttiHashDestroyGoal == uRtti)
    {
        return true;
    }
    return AIGoal::IsRtti(uRtti);
}

inline unsigned int AI::DestroyGoal::GetDerivedRtti() const
{
    return rttiHashDestroyGoal;
}

inline const char* AI::DestroyGoal::GetDerivedRttiName() const
{
    return rttiNameDestroyGoal;
}
