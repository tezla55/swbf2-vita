#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include "Navigator.h"

class Obstacle;

class NavigatorPathFollower : public Navigator
{
public:

    enum
    {
        STATE_WAITFORPATH = 2,
        STATE_FOLLOWPATH = 3,
        STATE_FINAL = 4
    };

    static PblHash rttiHashNavigatorPathFollower;
    static const char rttiNameNavigatorPathFollower[];

    NavigatorPathFollower(AILowLevel* pOwner, bool bDoCallbacksOnPts,
                          const Obstacle** ppIgnore, int iIgnoreCnt,
                          bool bRollIntoDest);
    NavigatorPathFollower(AILowLevel* pOwner, bool bDoCallbacksOnPts,
                          const Obstacle** ppIgnore, int iIgnoreCnt,
                          bool bRollIntoDest, AIPath* pPath);
    virtual ~NavigatorPathFollower();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void ReceivePathResult(AIPath* pPath);

protected:
    virtual void EnterState();
    virtual void ExitState();
    virtual void UpdateState(float dt);

public:
    int mIgnoreCnt;
    const Obstacle* mIgnore[2];
    bool mRollIntoDest;
    bool mDoCallbacksOnPts;
};

inline bool NavigatorPathFollower::IsRtti(unsigned int uRtti) const
{
    if (rttiHashNavigatorPathFollower == uRtti)
    {
        return true;
    }
    return Navigator::IsRtti(uRtti);
}

inline unsigned int NavigatorPathFollower::GetDerivedRtti() const
{
    return rttiHashNavigatorPathFollower;
}

inline const char* NavigatorPathFollower::GetDerivedRttiName() const
{
    return rttiNameNavigatorPathFollower;
}
