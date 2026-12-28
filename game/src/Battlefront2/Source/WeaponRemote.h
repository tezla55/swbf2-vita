#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "WeaponDispenser.h"
#include "PebbleFL/Common/PblHashTable.h"

class WeaponRemoteClass : public WeaponDispenserClass
{
public:
    WeaponRemoteClass(unsigned int uHash);

    WeaponRemoteClass(WeaponRemoteClass* pBase, unsigned int uHash);

    virtual ~WeaponRemoteClass();

    static PblHash rttiHashWeaponRemoteClass;
    static const char rttiNameWeaponRemoteClass[];

    virtual WeaponDispenserClass* Derive(unsigned int uHash);
    virtual WeaponDispenser* Build(const WeaponDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    bool mSwitchImmediately;
    bool mAllowDestruct;
};

class WeaponRemote : public WeaponDispenser
{
public:
    WeaponRemote(const WeaponRemoteClass* pClass, const WeaponDesc& desc);

    virtual bool Update(float fDeltaTime);
    virtual bool IsRtti(unsigned int uRtti) const;

    virtual ~WeaponRemote();
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual bool IsBusy() const;
    virtual void Write(NetPktGroup& group);
    virtual void Read(NetPktGroup& group);

protected:

    virtual bool CheckCharge() const;
    virtual bool CheckFire() const;
    virtual bool FireDone() const;
    virtual Entity* Fire();

public:

    static PblHash rttiHashWeaponRemote;
    static const char rttiNameWeaponRemote[];

    PblHandle<GameObject> mItem;
};

inline bool WeaponRemoteClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponRemoteClass == uRtti)
    {
        return true;
    }
    return WeaponDispenserClass::IsRtti(uRtti);
}

inline unsigned int WeaponRemoteClass::GetDerivedRtti() const
{
    return rttiHashWeaponRemoteClass;
}

inline const char* WeaponRemoteClass::GetDerivedRttiName() const
{
    return rttiNameWeaponRemoteClass;
}

inline bool WeaponRemote::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponRemote == uRtti)
    {
        return true;
    }
    return WeaponDispenser::IsRtti(uRtti);
}

inline unsigned int WeaponRemote::GetDerivedRtti() const
{
    return rttiHashWeaponRemote;
}

inline const char* WeaponRemote::GetDerivedRttiName() const
{
    return "WeaponRemote";
}
