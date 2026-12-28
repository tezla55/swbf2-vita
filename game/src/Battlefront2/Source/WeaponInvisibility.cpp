#include <stdio.h>

#include "WeaponInvisibility.h"

#include "Character.h"
#include "Controllable.h"
#include "EnergyBar.h"
#include "EntitySoldier.h"
#include "GameObject.h"
#include "Trigger.h"
#include "PebbleFL/Common/PblRandom.h"

PblHash WeaponInvisibility::rttiHashWeaponInvisibility("WeaponInvisibility");

const char WeaponInvisibility::rttiNameWeaponInvisibility[] = "WeaponInvisibility";

PblHash WeaponInvisibilityClass::rttiHashWeaponInvisibilityClass("WeaponInvisibilityClass");

const char WeaponInvisibilityClass::rttiNameWeaponInvisibilityClass[] = "WeaponInvisibilityClass";

WeaponInvisibilityClass::WeaponInvisibilityClass(unsigned int uHash)
    : WeaponClass(uHash)
{
    mTargetSides = 0;
    mTargetTypes = 0;
    mAITargetTypes = 0;

    m_eInvisibilityTrigger = TRIGGER_TOGGLE;
    m_fInvisibilityPersistTime = 0.0f;
    m_fInvisibilityMin = 0.4f;
    m_fInvisibilityMax = 0.8f;
    m_fSpeedForInvisibilityMin = 8.0f;
    m_fSpeedForInvisibilityMax = 2.0f;
    m_fInvisibilityIncRate = 0.4f;
    m_fInvisibilityDecRate = 0.8f;
    m_fFlickerAmplitude = 0.0f;
    m_fFlickerTimeMin = 10.0f;
    m_fFlickerTimeMax = 10.0f;
    mInitialSalvoDelay = 0.6f;
    mInitialEnergyDrain = 0.0f;
}

WeaponInvisibilityClass::WeaponInvisibilityClass(WeaponInvisibilityClass* pBase, unsigned int uHash)
    : WeaponClass(pBase, uHash)
{
    m_eInvisibilityTrigger = pBase->m_eInvisibilityTrigger;
    m_fInvisibilityPersistTime = pBase->m_fInvisibilityPersistTime;
    m_fInvisibilityMin = pBase->m_fInvisibilityMin;
    m_fInvisibilityMax = pBase->m_fInvisibilityMax;
    m_fSpeedForInvisibilityMin = pBase->m_fSpeedForInvisibilityMin;
    m_fSpeedForInvisibilityMax = pBase->m_fSpeedForInvisibilityMax;
    m_fInvisibilityIncRate = pBase->m_fInvisibilityIncRate;
    m_fInvisibilityDecRate = pBase->m_fInvisibilityDecRate;
    m_fFlickerAmplitude = pBase->m_fFlickerAmplitude;
    m_fFlickerTimeMin = pBase->m_fFlickerTimeMin;
    m_fFlickerTimeMax = pBase->m_fFlickerTimeMax;
    mInitialSalvoDelay = pBase->mInitialSalvoDelay;
    mInitialEnergyDrain = pBase->mInitialEnergyDrain;
}

WeaponInvisibilityClass::~WeaponInvisibilityClass()
{
}

void WeaponInvisibilityClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x2f19df96:
        switch (PblHash(pszValue))
        {
        case 0x01fcf9b4:
        case 0x350ca8af:
            m_eInvisibilityTrigger = TRIGGER_PRESS;
            break;
        case 0x40296205:
        case 0x340ca71c:
            m_eInvisibilityTrigger = TRIGGER_TOGGLE;
            break;
        case 0xadc649b8:
        case 0x370cabd5:
            m_eInvisibilityTrigger = TRIGGER_HOLD;
            break;
        }
        break;
    case 0xfb2e6bba:
        sscanf(pszValue, "%f", &m_fInvisibilityMin);
        break;
    case 0xe54363d0:
        sscanf(pszValue, "%f", &m_fInvisibilityMax);
        break;
    case 0xe0716444:
        sscanf(pszValue, "%f", &m_fSpeedForInvisibilityMin);
        break;
    case 0xee850206:
        sscanf(pszValue, "%f", &m_fSpeedForInvisibilityMax);
        break;
    case 0xb6243814:
        sscanf(pszValue, "%f", &m_fInvisibilityIncRate);
        break;
    case 0x5d77dec4:
        sscanf(pszValue, "%f", &m_fInvisibilityDecRate);
        break;
    case 0xa591fd27:
        sscanf(pszValue, "%f", &m_fInvisibilityPersistTime);
        break;
    case 0xe91ab0b8:
        sscanf(pszValue, "%f", &m_fFlickerAmplitude);
        break;
    case 0xc2298dea:
        sscanf(pszValue, "%f", &m_fFlickerTimeMin);
        break;
    case 0xcc3d2560:
        sscanf(pszValue, "%f", &m_fFlickerTimeMax);
        break;
    case 0xc8388d9d:
        sscanf(pszValue, "%f", &mInitialSalvoDelay);
        break;
    case 0xb4932ba7:
        sscanf(pszValue, "%f", &mInitialEnergyDrain);
        break;
    default:
        WeaponClass::SetProperty(uProperty, pszValue);
        break;
    }
}

WeaponClass* WeaponInvisibilityClass::Derive(unsigned int uHash)
{
    return new WeaponInvisibilityClass(this, uHash);
}

inline float Controllable::GetEnergy() const
{
    const EnergyBar* pEnergyBar = GetEnergyBar();
    return pEnergyBar ? pEnergyBar->GetEnergy() : 0.0f;
}

Weapon* WeaponInvisibilityClass::Build(const WeaponDesc& desc)
{
    PostLoadInit();
    return new WeaponInvisibility(this, desc);
}

WeaponInvisibility::WeaponInvisibility(const WeaponInvisibilityClass* pClass, const WeaponDesc& desc)
    : Weapon(pClass, desc)
{
    m_bInvisibilityOn = false;
    m_bInvisibilityActive = false;
    m_fInvisibilityFactor = 0.0f;
    m_fInvisibilityPersistTimer = 0.0f;
    m_fInvisibilityFlickerTimer = 0.0f;
    mFired = false;
    mOwnerHealth = 0.0f;
}

WeaponInvisibility::~WeaponInvisibility()
{
}

void WeaponInvisibility::Select(unsigned int uFlags, bool bOffhand)
{
    Weapon::Select(uFlags, bOffhand);
}

void WeaponInvisibility::Deselect(unsigned int uFlags, bool bOffhand)
{
    InputInvisibilityOff();
    Weapon::Deselect(uFlags, bOffhand);
}

void WeaponInvisibility::EnterIdle()
{
    Weapon::EnterIdle();
}

bool WeaponInvisibility::UpdateIdle(float fDeltaTime)
{
    UpdateInvisibility(fDeltaTime);
    return Weapon::UpdateIdle(fDeltaTime);
}

void WeaponInvisibility::ExitIdle()
{
}

void WeaponInvisibility::EnterFire()
{
    const WeaponInvisibilityClass* pClass = (const WeaponInvisibilityClass*)mClass;
    mStateTimer = 0.0f;

    if (!m_bInvisibilityActive)
    {
        float fDrain = pClass->mInitialEnergyDrain;
        if (EnergyBar* pEnergyBar = mOwner->GetEnergyBar())
        {
            pEnergyBar->SpendEnergy(fDrain);
        }
    }
    if (pClass->m_eInvisibilityTrigger == WeaponInvisibilityClass::TRIGGER_PRESS)
    {
        float fDrain = pClass->mEnergyDrain;
        if (EnergyBar* pEnergyBar = mOwner->GetEnergyBar())
        {
            pEnergyBar->SpendEnergy(fDrain);
        }
    }

    if (pClass->m_eInvisibilityTrigger != WeaponInvisibilityClass::TRIGGER_HOLD && m_bInvisibilityActive)
    {
        if (mOwner->mPlayerId >= 0)
        {
            StopInvisibility();
            mFired = true;
            mTrigger->Clear();
            mStateLimit = 0.0f;
        }
    }
    else
    {
        mFiredFlag = 1;
        mStateLimit = pClass->mInitialSalvoDelay;
        Weapon::EnterFire();
    }
}

bool WeaponInvisibility::UpdateFire(float fDeltaTime)
{
    const WeaponInvisibilityClass* pClass = (const WeaponInvisibilityClass*)mClass;
    mStateTimer += fDeltaTime;
    if (!mSelectedFlag && pClass->m_eInvisibilityTrigger != WeaponInvisibilityClass::TRIGGER_PRESS)
    {
        mFired = true;
    }
    if (!mFired && mStateTimer >= pClass->mInitialSalvoDelay)
    {
        Fire();
        mFired = true;
    }
    UpdateInvisibility(fDeltaTime);
    return Weapon::UpdateFire(fDeltaTime);
}

void WeaponInvisibility::ExitFire()
{
    const WeaponInvisibilityClass* pClass = (const WeaponInvisibilityClass*)mClass;
    if (pClass->m_eInvisibilityTrigger == WeaponInvisibilityClass::TRIGGER_HOLD && m_bInvisibilityActive)
    {
        InputInvisibilityOff();
    }
    mFired = false;
    Weapon::ExitFire();
}

void WeaponInvisibility::EnterEmpty()
{
    StopInvisibility();
    Weapon::EnterEmpty();
}

bool WeaponInvisibility::UpdateEmpty(float fDeltaTime)
{
    return Weapon::UpdateEmpty(fDeltaTime);
}

void WeaponInvisibility::ExitEmpty()
{
}

bool WeaponInvisibility::CheckFire() const
{
    if (!mTrigger || CheckEmpty() || mFired)
    {
        return false;
    }
    return mTrigger->IsPressed();
}

bool WeaponInvisibility::CheckReload() const
{
    const WeaponInvisibilityClass* pClass = (const WeaponInvisibilityClass*)mClass;
    if (!m_bInvisibilityActive && pClass->mInitialEnergyDrain > 0.0f && mOwner &&
        pClass->mInitialEnergyDrain > mOwner->GetEnergy())
    {
        return true;
    }
    return false;
}

bool WeaponInvisibility::UpdateReload(float fDeltaTime)
{
    const WeaponInvisibilityClass* pClass = (const WeaponInvisibilityClass*)mClass;
    mStateTimer = mOwner->GetEnergy() / 100.0f;
    mStateLimit = pClass->mInitialEnergyDrain / 100.0f;
    UpdateInvisibility(fDeltaTime);
    return true;
}

bool WeaponInvisibility::CheckEmpty() const
{
    const WeaponInvisibilityClass* pClass = (const WeaponInvisibilityClass*)mClass;
    float fDrain = pClass->mEnergyDrain;
    EnergyBar* pEnergyBar = mOwner->GetEnergyBar();
    if (pEnergyBar && pEnergyBar->IsOverheating() && !(0.0f >= fDrain))
    {
        return true;
    }
    if (!m_bInvisibilityActive && mOwner && pClass->mInitialEnergyDrain > 0.0f &&
        pClass->mInitialEnergyDrain > mOwner->GetEnergy() && mState == IDLE)
    {
        return true;
    }
    return false;
}

bool WeaponInvisibility::FireDone() const
{
    if (!mFired)
    {
        return false;
    }
    const WeaponInvisibilityClass* pClass = (const WeaponInvisibilityClass*)mClass;
    if (pClass->m_eInvisibilityTrigger == WeaponInvisibilityClass::TRIGGER_HOLD && !CheckEmpty())
    {
        return mTrigger->IsRelease();
    }
    return true;
}

void WeaponInvisibility::Fire()
{
    if (((const WeaponInvisibilityClass*)mClass)->m_eInvisibilityTrigger !=
        WeaponInvisibilityClass::TRIGGER_PRESS)
    {
        InputInvisibilityOn();
        return;
    }
    InputInvisibilityOn();
    InputInvisibilityOff();
}

void WeaponInvisibility::InputInvisibilityOn()
{
    StartInvisibility();
}

void WeaponInvisibility::InputInvisibilityOff()
{
    m_fInvisibilityPersistTimer = ((const WeaponInvisibilityClass*)mClass)->m_fInvisibilityPersistTime;
    m_bInvisibilityOn = false;
}

void WeaponInvisibility::StartInvisibility()
{
    m_fInvisibilityPersistTimer = ((const WeaponInvisibilityClass*)mClass)->m_fInvisibilityPersistTime;
    m_bInvisibilityOn = true;
    m_bInvisibilityActive = true;
}

void WeaponInvisibility::StopInvisibility()
{
    m_bInvisibilityOn = false;
    m_bInvisibilityActive = false;
    m_fInvisibilityPersistTimer = 0.0f;
}

void WeaponInvisibility::StartFlicker()
{
    const WeaponInvisibilityClass* pClass = (const WeaponInvisibilityClass*)mClass;
    m_fInvisibilityFactor -= pClass->m_fFlickerAmplitude;
    if (m_fInvisibilityFactor < 0.0f)
    {
        m_fInvisibilityFactor = 0.0f;
    }
    m_fInvisibilityFlickerTimer = pClass->m_fFlickerTimeMin;
    if (pClass->m_fFlickerTimeMax > pClass->m_fFlickerTimeMin)
    {
        m_fInvisibilityFlickerTimer +=
            (pClass->m_fFlickerTimeMax - pClass->m_fFlickerTimeMin) * PblRandom::_Global.GetFloat();
    }
}

void WeaponInvisibility::UpdateInvisibility(float fDeltaTime)
{
    if (mOwner->mCharacter && mOwner->mCharacter->mCarriedFlagPtr)
    {
        StopInvisibility();
    }

    float fHealth = mOwner->GetGameObject()->mCurHealth;
    if (fHealth != mOwnerHealth)
    {
        mOwnerHealth = fHealth;
        m_fInvisibilityFactor = 0.0f;
    }

    const WeaponInvisibilityClass* pClass = (const WeaponInvisibilityClass*)mClass;
    if (m_bInvisibilityActive)
    {
        if (!m_bInvisibilityOn)
        {
            m_fInvisibilityPersistTimer -= fDeltaTime;
            if (m_fInvisibilityPersistTimer < 0.0f)
            {
                StopInvisibility();
            }
        }
        if (pClass->m_eInvisibilityTrigger != WeaponInvisibilityClass::TRIGGER_PRESS)
        {
            float fDrain = pClass->mEnergyDrain * fDeltaTime;
            EnergyBar* pEnergyBar = mOwner->GetEnergyBar();
            if (pEnergyBar && !pEnergyBar->SpendEnergy(fDrain))
            {
                StopInvisibility();
            }
        }
    }

    if (!m_bInvisibilityActive)
    {
        if (m_fInvisibilityFactor > 0.0f)
        {
            float fDec = pClass->m_fInvisibilityDecRate * fDeltaTime;
            if (fDec >= m_fInvisibilityFactor)
            {
                m_fInvisibilityFactor = 0.0f;
            }
            else
            {
                m_fInvisibilityFactor -= fDec;
            }
        }
    }
    else
    {
        const PblVector3& vVelocity = mOwner->GetGameObject()->GetVelocity();
        float fSpeedSq = vVelocity.x * vVelocity.x + vVelocity.y * vVelocity.y + vVelocity.z * vVelocity.z;
        float fMinSpeedSq = pClass->m_fSpeedForInvisibilityMin * pClass->m_fSpeedForInvisibilityMin;
        float fTarget = pClass->m_fInvisibilityMax;
        if (fSpeedSq > fMinSpeedSq)
        {
            fTarget = pClass->m_fInvisibilityMin;
        }
        else
        {
            float fMaxSpeedSq = pClass->m_fSpeedForInvisibilityMax * pClass->m_fSpeedForInvisibilityMax;
            if (fSpeedSq > fMaxSpeedSq)
            {
                float fBlend = (fMinSpeedSq - fSpeedSq) / (fMinSpeedSq - fMaxSpeedSq);
                fBlend *= fBlend;
                fTarget = (1.0f - fBlend) * pClass->m_fInvisibilityMin + fTarget * fBlend;
            }
        }

        if (fTarget > m_fInvisibilityFactor)
        {
            float fInc = pClass->m_fInvisibilityIncRate * fDeltaTime;
            if (fInc >= fTarget - m_fInvisibilityFactor)
            {
                m_fInvisibilityFactor = fTarget;
            }
            else
            {
                m_fInvisibilityFactor += fInc;
            }
        }
        else if (m_fInvisibilityFactor > fTarget)
        {
            float fDec = pClass->m_fInvisibilityDecRate * fDeltaTime;
            if (fDec >= m_fInvisibilityFactor - fTarget)
            {
                m_fInvisibilityFactor = fTarget;
            }
            else
            {
                m_fInvisibilityFactor -= fDec;
            }
        }

        if (pClass->m_fFlickerAmplitude > 0.0f)
        {
            m_fInvisibilityFlickerTimer -= fDeltaTime;
            if (m_fInvisibilityFlickerTimer <= 0.0f)
            {
                StartFlicker();
            }
        }
    }

    if (mOwner->GetGameObject()->GetEntityType() == ENT_SOLDIER)
    {
        ((EntitySoldier*)mOwner->GetGameObject()->GetEntity())
            ->SetInvisibilityFactor(m_fInvisibilityFactor);
    }
}
