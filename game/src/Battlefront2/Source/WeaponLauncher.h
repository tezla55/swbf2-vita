#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "WeaponCannon.h"
#include "WeaponCannonInstance.h"
#include "PebbleFL/Common/PblHashTable.h"

#include "PebbleFL/Common/PblHandle.h"

class GameObject;
class WeaponLauncherClass;

class WeaponLauncher : public WeaponCannon
{
public:
    WeaponLauncher(const WeaponLauncherClass* pClass, const WeaponDesc& desc);

    virtual ~WeaponLauncher();
    bool IsRtti(unsigned int uRtti) const;
    unsigned int GetDerivedRtti() const;
    const char* GetDerivedRttiName() const;
    bool IsLocked() const;
    const GameObject* GetLocked() const;
    int GetLockedTargetBodyId() const;
    void Write(NetPktGroup& group);
    void Read(NetPktGroup& group);

protected:
    void EnterIdle();
    void ExitFire();
    void EnterCharge();
    bool UpdateCharge(float fDeltaTime);
    void ExitCharge();
    void EnterEmpty();
    bool CheckCharge() const;
    bool CheckFire() const;

    void SetupTarget(const GameObject** ppTarget, int* pBodyId) const;

public:

    static PblHash rttiHashWeaponLauncher;
    static const char rttiNameWeaponLauncher[];

    PblHandle<const GameObject> mCurTarget;
    int mCurTargetBodyID;
    bool mLocked;
    float mTrackingSoundInterval;
    float mTrackingSoundTimer;

    char mUnmodeledTail[8];
};

class WeaponLauncherClass : public WeaponCannonClass
{
public:
    WeaponLauncherClass(unsigned int uHash);
    WeaponLauncherClass(WeaponLauncherClass* pBase, unsigned int uHash);
    virtual ~WeaponLauncherClass();

    static PblHash rttiHashWeaponLauncherClass;
    static const char rttiNameWeaponLauncherClass[];

    virtual WeaponClass* Derive(unsigned int uHash);

    virtual WeaponLauncher* Build(const WeaponDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    float mLockTime;
    bool mClearLockOnFire;
    bool mHasTrackingAmmo;
};

inline bool WeaponLauncherClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponLauncherClass == uRtti)
    {
        return true;
    }
    return WeaponCannonClass::IsRtti(uRtti);
}

inline unsigned int WeaponLauncherClass::GetDerivedRtti() const
{
    return rttiHashWeaponLauncherClass;
}

inline const char* WeaponLauncherClass::GetDerivedRttiName() const
{
    return rttiNameWeaponLauncherClass;
}

inline bool WeaponLauncher::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponLauncher == uRtti)
    {
        return true;
    }
    return reinterpret_cast<const Weapon*>(this)->Weapon::IsRtti(uRtti);
}

inline unsigned int WeaponLauncher::GetDerivedRtti() const
{
    return rttiHashWeaponLauncher;
}

inline const char* WeaponLauncher::GetDerivedRttiName() const
{
    return rttiNameWeaponLauncher;
}
