#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "EntityBuilding.h"
#include "Thread.h"

class MountedTurretClass;

class EntityBuildingArmedClass : public EntityBuildingClass
{
public:
    static const int kMaxTurrets = 8;
    EntityBuildingArmedClass(unsigned int uHash);

    EntityBuildingArmedClass(EntityBuildingArmedClass* pBase, unsigned int uHash);

    virtual ~EntityBuildingArmedClass();

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    const MountedTurretClass* GetTurretClass(int iIndex) const;

    MountedTurretClass* mTurretClass[kMaxTurrets];

    static PblHash rttiHashEntityBuildingArmedClass;

    static unsigned int GetRtti() { return rttiHashEntityBuildingArmedClass; }
    static const char rttiNameEntityBuildingArmedClass[];

};

#include "PebbleFL/Common/PblHandle.h"
#include "RedEngineFL/Graphics/RedPose.h"

class Controllable;
class MountedTurret;
class Trackable;
class FLEffectObject;

class EntityBuildingArmed : public EntityBuilding, public Thread
{
public:
    static const int kMaxTurrets = EntityBuildingArmedClass::kMaxTurrets;

    EntityBuildingArmed(EntityBuildingArmedClass* pClass, const EntityDesc& desc);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~EntityBuildingArmed();
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
    virtual void Init();
    virtual const Controllable* GetControllable() const;
    virtual Controllable* GetControllable();
    virtual void ActivatePhysics();
    virtual void DeactivatePhysics();
    virtual GameObjectType GetGameObjectType();
    virtual EntityType GetEntityType() const;
    virtual void AddSends(void (*pfnSend)(GameObject*, int), int iArg);
    virtual void WriteObject(NetPktGroup& group, NetObjState* pState);
    virtual void ReadObject(NetPktGroup& group, NetObjState* pState);
    virtual GameObject* AddToClient();
    virtual Trackable* GetTrackable();
    virtual int GetTurretCount() const;
    virtual const Controllable* GetTurretPtr(int iIndex) const;
    virtual const RedPose* GetPose() const;
    virtual void Render(unsigned char uFlags, float fDist, unsigned int uMask);
    virtual void Kill();
    virtual void Respawn();
    virtual bool Update(float fDeltaTime);

    RedPose mPose;
    MountedTurret* mTurret[kMaxTurrets];
    int mNumTurrets;
    PblHandle<FLEffectObject> mSmokePlume;
    bool mNoAIBoard : 1;

    static PblHash rttiHashEntityBuildingArmed;

    static unsigned int GetRtti() { return rttiHashEntityBuildingArmed; }
    static const char rttiNameEntityBuildingArmed[];
};

inline bool EntityBuildingArmedClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityBuildingArmedClass == uRtti)
    {
        return true;
    }
    return EntityBuildingClass::IsRtti(uRtti);
}

inline unsigned int EntityBuildingArmedClass::GetDerivedRtti() const
{
    return rttiHashEntityBuildingArmedClass;
}

inline const char* EntityBuildingArmedClass::GetDerivedRttiName() const
{
    return rttiNameEntityBuildingArmedClass;
}

inline bool EntityBuildingArmed::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityBuildingArmed == uRtti)
    {
        return true;
    }
    return EntityBuilding::IsRtti(uRtti);
}

inline unsigned int EntityBuildingArmed::GetDerivedRtti() const
{
    return rttiHashEntityBuildingArmed;
}

inline const char* EntityBuildingArmed::GetDerivedRttiName() const
{
    return rttiNameEntityBuildingArmed;
}
