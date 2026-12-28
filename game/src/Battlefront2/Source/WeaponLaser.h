#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "Weapon.h"
#include "PebbleFL/Common/PblHashTable.h"

class WeaponLaserClass : public WeaponClass
{
public:
    WeaponLaserClass(unsigned int uHash);
    WeaponLaserClass(WeaponLaserClass* pBase, unsigned int uHash);
    virtual ~WeaponLaserClass();

    static PblHash rttiHashWeaponLaserClass;
    static const char rttiNameWeaponLaserClass[];

    virtual WeaponClass* Derive(unsigned int uHash);
    virtual Weapon* Build(const WeaponDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    float mShotDelay;
    float mSalvoTime;
};

#include "WeaponCannonInstance.h"

class WeaponLaser : public Weapon
{
public:
    WeaponLaser(const WeaponLaserClass* pClass, const WeaponDesc& desc);
    virtual ~WeaponLaser();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual bool IsBusy() const;
    virtual void Write(NetPktGroup& group);
    virtual void Read(NetPktGroup& group);

protected:
    virtual void EnterFire();
    virtual bool UpdateFire(float fDeltaTime);
    virtual void ExitFire();
    virtual void EnterEmpty();
    virtual bool CheckFire() const;
    virtual bool FireDone() const;

    bool Fire(float fTime);

public:
    static PblHash rttiHashWeaponLaser;
    static const char rttiNameWeaponLaser[];

    float mSalvoTimer;
};

inline bool WeaponLaser::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponLaser == uRtti)
    {
        return true;
    }
    return Weapon::IsRtti(uRtti);
}

inline unsigned int WeaponLaser::GetDerivedRtti() const
{
    return rttiHashWeaponLaser;
}

inline const char* WeaponLaser::GetDerivedRttiName() const
{
    return rttiNameWeaponLaser;
}

inline bool WeaponLaserClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponLaserClass == uRtti)
    {
        return true;
    }
    return WeaponClass::IsRtti(uRtti);
}

inline unsigned int WeaponLaserClass::GetDerivedRtti() const
{
    return rttiHashWeaponLaserClass;
}

inline const char* WeaponLaserClass::GetDerivedRttiName() const
{
    return rttiNameWeaponLaserClass;
}
