#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include "AIGoal.h"

namespace AI
{

class DeathmatchGoal : public AIGoal
{
public:
    DeathmatchGoal(unsigned char uTeam, float fWeight);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

protected:

    virtual void Assign(Character* pChr);

public:
    static PblHash rttiHashDeathmatchGoal;
    static const char rttiNameDeathmatchGoal[];
};

}

inline bool AI::DeathmatchGoal::IsRtti(unsigned int uRtti) const
{
    if (rttiHashDeathmatchGoal == uRtti)
    {
        return true;
    }
    return AIGoal::IsRtti(uRtti);
}

inline unsigned int AI::DeathmatchGoal::GetDerivedRtti() const
{
    return rttiHashDeathmatchGoal;
}

inline const char* AI::DeathmatchGoal::GetDerivedRttiName() const
{
    return rttiNameDeathmatchGoal;
}
