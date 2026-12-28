#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "CommandPost.h"
#include "EntityBuildingArmed.h"
#include "PebbleFL/Common/PblHashTable.h"

class CommandBuildingArmedClass : public EntityBuildingArmedClass, public CommandPostClass
{
public:
    CommandBuildingArmedClass(unsigned int uHash);

    CommandBuildingArmedClass(CommandBuildingArmedClass* pBase, unsigned int uHash);

    virtual ~CommandBuildingArmedClass();

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    static PblHash rttiHashCommandBuildingArmedClass;
    static const char rttiNameCommandBuildingArmedClass[];
};

class CommandBuildingArmed : public EntityBuildingArmed
{
public:

    CommandBuildingArmed(CommandBuildingArmedClass* pClass, const EntityDesc& desc);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~CommandBuildingArmed();
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
    virtual void Init();
    virtual void SetTeam(int iTeam);
    virtual EntityType GetEntityType() const;
    virtual void Kill();
    virtual void Respawn();
    virtual void WriteObject(NetPktGroup& group, NetObjState* pState);
    virtual void ReadObject(NetPktGroup& group, NetObjState* pState);
    virtual GameObject* AddToClient();

    static PblHash rttiHashCommandBuildingArmed;
    static const char rttiNameCommandBuildingArmed[];

    CommandBuildingArmedClass* mClass;
    CommandPost* mPost;
};

inline bool CommandBuildingArmed::IsRtti(unsigned int uRtti) const
{
    if (rttiHashCommandBuildingArmed == uRtti)
    {
        return true;
    }
    return EntityBuildingArmed::IsRtti(uRtti);
}

inline unsigned int CommandBuildingArmed::GetDerivedRtti() const
{
    return rttiHashCommandBuildingArmed;
}

inline const char* CommandBuildingArmed::GetDerivedRttiName() const
{
    return rttiNameCommandBuildingArmed;
}

inline bool CommandBuildingArmedClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashCommandBuildingArmedClass == uRtti)
    {
        return true;
    }
    return EntityBuildingArmedClass::IsRtti(uRtti);
}

inline unsigned int CommandBuildingArmedClass::GetDerivedRtti() const
{
    return rttiHashCommandBuildingArmedClass;
}

inline const char* CommandBuildingArmedClass::GetDerivedRttiName() const
{
    return rttiNameCommandBuildingArmedClass;
}
