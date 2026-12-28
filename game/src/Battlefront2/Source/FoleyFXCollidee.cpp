#include "FoleyFX.h"
#include "CollisionObject.h"
#include "PebbleFL/Common/PblHashTable.h"

FoleyFXCollideeClass::FoleyFXCollideeClass()
{
    mGroup = 0;
}

FoleyFXCollidee::FoleyFXCollidee(FoleyFXCollideeClass* pClass)
{
    mCollideeClass = pClass;
}

FoleyFXCollideeClass* FoleyFXCollidee::GetFoleyFXCollideeClass() const
{
    return mCollideeClass;
}

FoleyFXCollideeClass::FoleyFXCollideeClass(const FoleyFXCollideeClass* pClass)
{
    mGroup = pClass->mGroup;
}

bool FoleyFXCollideeClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty != 0xa1c9cbc5  )
    {
        return false;
    }
    mGroup = FoleyFXGroup::FindByID(PblHash(pszValue));
    return true;
}

FoleyFXGroup* FoleyFXCollideeClass::GetFoleyFXGroup() const
{
    return mGroup;
}
