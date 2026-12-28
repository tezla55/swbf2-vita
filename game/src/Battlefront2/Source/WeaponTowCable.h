#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "GameSound.h"
#include "WeaponCannon.h"
#include "WeaponCannonInstance.h"
#include "PebbleFL/Common/PblHashTable.h"

class WeaponTowCableClass;

class WeaponTowCable : public WeaponCannon
{
public:
    WeaponTowCable(const WeaponTowCableClass* pClass, const WeaponDesc& desc);
    virtual ~WeaponTowCable();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void Write(NetPktGroup& group);
    virtual void Read(NetPktGroup& group);

protected:
    virtual bool CheckFire() const;

public:
    virtual void SetOrdnance(Ordnance* pOrdnance);
    virtual Ordnance* CreateOrdnance(OrdnanceDesc& desc);

    bool HasOrdnance() const;
    void KillMyCable();

    static PblHash rttiHashWeaponTowCable;
    static const char rttiNameWeaponTowCable[];

    Ordnance* mMyCable;
    bool mCableOut;
};

class WeaponTowCableClass : public WeaponCannonClass
{
public:
    WeaponTowCableClass(unsigned int uHash);

    WeaponTowCableClass(WeaponTowCableClass* pBase, unsigned int uHash);
    virtual ~WeaponTowCableClass();

    static PblHash rttiHashWeaponTowCableClass;
    static const char rttiNameWeaponTowCableClass[];

    static unsigned int GetRtti() { return rttiHashWeaponTowCableClass; }

    virtual WeaponClass* Derive(unsigned int uHash);

    virtual WeaponTowCable* Build(const WeaponDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    GameSound mWhir;
    GameSound mDetatch;
};

inline bool WeaponTowCableClass::IsRtti(unsigned int uRtti) const
{
    if (GetRtti() == uRtti)
    {
        return true;
    }
    return WeaponCannonClass::IsRtti(uRtti);
}

inline unsigned int WeaponTowCableClass::GetDerivedRtti() const
{
    return rttiHashWeaponTowCableClass;
}

inline const char* WeaponTowCableClass::GetDerivedRttiName() const
{
    return rttiNameWeaponTowCableClass;
}

inline bool WeaponTowCable::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponTowCable == uRtti)
    {
        return true;
    }
    return WeaponCannon::IsRtti(uRtti);
}

inline unsigned int WeaponTowCable::GetDerivedRtti() const
{
    return rttiHashWeaponTowCable;
}

inline const char* WeaponTowCable::GetDerivedRttiName() const
{
    return rttiNameWeaponTowCable;
}
