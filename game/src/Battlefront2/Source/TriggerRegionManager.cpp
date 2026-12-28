#include "TriggerRegionManager.h"

#include <float.h>
#include <string.h>

#include "CollisionObject.h"
#include "CollisionManager.h"
#include "Damageable.h"
#include "Entity.h"
#include "EntityCarrier.h"
#include "GameObject.h"
#include "NetGame.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Util/RedRegion.h"

static inline CollisionObject* GetCollisionObject(GameObject* pObject)
{
    return &(CollisionObject&)(*pObject);
}

static inline Damageable* GetDamageable(GameObject* pObject)
{
    return &(Damageable&)(*pObject);
}

TriggerRegionManager* TriggerRegionManager::sInstance;

TriggerRegionManager::TriggerRegionManager()
{
    ActivateThread(-10, PER_TURN);
    memset(mTriggerRegions, 0, sizeof(mTriggerRegions));
    mSinkHeight = -FLT_MAX;
    mLandingRegionsExist = false;
}

TriggerRegionManager::~TriggerRegionManager()
{
    DeactivateThread();
}

bool TriggerRegionManager::Create()
{
    if (sInstance)
    {
        return false;
    }
    sInstance = new TriggerRegionManager;
    return true;
}

bool TriggerRegionManager::Destroy()
{
    if (sInstance)
    {
        delete sInstance;
        sInstance = 0;
        return true;
    }
    return false;
}

void TriggerRegionManager::CreateClient()
{
    if (sInstance && NetGame::IsOneWorld())
    {
        sInstance->DeactivateThread();
        sInstance->ActivateThread(-10, PER_TURN);
    }
}

void TriggerRegionManager::DestroyClient()
{
}

void TriggerRegionManager::InitialUpdate()
{
}

int TriggerRegionManager::GetObjectsInRegion(const RedRegion* pRegion, GameObject** const ppObjects,
                                             int iMaxObjects)
{
    if (!pRegion)
    {
        return 0;
    }
    return CollisionManager::GetObjectsInRegion(*pRegion, ppObjects, iMaxObjects, 0,
                                                COLL_ITEM | COLL_SOFT | COLL_RIGID);
}

void TriggerRegionManager::TriggerDeath(GameObject* pObject)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    pObject->InstantDeath(DamageOwner(0, 0, 0, 0, 0, 1.0f), false);
}

void TriggerRegionManager::ApplyTempDeathRegion(const RedRegion* pRegion)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    GameObject* apObjects[64];
    int iCount = GetObjectsInRegion(pRegion, apObjects, 64);
    for (int i = 0; i < iCount; ++i)
    {
        TriggerDeath(apObjects[i]);
    }
}

bool TriggerRegionManager::Update(float)
{
    mLandingRegionsExist = false;
    for (int i = 0; i < 32; ++i)
    {
        TriggerRegionData& data = mTriggerRegions[i];
        if (!data.mRegion)
        {
            continue;
        }
        if (data.mType == TRIGGER_LANDING)
        {
            mLandingRegionsExist = true;
        }

        GameObject* apObjects[64];
        int iCount = GetObjectsInRegion(data.mRegion, apObjects, 64);
        for (int j = 0; j < iCount; ++j)
        {
            switch (data.mType)
            {
            case TRIGGER_DEATH:
                TriggerDeath(apObjects[j]);
                break;
            case TRIGGER_SINK:
                TriggerDeath(apObjects[j]);
                break;
            case TRIGGER_LANDING:
                if (((Entity*)apObjects[j])->IsRtti(EntityFlyer::rttiHashEntityFlyer))
                {
                    EntityFlyer* pFlyer = (EntityFlyer*)apObjects[j];
                    pFlyer->SetInLandingRegion(data.mRegion->GetIntersectionFactor(
                        pFlyer->GetCollisionCenter(), pFlyer->GetCollisionRadius()));
                }
                break;
            }
        }
    }
    return true;
}

void TriggerRegionManager::AddDeathRegion(const char* pcName)
{
    if (!NetGame::IsEnabled() || NetGame::IsHost())
    {
        AddRegion(pcName, TRIGGER_DEATH);
    }
}

void TriggerRegionManager::AddLandingRegion(const char* pcName)
{
    if (!NetGame::IsEnabled() || !NetGame::IsClient())
    {
        AddRegion(pcName, TRIGGER_LANDING);
    }
}

void TriggerRegionManager::AddSinkRegion(const char* pcName)
{
    if (!NetGame::IsEnabled() || NetGame::IsHost())
    {
        AddRegion(pcName, TRIGGER_SINK);
    }
}

void TriggerRegionManager::AddRegion(const char* pcName, TriggerType eType)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    RedRegion* pRegion = RedRegion::Find(PblHash(pcName));
    if (!pRegion)
    {
        return;
    }
    if (pRegion->mType == PblRegion::type_plane && eType == TRIGGER_SINK)
    {
        PblVector3 vPosition;
        vPosition = pRegion->mMatrix.GetTranslation();
        mSinkHeight = vPosition.y;
        return;
    }
    for (int i = 0; i < 32; ++i)
    {
        if (!mTriggerRegions[i].mRegion)
        {
            mTriggerRegions[i].mRegion = pRegion;
            mTriggerRegions[i].mType = eType;
            return;
        }
    }
}

void TriggerRegionManager::RemoveRegion(const char* pcName)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    for (int i = 0; i < 32; ++i)
    {
        if (mTriggerRegions[i].mRegion && mTriggerRegions[i].mRegion->mId == PblHash(pcName))
        {
            mTriggerRegions[i].mRegion = 0;
        }
    }
}

TriggerRegionManager::TriggerRegionData* TriggerRegionManager::GetTriggerRegionData(int iIndex)
{
    if ((unsigned int)iIndex <= 31 && mTriggerRegions[iIndex].mRegion)
    {
        return &mTriggerRegions[iIndex];
    }
    return 0;
}
