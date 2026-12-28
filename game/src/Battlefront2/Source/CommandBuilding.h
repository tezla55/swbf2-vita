#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "CommandPost.h"
#include "EntityBuildingAnimated.h"
#include "PebbleFL/Common/PblHashTable.h"

class CommandBuildingClass : public EntityBuildingAnimatedClass, public CommandPostClass
{
public:
    CommandBuildingClass(unsigned int uHash);

    CommandBuildingClass(CommandBuildingClass* pBase, unsigned int uHash);
    virtual ~CommandBuildingClass();

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    static PblHash rttiHashCommandBuildingClass;
    static const char rttiNameCommandBuildingClass[];
};

class CommandBuilding : public EntityBuildingAnimated
{
public:

    CommandBuilding(CommandBuildingClass* pClass, const EntityDesc& desc);

    virtual bool IsRtti(unsigned int uRtti) const;
    unsigned int GetDerivedRtti() const;
    const char* GetDerivedRttiName() const;
    virtual ~CommandBuilding();
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
    virtual void Init();
    virtual void SetTeam(int iTeam);
    virtual void Kill();
    virtual void Respawn();

    EntityType GetEntityType() const;
    virtual void WriteObject(NetPktGroup& group, NetObjState* pState);
    virtual void ReadObject(NetPktGroup& group, NetObjState* pState);
    virtual GameObject* AddToClient();

    static PblHash rttiHashCommandBuilding;
    static const char rttiNameCommandBuilding[];

    CommandBuildingClass* mClass;
    CommandPost* mPost;
};

inline bool CommandBuildingClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashCommandBuildingClass == uRtti)
    {
        return true;
    }
    return EntityBuildingAnimatedClass::IsRtti(uRtti);
}

inline unsigned int CommandBuildingClass::GetDerivedRtti() const
{
    return rttiHashCommandBuildingClass;
}

inline const char* CommandBuildingClass::GetDerivedRttiName() const
{
    return rttiNameCommandBuildingClass;
}

inline unsigned int CommandBuilding::GetDerivedRtti() const
{
    return rttiHashCommandBuilding;
}

inline const char* CommandBuilding::GetDerivedRttiName() const
{
    return rttiNameCommandBuilding;
}

inline bool CommandBuilding::IsRtti(unsigned int uRtti) const
{
    if (rttiHashCommandBuilding == uRtti)
    {
        return true;
    }
    return EntityBuildingAnimated::IsRtti(uRtti);
}
