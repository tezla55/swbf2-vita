#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "Entity.h"
#include "PebbleFL/Common/PblHashTable.h"

class FLEffectClass;

class EntityEffectClass : public EntityClass
{
public:
    EntityEffectClass(unsigned int uHash);

    virtual ~EntityEffectClass();
    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    static PblHash rttiHashEntityEffectClass;
    static const char rttiNameEntityEffectClass[];

    FLEffectClass* mEffectClass;
};

inline bool EntityEffectClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityEffectClass == uRtti)
    {
        return true;
    }
    return EntityClass::IsRtti(uRtti);
}

inline unsigned int EntityEffectClass::GetDerivedRtti() const
{
    return rttiHashEntityEffectClass;
}

inline const char* EntityEffectClass::GetDerivedRttiName() const
{
    return rttiNameEntityEffectClass;
}
