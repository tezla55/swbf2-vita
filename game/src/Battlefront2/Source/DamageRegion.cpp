#include <stdio.h>
#include <string.h>

#include "DamageRegion.h"
#include "Damageable.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "TriggerRegionManager.h"

static inline Damageable* GetDamageable(GameObject* pObject)
{
    return (Damageable*)pObject;
}

PblList<DamageRegion> DamageRegion::sList;

DamageRegion::UpdateThread* DamageRegion::mUpdateThread;

static const char* sDamageParameterNames[8] =
{
    "damagerate",
    "personscale",
    "animalscale",
    "droidscale",
    "vehiclescale",
    "buildingscale",
    "buildingdeadscale",
    "buildingunbuiltscale"
};

bool DamageRegion::UpdateThread::Update(float fDeltaTime)
{
    DamageRegion::UpdateAll(fDeltaTime);
    return true;
}

DamageRegion::DamageRegion(RedRegionDesc& desc, const Damage& damage)
    : RedRegion(desc), mDamage(damage)
{
    sList.Add(&mDamageListNode, this);
}

void DamageRegion::Update(float fDeltaTime) const
{
    GameObject* apObjects[64];
    int iCount = TriggerRegionManager::GetObjectsInRegion(this, apObjects, 64);
    if (!iCount)
    {
        return;
    }

    DamageDesc damage(DamageOwner(NULL, NULL, 0, NULL, NULL, 1.0f), 0.0f);
    damage.mDamageOwner.mCharacter = NULL;
    damage.mDamageOwner.mGameObject = NULL;
    damage.mDamageOwner.mClass = NULL;
    damage.mDamageOwner.mTeam = 0;
    damage.mDamageOwner.mWeapon = NULL;
    damage.mDamageOwner.mDamageMultiplier = 1.0f;
    damage.mBaseValue = mDamage.damageRate * fDeltaTime;
    damage.mShieldScale = mDamage.shieldScale;
    for (int i = 0; i < 8; ++i)
    {
        damage.mHealthScale[i] = mDamage.healthScale[i];
    }

    do
    {
        --iCount;
        if (apObjects[iCount]->IsAlive() && GameLoop::GetMissionTime() > apObjects[iCount]->mDamageRegionTime)
        {
            apObjects[iCount]->SetDamageRegionTime();
            apObjects[iCount]->ApplyDamage(damage, 0xFFFFFFFB);
            apObjects[iCount]->PlayDamageRegionSound(mId);
        }
    } while (iCount);
}

void DamageRegion::ClearList()
{
    sList.Clear();
}

template void PblList<DamageRegion>::Clear();

void DamageRegion::UpdateAll(float fDeltaTime)
{
    if (fDeltaTime != 0.0f)
    {
        for (PblList<DamageRegion>::Itor it(sList); (DamageRegion*)it; ++it)
        {
            it->Update(fDeltaTime);
        }
    }
}

void DamageRegion::Create()
{
    mUpdateThread = new UpdateThread;
    mUpdateThread->ActivateThread(0, PER_FRAME);
}

void DamageRegion::Destroy()
{
    sList.Clear();
    mUpdateThread = 0;
}

void* DamageRegionFactory::CreateRegion(RedRegionDesc& desc, const char* pcName) const
{
    DamageRegion::Damage damage;
    memset(&damage, 0, sizeof(damage));
    ProcessRegionName(pcName, &damage);
    return new DamageRegion(desc, damage);
}

void DamageRegionFactory::ReadParameter(const char* pcRegionName, const char* pcParameter,
                                        unsigned int uiIndex, unsigned int uiCount,
                                        const char* pcValue, unsigned int uiValueIndex,
                                        void* pDesc) const
{
    unsigned int uiParam = GetParameterIndex(sDamageParameterNames, 8, pcParameter, uiIndex);
    if (uiParam)
    {
        sscanf(pcValue, "%f", (float*)pDesc + (uiParam - 1));
    }
}
