#include "OrdnanceHaywire.h"
#include "GameObject.h"
#include "StickInfo.h"

#include <stdio.h>

OrdnanceHaywire::OrdnanceHaywire(OrdnanceHaywireClass* pClass, const OrdnanceDesc& desc)
    : OrdnanceSticky(pClass, desc)
{
}

OrdnanceHaywire::~OrdnanceHaywire()
{
}

bool OrdnanceHaywire::Update(float fDeltaTime)
{
    if (!OrdnanceSticky::Update(fDeltaTime))
    {
        auto* pStick = mStickInfo;
        if (pStick && pStick->mCollHandle.mObject)
        {
            GameObject* pObject = pStick->mCollHandle.mObject;
            if (pObject->GetHandleId() == pStick->mCollHandle.mSavedHandleId)
            {
                pObject->mDisableTime = ((OrdnanceHaywireClass*)mClass)->mDisableTime;
            }
            else
            {
                pStick->mCollHandle.mObject = 0;
                pStick->mCollHandle.mSavedHandleId = 0;
            }
        }
        return false;
    }
    return true;
}

Ordnance* OrdnanceHaywireClass::Build(const OrdnanceDesc& desc)
{
    if (Ordnance::sMemoryPool.IsFull())
    {
        return 0;
    }
    OrdnanceHaywire* pOrdnance = new OrdnanceHaywire(this, desc);
    pOrdnance->ActivateThread(-40, PER_LOCAL_TURN);
    pOrdnance->AddOrdnanceToCollisionManager();
    return pOrdnance;
}

PblHash OrdnanceHaywire::rttiHashOrdnanceHaywire("OrdnanceHaywire");

const char OrdnanceHaywire::rttiNameOrdnanceHaywire[] = "OrdnanceHaywire";

PblHash OrdnanceHaywireClass::rttiHashOrdnanceHaywireClass("OrdnanceHaywireClass");

const char OrdnanceHaywireClass::rttiNameOrdnanceHaywireClass[] = "OrdnanceHaywireClass";

OrdnanceHaywireClass::OrdnanceHaywireClass(unsigned int uHash)
    : OrdnanceStickyClass(uHash)
{
    mDisableTime = 10.0f;
}

OrdnanceHaywireClass::OrdnanceHaywireClass(OrdnanceHaywireClass* pBase, unsigned int uHash)
    : OrdnanceStickyClass(pBase, uHash)
{
    mDisableTime = pBase->mDisableTime;
}

void OrdnanceHaywireClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty != 0x1C1694FA  )
    {
        OrdnanceStickyClass::SetProperty(uProperty, pszValue);
        return;
    }
    sscanf(pszValue, "%f", &mDisableTime);
}

OrdnanceClass* OrdnanceHaywireClass::Derive(unsigned int uHash)
{
    return new OrdnanceHaywireClass(this, uHash);
}

OrdnanceHaywireClass::~OrdnanceHaywireClass()
{
}
