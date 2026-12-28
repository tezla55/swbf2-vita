#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "OrdnanceSticky.h"

class OrdnanceHaywireClass : public OrdnanceStickyClass
{
public:
    virtual ~OrdnanceHaywireClass();
    OrdnanceHaywireClass(unsigned int uHash);
    OrdnanceHaywireClass(OrdnanceHaywireClass* pBase, unsigned int uHash);

    virtual OrdnanceClass* Derive(unsigned int uHash);
    virtual Ordnance* Build(const OrdnanceDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    float mDisableTime;

    static PblHash rttiHashOrdnanceHaywireClass;
    static const char rttiNameOrdnanceHaywireClass[];
};

class OrdnanceHaywire : public OrdnanceSticky
{
public:
    OrdnanceHaywire(OrdnanceHaywireClass* pClass, const OrdnanceDesc& desc);
    virtual ~OrdnanceHaywire();
    virtual bool Update(float fDeltaTime);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    static PblHash rttiHashOrdnanceHaywire;
    static const char rttiNameOrdnanceHaywire[];
};

inline bool OrdnanceHaywire::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceHaywire == uRtti)
    {
        return true;
    }
    return OrdnanceSticky::IsRtti(uRtti);
}

inline unsigned int OrdnanceHaywire::GetDerivedRtti() const
{
    return rttiHashOrdnanceHaywire;
}

inline const char* OrdnanceHaywire::GetDerivedRttiName() const
{
    return rttiNameOrdnanceHaywire;
}

inline bool OrdnanceHaywireClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceHaywireClass == uRtti)
    {
        return true;
    }
    return OrdnanceStickyClass::IsRtti(uRtti);
}

inline unsigned int OrdnanceHaywireClass::GetDerivedRtti() const
{
    return rttiHashOrdnanceHaywireClass;
}

inline const char* OrdnanceHaywireClass::GetDerivedRttiName() const
{
    return rttiNameOrdnanceHaywireClass;
}
