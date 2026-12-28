
extern "C" {
void Stage2Log(const char* fmt, ...);
double Stage2NowMs();
void Stage2AddSimMs(double ms);
void Stage2AddHarnMs(double ms);
void Stage2Frame(float deltaTime, float missionTime);
void Stage2CountSoldierSpawn();
void Stage2CountSoldierDeath();
void Stage2CountDamage();
void Stage2FreeFallback(void* block, void* ra0, void* ra1);
void Stage4StatusSetMission(const char* mission);
void Stage4StatusEvent(const char* what);
}
extern bool g_bNoRender;
#include <d3dx9math.h>
#include <float.h>
#include <string.h>

#include "Damageable.h"
#include "AIDifficulty.h"
#include "Character.h"
#include "CollisionObject.h"
#include "Controllable.h"
#include "Controller.h"
#include "EventInfo.h"
#include "EventManager_Object.h"
#include "FLEffect.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "MedalsMgr.h"
#include "NetGame.h"
#include "NetComm.h"
#include "NetSetup.h"
#include "ParticleEmitterObject.h"
#include "PlayerStats.h"
#include "PlayerProfile.h"
#include "ScreenFilterEffect.h"
#include "Team.h"
#include "UnitController.h"
#include "Weapon.h"

#include "ParticleEmitter.h"
#include "PebbleFL/Common/PblHandle.h"
#include "Adrenaline.h"

void Damageable::Kill()
{
}

void Damageable::Respawn()
{
}

GameObject* Damageable::GetGameObject()
{
    return 0;
}

const GameObject* Damageable::GetGameObject() const
{
    return 0;
}

extern bool netTeamDamage;

DamageOwner::DamageOwner(Character* pCharacter, GameObject* pGameObject, int iTeam,
                         const EntityClass* pClass, const WeaponClass* pWeapon, float fDamageMultiplier)
    : mCharacter(pCharacter),
      mGameObject(pGameObject),
      mTeam(iTeam),
      mClass(pClass),
      mWeapon(pWeapon),
      mDamageMultiplier(fDamageMultiplier)
{
}

Damageable::Damageable()
    : mCurHealth(FLT_MAX),
      mMaxHealth(FLT_MAX),
      mAddHealth(0.0f),
      mCurShield(0.0f),
      mMaxShield(0.0f),
      mAddShield(0.0f),
      mDisableTime(0.0f),
      mAIDamageThreshold(0.0f),
      mDamageOwner(0, 0, 0, 0, 0, 1.0f)
{
    mDamageRegionTime = 0.0f;
    mHealthType = 0;
    mIsAlive = true;
    mVanishing = false;
    mIsShielded = true;
    memset(mDamageEffect, 0, sizeof(mDamageEffect));
}

Damageable::~Damageable()
{
    for (int i = 0; i < 10; ++i)
    {
        if (!(mDamageEffect[i] == 0))
        {
            mDamageEffect[i]->DeactivateEffect();
            mDamageEffect[i] = 0;
            mDamageEffectSound[i].Stop(true);
        }
    }
}

float Damageable::sSameTeamDamageScale = 1.0f;

void Damageable::StaticInit()
{
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(0);
    if (pProfile && !NetGame::IsEnabled())
    {
        SetTeamDamageScale(pProfile->mGameOptions.mFriendlyFire / 100.0f);
    }
    else
    {
        SetTeamDamageScale(netTeamDamage ? 1.0f : 0.0f);
    }
}

void Damageable::SetTeamDamageScale(float fScale)
{
    sSameTeamDamageScale = fScale;
}

extern PblVector3 gVectorZero;
class PblMatrix;
extern PblMatrix gMatrixIdentity;
extern int gSpawnInvicibility;

bool gInvincibleAll;

namespace EventManager
{
template <>
void Event<GameObject, float>::Callback::Trigger(GameObject& item, float& param);
template <>
void Event<GameObject, DamageOwner>::Callback::Trigger(GameObject& item, DamageOwner& param);
}

void Damageable::SetCurHealth(float fHealth, bool bNotify, DamageOwner* pOwner)
{
    if (NetGame::IsEnabled() && NetGame::IsClient() && fHealth <= 0.0f)
    {
        fHealth = 0.0001f;
    }
    float fOld = mCurHealth;
    if (fOld != fHealth)
    {
        if (pOwner)
        {
            mDamageOwner = *pOwner;
        }
        float fDifference = fOld - fHealth;
        mCurHealth = fHealth;
        if (bNotify)
        {
            HealthChangeCallback(false, fDifference);
        }
        else
        {
            Damageable::HealthChangeCallback(false, 0.0f);
        }
    }
}

void Damageable::SetCurShield(float fShield, bool, DamageOwner*)
{
    float fOld = mCurShield;
    if (fOld != fShield)
    {
        mCurShield = fShield;
        ShieldChangeCallback(fOld - fShield);
    }
}

void Damageable::UpdateStatus(float fDeltaTime)
{
    if (mAddHealth != 0.0f && mCurHealth < mMaxHealth)
    {
        float fHealth = mCurHealth + mAddHealth * fDeltaTime;
        SetCurHealth(mMaxHealth > fHealth ? fHealth : mMaxHealth, true, 0);
    }
    if (mAddShield != 0.0f && mCurShield < mMaxShield)
    {
        float fShield = mCurShield + mAddShield * fDeltaTime;
        float fNew = mMaxShield;
        if (0.0f > fShield)
        {
            fNew = 0.0f;
        }
        else if (!(fShield > fNew))
        {
            fNew = fShield;
        }
        SetCurShield(fNew, true, 0);
    }
    float fTime = mDisableTime - fDeltaTime;
    mDisableTime = fTime > 0.0f ? fTime : 0.0f;
}

void Damageable::InstantDeath(const DamageOwner& owner, bool bCheckProtection)
{
    if (IsAlive())
    {
        mDamageOwner = owner;
    }
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    if (bCheckProtection)
    {
        if (gInvincibleAll)
        {
            return;
        }
        if (GameLoop::gInvincible && !NetGame::IsEnabled())
        {
            const PblList<Controllable>& list = GetGameObject()->GetControllableList();
            for (PblList<Controllable>::Itor it = list.Begin(); it != list.End(); ++it)
            {
                if (it->mPlayerId >= 0)
                {
                    return;
                }
            }
        }
    }
    if (mCurHealth > 0.0f)
    {
        GameObject* pObject = GetGameObject();
        if (pObject)
        {
            pObject->PlayDeathSound();
        }
        mCurHealth = 0.0f;
    }
    HealthChangeCallback(true, mMaxHealth);
}

void Damageable::ApplyNetClientDamage(const DamageDesc& damage, unsigned int uFlags,
                                      float fMultiplier, bool, const PblVector3&)
{
    GameObject* pObject = GetGameObject();
    float fDamage = damage.mBaseValue * fMultiplier * damage.mDamageOwner.mDamageMultiplier;
    if (damage.mDamageOwner.mTeam == ((const GameObject*)this)->GetTeam())
    {
        Character* pAttacker = damage.mDamageOwner.mCharacter;
        if (pAttacker && pAttacker->mPlayerId < 0 && pObject->GetControllable() &&
            pObject->GetControllable()->mPlayerId >= 0)
        {
            return;
        }
        fDamage = sSameTeamDamageScale * fDamage;
    }
    if ((uFlags & 2) && mMaxHealth < FLT_MAX)
    {
        float fHealthLost = damage.mHealthScale[mHealthType] * fDamage;
        if (fHealthLost > 0.0f)
        {
            bool bBigHit = fHealthLost > mCurHealth * 0.02f;
            if (bBigHit)
            {
                const PblList<Controllable>& list = pObject->GetControllableList();
                for (PblList<Controllable>::Itor it = list.Begin(); it != list.End(); ++it)
                {
                    if (it->mPlayerId < 0)
                    {
                        continue;
                    }
                    int iViewport = NetGame::GetJoystickIndex(it->mPlayerId);
                    if (iViewport >= 0 && IsAlive())
                    {
                        float fAmount;
                        if (mCurHealth > 0.0f)
                        {
                            fAmount = fHealthLost / (mCurHealth * 0.2f);
                            if (fAmount > 1.0f)
                            {
                                fAmount = 1.0f;
                            }
                        }
                        else
                        {
                            fAmount = 1.0f;
                        }
                        ScreenFilterEffect::Instance()->TimedFilter(
                            iViewport, fAmount * 0.15f + 0.15f, 0.0f, fAmount * 0.15f + 0.15f,
                            RedColor(RedColor::RED, (unsigned char)(int)(fAmount * 96.0f + 32.0f)),
                            0xDE020766  );
                    }
                }
            }
            if (IsAlive())
            {
                if (bBigHit && (uFlags & 4))
                {
                    pObject->PlayHurtSound(damage.mDamageOwner.mCharacter != 0);
                }
            }
            else
            {
                pObject->PlayDeathSound();
            }
        }
    }
}

void Damageable::ApplyDamageCommon(const DamageDesc& damage, unsigned int uFlags,
                                   float fMultiplier, bool bIsShot, const PblVector3& vPos)
{
    Stage2CountDamage();
    GameObject* pObject = GetGameObject();
    if (GameLoop::IsGameOver())
    {
        return;
    }
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        ApplyNetClientDamage(damage, uFlags, fMultiplier, bIsShot, vPos);
        return;
    }

    bool bWasAlive = IsAlive();
    if (damage.mDamageOwner.mCharacter && mMaxHealth < FLT_MAX)
    {
        Character::GetPlayerStats(damage.mDamageOwner.mCharacter).AddHit();
    }
    if (gInvincibleAll)
    {
        return;
    }
    if (GameLoop::gInvincible && !NetGame::IsEnabled())
    {
        const PblList<Controllable>& list = pObject->GetControllableList();
        for (PblList<Controllable>::Itor it = list.Begin(); it != list.End(); ++it)
        {
            if (it->mPlayerId >= 0)
            {
                return;
            }
        }
    }
    if (NetSetup::InNetGame() && pObject->GetControllable() &&
        pObject->GetControllable()->mPlayerId >= 0)
    {
        Character* pCharacter = pObject->GetControllable()->mCharacter;
        if (pCharacter && (int)(NetComm::GetTime() - pCharacter->GetSpawnTime()) < gSpawnInvicibility)
        {
            return;
        }
    }

    if (bWasAlive)
    {
        mDamageOwner = damage.mDamageOwner;
    }

    float fDamage = damage.mBaseValue * fMultiplier * damage.mDamageOwner.mDamageMultiplier;
    if (Team::sTeams[((const GameObject*)this)->GetTeam()]->GetAffiliation(damage.mDamageOwner.mTeam) > 0)
    {
        Character* pAttacker = damage.mDamageOwner.mCharacter;
        if (pAttacker && pAttacker->mPlayerId < 0 && pObject->GetControllable() &&
            pObject->GetControllable()->mPlayerId >= 0)
        {
            return;
        }
        fDamage = sSameTeamDamageScale * fDamage;
    }

    bool bDamaged = false;
    float fTotalLost = 0.0f;
    if ((uFlags & 1) && mCurShield > 0.0f && mIsShielded)
    {
        float fShieldLost = damage.mShieldScale * fDamage;
        fTotalLost = fShieldLost + 0.0f;
        if (fShieldLost > 0.0f)
        {
            bDamaged = true;
            if (fShieldLost > mCurShield)
            {
                fDamage -= mCurShield / damage.mShieldScale;
                fShieldLost = mCurShield;
            }
            else
            {
                fDamage = 0.0f;
            }
            float fShield = mCurShield - fShieldLost;
            float fFloor = mAIDamageThreshold * mMaxShield;
            mCurShield = fShield;
            Character* pAttacker = damage.mDamageOwner.mCharacter;
            if ((!pAttacker || pAttacker->mPlayerId < 0) && fFloor > 0.0f && fFloor > fShield)
            {
                if (fShield + fShieldLost >= fFloor)
                {
                    mCurShield = fShieldLost;
                }
                else
                {
                    mCurShield = fShield + fShieldLost;
                }
            }
            ShieldChangeCallback(fShieldLost);
            SpreadDamageEvent(damage, bIsShot, vPos, 0.0f, fShieldLost);
        }
    }

    if ((uFlags & 2) && mMaxHealth < FLT_MAX)
    {
        float fHealthLost = damage.mHealthScale[mHealthType] * fDamage;
        fTotalLost = fHealthLost + fTotalLost;
        if (fHealthLost > 0.0f)
        {
            float fHealth = mCurHealth - fHealthLost;
            bDamaged = true;
            float fFloor = mAIDamageThreshold * mMaxHealth;
            mCurHealth = fHealth;
            Character* pAttacker = damage.mDamageOwner.mCharacter;
            if ((!pAttacker || pAttacker->mPlayerId < 0) && fFloor > 0.0f && fFloor > fHealth)
            {
                if (fHealth + fHealthLost >= fFloor)
                {
                    mCurHealth = fFloor;
                }
                else
                {
                    mCurHealth = fHealth + fHealthLost;
                }
            }
            HealthChangeCallback(false, fHealthLost);
            SpreadDamageEvent(damage, bIsShot, vPos, fHealthLost, 0.0f);

            bool bBigHit = fHealthLost > mCurHealth * 0.02f;
            if (bBigHit)
            {
                const PblList<Controllable>& list = pObject->GetControllableList();
                for (PblList<Controllable>::Itor it = list.Begin(); it != list.End(); ++it)
                {
                    if (it->mPlayerId < 0)
                    {
                        continue;
                    }
                    int iViewport = NetGame::GetJoystickIndex(it->mPlayerId);
                    if (iViewport >= 0 && IsAlive())
                    {
                        float fAmount;
                        if (mCurHealth > 0.0f)
                        {
                            fAmount = fHealthLost / (mCurHealth * 0.2f);
                            if (fAmount > 1.0f)
                            {
                                fAmount = 1.0f;
                            }
                        }
                        else
                        {
                            fAmount = 1.0f;
                        }
                        ScreenFilterEffect::Instance()->TimedFilter(
                            iViewport, fAmount * 0.15f + 0.15f, 0.0f, fAmount * 0.15f + 0.15f,
                            RedColor(RedColor::RED, (unsigned char)(int)(fAmount * 96.0f + 32.0f)),
                            0xDE020766  );
                    }
                }
            }
            if (IsAlive())
            {
                if (bBigHit && (uFlags & 4))
                {
                    pObject->PlayHurtSound(damage.mDamageOwner.mCharacter != 0);
                }
            }
            else
            {
                pObject->PlayDeathSound();
            }
        }
    }

    if (damage.mDamageOwner.mCharacter &&
        GetGameObject()->GetGameObjectClass()->GetVehicleType() != 9 &&
        GetGameObject()->GetTeam() != damage.mDamageOwner.mTeam)
    {
        if (GetGameObject() == damage.mDamageOwner.mCharacter->GetDamagedVehicle())
        {
            damage.mDamageOwner.mCharacter->AddTotalVehicleDamage(fTotalLost);
        }
        else
        {
            damage.mDamageOwner.mCharacter->SetDamagedVehicle(GetGameObject());
        }
    }

    if (bWasAlive && bDamaged)
    {
        if (mDamageOwner.mCharacter)
        {
            mDamageOwner.mCharacter->RegisterHit(pObject->GetTeam(), fMultiplier);
        }
        EventManager::ObjectEvent::mDamage.Trigger(*pObject, mDamageOwner);
    }
}

bool Damageable::ApplyDamage(const DamageDesc& damage, const PblVector3& vDir,
                             const PblVector3& vPos, int iBodyPart, unsigned int uFlags)
{
    float fMultiplier = GetDamageMultiplier(iBodyPart);
    if (fMultiplier > 1.0f && AIDifficulty::GetProfileDifficulty() < 3)
    {
        Character* pAttacker = damage.mDamageOwner.mCharacter;
        if (!pAttacker || pAttacker->mPlayerId < 0)
        {
            fMultiplier = 1.0f;
        }
    }
    GameObject* pAttackerObject = damage.mDamageOwner.mGameObject;
    bool bWasAlive = mIsAlive;
    if (fMultiplier > 1.0f && pAttackerObject &&
        pAttackerObject->GetAffiliationToMe(GetGameObject()) < 0 &&
        damage.mHealthScale[mHealthType] >= 1.0f)
    {
        if (!(NetGame::IsEnabled() && (netEnabledNext && netClientActive)) && damage.mDamageOwner.mCharacter)
        {
            Character::GetPlayerStats(damage.mDamageOwner.mCharacter).AddCriticalShot();
        }
        FLEffectClass* pClass = FLEffect::s_EffectClasses.Find(0xD7A77563  );
        if (pClass)
        {
            FLEffectObject* pEffect = pClass->BuildEffect();
            if (pEffect)
            {
                pEffect->AttachEffectToVector(&vPos, false);
            }
        }
    }

    PblVector3 vFlat;
    vFlat.x = vDir.x;
    vFlat.y = 0.0001f;
    vFlat.z = vDir.z;
    {
        PblVector3 vNormal;
        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vNormal), reinterpret_cast<const D3DXVECTOR3*>(&vFlat));
        vFlat = vNormal;
    }
    PblVector3 vHit = GetGameObject()->GetMatrix().GetTranslation() - vFlat * 30.0f;
    ApplyDamageCommon(damage, uFlags, fMultiplier, true, vHit);

    bool bAlive = mIsAlive;
    if (bWasAlive && damage.mDamageOwner.mWeapon && damage.mDamageOwner.mCharacter &&
        pAttackerObject && pAttackerObject->GetAffiliationToMe(GetGameObject()) < 0)
    {
        short sMedalsType = damage.mDamageOwner.mWeapon->mScoreForMedalsType;
        if (sMedalsType >= 0)
        {
            MedalsMgr* pMedals = damage.mDamageOwner.mCharacter->mMedalsMgr;
            if (pMedals)
            {
                pMedals->AddMedalPoints(sMedalsType, !bAlive, fMultiplier > 1.0f, (HealthType)mHealthType,
                                        false, false, 1);
            }
        }
    }
    return bAlive;
}

bool Damageable::ApplyDamage(const DamageDesc& damage, unsigned int uFlags)
{
    ApplyDamageCommon(damage, uFlags, GetDamageMultiplier(-1), false, gVectorZero);
    return mIsAlive;
}

void Damageable::SpreadDamageEvent(const DamageDesc& damage, bool bIsShot, const PblVector3& vPos,
                                   float fHealthLost, float)
{
    if (!damage.mDamageOwner.mCharacter)
    {
        return;
    }
    GameObject* pObject = GetGameObject();
    float fShieldHit = damage.mShieldScale * damage.mBaseValue;
    float fHealthHit =
        damage.mHealthScale[pObject->mHealthType] * damage.mBaseValue;
    if (!(fShieldHit > 1.0f) && !(fHealthHit > 1.0f))
    {
        return;
    }

    if (GetGameObject()->GetControllable() &&
        GetGameObject()->GetControllable()->mCharacter)
    {
        GameObject* pOwner = GetGameObject();
        float fMaxHealth = mMaxHealth;
        pOwner->GetControllable()->mCharacter->GetAdrenaline().GetHit(fHealthHit / fMaxHealth);
    }
    damage.mDamageOwner.mCharacter->GetAdrenaline().AddHit(fHealthHit / mMaxHealth);

    if (pObject->GetControllable() && pObject->GetControllable()->mCharacter &&
        pObject->GetControllable()->mCharacter->mVehicle)
    {
        pObject = pObject->GetControllable()->mCharacter->mVehicle->GetGameObject();
    }

    const PblList<Controllable>& list = pObject->GetControllableList();
    for (PblList<Controllable>::Itor it = list.Begin(); it != list.End(); ++it)
    {
        if (it->mCtrl && it->mCtrl->IsRtti(UnitController::GetRtti()))
        {
            UnitController* pUnit = (UnitController*)it->mCtrl;
            AI::EventInfo_Damaged info(damage.mDamageOwner.mCharacter, bIsShot, vPos, fHealthLost, false);
            pUnit->SendEvent(&info);
        }
    }
}

void Damageable::HealthChangeCallback(bool, float)
{
    if (mCurHealth <= 0.0f)
    {
        mIsAlive = false;
    }
    GameObject* pObject = GetGameObject();
    EventManager::ObjectEvent::mHealthChange.Trigger(*pObject, mCurHealth);
    if (!GetGameObject())
    {
        return;
    }
    GameObjectClass* pClass = GetGameObject()->GetGameObjectClass();
    if (!pClass)
    {
        return;
    }

    float fRatio = 0.0f;
    if (mIsAlive && mMaxHealth > 0.0f)
    {
        fRatio = mCurHealth / mMaxHealth;
    }
    bool bUnbuilt = GetGameObject()->IsUnbuilt();

    if (0.0001f > mCurHealth || !mIsAlive)
    {
        for (int i = 0; i < 10; ++i)
        {
            if (!(mDamageEffect[i] == 0))
            {
                mDamageEffect[i]->DeactivateEffect();
                mDamageEffect[i] = 0;
                mDamageEffectSound[i].Stop(true);
            }
        }
        return;
    }

    for (int i = 0; i < 10; ++i)
    {
        const DamageEffectClass* pStage = pClass->GetDamageEffectClass(i);
        if (!pStage)
        {
            return;
        }
        const bool bShow = !bUnbuilt && fRatio < pStage->mPercent + 0.0001f &&
                           (pStage->mPercentStop <= 0.0f || pStage->mPercentStop - 0.0001f <= fRatio);

        if (!(mDamageEffect[i] == 0))
        {
            GameObject* pOwner = GetGameObject();
            mDamageEffectSound[i].Update(&pStage->mSound,
                                         reinterpret_cast<const PblVector3*>(&mDamageEffect[i]->m_mWorldMatrix.m[3][0]),
                                         &pOwner->GetVelocity());
            if (!bShow)
            {
                mDamageEffect[i]->DeactivateEffect();
                mDamageEffect[i] = 0;
                mDamageEffectSound[i].Stop(true);
            }
        }
        else if (bShow)
        {
            FLEffectClass* pEffectClass = FLEffect::Get(pStage->mNameHash);
            if (!pEffectClass)
            {
                continue;
            }
            mDamageEffect[i] = pEffectClass->BuildEffect();
            if (mDamageEffect[i] == 0)
            {
                continue;
            }
            if (pEffectClass->mType == 1)
            {
                ParticleEmitterObject* pEmitter = (ParticleEmitterObject*)(FLEffectObject*)mDamageEffect[i];
                pEmitter->ScaleMultiply(pStage->mScale);
                pEmitter->SetInheritVelocity(pStage->mInheritVelocity);
            }
            PblMatrix mOffset = gMatrixIdentity;
            mOffset.SetTranslation(pStage->mAttachOffset);
            const EntityGeometry* pGeometry =
                reinterpret_cast<const EntityGeometry*>(GetGameObject()->GetEntity());
            if (pStage->mHardPoint == 0)
            {
                mDamageEffect[i]->AttachEffectToObject(pGeometry, mOffset, true);
            }
            else
            {
                mDamageEffect[i]->AttachEffectToObject(pGeometry, pStage->mHardPoint, mOffset, true);
            }
            GameObject* pOwner = GetGameObject();
            const FLEffectObject* pEffect = mDamageEffect[i].operator->();
            mDamageEffectSound[i].Play(&pStage->mSound,
                                       reinterpret_cast<const PblVector3*>(&pEffect->m_mWorldMatrix.m[3][0]),
                                       &pOwner->GetVelocity(), true);
        }
    }
}

void Damageable::ShieldChangeCallback(float)
{
    GameObject* pObject = GetGameObject();
    EventManager::ObjectEvent::mShieldChange.Trigger(*pObject, mCurShield);
}

void Damageable::SetDamageRegionTime()
{
    mDamageRegionTime = GameLoop::GetMissionTime();
}

namespace EventManager
{

template <>
void Event<GameObject, DamageOwner>::Callback::Trigger(GameObject& item, DamageOwner& param)
{
    AddRef();
    if ((*this)(item, param))
    {
        Callback* pChild = (Callback*)mChild;
        if (pChild)
        {
            pChild->AddRef();
        }
        while (pChild)
        {
            if (!pChild->IsAlive())
            {
                pChild->Release();
                break;
            }
            Callback* pNext = (Callback*)pChild->mSibling;
            if (pNext)
            {
                pNext->AddRef();
            }
            pChild->Trigger(item, param);
            pChild->Release();
            pChild = pNext;
        }
    }
    Release();
}

template <>
void Event<GameObject, float>::Callback::Trigger(GameObject& item, float& param)
{
    AddRef();
    if ((*this)(item, param))
    {
        Callback* pChild = (Callback*)mChild;
        if (pChild)
        {
            pChild->AddRef();
        }
        while (pChild)
        {
            if (!pChild->IsAlive())
            {
                pChild->Release();
                break;
            }
            Callback* pNext = (Callback*)pChild->mSibling;
            if (pNext)
            {
                pNext->AddRef();
            }
            pChild->Trigger(item, param);
            pChild->Release();
            pChild = pNext;
        }
    }
    Release();
}
}

int gSpawnInvicibility = 2;
