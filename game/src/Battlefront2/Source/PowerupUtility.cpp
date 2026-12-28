#include "AmmoCounter.h"
#include "PowerupUtility.h"

#include <float.h>

#include "Controllable.h"
#include "Damageable.h"
#include "EntityDroideka.h"
#include "EntitySoldier.h"
#include "EnergyBar.h"
#include "GameObject.h"
#include "PowerupItem.h"
#include "WeaponCannonInstance.h"
#include "WeaponDispenser.h"
#include "PebbleFL/Common/PblList.h"

namespace PowerupUtility
{

static bool DoHealth(GameObject* pObject, float fHealth, bool bApply, DamageOwner* pOwner)
{
    bool bResult = false;
    if (fHealth != 0.0f)
    {
        if ((pObject->mCurHealth < pObject->mMaxHealth && pObject->mAddHealth >= 0.0f) || fHealth < 0.0f)
        {
            if (bApply)
            {
                float fNewHealth = pObject->mCurHealth + fHealth;
                pObject->SetCurHealth(fNewHealth > pObject->mMaxHealth ? pObject->mMaxHealth : fNewHealth,
                                      true, pOwner);
            }
            bResult = true;
        }
    }
    return bResult;
}

bool ApplyHealth(GameObject* pObject, float fHealth, DamageOwner* pOwner, bool bIgnoreHero)
{
    if (!bIgnoreHero && pObject->GetGameObjectClass()->mHeroFlag)
    {
        return false;
    }
    return DoHealth(pObject, fHealth, true, pOwner);
}

bool CheckHealth(GameObject* pObject, float fHealth)
{
    return DoHealth(pObject, fHealth, false, 0);
}

static bool DoAmmo(GameObject* pObject, float fAmmo, bool bSkipPowerupDispensers, bool bApply)
{
    bool bResult = false;
    if (fAmmo != 0.0f)
    {
        for (PblList<Controllable>::Itor it(pObject->GetControllableList()); it; ++it)
        {
            int iNumWeapons = it->GetWeaponCount();
            for (int i = 0; i < iNumWeapons; ++i)
            {
                Weapon* pWeapon = it->GetWeaponPtr(i);
                if (!pWeapon)
                {
                    continue;
                }
                if (bSkipPowerupDispensers &&
                    pWeapon->mClass->IsRtti(WeaponDispenserClass::rttiHashWeaponDispenserClass))
                {
                    EntityClass* pDispenseClass = ((WeaponDispenserClass*)pWeapon->mClass)->mDispenseClass;
                    if (pDispenseClass && pDispenseClass->IsRtti(PowerupItemClass::rttiHashPowerupItemClass))
                    {
                        continue;
                    }
                }

                bool bReserveNotFull = !pWeapon->m_pAmmoCounter->IsReserveFull();
                bool bClipEmpty = pWeapon->m_pAmmoCounter->mMaxClips <= 1.0f && !(pWeapon->m_pAmmoCounter->mCurClip >= 1.0f);
                bool bInfinite = pWeapon->m_pAmmoCounter->HasInfiniteAmmo();
                bool bTook;
                if (fAmmo > 0.0f && !bInfinite && (bReserveNotFull || bClipEmpty))
                {
                    bTook = true;
                    if (bApply)
                    {
                        if (bClipEmpty)
                        {
                            pWeapon->m_pAmmoCounter->UnloadClip();
                        }
                        pWeapon->m_pAmmoCounter->AddClips(fAmmo);
                    }
                }
                else
                {
                    bTook = false;
                }
                bResult |= bTook;
            }
        }
    }
    return bResult;
}

extern "C" int g_r0AmmoLog;
extern "C" void Stage4Log(const char* fmt, ...);
static void R0AmmoLog(GameObject* pObject, const char* pcWhat)
{
    for (PblList<Controllable>::Itor it(pObject->GetControllableList()); it; ++it)
    {
        for (int i = 0; i < it->GetWeaponCount(); ++i)
        {
            Weapon* pWeapon = it->GetWeaponPtr(i);
            if (!pWeapon) continue;
            const AmmoCounter* pAmmo = pWeapon->m_pAmmoCounter;
            Stage4Log("R0AMMO %s class=%08x player=%d hp=%.0f/%.0f w%d %s max=%g num=%g cur=%g state=%d", pcWhat,
                      pObject->GetGameObjectClass()->mId, it->GetPlayerId(), pObject->mCurHealth, pObject->mMaxHealth, i,
                      pWeapon->mClass->mName, pAmmo->mMaxClips, pAmmo->mNumClips, pAmmo->mCurClip, (int)pWeapon->mState);
        }
    }
}

bool ApplyAmmo(GameObject* pObject, float fAmmo, bool bSkipPowerupDispensers)
{
    if (g_r0AmmoLog && fAmmo != 0.0f) R0AmmoLog(pObject, "before");
    bool bResult = DoAmmo(pObject, fAmmo, bSkipPowerupDispensers, true);
    if (g_r0AmmoLog && fAmmo != 0.0f)
    {
        R0AmmoLog(pObject, bResult ? "TOOK" : "refused");
    }
    if (bResult)
    {
        if (pObject->GetEntityType() == ENT_SOLDIER)
        {
            ((EntitySoldier*)pObject)->TriggerAmmoGainEffect();
        }
        else if (pObject->GetEntityType() == ENT_DROIDEKA)
        {
            ((EntityDroideka*)pObject)->TriggerAmmoGainEffect();
        }
    }
    return bResult;
}

bool CheckAmmo(GameObject* pObject, float fAmmo, bool bSkipPowerupDispensers)
{
    return DoAmmo(pObject, fAmmo, bSkipPowerupDispensers, false);
}

static bool DoEnergy(GameObject* pObject, float fEnergy, bool bApply)
{
    bool bResult = false;
    if (fEnergy != 0.0f)
    {
        for (PblList<Controllable>::Itor it(pObject->GetControllableList()); it; ++it)
        {
            EnergyBar* pBar = it->GetEnergyBar();
            if (!pBar)
            {
                continue;
            }
            float fCur = pBar->m_fEnergy;
            if (fEnergy > 0.0f)
            {
                float fMax = pBar->m_pClass->m_fEnergyMax;
                if (fMax > fCur)
                {
                    float fAdd = fMax - fCur;
                    bResult = true;
                    if (fAdd > fEnergy)
                    {
                        fAdd = fEnergy;
                    }
                    if (bApply)
                    {
                        pBar->AddEnergy(fAdd);
                    }
                }
            }
            else if (fCur > 0.0f)
            {
                float fSpend = -fEnergy;
                bResult = true;
                fSpend = fCur > fSpend ? fSpend : fCur;
                if (bApply)
                {
                    pBar->SpendEnergy(fSpend);
                }
            }
        }
    }
    return bResult;
}

bool ApplyEnergy(GameObject* pObject, float fEnergy)
{
    bool bResult = DoEnergy(pObject, fEnergy, true);
    if (bResult)
    {
        if (pObject->GetEntityType() == ENT_SOLDIER)
        {
            ((EntitySoldier*)pObject)->TriggerEnergyGainEffect();
        }
        else if (pObject->GetEntityType() == ENT_DROIDEKA)
        {
            ((EntityDroideka*)pObject)->TriggerEnergyGainEffect();
        }
    }
    return bResult;
}

static bool DoBuff(GameObject* pObject, float fOffenseTimer, float fOffenseMult, float fDefenseTimer,
                   float fDefenseMult, float fHealthTimer, float fHealthRate, float fDamageTimer,
                   float fDamageRate, bool bApply)
{
    bool bResult = false;
    if (fOffenseTimer > 0.0f || fDefenseTimer > 0.0f || fHealthTimer > 0.0f || fDamageTimer > 0.0f)
    {
        if (pObject->GetDerivedRtti() == EntitySoldier::rttiHashEntitySoldier)
        {
            EntitySoldier* pSoldier = (EntitySoldier*)pObject;
            bResult = true;
            if (bApply)
            {
                if (fDamageTimer > 0.0f)
                {
                    DamageOwner owner(0, 0, 0, 0, 0, 1.0f);
                    pSoldier->DebuffDamage(fDamageTimer, fDamageRate, owner);
                }
                if (fOffenseTimer > 0.0f)
                {
                    pSoldier->BuffOffense(fOffenseTimer, fOffenseMult);
                }
                if (fDefenseTimer > 0.0f)
                {
                    pSoldier->BuffDefense(fDefenseTimer, fDefenseMult);
                }
                if (fHealthTimer > 0.0f)
                {
                    pSoldier->BuffHealth(fHealthTimer, fHealthRate);
                }
            }
        }
        else if (pObject->GetDerivedRtti() == EntityDroideka::rttiHashEntityDroideka)
        {
            EntityDroideka* pDroideka = (EntityDroideka*)pObject;
            bResult = true;
            if (bApply)
            {
                if (fDamageTimer > 0.0f)
                {
                    DamageOwner owner(0, 0, 0, 0, 0, 1.0f);
                    pDroideka->DebuffDamage(fDamageTimer, fDamageRate, owner);
                }
                if (fOffenseTimer > 0.0f)
                {
                    pDroideka->BuffOffense(fOffenseTimer, fOffenseMult);
                }
                if (fDefenseTimer > 0.0f)
                {
                    pDroideka->BuffDefense(fDefenseTimer, fDefenseMult);
                }
                if (fHealthTimer > 0.0f)
                {
                    pDroideka->BuffHealth(fHealthTimer, fHealthRate);
                }
            }
        }
    }
    return bResult;
}

bool ApplyBuff(GameObject* pObject, float fOffenseTimer, float fOffenseMult, float fDefenseTimer,
               float fDefenseMult, float fHealthTimer, float fHealthRate, float fDamageTimer,
               float fDamageRate)
{
    return DoBuff(pObject, fOffenseTimer, fOffenseMult, fDefenseTimer, fDefenseMult, fHealthTimer,
                  fHealthRate, fDamageTimer, fDamageRate, true);
}

}
