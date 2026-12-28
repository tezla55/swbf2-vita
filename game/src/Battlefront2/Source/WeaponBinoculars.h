#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include "Weapon.h"
#include "PebbleFL/Common/PblHashTable.h"

class WeaponBinocularsClass : public WeaponClass
{
public:
    WeaponBinocularsClass(unsigned int uHash);
    WeaponBinocularsClass(WeaponBinocularsClass* pBase, unsigned int uHash);
    virtual ~WeaponBinocularsClass();

    static PblHash rttiHashWeaponBinocularsClass;
    static const char rttiNameWeaponBinocularsClass[];

    virtual WeaponClass* Derive(unsigned int uHash);
    virtual Weapon* Build(const WeaponDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
};

#include "WeaponCannonInstance.h"

class WeaponBinoculars : public Weapon
{
public:
    WeaponBinoculars(const WeaponBinocularsClass* pClass, const WeaponDesc& desc);
    virtual ~WeaponBinoculars();
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    static PblHash rttiHashWeaponBinoculars;
    static const char rttiNameWeaponBinoculars[];
};

inline bool WeaponBinoculars::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponBinoculars == uRtti)
    {
        return true;
    }
    return Weapon::IsRtti(uRtti);
}

inline unsigned int WeaponBinoculars::GetDerivedRtti() const
{
    return rttiHashWeaponBinoculars;
}

inline const char* WeaponBinoculars::GetDerivedRttiName() const
{
    return rttiNameWeaponBinoculars;
}

inline bool WeaponBinocularsClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponBinocularsClass == uRtti)
    {
        return true;
    }
    return WeaponClass::IsRtti(uRtti);
}

inline unsigned int WeaponBinocularsClass::GetDerivedRtti() const
{
    return rttiHashWeaponBinocularsClass;
}

inline const char* WeaponBinocularsClass::GetDerivedRttiName() const
{
    return rttiNameWeaponBinocularsClass;
}
