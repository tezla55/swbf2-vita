#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "OrdnanceBullet.h"

class OrdnanceFatRayClass : public OrdnanceBulletClass
{
public:
    OrdnanceFatRayClass(unsigned int uHash);
    virtual ~OrdnanceFatRayClass();
    OrdnanceFatRayClass(OrdnanceFatRayClass* pBase, unsigned int uHash);

    virtual OrdnanceClass* Derive(unsigned int uHash);
    virtual Ordnance* Build(const OrdnanceDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    float mMaxDamage;
    float mMinDamage;
    float mDamageDeduction;
    float mMaxPush;
    float mMinPush;
    float mPushDeduction;
    float mRayRadius;

    static PblHash rttiHashOrdnanceFatRayClass;
    static const char rttiNameOrdnanceFatRayClass[];
};

class OrdnanceFatRay : public OrdnanceBullet
{
public:
    OrdnanceFatRay(OrdnanceFatRayClass* pClass, const OrdnanceDesc& desc);
    virtual ~OrdnanceFatRay();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    virtual bool CheckCollision();

    float mDamage;
    float mPush;

    static PblHash rttiHashOrdnanceFatRay;
    static const char rttiNameOrdnanceFatRay[];
};

inline bool OrdnanceFatRay::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceFatRay == uRtti)
    {
        return true;
    }
    return OrdnanceBullet::IsRtti(uRtti);
}

inline unsigned int OrdnanceFatRay::GetDerivedRtti() const
{
    return rttiHashOrdnanceFatRay;
}

inline const char* OrdnanceFatRay::GetDerivedRttiName() const
{
    return rttiNameOrdnanceFatRay;
}

inline bool OrdnanceFatRayClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceFatRayClass == uRtti)
    {
        return true;
    }
    return OrdnanceBulletClass::IsRtti(uRtti);
}

inline unsigned int OrdnanceFatRayClass::GetDerivedRtti() const
{
    return rttiHashOrdnanceFatRayClass;
}

inline const char* OrdnanceFatRayClass::GetDerivedRttiName() const
{
    return rttiNameOrdnanceFatRayClass;
}
