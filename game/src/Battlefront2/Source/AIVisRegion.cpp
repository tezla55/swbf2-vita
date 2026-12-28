#include "AIVisRegion.h"

#include <stdio.h>
#include <string.h>

#include "CollisionObject.h"
#include "Controllable.h"
#include "Controller.h"
#include "GameObject.h"
#include "TriggerRegionManager.h"

namespace
{

    inline Controllable* GetControllable(GameObject* pObject)
    {
        return pObject->GetControllable();
    }

    const PblMatrix& GetMatrix(GameObject* pObject)
    {
        return ((CollisionObject&)(*pObject)).GetMatrix();
    }
}

ListPool<AIVisRegion*, int> AIVisRegionManager::sRegions(20);

int AIVisRegionManager::mNextUpdateRegion;

float AIVisRegion::GetVisStand()
{
    return mEnabled ? mVisStand : 1.0f;
}

float AIVisRegion::GetVisCrouch()
{
    return mEnabled ? mVisCrouch : 1.0f;
}

AIVisRegionManager::AIVisRegionManager()
    : RedRegionFactory("aivis")
{
}

void AIVisRegionManager::Reset()
{
    sRegions.Clear();
    mNextUpdateRegion = 0;
}

void* AIVisRegionManager::CreateRegion(RedRegionDesc& desc, const char* pcName) const
{
    AIVisRegion* pRegion = new AIVisRegion(desc, 1.0f, 1.0f);
    if (pRegion)
    {
        ProcessRegionName(pcName, pRegion);
        sRegions.Append(pRegion);
    }
    return pRegion;
}

void AIVisRegionManager::ReadParameter(const char* pcRegionName, const char* pcParameter,
                                       unsigned int uiIndex, unsigned int uiCount,
                                       const char* pcValue, unsigned int uiValueIndex,
                                       void* pDesc) const
{
    AIVisRegion* pRegion = (AIVisRegion*)pDesc;
    float* pfValue;
    if (_stricmp(pcParameter, "stand") == 0)
    {
        pfValue = &pRegion->mVisStand;
    }
    else if (_stricmp(pcParameter, "crouch") == 0)
    {
        pfValue = &pRegion->mVisCrouch;
    }
    else
    {
        return;
    }
    sscanf(pcValue, "%f", pfValue);
}

void AIVisRegionManager::UpdateNextRegion()
{
    if (!sRegions.GetLength())
    {
        return;
    }

    AIVisRegion* pRegion = sRegions[mNextUpdateRegion];
    GameObject* apObjects[40];
    int iCount = TriggerRegionManager::GetObjectsInRegion(pRegion, apObjects, 40);
    for (int i = 0; i < iCount; ++i)
    {
        if (apObjects[i] && GetControllable(apObjects[i]))
        {
            Controller* pController = GetControllable(apObjects[i])->mCtrl;
            if (pController && pRegion->IsPointInside(apObjects[i]->GetMatrix().GetTranslation()))
            {
                pController->SetRegionVisFactor(pRegion->GetVisCrouch(), pRegion->GetVisStand());
            }
        }
    }
    mNextUpdateRegion = (mNextUpdateRegion + 1) % sRegions.GetLength();
}
