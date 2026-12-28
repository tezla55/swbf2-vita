#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "EntityBuildingArmed.h"
#include "PebbleFL/Common/PblHashTable.h"

class MemoryPool;

class EntityBuildingArmedDynamicClass : public EntityBuildingArmedClass
{
public:
    EntityBuildingArmedDynamicClass(unsigned int uHash);

    EntityBuildingArmedDynamicClass(EntityBuildingArmedDynamicClass* pBase, unsigned int uHash);

    virtual ~EntityBuildingArmedDynamicClass();

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    static PblHash rttiHashEntityBuildingArmedDynamicClass;
    static const char rttiNameEntityBuildingArmedDynamicClass[];
};

class EntityBuildingArmedDynamic : public EntityBuildingArmed
{
public:

    EntityBuildingArmedDynamic(EntityBuildingArmedDynamicClass* pClass, const EntityDesc& desc);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    virtual EntityType GetEntityType() const;
    virtual void AddSends(void (*pfnSend)(GameObject*, int), int iArg);
    virtual void WriteObject(NetPktGroup& group, NetObjState* pState);
    virtual void ReadObject(NetPktGroup& group, NetObjState* pState);

    static void* operator new(unsigned int uSize);
    static void operator delete(void* pBlock);

    static PblHash rttiHashEntityBuildingArmedDynamic;
    static MemoryPool sMemoryPool;
    static const char rttiNameEntityBuildingArmedDynamic[];
};

inline bool EntityBuildingArmedDynamicClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityBuildingArmedDynamicClass == uRtti)
    {
        return true;
    }
    return EntityBuildingArmedClass::IsRtti(uRtti);
}

inline unsigned int EntityBuildingArmedDynamicClass::GetDerivedRtti() const
{
    return rttiHashEntityBuildingArmedDynamicClass;
}

inline const char* EntityBuildingArmedDynamicClass::GetDerivedRttiName() const
{
    return rttiNameEntityBuildingArmedDynamicClass;
}

inline unsigned int EntityBuildingArmedDynamic::GetDerivedRtti() const
{
    return rttiHashEntityBuildingArmedDynamic;
}

inline const char* EntityBuildingArmedDynamic::GetDerivedRttiName() const
{
    return rttiNameEntityBuildingArmedDynamic;
}

inline bool EntityBuildingArmedDynamic::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityBuildingArmedDynamic == uRtti)
    {
        return true;
    }
    return EntityBuildingArmed::IsRtti(uRtti);
}
