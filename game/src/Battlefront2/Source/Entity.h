#pragma once

#include "PebbleFL/Common/PblHashTable.h"

class PblFileChunk;

#include <stddef.h>

#include "Factory.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblMath.h"

class Entity;
class EntityClass;
class GameObject;

class PblMatrix;
extern PblMatrix gMatrixIdentity;

struct EntityDesc
{

    EntityDesc()
        : mMatrix(*reinterpret_cast<const PblMatrix*>(&gMatrixIdentity)),
mNameId(0), mPlayerId(-1), mPriority(0.001f)
{
}

    PblMatrix mMatrix;
    unsigned int mNameId;
    int mPlayerId;
    float mPriority;
};

class Entity
{
public:
    Entity() {}

    virtual bool IsRtti(unsigned int uRtti) const { return rttiHashEntity == uRtti; }

    virtual unsigned int GetDerivedRtti() const { return rttiHashEntity; }

    virtual const char* GetDerivedRttiName() const { return rttiNameEntity; }

    virtual ~Entity() {}

    virtual void SetProperty(unsigned int, const char*) {}

    virtual void Init() {}

    virtual Entity* GetEntity() { return this; }

    virtual const Entity* GetEntity() const { return this; }

    virtual GameObject* GetGameObject() { return 0; }

    virtual const GameObject* GetGameObject() const { return 0; }

    virtual EntityClass* GetEntityClass() { return 0; }

    virtual const EntityClass* GetEntityClass() const { return 0; }

    static PblHash rttiHashEntity;

    static unsigned int GetRtti() { return rttiHashEntity; }
    static const char rttiNameEntity[];
};

class EntityEx : public Entity
{
public:
    EntityEx(unsigned int uId, EntityClass* pEntityClass);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~EntityEx();

    virtual EntityClass* GetEntityClass() { return mEntityClass; }

    virtual const EntityClass* GetEntityClass() const { return mEntityClass; }

    unsigned int GetId() const { return mId; }

    unsigned int mId;
    EntityClass* mEntityClass;

    static PblHash rttiHashEntityEx;

    static unsigned int GetRtti() { return rttiHashEntityEx; }
    static const char rttiNameEntityEx[];
    static PblHashTable<EntityEx, 1024> mIdMap;

    static PblHashTable<EntityEx, 1024>& GetEntityMap() { return mIdMap; }

    static void InitFind() { mIdMap.Clear(); }

    static EntityEx* Find(unsigned int uiHash) { return mIdMap.Find(uiHash); }

private:
    static void Store(unsigned int uId, EntityEx* pEntity);
    static void Remove(unsigned int uId);
};

class EntityClass : public Factory<Entity, EntityClass, EntityDesc>
{
public:

    static void Read(PblFileChunk& chunk);

    class MapParams
    {
    public:
        MapParams(float scale = 1.0f, float speedMin = 10.0f, float speedMax = 100.0f,
                  float viewRangeMin = 125.0f, float viewRangeMax = 250.0f);

        float mScale;
        float mSpeedMin;
        float mSpeedMax;
        float mViewRangeMin;
        float mViewRangeMax;
        unsigned int mTexture;
        float mTargetFadeTime;
        float mRangeOverall;
        float mRangeShooting;
        float mRangeViewCone;
        float mViewConeCosine;
    };

    EntityClass(unsigned int uHash);
    EntityClass(EntityClass* pParent, unsigned int uHash);

    virtual ~EntityClass();
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
    virtual void PostReadSetup();

    static PblHash rttiHashEntityClass;
    static const char rttiNameEntityClass[];

    unsigned short* mLabel;
    unsigned int mIconTexture;
    unsigned int mHealthTexture;
    unsigned int mHUDModelID;
    MapParams mMapParams;
    bool mRemoveFromMapWhenDead;
};

inline bool EntityClass::IsRtti(unsigned int uRtti) const
{
    return rttiHashEntityClass == uRtti;
}

inline unsigned int EntityClass::GetDerivedRtti() const
{
    return rttiHashEntityClass;
}

inline const char* EntityClass::GetDerivedRttiName() const
{
    return rttiNameEntityClass;
}

inline bool EntityEx::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityEx == uRtti)
    {
        return true;
    }
    return Entity::IsRtti(uRtti);
}

inline unsigned int EntityEx::GetDerivedRtti() const
{
    return rttiHashEntityEx;
}

inline const char* EntityEx::GetDerivedRttiName() const
{
    return rttiNameEntityEx;
}

inline EntityClass::MapParams::MapParams(float scale, float speedMin, float speedMax,
                                         float viewRangeMin, float viewRangeMax)
{
    mScale = scale;
    mSpeedMin = speedMin;
    mSpeedMax = speedMax;
    mViewRangeMin = viewRangeMin;
    mViewRangeMax = viewRangeMax;
    mTexture = 0;
    mTargetFadeTime = 32.0f;
    mRangeOverall = 15.0f;
    mRangeShooting = 1000.0f;
    mRangeViewCone = 60.0f;
    mViewConeCosine = PblMath::Cos(0.41887903f);
}
