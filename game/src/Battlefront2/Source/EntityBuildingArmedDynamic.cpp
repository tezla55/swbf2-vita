#include "EntityBuildingArmedDynamic.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"

PblHash EntityBuildingArmedDynamicClass::rttiHashEntityBuildingArmedDynamicClass("EntityBuildingArmedDynamicClass");

const char EntityBuildingArmedDynamicClass::rttiNameEntityBuildingArmedDynamicClass[] = "EntityBuildingArmedDynamicClass";

EntityBuildingArmedDynamicClass::EntityBuildingArmedDynamicClass(unsigned int uHash)
    : EntityBuildingArmedClass(uHash)
{
}

EntityBuildingArmedDynamicClass::EntityBuildingArmedDynamicClass(EntityBuildingArmedDynamicClass* pBase,
                                                                 unsigned int uHash)
    : EntityBuildingArmedClass(pBase, uHash)
{
}

EntityBuildingArmedDynamicClass::~EntityBuildingArmedDynamicClass()
{
}

EntityClass* EntityBuildingArmedDynamicClass::Derive(unsigned int uHash)
{
    return new EntityBuildingArmedDynamicClass(this, uHash);
}

Entity* EntityBuildingArmedDynamicClass::Build(const EntityDesc& desc)
{
    if (EntityBuildingArmedDynamic::sMemoryPool.mUsed >=
        EntityBuildingArmedDynamic::sMemoryPool.GetCount())
    {
        return 0;
    }

    EntityBuildingArmedDynamic* pBuilding = new EntityBuildingArmedDynamic(this, desc);
    if (pBuilding)
    {
        pBuilding->AddStaticToCollisionManager();
        pBuilding->ActivatePhysics();
    }
    return pBuilding;
}

PblHash EntityBuildingArmedDynamic::rttiHashEntityBuildingArmedDynamic("EntityBuildingArmedDynamic");

const char EntityBuildingArmedDynamic::rttiNameEntityBuildingArmedDynamic[] = "EntityBuildingArmedDynamic";

MemoryPool EntityBuildingArmedDynamic::sMemoryPool("EntityBuildingArmedDynamic", sizeof(EntityBuildingArmedDynamic));

EntityType EntityBuildingArmedDynamic::GetEntityType() const
{
    return ENT_ARMED_DYNAMIC;
}

EntityBuildingArmedDynamic::EntityBuildingArmedDynamic(EntityBuildingArmedDynamicClass* pClass,
                                                       const EntityDesc& desc)
    : EntityBuildingArmed(pClass, desc)
{
}

inline void* EntityBuildingArmedDynamic::operator new(unsigned int uSize)
{
    return sMemoryPool.Allocate(uSize);
}

void EntityBuildingArmedDynamic::operator delete(void* pBlock)
{
    sMemoryPool.Free(pBlock);
}
