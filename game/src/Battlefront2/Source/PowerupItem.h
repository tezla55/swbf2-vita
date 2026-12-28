#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "EntityItem.h"

class PowerupItemClass : public EntityItemClass
{
public:
    PowerupItemClass(unsigned int uHash);
    PowerupItemClass(PowerupItemClass* pBase, unsigned int uHash);
    virtual ~PowerupItemClass();

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    float mAddHealth[8];
    float mAddAmmo[8];
    float mAddEnergy[8];
    float mBuffOffenseTimer;
    float mBuffOffenseMult;
    float mBuffDefenseTimer;
    float mBuffDefenseMult;
    float mBuffHealthTimer;
    float mBuffHealthRate;
    float mDebuffDamageTimer;
    float mDebuffDamageRate;
    GameSound mPowerupSound;
    GameSound mAmbientSound;

    static PblHash rttiHashPowerupItemClass;
    static const char rttiNamePowerupItemClass[];
};

#include "GameSound.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"

class PowerupItem : public EntityItem
{
public:
    PowerupItem(PowerupItemClass* pClass, const EntityDesc& desc);
    virtual ~PowerupItem();

    static void* operator new(unsigned int uSize) { return sMemoryPool.Allocate(uSize); }

    static void operator delete(void* pBlock) { sMemoryPool.Free(pBlock); }

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual EntityType GetEntityType() const;
    virtual bool AddToTeamManager() const;
    virtual void WriteObject(NetPktGroup& group, NetObjState* pState);
    virtual void ReadObject(NetPktGroup& group, NetObjState* pState);

    virtual bool CollisionCallback(const CollisionResult* pResult, CollisionObject* pOther,
                                   Restrictor* pRestrictor);

    virtual bool Update(float fDeltaTime);

    GameSoundControllable mAmbientSound;

    static unsigned int GetRtti() { return rttiHashPowerupItem; }

    static MemoryPool sMemoryPool;
    static PblHash rttiHashPowerupItem;
    static const char rttiNamePowerupItem[];
};

inline bool PowerupItemClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashPowerupItemClass == uRtti)
    {
        return true;
    }
    return EntityItemClass::IsRtti(uRtti);
}

inline unsigned int PowerupItemClass::GetDerivedRtti() const
{
    return rttiHashPowerupItemClass;
}

inline const char* PowerupItemClass::GetDerivedRttiName() const
{
    return rttiNamePowerupItemClass;
}

inline bool PowerupItem::IsRtti(unsigned int uRtti) const
{
    if (rttiHashPowerupItem == uRtti)
    {
        return true;
    }
    return EntityItem::rttiHashEntityItem == uRtti || GameObject::IsRtti(uRtti);
}

inline unsigned int PowerupItem::GetDerivedRtti() const
{
    return rttiHashPowerupItem;
}

inline const char* PowerupItem::GetDerivedRttiName() const
{
    return rttiNamePowerupItem;
}
