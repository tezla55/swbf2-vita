#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>
#include "Entity.h"
#include "RedEngineFL/Util/RedRegion.h"

class SoundSpaceRegionFactory : public RedRegionFactory
{
public:
    SoundSpaceRegionFactory() : RedRegionFactory("soundspace") {}

    virtual void* CreateRegion(RedRegionDesc& desc, const char* pcName) const;
};

class EntitySoundOverrides
{
public:

    EntitySoundOverrides()
    {
        mMinDistance = 1.0f;
        mMaxDistance = 10.0f;
        mMuteDistance = 10.0f;
        mFlags = 0;
    }

    void SetMinDistance(float fDistance)
    {
        mFlags |= 1;
        mMinDistance = fDistance;
    }
    void SetMaxDistance(float fDistance)
    {
        mFlags |= 2;
        mMaxDistance = fDistance;
    }
    void SetMuteDistance(float fDistance)
    {
        mFlags |= 4;
        mMuteDistance = fDistance;
    }

    float mMinDistance;
    float mMaxDistance;
    float mMuteDistance;
    unsigned char mFlags;
};

class EntitySoundClass : public EntityClass, public EntitySoundOverrides
{
public:
    EntitySoundClass(unsigned int uHash);

    EntitySoundClass(EntitySoundClass* pBase, unsigned int uHash);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~EntitySoundClass();
    virtual void SetProperty(unsigned int uProperty, const char* pcValue);

    static PblHash rttiHashEntitySoundClass;
    static const char rttiNameEntitySoundClass[];

    static class EntitySound* CreateSoundFromRegion(RedRegionDesc& desc, const char* pcName,
                                                    const char* pcPrefix, EntitySoundClass& soundClass);

    unsigned int mSoundId;
};

class EntitySound : public Entity, public EntitySoundOverrides
{
public:
    EntitySound(EntitySoundClass* pClass, const EntityDesc& desc);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~EntitySound();
    virtual void SetProperty(unsigned int uProperty, const char* pcValue);
    virtual void Play() = 0;

    void SetSoundId(unsigned int uSoundId) { mSoundId = uSoundId; }

    static void PlayAll();
    static void DestroyAll();

    static PblHash rttiHashEntitySound;
    static const char rttiNameEntitySound[];
    static PblListSingle sEntitySoundList;

    PblVector3 mPosition;
    unsigned int mSoundId;
    PblListSingle::Node mNode;
};

inline bool EntitySound::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntitySound == uRtti)
    {
        return true;
    }
    return Entity::IsRtti(uRtti);
}

inline unsigned int EntitySound::GetDerivedRtti() const
{
    return rttiHashEntitySound;
}

inline const char* EntitySound::GetDerivedRttiName() const
{
    return rttiNameEntitySound;
}

inline bool EntitySoundClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntitySoundClass == uRtti)
    {
        return true;
    }
    return EntityClass::IsRtti(uRtti);
}

inline unsigned int EntitySoundClass::GetDerivedRtti() const
{
    return rttiHashEntitySoundClass;
}

inline const char* EntitySoundClass::GetDerivedRttiName() const
{
    return rttiNameEntitySoundClass;
}
