#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "OrbitalStrike.h"
#include "Weapon.h"
#include "WeaponCannonInstance.h"
#include "PebbleFL/Common/PblHashTable.h"

class ExplosionClass;

class WeaponDestructClass : public WeaponClass, public OrbitalStrikeClass
{
public:
    WeaponDestructClass(unsigned int uHash);

    WeaponDestructClass(WeaponDestructClass* pBase, unsigned int uHash);
    virtual ~WeaponDestructClass();

    static PblHash rttiHashWeaponDestructClass;
    static const char rttiNameWeaponDestructClass[];

    virtual WeaponClass* Derive(unsigned int uHash);
    virtual Weapon* Build(const WeaponDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    float mMaxPressedTime;
    ExplosionClass* mExplosionClass;
};

class WeaponDestruct : public Weapon
{
public:
    WeaponDestruct(const WeaponDestructClass* pClass, const WeaponDesc& desc);
    virtual ~WeaponDestruct();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual bool IsBusy() const;

protected:
    virtual void EnterFire();
    virtual void ExitFire();
    virtual void EnterCharge();
    virtual bool UpdateCharge(float fDeltaTime);
    virtual bool CheckCharge() const;
    virtual bool CheckFire() const;
    virtual bool FireDone() const;

public:
    static PblHash rttiHashWeaponDestruct;
    static const char rttiNameWeaponDestruct[];

    PblHandle<OrbitalStrike> mStrike;
};

inline bool WeaponDestruct::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponDestruct == uRtti)
    {
        return true;
    }
    return Weapon::IsRtti(uRtti);
}

inline unsigned int WeaponDestruct::GetDerivedRtti() const
{
    return rttiHashWeaponDestruct;
}

inline const char* WeaponDestruct::GetDerivedRttiName() const
{
    return rttiNameWeaponDestruct;
}

inline bool WeaponDestructClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponDestructClass == uRtti)
    {
        return true;
    }
    return WeaponClass::IsRtti(uRtti);
}

inline unsigned int WeaponDestructClass::GetDerivedRtti() const
{
    return rttiHashWeaponDestructClass;
}

inline const char* WeaponDestructClass::GetDerivedRttiName() const
{
    return rttiNameWeaponDestructClass;
}
