#include "OrdnanceShell.h"

#include <stdio.h>

#include "RedEngineFL/Application/RedWater.h"

PblHash OrdnanceShell::rttiHashOrdnanceShell("OrdnanceShell");

const char OrdnanceShell::rttiNameOrdnanceShell[] = "OrdnanceShell";

PblHash OrdnanceShellClass::rttiHashOrdnanceShellClass("OrdnanceShellClass");

const char OrdnanceShellClass::rttiNameOrdnanceShellClass[] = "OrdnanceShellClass";

OrdnanceShellClass::OrdnanceShellClass(unsigned int uHash)
    : OrdnanceBulletClass(uHash)
{
    mLifeSpan = 3.0f;
    mStraightBullet = false;
    mVelocity = 35.0f;

    mGravity = -9.8f;
}

OrdnanceShellClass::OrdnanceShellClass(OrdnanceShellClass* pBase, unsigned int uHash)
    : OrdnanceBulletClass(pBase, uHash)
{
    mGravity = pBase->mGravity;
}

OrdnanceClass* OrdnanceShellClass::Derive(unsigned int uHash)
{
    return new OrdnanceShellClass(this, uHash);
}

Ordnance* OrdnanceShellClass::Build(const OrdnanceDesc& desc)
{
    if (Ordnance::sMemoryPool.mUsed >= Ordnance::sMemoryPool.mCount)
    {
        return 0;
    }

    OrdnanceShell* pShell = new OrdnanceShell(this, desc);
    pShell->ActivateThread(-40, PER_LOCAL_TURN);
    pShell->AddOrdnanceToCollisionManager();
    return pShell;
}

void OrdnanceShellClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty != 0xD209FF45  )
    {
        OrdnanceBulletClass::SetProperty(uProperty, pszValue);
    }
    else
    {
        sscanf(pszValue, "%f", &mGravity);
        mGravity *= -9.8f;
    }
}

OrdnanceShell::OrdnanceShell(OrdnanceShellClass* pClass, const OrdnanceDesc& desc)
    : OrdnanceBullet(pClass, desc)
{
    OrdnanceShellClass* pShellClass = (OrdnanceShellClass*)mClass;
    mGravity = (((OrdnanceShellClass*)pShellClass->mNextCharge)->mGravity - pShellClass->mGravity) * mRatio
             + pShellClass->mGravity;
}

OrdnanceShell::~OrdnanceShell()
{
}

bool OrdnanceShell::Update(float fDeltaTime)
{
    float fWaterHeight = 0.0f;
    if (RedWater::GetWaterHeight(mPosition, fWaterHeight) && fWaterHeight > mPosition.y)
    {
        float fDrag = fDeltaTime * 0.7f;
        fDrag = fDrag / (fDrag + 1.0f);
        mVelocity -= PblVector3(mVelocity.x, mVelocity.y - -0.5f, mVelocity.z) * fDrag;
        if (!OrdnanceBullet::Update(fDeltaTime))
        {
            return false;
        }
    }
    else
    {
        mVelocity.y += mGravity * fDeltaTime;
        if (!OrdnanceBullet::Update(fDeltaTime))
        {
            return false;
        }
    }

    return true;
}

OrdnanceShellClass::~OrdnanceShellClass()
{
}
