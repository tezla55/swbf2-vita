#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "OrdnanceShell.h"

class OrdnanceGrenadeClass : public OrdnanceShellClass
{
public:
    virtual ~OrdnanceGrenadeClass();
    OrdnanceGrenadeClass(unsigned int uHash);
    OrdnanceGrenadeClass(OrdnanceGrenadeClass* pBase, unsigned int uHash);

    virtual OrdnanceClass* Derive(unsigned int uHash);
    virtual Ordnance* Build(const OrdnanceDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    float mRebound;
    float mFriction;
    GameSound mSoundCollisionLeaf;
    GameSound mSoundCollisionOther;
    unsigned int mImpactEffectWater;
    bool mStartTimerOnContact;
    bool mAlignVertical;

    static PblHash rttiHashOrdnanceGrenadeClass;
    static const char rttiNameOrdnanceGrenadeClass[];
};

class OrdnanceGrenade : public OrdnanceShell
{
public:
    OrdnanceGrenade(OrdnanceGrenadeClass* pClass, const OrdnanceDesc& desc);
    virtual ~OrdnanceGrenade();

    virtual bool Update(float fDeltaTime);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual bool CheckCollision();
    virtual bool Collide(CollisionObject* pObject, const PblVector3& vPos,
                         const PblVector3& vNormal, int iBodyId);
    virtual void Render(unsigned char ucViewport, float fDist, unsigned int uiFlags);
    virtual void SoundEvent();

    int mNumBounces;
    float mBeginTime;
    float mLastEventTime;

    static PblHash rttiHashOrdnanceGrenade;
    static const char rttiNameOrdnanceGrenade[];
};

inline bool OrdnanceGrenadeClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceGrenadeClass == uRtti)
    {
        return true;
    }
    return OrdnanceShellClass::IsRtti(uRtti);
}

inline unsigned int OrdnanceGrenadeClass::GetDerivedRtti() const
{
    return rttiHashOrdnanceGrenadeClass;
}

inline const char* OrdnanceGrenadeClass::GetDerivedRttiName() const
{
    return rttiNameOrdnanceGrenadeClass;
}

inline bool OrdnanceGrenade::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceGrenade == uRtti)
    {
        return true;
    }
    return OrdnanceShell::IsRtti(uRtti);
}

inline unsigned int OrdnanceGrenade::GetDerivedRtti() const
{
    return rttiHashOrdnanceGrenade;
}

inline const char* OrdnanceGrenade::GetDerivedRttiName() const
{
    return rttiNameOrdnanceGrenade;
}
