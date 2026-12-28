#include "WeaponTowCable.h"
#include "Controllable.h"
#include "NetGame.h"
#include "OrdnanceTowCable.h"
#include "CollisionManager.h"
#include "EntityCarrier.h"
#include "GameObject.h"

namespace
{

    inline const PblMatrix& GetCollisionMatrix(GameObject* pObject)
    {
        typedef const PblMatrix& (__thiscall * Fn)(void*);
        return ((CollisionObject*)pObject)->GetMatrix();
    }

    inline const PblVector3& GetVelocity(GameObject* pObject)
    {
        typedef const PblVector3& (__thiscall * Fn)(GameObject*);
        return pObject->GetVelocity();
    }

}

PblHash WeaponTowCable::rttiHashWeaponTowCable("WeaponTowCable");

const char WeaponTowCable::rttiNameWeaponTowCable[] = "WeaponTowCable";

PblHash WeaponTowCableClass::rttiHashWeaponTowCableClass("WeaponTowCableClass");

const char WeaponTowCableClass::rttiNameWeaponTowCableClass[] = "WeaponTowCableClass";

WeaponTowCableClass::WeaponTowCableClass(unsigned int uHash)
    : WeaponCannonClass(uHash)
{
}

WeaponTowCableClass::WeaponTowCableClass(WeaponTowCableClass* pBase, unsigned int uHash)
    : WeaponCannonClass(pBase, uHash)
{
    mWhir = pBase->mWhir;
    mDetatch = pBase->mDetatch;
}

WeaponTowCableClass::~WeaponTowCableClass()
{
}

void WeaponTowCableClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x5EDE4703:
        mDetatch.SetID(pszValue, false, false);
        return;
    case 0x96A1687E:
        mWhir.SetID(pszValue, false, false);
        return;
    default:
        WeaponCannonClass::SetProperty(uProperty, pszValue);
        return;
    }
}

WeaponClass* WeaponTowCableClass::Derive(unsigned int uHash)
{
    return new WeaponTowCableClass(this, uHash);
}

WeaponTowCable* WeaponTowCableClass::Build(const WeaponDesc& desc)
{
    PostLoadInit();
    return new WeaponTowCable(this, desc);
}

WeaponTowCable::WeaponTowCable(const WeaponTowCableClass* pClass, const WeaponDesc& desc)
    : WeaponCannon(pClass, desc)
{
    mCableOut = false;
    mMyCable = 0;
}

WeaponTowCable::~WeaponTowCable()
{
}

bool WeaponTowCable::CheckFire() const
{
    if (mCableOut)
    {
        return false;
    }
    return WeaponCannon::CheckFire();
}

void WeaponTowCable::SetOrdnance(Ordnance* pOrdnance)
{
    if (pOrdnance)
    {
        if (mCableOut)
        {
            return;
        }
    }
    else if (!mCableOut)
    {
        return;
    }

    GameObject* pObject = mOwner->GetGameObject();
    const WeaponTowCableClass* pClass = (const WeaponTowCableClass*)mClass;
    mSoundControl.Stop(true);
    mSoundProps = mCableOut ? pClass->mDetatch : pClass->mWhir;
    mSoundControl.Play(&mSoundProps, &(GetCollisionMatrix(pObject)).GetTranslation(), &GetVelocity(pObject), true);
    mMyCable = pOrdnance;
    mCableOut = pOrdnance != 0;
}

bool WeaponTowCable::HasOrdnance() const
{
    return mMyCable != 0;
}

void WeaponTowCable::KillMyCable()
{
    if (mMyCable && NetGame::IsEnabled() && NetGame::IsClient())
    {
        CollisionManager::RemoveOrdnance(mMyCable);
        if (mMyCable->mOwner)
        {
            ((EntityFlyer*)mMyCable->GetOwner()->GetEntity())->SetTowCableWalker(0);
        }
        mMyCable->KillOrdnance();
        SetOrdnance(0);
    }
}

Ordnance* WeaponTowCable::CreateOrdnance(OrdnanceDesc& desc)
{
    Ordnance* pOrdnance = WeaponCannon::CreateOrdnance(desc);
    if (pOrdnance)
    {
        ((OrdnanceTowCable*)pOrdnance)->SetFakeCable(NetGame::IsEnabled() && NetGame::IsClient());
    }
    return pOrdnance;
}
