#pragma once

#include <stddef.h>
#include "RedEngineFL/Util/RedRegion.h"

class FoleyFXRegionFactory : public RedRegionFactory
{
public:

    FoleyFXRegionFactory();

    virtual void* CreateRegion(RedRegionDesc& desc, const char* pcName) const;
};

class FoleyFXGroup;

class FoleyFXRegion : public RedRegion
{
public:
    FoleyFXRegion(RedRegionDesc& desc, FoleyFXGroup* const pGroup);

    static PblListSingle smList;

    FoleyFXGroup* mGroup;
    PblListSingle::Node mNode;
};
