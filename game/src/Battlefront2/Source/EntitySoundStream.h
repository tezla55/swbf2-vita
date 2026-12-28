#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "EntitySound.h"
#include "Thread.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "SoundFL/source/sndsoundstream.h"

#include "RedEngineFL/Memory/RedMemoryPool.h"

class EntitySoundStreamClass : public EntitySoundClass
{
public:
    EntitySoundStreamClass(unsigned int uHash);
    EntitySoundStreamClass(EntitySoundStreamClass* pBase, unsigned int uHash);
    virtual ~EntitySoundStreamClass();

    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    static PblHash rttiHashEntitySoundStreamClass;
    static const char rttiNameEntitySoundStreamClass[];
};

class EntitySoundStream : public EntitySound, public Thread
{
public:
    EntitySoundStream(EntitySoundStreamClass* pClass, const EntityDesc& desc);
    virtual ~EntitySoundStream();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void Play();
    virtual bool Update(float fDeltaTime);

    static void* operator new(unsigned int uSize) { return sMemoryPool.Allocate(uSize); }

    static void operator delete(void* pBlock) { sMemoryPool.Free(pBlock); }

    static PblHash rttiHashEntitySoundStream;
    static MemoryPool sMemoryPool;
    static const char rttiNameEntitySoundStream[];

    Snd::SoundStream mSoundStream;
};

inline bool EntitySoundStreamClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntitySoundStreamClass == uRtti)
    {
        return true;
    }
    return EntitySoundClass::IsRtti(uRtti);
}

inline unsigned int EntitySoundStreamClass::GetDerivedRtti() const
{
    return rttiHashEntitySoundStreamClass;
}

inline const char* EntitySoundStreamClass::GetDerivedRttiName() const
{
    return rttiNameEntitySoundStreamClass;
}

inline bool EntitySoundStream::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntitySoundStream == uRtti)
    {
        return true;
    }
    return Entity::IsRtti(uRtti);
}

inline unsigned int EntitySoundStream::GetDerivedRtti() const
{
    return rttiHashEntitySoundStream;
}

inline const char* EntitySoundStream::GetDerivedRttiName() const
{
    return rttiNameEntitySoundStream;
}
