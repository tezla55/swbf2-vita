#include "WeaponBinoculars.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include <new>

Weapon* WeaponBinocularsClass::Build(const WeaponDesc& desc)
{
    PostLoadInit();
    return new WeaponBinoculars(this, desc);
}

PblHash WeaponBinoculars::rttiHashWeaponBinoculars("WeaponBinoculars");

const char WeaponBinoculars::rttiNameWeaponBinoculars[] = "WeaponBinoculars";

WeaponBinoculars::WeaponBinoculars(const WeaponBinocularsClass* pClass, const WeaponDesc& desc)
    : Weapon(pClass, desc)
{
}

WeaponBinoculars::~WeaponBinoculars()
{
}

PblHash WeaponBinocularsClass::rttiHashWeaponBinocularsClass("WeaponBinocularsClass");

const char WeaponBinocularsClass::rttiNameWeaponBinocularsClass[] = "WeaponBinocularsClass";

WeaponBinocularsClass::WeaponBinocularsClass(unsigned int uHash)
    : WeaponClass(uHash)
{
    mLockOnAngle = 0.0f;
    mTargetSides = 0;
    mTargetTypes = 0;
    mAITargetTypes = 0;
}

WeaponBinocularsClass::WeaponBinocularsClass(WeaponBinocularsClass* pBase, unsigned int uHash)
    : WeaponClass(pBase, uHash)
{
}

WeaponBinocularsClass::~WeaponBinocularsClass()
{
}

void WeaponBinocularsClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    WeaponClass::SetProperty(uProperty, pszValue);
}

WeaponClass* WeaponBinocularsClass::Derive(unsigned int uHash)
{
    return new WeaponBinocularsClass(this, uHash);
}
