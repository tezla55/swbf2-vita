#include "EntityEffect.h"
#include "FLEffect.h"

PblHash EntityEffectClass::rttiHashEntityEffectClass("EntityEffectClass");

const char EntityEffectClass::rttiNameEntityEffectClass[] = "EntityEffectClass";

EntityEffectClass::EntityEffectClass(unsigned int uHash)
    : EntityClass(uHash)
{
    mEffectClass = 0;
}

EntityEffectClass::~EntityEffectClass()
{
}

void EntityEffectClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty != 0x6E6E8D54  )
    {
        EntityClass::SetProperty(uProperty, pszValue);
        return;
    }
    mEffectClass = FLEffect::s_EffectClasses.Find(PblHash(pszValue));
}

EntityClass* EntityEffectClass::Derive(unsigned int uHash)
{
    return new EntityEffectClass(uHash);
}

Entity* EntityEffectClass::Build(const EntityDesc& desc)
{
    if (mEffectClass)
    {
        FLEffectObject* pEffect = mEffectClass->BuildEffect();
        if (pEffect)
        {
            pEffect->AttachEffectToMatrix((const PblMatrix*)&desc, false);
        }
    }
    return 0;
}
