#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "OrdnanceSticky.h"

class OrdnanceClass;

class OrdnanceBeaconClass : public OrdnanceStickyClass
{
public:
    OrdnanceBeaconClass(unsigned int uHash);
    OrdnanceBeaconClass(OrdnanceBeaconClass* pBase, unsigned int uHash);
    virtual ~OrdnanceBeaconClass();

    virtual OrdnanceClass* Derive(unsigned int uHash);
    virtual Ordnance* Build(const OrdnanceDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    static PblHash rttiHashOrdnanceBeaconClass;
    static const char rttiNameOrdnanceBeaconClass[];

    float mAimAzimuth;
    float mAimElevation;
    float mAimDistance;
    int mSalvoCount;
    float mSalvoDelay;
    float mScatterDistance;
    OrdnanceClass* mOrdnanceClass;
};

class OrdnanceBeacon : public OrdnanceSticky
{
public:
    OrdnanceBeacon(OrdnanceBeaconClass* pClass, const OrdnanceDesc& desc);
    virtual ~OrdnanceBeacon();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual bool Update(float fDeltaTime);

    int mSalvoCount;

    static PblHash rttiHashOrdnanceBeacon;
    static const char rttiNameOrdnanceBeacon[];
};

inline bool OrdnanceBeacon::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceBeacon == uRtti)
    {
        return true;
    }
    return OrdnanceSticky::IsRtti(uRtti);
}

inline unsigned int OrdnanceBeacon::GetDerivedRtti() const
{
    return rttiHashOrdnanceBeacon;
}

inline const char* OrdnanceBeacon::GetDerivedRttiName() const
{
    return rttiNameOrdnanceBeacon;
}

inline bool OrdnanceBeaconClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceBeaconClass == uRtti)
    {
        return true;
    }
    return OrdnanceStickyClass::IsRtti(uRtti);
}

inline unsigned int OrdnanceBeaconClass::GetDerivedRtti() const
{
    return rttiHashOrdnanceBeaconClass;
}

inline const char* OrdnanceBeaconClass::GetDerivedRttiName() const
{
    return rttiNameOrdnanceBeaconClass;
}
