#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "AIGoal.h"
#include "PebbleFL/Common/PblHandle.h"
#include "PebbleFL/Common/PblVector.h"

class GameObject;

namespace AI
{

class CTFGoal : public AIGoal
{
public:

    CTFGoal(unsigned char uTeam, float fWeight, const GoalTarget& target);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    virtual void Update();

protected:

    virtual void Assign(Character* pChr);

public:
    static PblHash rttiHashCTFGoal;
    static const char rttiNameCTFGoal[];

    PblHandle<const GameObject> mFlag;
    PblVector3 mCapturePos;
};

}

inline bool AI::CTFGoal::IsRtti(unsigned int uRtti) const
{
    if (rttiHashCTFGoal == uRtti)
    {
        return true;
    }
    return AIGoal::IsRtti(uRtti);
}

inline unsigned int AI::CTFGoal::GetDerivedRtti() const
{
    return rttiHashCTFGoal;
}

inline const char* AI::CTFGoal::GetDerivedRttiName() const
{
    return rttiNameCTFGoal;
}
