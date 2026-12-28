#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "EntityBuildingArmedDynamic.h"

class EntityDefenseGridTurretClass : public EntityBuildingArmedDynamicClass
{
public:
    EntityDefenseGridTurretClass(unsigned int uHash);

    EntityDefenseGridTurretClass(EntityDefenseGridTurretClass* pBase, unsigned int uHash);

    virtual ~EntityDefenseGridTurretClass();

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    float mRespawnTime;

    static PblHash rttiHashEntityDefenseGridTurretClass;

    static unsigned int GetRtti() { return rttiHashEntityDefenseGridTurretClass; }
    static const char rttiNameEntityDefenseGridTurretClass[];
};

class MemoryPool;

class EntityDefenseGridTurret : public EntityBuildingArmedDynamic
{
public:

    EntityDefenseGridTurret(EntityDefenseGridTurretClass* pClass, const EntityDesc& desc);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual bool Update(float fDeltaTime);

    static void* operator new(unsigned int uSize);
    static void operator delete(void* pBlock);

    static MemoryPool sMemoryPool;
    static PblHash rttiHashEntityDefenseGridTurret;
    static const char rttiNameEntityDefenseGridTurret[];

    EntityDefenseGridTurretClass* mClass;
    float mRespawnTimer;
};

inline bool EntityDefenseGridTurret::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityDefenseGridTurret == uRtti)
    {
        return true;
    }
    return EntityBuildingArmedDynamic::IsRtti(uRtti);
}

inline unsigned int EntityDefenseGridTurret::GetDerivedRtti() const
{
    return rttiHashEntityDefenseGridTurret;
}

inline const char* EntityDefenseGridTurret::GetDerivedRttiName() const
{
    return rttiNameEntityDefenseGridTurret;
}

inline bool EntityDefenseGridTurretClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityDefenseGridTurretClass == uRtti)
    {
        return true;
    }
    return EntityBuildingArmedDynamicClass::IsRtti(uRtti);
}

inline unsigned int EntityDefenseGridTurretClass::GetDerivedRtti() const
{
    return rttiHashEntityDefenseGridTurretClass;
}

inline const char* EntityDefenseGridTurretClass::GetDerivedRttiName() const
{
    return rttiNameEntityDefenseGridTurretClass;
}
