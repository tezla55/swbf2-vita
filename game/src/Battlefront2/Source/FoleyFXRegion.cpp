#include <stdio.h>

#include "FoleyFXRegion.h"
#include "FoleyFX.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblUnicode.h"

FoleyFXRegionFactory::FoleyFXRegionFactory()
    : RedRegionFactory("foleyfx")
{
}

FoleyFXRegion::FoleyFXRegion(RedRegionDesc& desc, FoleyFXGroup* const pGroup)
    : RedRegion(desc), mGroup(pGroup)
{
    smList.AddLast(&mNode);
}

void* FoleyFXRegionFactory::CreateRegion(RedRegionDesc& desc, const char* pcName) const
{
    char acGroupName[512];
    char acFormat[512];

    strlcpy(acFormat, GetPrefix(), sizeof(acFormat));
    strlcat(acFormat, " %s", sizeof(acFormat));
    sscanf(pcName, acFormat, acGroupName);

    FoleyFXGroup* const pGroup = FoleyFXGroup::FindByID(PblHash(acGroupName));
    return new FoleyFXRegion(desc, pGroup);
}

PblListSingle FoleyFXRegion::smList;
