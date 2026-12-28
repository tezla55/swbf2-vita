#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "EntityBuildingAnimated.h"

class MountedTurretClass;

class EntityBuildingAnimatedArmedClass : public EntityBuildingAnimatedClass
{
public:
    static const int kMaxTurrets = 8;
    EntityBuildingAnimatedArmedClass(unsigned int uHash);

    EntityBuildingAnimatedArmedClass(EntityBuildingAnimatedArmedClass* pBase, unsigned int uHash);

    virtual ~EntityBuildingAnimatedArmedClass();

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    static PblHash rttiHashEntityBuildingAnimatedArmedClass;
    static const char rttiNameEntityBuildingAnimatedArmedClass[];

    MountedTurretClass* mTurretClass[kMaxTurrets];
};

class Controllable;
class MountedTurret;
class Trackable;

class EntityBuildingAnimatedArmed : public EntityBuildingAnimated
{
public:
    static const int kMaxTurrets = EntityBuildingAnimatedArmedClass::kMaxTurrets;
    EntityBuildingAnimatedArmed(EntityBuildingAnimatedArmedClass* pClass, const EntityDesc& desc);
    virtual ~EntityBuildingAnimatedArmed();
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual void Init();
    virtual void ActivatePhysics();
    virtual void DeactivatePhysics();
    virtual bool Update(float fDeltaTime);
    virtual void Kill();
    virtual void Respawn();
    virtual void Render(unsigned char uFlags, float fDist, unsigned int uMask);
    unsigned int GetDerivedRtti() const;
    const char* GetDerivedRttiName() const;

    GameObjectType GetGameObjectType();
    EntityType GetEntityType() const;
    virtual Trackable* GetTrackable();
    virtual int GetTurretCount() const;
    virtual void AddSends(void (*pfnSend)(GameObject*, int), int iArg);
    virtual void WriteObject(NetPktGroup& group, NetObjState* pState);
    virtual void ReadObject(NetPktGroup& group, NetObjState* pState);
    virtual GameObject* AddToClient();
    virtual const Controllable* GetTurretPtr(int iIndex) const;

    static unsigned int GetRtti();

    static PblHash rttiHashEntityBuildingAnimatedArmed;
    static const char rttiNameEntityBuildingAnimatedArmed[];

    MountedTurret* mTurret[kMaxTurrets];
    int mNumTurrets;

    char mTailPadding[0xc];
};

inline bool EntityBuildingAnimatedArmedClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityBuildingAnimatedArmedClass == uRtti)
    {
        return true;
    }
    return EntityBuildingAnimatedClass::IsRtti(uRtti);
}

inline unsigned int EntityBuildingAnimatedArmedClass::GetDerivedRtti() const
{
    return rttiHashEntityBuildingAnimatedArmedClass;
}

inline const char* EntityBuildingAnimatedArmedClass::GetDerivedRttiName() const
{
    return rttiNameEntityBuildingAnimatedArmedClass;
}

inline bool EntityBuildingAnimatedArmed::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityBuildingAnimatedArmed == uRtti)
    {
        return true;
    }
    return EntityBuildingAnimated::IsRtti(uRtti);
}

inline unsigned int EntityBuildingAnimatedArmed::GetDerivedRtti() const
{
    return rttiHashEntityBuildingAnimatedArmed;
}

inline const char* EntityBuildingAnimatedArmed::GetDerivedRttiName() const
{
    return rttiNameEntityBuildingAnimatedArmed;
}
