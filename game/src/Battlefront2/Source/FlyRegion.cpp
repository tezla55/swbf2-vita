#include "FlyRegion.h"

FlyRegionManager::FlyRegionManager()
    : RedRegionFactory("danger")
{
}

ListPool<RedRegion*, int> FlyRegionManager::sRegions(5);

void FlyRegionManager::Reset()
{
    sRegions.Clear();
}

void* FlyRegionManager::CreateRegion(RedRegionDesc& desc, const char* pcName) const
{
    if (desc.mTypeId != 0x70C67E32u  )
    {
        return 0;
    }

    desc.mSize.y += 1000.0f;
    RedRegion* pRegion = new RedRegion(desc);
    sRegions.Append(pRegion);
    return pRegion;
}

bool FlyRegionManager::IsInside(const PblVector3& rPoint, float fRadius)
{
    for (int i = 0; i < sRegions.GetLength(); ++i)
    {
        RedRegion region(*sRegions[i]);
        region.mSize.x += fRadius;
        region.mSize.z += fRadius;
        if (region.IsPointInside(rPoint))
        {
            return true;
        }
    }
    return false;
}

bool FlyRegionManager::RayTest(const PblVector3& rStart, const PblVector3& rEnd, float fRadius)
{
    for (int i = 0; i < sRegions.GetLength(); ++i)
    {
        RedRegion region(*sRegions[i]);
        region.mSize.x += fRadius;
        region.mSize.z += fRadius;
        if (region.DoesRayIntersect(rStart, rEnd))
        {
            return true;
        }
    }
    return false;
}
