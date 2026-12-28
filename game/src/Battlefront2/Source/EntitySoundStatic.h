#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "EntitySound.h"
#include "GameSound.h"
#include "Thread.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "PebbleFL/Common/PblHashTable.h"

class EntitySoundStaticClass : public EntitySoundClass
{
public:
    EntitySoundStaticClass(unsigned int uHash);
    EntitySoundStaticClass(EntitySoundStaticClass* pBase, unsigned int uHash);
    virtual ~EntitySoundStaticClass();

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    static PblHash rttiHashEntitySoundStaticClass;
    static const char rttiNameEntitySoundStaticClass[];
};

class EntitySoundStatic : public EntitySound, public Thread
{
public:
    EntitySoundStatic(EntitySoundStaticClass* pClass, const EntityDesc& desc);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~EntitySoundStatic();
    virtual void Play();
    virtual bool Update(float fDeltaTime);

    static void* operator new(unsigned int uSize);

    static void operator delete(void* pBlock) { sMemoryPool.Free(pBlock); }

    static PblHash rttiHashEntitySoundStatic;
    static const char rttiNameEntitySoundStatic[];
    static MemoryPool sMemoryPool;

    GameSoundControllable mSound;
    GameSound mSoundProperties;
};

inline bool EntitySoundStaticClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntitySoundStaticClass == uRtti)
    {
        return true;
    }
    return EntitySoundClass::IsRtti(uRtti);
}

inline unsigned int EntitySoundStaticClass::GetDerivedRtti() const
{
    return rttiHashEntitySoundStaticClass;
}

inline const char* EntitySoundStaticClass::GetDerivedRttiName() const
{
    return rttiNameEntitySoundStaticClass;
}

inline bool EntitySoundStatic::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntitySoundStatic == uRtti)
    {
        return true;
    }
    return Entity::IsRtti(uRtti);
}

inline unsigned int EntitySoundStatic::GetDerivedRtti() const
{
    return rttiHashEntitySoundStatic;
}

inline const char* EntitySoundStatic::GetDerivedRttiName() const
{
    return rttiNameEntitySoundStatic;
}
