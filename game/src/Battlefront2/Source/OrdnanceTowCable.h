#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "OrdnanceBullet.h"

class pcRedShader;

class OrdnanceTowCableClass : public OrdnanceBulletClass
{
public:
    virtual ~OrdnanceTowCableClass();
    OrdnanceTowCableClass(unsigned int uHash);
    OrdnanceTowCableClass(OrdnanceTowCableClass* pBase, unsigned int uHash);

    virtual OrdnanceClass* Derive(unsigned int uHash);
    virtual Ordnance* Build(const OrdnanceDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    float mInitialCableLimit;
    float mCableLimit;

    static PblHash rttiHashOrdnanceTowCableClass;
    static const char rttiNameOrdnanceTowCableClass[];
};

class WeaponTowCable;

enum TowCableState
{
    TOW_ATTACHING = 0,
    TOW_WRAP = 1,
    TOW_FALL = 2,
    TOW_DAMAGE = 3,
};

struct TowCableAttachPointData
{
    TowCableAttachPointData() {}

    float mFinalHeight;
    float mFallSpeed;
    bool mIsAttached;
    int mBodyID;
    PblVector3 mWorldBodyOffset;
    PblVector3 mWorldInitialBodyOffset;
    PblVector3 mBodyOffset;
    PblVector3 mInitialBodyOffset;
    PblVector3 mFinalSlope;
    PblVector3 mSlopeIn;
    PblVector3 mSlopeOut;
};

class TowCableRenderObject
{
public:
    static const int kNumAttachPoints = 13;
    TowCableRenderObject();
    ~TowCableRenderObject() {}

    void Clear();
    void AddAttachPoint(int iBodyID, const PblVector3& vOffset, const PblVector3& vSlope);
    void UpdateAttachPoints(float fDeltaTime, GameObject* pObject);
    void Render(GameObject* pObject, unsigned char ucViewport, float fDist, unsigned int uiFlags);

    TowCableState mTowState;
    TowCableAttachPointData mAttachPoints[kNumAttachPoints];
};

class OrdnanceTowCable : public OrdnanceBullet
{
public:
    OrdnanceTowCable(OrdnanceTowCableClass* pClass, const OrdnanceDesc& desc);
    virtual ~OrdnanceTowCable();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual bool Collide(CollisionObject* pObject, const PblVector3& vPos,
                         const PblVector3& vNormal, int iBodyId);
    virtual void Render(unsigned char ucViewport, float fDist, unsigned int uiFlags);

    void SetFakeCable(bool bFake) { mFakeCable = bFake; }

    static void operator delete(void* pBlock) { sMemoryPool.Free(pBlock); }

    static void* operator new(unsigned int uSize) { return sMemoryPool.Allocate(uSize); }

protected:
    virtual bool Update(float fDeltaTime);

    void CalculateWorldSpacePoints();
    void ConvertPointsToWorldSpace();
    void RecalculateCenterAndRadius();
    void TowCableFailure();

public:
    WeaponTowCable* mFireWeapon;
    float mTowCableFallTime;
    PblVector3 mLastOwnerFirePos;
    PblVector3 mLastOwnerFireDir;
    TowCableRenderObject mTowCable;
    PblHandle<GameObject> mHitWalker;
    bool mFakeCable;
    bool mDeleteNextUpdate;

    static PblHash rttiHashOrdnanceTowCable;
    static const char rttiNameOrdnanceTowCable[];
    static MemoryPool sMemoryPool;

    static void PlatformInit();
    static pcRedShader* sShader;
    static void PlatformCleanup();
    static unsigned int sTextureHash;
    static float sCableThickness;
};

inline bool OrdnanceTowCable::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceTowCable == uRtti)
    {
        return true;
    }
    return OrdnanceBullet::IsRtti(uRtti);
}

inline unsigned int OrdnanceTowCable::GetDerivedRtti() const
{
    return rttiHashOrdnanceTowCable;
}

inline const char* OrdnanceTowCable::GetDerivedRttiName() const
{
    return rttiNameOrdnanceTowCable;
}

inline bool OrdnanceTowCableClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashOrdnanceTowCableClass == uRtti)
    {
        return true;
    }
    return OrdnanceBulletClass::IsRtti(uRtti);
}

inline unsigned int OrdnanceTowCableClass::GetDerivedRtti() const
{
    return rttiHashOrdnanceTowCableClass;
}

inline const char* OrdnanceTowCableClass::GetDerivedRttiName() const
{
    return rttiNameOrdnanceTowCableClass;
}
