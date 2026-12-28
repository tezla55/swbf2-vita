#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "OrdnanceBullet.h"

class OrdnanceMissileClass : public OrdnanceBulletClass
{
public:
    OrdnanceMissileClass(unsigned int uHash);
    virtual ~OrdnanceMissileClass();
    OrdnanceMissileClass(OrdnanceMissileClass* pBase, unsigned int uHash);

    virtual OrdnanceClass* Derive(unsigned int uHash);
    virtual Ordnance* Build(const OrdnanceDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
    virtual float GetVelocity();

    static PblHash rttiHashOrdnanceMissileClass;
    static const char rttiNameOrdnanceMissileClass[];

    float mScaleRate;
    float mTurnRate;
    float mWaverRate;
    float mWaverTurn;
    GameSound mLockedOnSound;
    float mMinSpeed;
    float mAcceleration;
};

class GameObject;

class OrdnanceMissile : public OrdnanceBullet
{
public:
    OrdnanceMissile(OrdnanceMissileClass* pClass, const OrdnanceDesc& desc);
    virtual ~OrdnanceMissile();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

protected:
    virtual bool Update(float fDeltaTime);

public:
    PblVector3 mTargetDir;
    PblHandle<GameObject const> mTarget;
    int mBodyID;
    float mScale;
    float mWaverPitch;
    float mWaverYaw;
    GameSoundControllable mLockedOnSoundCtrl;
    PblVector3 mVelocityDir;
    float mGoalSpeed;
    float mSpeed;

    static PblHash rttiHashOrdnanceMissile;
    static const char rttiNameOrdnanceMissile[];
};

inline bool OrdnanceMissile::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceMissile == uRtti)
    {
        return true;
    }
    return OrdnanceBullet::IsRtti(uRtti);
}

inline unsigned int OrdnanceMissile::GetDerivedRtti() const
{
    return rttiHashOrdnanceMissile;
}

inline const char* OrdnanceMissile::GetDerivedRttiName() const
{
    return rttiNameOrdnanceMissile;
}

inline bool OrdnanceMissileClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceMissileClass == uRtti)
    {
        return true;
    }
    return OrdnanceBulletClass::IsRtti(uRtti);
}

inline unsigned int OrdnanceMissileClass::GetDerivedRtti() const
{
    return rttiHashOrdnanceMissileClass;
}

inline const char* OrdnanceMissileClass::GetDerivedRttiName() const
{
    return rttiNameOrdnanceMissileClass;
}
