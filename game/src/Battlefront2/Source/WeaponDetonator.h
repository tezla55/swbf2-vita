#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "WeaponDispenser.h"
#include "PebbleFL/Common/PblHashTable.h"

class WeaponDetonatorClass : public WeaponDispenserClass
{
public:
    virtual ~WeaponDetonatorClass();
    WeaponDetonatorClass(unsigned int uHash);
    WeaponDetonatorClass(WeaponDetonatorClass* pBase, unsigned int uHash);

    virtual WeaponClass* Derive(unsigned int uHash);
    virtual WeaponDispenser* Build(const WeaponDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    unsigned int mPlantedHash;

    static PblHash rttiHashWeaponDetonatorClass;
    static const char rttiNameWeaponDetonatorClass[];
};

class WeaponDetonator : public WeaponDispenser
{
public:
    virtual ~WeaponDetonator();
    WeaponDetonator(const WeaponDetonatorClass* pClass, const WeaponDesc& desc);

    virtual bool Update(float fDeltaTime);
    virtual bool IsRtti(unsigned int uRtti) const;

    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void Write(NetPktGroup& group);
    virtual void Read(NetPktGroup& group);
    virtual unsigned int GetNameHash() const;

    bool HasItemsDispensed() const;

    void NetAttachItem(Entity* pAttach);

    virtual bool CheckCharge() const;
    virtual bool CheckFire() const;

    static unsigned int GetRtti() { return rttiHashWeaponDetonator; }

    static PblHash rttiHashWeaponDetonator;
    static const char rttiNameWeaponDetonator[];
};

inline unsigned int WeaponDetonator::GetDerivedRtti() const
{
    return rttiHashWeaponDetonator;
}

inline const char* WeaponDetonator::GetDerivedRttiName() const
{
    return rttiNameWeaponDetonator;
}

inline bool WeaponDetonatorClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponDetonatorClass == uRtti)
    {
        return true;
    }
    return WeaponDispenserClass::IsRtti(uRtti);
}

inline unsigned int WeaponDetonatorClass::GetDerivedRtti() const
{
    return rttiHashWeaponDetonatorClass;
}

inline const char* WeaponDetonatorClass::GetDerivedRttiName() const
{
    return rttiNameWeaponDetonatorClass;
}

inline bool WeaponDetonator::IsRtti(unsigned int uRtti) const
{
    if (GetRtti() == uRtti)
    {
        return true;
    }
    return WeaponDispenser::IsRtti(uRtti);
}
