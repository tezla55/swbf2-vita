#include "AmmoCounter.h"
#include "MineHelper.h"

#include "AILowLevel.h"
#include "Controllable.h"
#include "EntityMine.h"
#include "GameLoop.h"
#include "HintManager.h"
#include "UnitAgent.h"
#include "UnitController.h"
#include "WeaponDispenser.h"
#include "GameObject.h"
#include "RedEngineFL/Application/RedTerrain.h"

namespace AI
{
enum AIAffil
{
AFFIL_ENEMY = 1, AFFIL_NEUTRAL = 2, AFFIL_ALLY = 4
}
;
}
namespace TeamManager
{
int GetObjectsInRange(const PblVector3&, float, GameObject** const, int,
                      const GameObject*, AI::AIAffil);
}

MineHelper::MineHelper(UnitAgent* pAgent)
    : HelperFsm(STATE_START, STATE_START)
{
    mAgent = pAgent;
    mNextMineCheckTime = 0.0f;
}

bool MineHelper::CheckForHintsAndInit()
{
    if (!HELPERIsValidMineLayer(GetMe()))
    {
        return false;
    }
    if (mNextMineCheckTime > GameLoop::GetMissionTime())
    {
        return false;
    }

    mNextMineCheckTime = GameLoop::GetMissionTime() + 5.0f;
    mHint = NULL;
    if (!HELPERIsMinePosNearby((const MinefieldHint**)&mHint, &mMinePos))
    {
        return false;
    }

    mHint->Reserve(GetMe()->GetGameObject());
    SetNextState(STATE_GOTO);
    FSMChangeState();
    return true;
}

void MineHelper::EnterState()
{
    switch (mCurState)
    {
    case STATE_GOTO:
    {
        mFacePos = mMinePos;
        if (RedTerrain::_bEnable)
        {
            mFacePos.y = RedTerrain::GetInterpolatedHeight(mFacePos.x, mFacePos.z) + 1.5f;
        }
        AILowLevel& rLowLevel = UnitControllerPtr(GetMe()->mCtrl)->mLowLevel;
        rLowLevel.SetNavigator_Goto(mMinePos, NULL, false, false);
        break;
    }

    case STATE_LAYMINE:
        UnitControllerPtr(GetMe()->mCtrl)->mLowLevel
            .SetNavigator_Stationary();
        mMineTimer = -1.0f;
        mLaidMine = false;
        break;
    }
}

void MineHelper::ExitState()
{
}

void MineHelper::UpdateState(float)
{
    switch (mCurState)
    {
    case STATE_GOTO:
        mHint->Reserve(GetMe()->GetGameObject());
        if (UnitControllerPtr(GetMe()->mCtrl)->mLowLevel.IsAtDest())
        {
            SetNextState(STATE_LAYMINE);
        }
        break;

    case STATE_LAYMINE:
    {
        mHint->Reserve(GetMe()->GetGameObject());
        bool bSwitching;
        if (!SetMineWpn(&bSwitching))
        {
            SetNextState(100);
        }
        else if (!bSwitching)
        {
            if (!mLaidMine)
            {
                AILowLevel& rLowLevel = UnitControllerPtr(GetMe()->mCtrl)->mLowLevel;
                rLowLevel.SetFireRequest(true, false);
                mMineTimer = GameLoop::GetMissionTime();
                mLaidMine = true;
            }
            else if (GameLoop::GetMissionTime() > mMineTimer + 3.0f)
            {
                if (!CheckForHintsAndInit())
                {
                    SetNextState(100);
                }
            }
        }
        break;
    }
    }
}

static bool sHasMines(const WeaponDispenser* pWpn)
{
    if (pWpn->m_pAmmoCounter->GetNumRounds() == 0)
    {
        return false;
    }

    int iMaxItems = ((const WeaponDispenserClass*)pWpn->mClass)->mMaxItems;
    return !iMaxItems || *pWpn->GetItemCount() < iMaxItems;
}

bool MineHelper::IsValidMineLayer(const Controllable* pMe) const
{
    for (int i = 0; i < pMe->GetWeaponCount(); ++i)
    {
        Weapon* pWpn = pMe->GetWeaponPtr(i);
        if (!pWpn || !pWpn->IsRtti(WeaponDispenser::rttiHashWeaponDispenser))
        {
            continue;
        }
        EntityClass* pDispense =
            ((const WeaponDispenserClass*)pWpn->mClass)->mDispenseClass;
        if (pDispense && pDispense->IsRtti(EntityMineClass::rttiHashEntityMineClass)
            && sHasMines((const WeaponDispenser*)pWpn))
        {
            return true;
        }
    }
    return false;
}

bool sContainsEnemyMines(const MinefieldHint* pHint, const GameObject* pMe)
{
    PblVector3 vPos = pHint->GetCollisionCenter();
    if (RedTerrain::_bEnable)
    {
        vPos.y = RedTerrain::GetInterpolatedHeight(vPos.x, vPos.z);
    }

    GameObject* apObjects[1];
    const int iCount = TeamManager::GetObjectsInRange(vPos, 6.1f, apObjects, 1,
                                                       pMe, AI::AFFIL_ENEMY);
    for (int i = 0; i < iCount; ++i)
    {
        const GameObject* pObject = apObjects[i];
        if (pObject->GetEntity()->IsRtti(EntityMine::rttiHashEntityMine))
        {
            return true;
        }
    }
    return false;
}

bool MineHelper::FindMinePos(const MinefieldHint* pHint, PblVector3* pPos) const
{
    PblVector3 vPos = pHint->GetCollisionCenter();
    if (RedTerrain::_bEnable)
    {
        vPos.y = RedTerrain::GetInterpolatedHeight(vPos.x, vPos.z);
    }

    GameObject* apObjects[30];
    const int iCount = TeamManager::GetObjectsInRange(vPos, 6.1f, apObjects, 30,
                                                       GetMe()->GetGameObject(), AI::AFFIL_ALLY);
    const PblVector3* apMinePositions[30];
    int iMineCount = 0;
    for (int i = 0; i < iCount; ++i)
    {
        const GameObject* pObject = apObjects[i];
        if (pObject->GetEntity()->IsRtti(EntityMine::rttiHashEntityMine))
        {
            apMinePositions[iMineCount++] = &pObject->GetMatrix().GetTranslation();
        }
    }
    bool bFound = false;
    for (int i = 0; i < iMineCount; ++i)
    {
        if (!bFound)
        {
            const PblVector3& vMine = *apMinePositions[i];
            const float fX = vPos.x - vMine.x;
            const float fZ = vPos.z - vMine.z;
            if (fX * fX + fZ * fZ < 5.0625f)
            {
                bFound = true;
            }
        }
    }
    if (bFound)
    {
        return false;
    }
    *pPos = vPos;
    return true;
}

bool MineHelper::HELPERIsMinePosNearby(const MinefieldHint** ppHint, PblVector3* pPos) const
{
    bool bFound = false;
    const BaseHint* apHints[3];
    int iCount = HintManager::RequestMinefieldHints(mAgent->mCtrl, GetMe()->GetMatrix().GetTranslation(),
                                                    100, 3, apHints);
    for (int i = 0; i < iCount; ++i)
    {
        const MinefieldHint* pHint = (const MinefieldHint*)apHints[i];
        if (pHint->IsReserved(GetMe()->GetGameObject()->GetTeam()))
        {
            continue;
        }
        if (sContainsEnemyMines(pHint, GetMe()->GetGameObject()))
        {
            continue;
        }

        PblVector3 vPos;
        if (FindMinePos(pHint, &vPos))
        {
            *ppHint = pHint;
            *pPos = vPos;
            bFound = true;
            break;
        }
    }
    return bFound;
}

bool MineHelper::HELPERIsValidMineLayer(const Controllable* pMe) const
{
    return IsValidMineLayer(pMe);
}

const Controllable* MineHelper::GetMe() const
{
    return mAgent->mCtrl->mOwner;
}

Controllable* MineHelper::GetMe()
{
    return mAgent->mCtrl->mOwner;
}

void MineHelper::HELPERClean()
{
    ExitState();
}

bool MineHelper::HELPERGrenadeEventInterrupt() const
{
    return true;
}

bool MineHelper::HELPERDamagedInterrupt(bool, const PblVector3&) const
{
    return true;
}

bool MineHelper::HELPERSeeEnemyInterrupt(const GameObject*) const
{
    return true;
}

bool MineHelper::HELPERHearEnemyInterrupt(const GameObject*) const
{
    return true;
}

bool MineHelper::HELPERVehicleNearbyInterrupt(const GameObject*) const
{
    return true;
}

bool MineHelper::SetMineWpn(bool* pbSwitching)
{
    *pbSwitching = false;
    Weapon* pCurrentWeapon = GetMe()->GetCurWpn();
    for (int iWeapon = 0; iWeapon < GetMe()->GetWeaponCount(); ++iWeapon)
    {
        Weapon* pWeapon = GetMe()->GetWeaponPtr(iWeapon);
        if (pWeapon->IsRtti(WeaponDispenser::rttiHashWeaponDispenser))
        {
            EntityClass* pDispenseClass = ((const WeaponDispenserClass*)pWeapon->mClass)->mDispenseClass;
            if (pDispenseClass->IsRtti(EntityMineClass::rttiHashEntityMineClass) &&
                sHasMines((WeaponDispenser*)pWeapon))
            {
                if (pCurrentWeapon != pWeapon)
                {
                    AILowLevel& rLowLevel = UnitControllerPtr(GetMe()->mCtrl)->mLowLevel;
                    rLowLevel.SetNextWeapon(iWeapon);
                    *pbSwitching = true;
                }
                return true;
            }
        }
    }
    return false;
}
