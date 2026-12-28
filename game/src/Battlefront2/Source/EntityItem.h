#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "GameObject.h"
#include "RedEngineFL/Graphics/RedColor.h"

class FLEffectClass;

class EntityItemClass : public GameObjectClass
{
public:
    EntityItemClass(unsigned int uHash);

    EntityItemClass(EntityItemClass* pBase, unsigned int uHash);
    virtual ~EntityItemClass();
    virtual EntityClass* Derive(unsigned int uHash);

    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    static PblHash rttiHashEntityItemClass;
    static const char rttiNameEntityItemClass[];

    float mLifeSpan;
    bool mNoLifeSpanDisplay : 1;
    GameSound mCollisionSound;
    GameSound mCollisionFoliageSound;
    GameSound mCollisionWaterSound;
    FLEffectClass* mTrailEffect;
    float mGravity;
    float mRebound;
    float mFriction;
    unsigned int m_uiLightOdfNameHash;
    RedColor m_colorLight;
    float m_fRadiusLight;
};

#include "Thread.h"

class Character;
class CollisionResult;
class EntityLight;
class FLEffectObject;
class NetPktGroup;
class Restrictor;

class EntityItem : public GameObject, public Thread
{
public:
    EntityItem(EntityItemClass* pClass, const EntityDesc& desc);
    virtual ~EntityItem();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual const PblVector3& GetVelocity() const;
    virtual void SetVelocity(const PblVector3& vVelocity);
    virtual float GetMaxSpeed() const;
    virtual float GetMaxStrafe() const;
    virtual bool IsSuitableEnemy() const;
    virtual void ActivatePhysics();
    virtual void DeactivatePhysics();
    virtual void WriteCreate(NetPktGroup& group);
    virtual void ReadCreate(NetPktGroup& group);

    virtual void SetPosition(const PblVector3& vPosition);

    virtual void SetMatrix(const PblMatrix& matrix);
    virtual bool CollisionCallback(const CollisionResult* pResult, CollisionObject* pOther,
                                   Restrictor* pRestrictor);

    virtual void Render(unsigned char ucLod, float fAlpha, unsigned int uiFlags);

    virtual bool Update(float fDeltaTime);

    Character* GetOwner() const { return mOwner; }
    float GetLifeTimer() const { return mLifeTimer; }
    bool NoDisplayLifeTimer() const;

    PblVector3 mVelocity;
    bool mStationary;
    EntityItemClass* mClass;
    float mLifeTimer;
    Character* mOwner;
    EntityLight* m_pLight;
    PblHandle<FLEffectObject> mTrailEmitterObj;

    static PblHash rttiHashEntityItem;
    static const char rttiNameEntityItem[];
};

inline bool EntityItemClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityItemClass == uRtti)
    {
        return true;
    }
    return GameObjectClass::IsRtti(uRtti);
}

inline unsigned int EntityItemClass::GetDerivedRtti() const
{
    return rttiHashEntityItemClass;
}

inline const char* EntityItemClass::GetDerivedRttiName() const
{
    return rttiNameEntityItemClass;
}

inline bool EntityItem::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityItem == uRtti)
    {
        return true;
    }
    return GameObject::IsRtti(uRtti);
}

inline unsigned int EntityItem::GetDerivedRtti() const
{
    return rttiHashEntityItem;
}

inline const char* EntityItem::GetDerivedRttiName() const
{
    return rttiNameEntityItem;
}
