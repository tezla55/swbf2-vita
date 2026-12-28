#include "WeaponGrapplingHook.h"

PblHash WeaponGrapplingHookClass::rttiHashWeaponGrapplingHookClass("WeaponGrapplingHookClass");

const char WeaponGrapplingHookClass::rttiNameWeaponGrapplingHookClass[] = "WeaponGrapplingHookClass";

PblHash WeaponGrapplingHook::rttiHashWeaponGrapplingHook("WeaponGrapplingHook");

const char WeaponGrapplingHook::rttiNameWeaponGrapplingHook[] = "WeaponGrapplingHook";

WeaponGrapplingHookClass::WeaponGrapplingHookClass(unsigned int uHash)
    : WeaponCannonClass(uHash)
{
}

WeaponGrapplingHookClass::WeaponGrapplingHookClass(WeaponGrapplingHookClass* pBase,
                                                   unsigned int uHash)
    : WeaponCannonClass(pBase, uHash)
{
}

WeaponGrapplingHookClass::~WeaponGrapplingHookClass()
{
}

WeaponClass* WeaponGrapplingHookClass::Derive(unsigned int uHash)
{
    return new WeaponGrapplingHookClass(this, uHash);
}

Weapon* WeaponGrapplingHookClass::Build(const WeaponDesc& desc)
{
    return new WeaponGrapplingHook(this, desc);
}

WeaponGrapplingHook::WeaponGrapplingHook(const WeaponGrapplingHookClass* pClass, const WeaponDesc& desc)
    : WeaponCannon(pClass, desc)
{
    mCableOut = false;
}

WeaponGrapplingHook::~WeaponGrapplingHook()
{
}

bool WeaponGrapplingHook::CheckFire() const
{
    if (mCableOut)
    {
        return false;
    }
    return WeaponCannon::CheckFire();
}

void WeaponGrapplingHook::SetOrdnance(Ordnance* pOrdnance)
{
    mCableOut = pOrdnance != 0;
}
