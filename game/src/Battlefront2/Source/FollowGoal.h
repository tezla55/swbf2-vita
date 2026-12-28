#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include "AIGoal.h"

namespace AI
{

class FollowGoal : public AIGoal
{
public:
    FollowGoal(unsigned char uTeam, float fWeight, const GoalTarget& target);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    virtual void Update();

protected:

    virtual void Assign(Character* pChr);

public:
    static PblHash rttiHashFollowGoal;
    static const char rttiNameFollowGoal[];

    GoalTarget mTarget;
};

}

inline bool AI::FollowGoal::IsRtti(unsigned int uRtti) const
{
    if (rttiHashFollowGoal == uRtti)
    {
        return true;
    }
    return AIGoal::IsRtti(uRtti);
}

inline unsigned int AI::FollowGoal::GetDerivedRtti() const
{
    return rttiHashFollowGoal;
}

inline const char* AI::FollowGoal::GetDerivedRttiName() const
{
    return rttiNameFollowGoal;
}
