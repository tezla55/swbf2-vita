#include "OrdnanceBeacon.h"

#include <stdio.h>

#include "Ordnance.h"
#include "GameObject.h"
#include "NetGame.h"
#include "StickInfo.h"
#include "PebbleFL/Common/PblRandom.h"

#include <d3dx9math.h>

extern bool netIsLocalTurn;

namespace
{

    inline GameObject* ResolveHandle(PblHandle<GameObject>& handle)
    {
        GameObject* pObject = handle.mObject;
        if (pObject &&
            pObject->GetHandleId() !=
                handle.mSavedHandleId)
        {
            handle.mObject = 0;
            handle.mSavedHandleId = 0;
            pObject = 0;
        }
        return pObject;
    }
}

PblHash OrdnanceBeacon::rttiHashOrdnanceBeacon("OrdnanceBeacon");

const char OrdnanceBeacon::rttiNameOrdnanceBeacon[] = "OrdnanceBeacon";

PblHash OrdnanceBeaconClass::rttiHashOrdnanceBeaconClass("OrdnanceBeaconClass");

const char OrdnanceBeaconClass::rttiNameOrdnanceBeaconClass[] = "OrdnanceBeaconClass";

const PblVector3& OrdnanceBullet::GetOldPosition() const
{
    return mOldPosition;
}

const PblVector3& OrdnanceBullet::GetVelocity() const
{
    return mVelocity;
}

float OrdnanceBulletClass::GetVelocity()
{
    return mVelocity;
}

float OrdnanceBulletClass::GetRange()
{
    return mVelocity * mLifeSpan;
}

float OrdnanceShellClass::GetGravity()
{
    return mGravity;
}

OrdnanceBeacon::OrdnanceBeacon(OrdnanceBeaconClass* pClass, const OrdnanceDesc& desc)
    : OrdnanceSticky(pClass, desc)
{
    mSalvoCount = pClass->mOrdnanceClass ? pClass->mSalvoCount : 0;
}

OrdnanceBeacon::~OrdnanceBeacon()
{
}

bool OrdnanceBeacon::Update(float fDeltaTime)
{
    while (mSalvoCount > 0 && fDeltaTime > mLifeTime)
    {
        PblMatrix aim;
        aim.SetRotateX(-((OrdnanceBeaconClass*)mClass)->mAimElevation);
        aim.RotateY(((OrdnanceBeaconClass*)mClass)->mAimAzimuth);

        OrdnanceDesc desc;
        desc.mPosition = mPosition;
        const float fDist = ((OrdnanceBeaconClass*)mClass)->mAimDistance;
        desc.mPosition += aim[2] * fDist;

        const float fRight = (PblRandom::GetSim().GetFloat() - PblRandom::GetSim().GetFloat()) *
                             ((OrdnanceBeaconClass*)mClass)->mScatterDistance;
        desc.mPosition += aim[0] * fRight;
        const float fUp = (PblRandom::GetSim().GetFloat() - PblRandom::GetSim().GetFloat()) *
                          ((OrdnanceBeaconClass*)mClass)->mScatterDistance;
        desc.mPosition += aim[1] * fUp;

        desc.mDirection = PblVector3(-aim.m[2][0], -aim.m[2][1], -aim.m[2][2]);
        desc.mStrength = 1.0f;
        desc.mOwner = ResolveHandle(mOwner);
        desc.mDamageOwner = mDamageOwner;
        desc.mTarget = mStickInfo ? ResolveHandle(mStickInfo->mCollHandle) : 0;
        desc.mBodyID = mStickInfo ? mStickInfo->mCollBodyID : -1;

        if (NetGame::IsEnabled() && (netEnabledNext && netClientActive))
        {
            if (netIsLocalTurn)
            {
                ((OrdnanceBeaconClass*)mClass)->mOrdnanceClass->Build(desc);
            }
        }
        else
        {
            if (NetGame::IsEnabled())
            {
                NetGame::CreateEvent_CreateOrdnance(((OrdnanceBeaconClass*)mClass)->mOrdnanceClass, desc);
            }
            ((OrdnanceBeaconClass*)mClass)->mOrdnanceClass->Build(desc);
        }

        --mSalvoCount;
        mLifeTime += ((OrdnanceBeaconClass*)mClass)->mSalvoDelay;
    }
    return OrdnanceSticky::Update(fDeltaTime);
}

OrdnanceBeaconClass::OrdnanceBeaconClass(unsigned int uHash)
    : OrdnanceStickyClass(uHash)
{
    mAimAzimuth = 0.0f;
    mAimElevation = PblMath::fHalfPi;
    mAimDistance = 100.0f;
    mSalvoCount = 1;
    mSalvoDelay = 0.0f;
    mScatterDistance = 0.0f;
    mOrdnanceClass = 0;
}

OrdnanceBeaconClass::OrdnanceBeaconClass(OrdnanceBeaconClass* pBase, unsigned int uHash)
    : OrdnanceStickyClass(pBase, uHash)
{
    mAimAzimuth = pBase->mAimAzimuth;
    mAimElevation = pBase->mAimElevation;
    mAimDistance = pBase->mAimDistance;
    mSalvoCount = pBase->mSalvoCount;
    mSalvoDelay = pBase->mSalvoDelay;
    mScatterDistance = pBase->mScatterDistance;
    mOrdnanceClass = pBase->mOrdnanceClass;
}

OrdnanceBeaconClass::~OrdnanceBeaconClass()
{
}

void OrdnanceBeaconClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x3186FBFE:
        if (sscanf(pszValue, "%f", &mAimAzimuth))
        {
            mAimAzimuth *= 0.017453292f;
        }
        break;
    case 0x8339FB35:
        if (sscanf(pszValue, "%f", &mAimElevation))
        {
            mAimElevation *= 0.017453292f;
        }
        break;
    case 0xECDB9D1D:
        sscanf(pszValue, "%f", &mAimDistance);
        break;
    case 0x9260EA63:
        sscanf(pszValue, "%i", &mSalvoCount);
        break;
    case 0xD76F37DB:
        sscanf(pszValue, "%f", &mSalvoDelay);
        break;
    case 0xEBD81A5E:
        sscanf(pszValue, "%f", &mScatterDistance);
        break;
    case 0x399BF05D:
    case 0xF8899C5E:
        mOrdnanceClass = Factory<Ordnance, OrdnanceClass, OrdnanceDesc>::Find(PblHash(pszValue));
        break;
    default:
        OrdnanceStickyClass::SetProperty(uProperty, pszValue);
        break;
    }
}

OrdnanceClass* OrdnanceBeaconClass::Derive(unsigned int uHash)
{
    return new OrdnanceBeaconClass(this, uHash);
}

Ordnance* OrdnanceBeaconClass::Build(const OrdnanceDesc& desc)
{
    if (Ordnance::sMemoryPool.mUsed >= Ordnance::sMemoryPool.mCount)
    {
        return 0;
    }

    OrdnanceBeacon* pBeacon = new OrdnanceBeacon(this, desc);
    pBeacon->ActivateThread(-40, PER_LOCAL_TURN);
    pBeacon->AddOrdnanceToCollisionManager();
    return pBeacon;
}
