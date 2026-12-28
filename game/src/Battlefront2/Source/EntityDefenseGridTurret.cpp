#include "EntityDefenseGridTurret.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "CollisionManager.h"
#include "NetGame.h"

#include <stdio.h>

PblHash EntityDefenseGridTurretClass::rttiHashEntityDefenseGridTurretClass("EntityDefenseGridTurretClass");

const char EntityDefenseGridTurretClass::rttiNameEntityDefenseGridTurretClass[] = "EntityDefenseGridTurretClass";

PblHash EntityDefenseGridTurret::rttiHashEntityDefenseGridTurret("EntityDefenseGridTurret");

const char EntityDefenseGridTurret::rttiNameEntityDefenseGridTurret[] = "EntityDefenseGridTurret";

MemoryPool EntityDefenseGridTurret::sMemoryPool("EntityDefenseGridTurret", sizeof(EntityDefenseGridTurret));

inline void* EntityDefenseGridTurret::operator new(unsigned int uSize)
{
    return sMemoryPool.Allocate(uSize);
}

void EntityDefenseGridTurret::operator delete(void* pBlock)
{
    sMemoryPool.Free(pBlock);
}

EntityDefenseGridTurret::EntityDefenseGridTurret(EntityDefenseGridTurretClass* pClass,
                                                   const EntityDesc& desc)
    : EntityBuildingArmedDynamic(pClass, desc)
{
    mClass = pClass;
    mRespawnTimer = pClass->mRespawnTime;
}

bool EntityDefenseGridTurret::Update(float fDeltaTime)
{
    const bool bClient = (netInShell ? netEnabled : netEnabledNext) &&
                         netEnabledNext && netClientActive;
    if (!bClient)
    {
        if (!IsAlive())
        {
            mRespawnTimer -= fDeltaTime;
            if (mRespawnTimer < 0.0f)
            {
                mRespawnTimer = mClass->mRespawnTime;
                Respawn();
            }
        }
        if (mMatrix.m[3][1] < -500.0f)
        {
            Kill();
            Deactivate();
        }
    }
    return true;
}

Entity* EntityDefenseGridTurretClass::Build(const EntityDesc& desc)
{
    if (EntityDefenseGridTurret::sMemoryPool.mUsed >= EntityDefenseGridTurret::sMemoryPool.mCount)
    {
        return 0;
    }
    EntityDefenseGridTurret* pTurret = new EntityDefenseGridTurret(this, desc);
    if (pTurret)
    {
        pTurret->AddStaticToCollisionManager();
        pTurret->ActivatePhysics();
    }
    return pTurret;
}

EntityDefenseGridTurretClass::EntityDefenseGridTurretClass(unsigned int uHash)
    : EntityBuildingArmedDynamicClass(uHash)
{
    mRespawnTime = 30.0f;
}

EntityDefenseGridTurretClass::EntityDefenseGridTurretClass(EntityDefenseGridTurretClass* pBase,
                                                           unsigned int uHash)
    : EntityBuildingArmedDynamicClass(pBase, uHash)
{
    mRespawnTime = 30.0f;
}

EntityDefenseGridTurretClass::~EntityDefenseGridTurretClass()
{
}

EntityClass* EntityDefenseGridTurretClass::Derive(unsigned int uHash)
{
    return new EntityDefenseGridTurretClass(this, uHash);
}

void EntityDefenseGridTurretClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty != 0xBD94B44E  )
    {
        EntityBuildingArmedDynamicClass::SetProperty(uProperty, pszValue);
        return;
    }
    sscanf(pszValue, "%f", &mRespawnTime);
}
