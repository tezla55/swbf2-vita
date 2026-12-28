#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "CommandPost.h"
#include "EntityBuildingAnimatedArmed.h"

class CommandBuildingAnimatedArmedClass : public EntityBuildingAnimatedArmedClass,
                                          public CommandPostClass
{
public:
    CommandBuildingAnimatedArmedClass(unsigned int uHash);

    CommandBuildingAnimatedArmedClass(CommandBuildingAnimatedArmedClass* pBase, unsigned int uHash);

    virtual ~CommandBuildingAnimatedArmedClass();

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    static PblHash rttiHashCommandBuildingAnimatedArmedClass;
    static const char rttiNameCommandBuildingAnimatedArmedClass[];
};

class CommandBuildingAnimatedArmed : public EntityBuildingAnimatedArmed
{
public:

    CommandBuildingAnimatedArmed(CommandBuildingAnimatedArmedClass* pClass, const EntityDesc& desc);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~CommandBuildingAnimatedArmed();
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
    virtual void Init();
    virtual void SetTeam(int iTeam);
    virtual EntityType GetEntityType() const;
    virtual void Kill();
    virtual void Respawn();
    virtual void WriteObject(NetPktGroup& group, NetObjState* pState);
    virtual void ReadObject(NetPktGroup& group, NetObjState* pState);
    virtual GameObject* AddToClient();

    static PblHash rttiHashCommandBuildingAnimatedArmed;
    static const char rttiNameCommandBuildingAnimatedArmed[];

    CommandBuildingAnimatedArmedClass* mClass;
    CommandPost* mPost;
};

inline bool CommandBuildingAnimatedArmed::IsRtti(unsigned int uRtti) const
{
    if (rttiHashCommandBuildingAnimatedArmed == uRtti)
    {
        return true;
    }
    return EntityBuildingAnimatedArmed::IsRtti(uRtti);
}

inline unsigned int CommandBuildingAnimatedArmed::GetDerivedRtti() const
{
    return rttiHashCommandBuildingAnimatedArmed;
}

inline const char* CommandBuildingAnimatedArmed::GetDerivedRttiName() const
{
    return rttiNameCommandBuildingAnimatedArmed;
}

inline bool CommandBuildingAnimatedArmedClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashCommandBuildingAnimatedArmedClass == uRtti)
    {
        return true;
    }
    return EntityBuildingAnimatedArmedClass::IsRtti(uRtti);
}

inline unsigned int CommandBuildingAnimatedArmedClass::GetDerivedRtti() const
{
    return rttiHashCommandBuildingAnimatedArmedClass;
}

inline const char* CommandBuildingAnimatedArmedClass::GetDerivedRttiName() const
{
    return rttiNameCommandBuildingAnimatedArmedClass;
}
