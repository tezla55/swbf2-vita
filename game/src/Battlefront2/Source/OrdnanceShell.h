#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "OrdnanceBullet.h"
#include "PebbleFL/Common/PblHashTable.h"

class OrdnanceShellClass : public OrdnanceBulletClass
{
public:
    virtual ~OrdnanceShellClass();
    OrdnanceShellClass(unsigned int uHash);
    OrdnanceShellClass(OrdnanceShellClass* pBase, unsigned int uHash);

    virtual OrdnanceClass* Derive(unsigned int uHash);
    virtual Ordnance* Build(const OrdnanceDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
    virtual float GetGravity();

    float mGravity;

    static PblHash rttiHashOrdnanceShellClass;
    static const char rttiNameOrdnanceShellClass[];
};

class OrdnanceShell : public OrdnanceBullet
{
public:
    OrdnanceShell(OrdnanceShellClass* pClass, const OrdnanceDesc& desc);
    virtual ~OrdnanceShell();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

protected:
    virtual bool Update(float fDeltaTime);

public:
    float mGravity;

    static PblHash rttiHashOrdnanceShell;
    static const char rttiNameOrdnanceShell[];
};

inline bool OrdnanceShellClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceShellClass == uRtti)
    {
        return true;
    }
    return OrdnanceBulletClass::IsRtti(uRtti);
}

inline unsigned int OrdnanceShellClass::GetDerivedRtti() const
{
    return rttiHashOrdnanceShellClass;
}

inline const char* OrdnanceShellClass::GetDerivedRttiName() const
{
    return rttiNameOrdnanceShellClass;
}

inline bool OrdnanceShell::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceShell == uRtti)
    {
        return true;
    }
    return OrdnanceBullet::IsRtti(uRtti);
}

inline unsigned int OrdnanceShell::GetDerivedRtti() const
{
    return rttiHashOrdnanceShell;
}

inline const char* OrdnanceShell::GetDerivedRttiName() const
{
    return rttiNameOrdnanceShell;
}
