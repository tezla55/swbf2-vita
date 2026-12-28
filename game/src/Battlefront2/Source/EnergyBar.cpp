#include "EnergyBar.h"

#include <stdio.h>

MemoryPool EnergyBar::sMemoryPool("EnergyBar", sizeof(EnergyBar));

void EnergyBarClass::Init(float fEnergyMax, float fEnergyOverheat)
{
    if (!(fEnergyMax > 0.0f))
    {
        fEnergyMax = 0.0f;
    }

    m_fEnergyMax = fEnergyMax;

    if (0.0f > fEnergyOverheat)
    {
        fEnergyOverheat = 0.0f;
    }
    else if (fEnergyOverheat > fEnergyMax)
    {
        fEnergyOverheat = fEnergyMax;
    }
    m_fEnergyOverheat = fEnergyOverheat;
}

bool EnergyBarClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x97105D6A:
        sscanf(pszValue, "%f", &m_fEnergyMax);
        if (0.0f > m_fEnergyMax)
        {
            m_fEnergyMax = 0.0f;
        }
        else if (m_fEnergyOverheat > m_fEnergyMax)
        {
            m_fEnergyOverheat = m_fEnergyMax;
        }
        return true;

    case 0x5621511E:
        sscanf(pszValue, "%f", &m_fEnergyOverheat);
        if (m_fEnergyOverheat >= 1.0f)
        {
            m_fEnergyOverheat = 0.0f;
        }
        else if (m_fEnergyOverheat <= 0.0f)
        {
            m_fEnergyOverheat = 1.0f;
        }
        else
        {
            m_fEnergyOverheat = 1.0f - m_fEnergyOverheat;
        }
        return true;

    case 0xA733FBF5:
    case 0xF03FFABB:
        sscanf(pszValue, "%f", &m_fEnergyOverheat);
        if (0.0f > m_fEnergyOverheat)
        {
            m_fEnergyOverheat = 0.0f;
        }
        else if (m_fEnergyOverheat > m_fEnergyMax)
        {
            m_fEnergyMax = m_fEnergyOverheat;
        }
        return true;
    }
    return false;
}

EnergyBar* EnergyBar::AddRef()
{
    if (!m_uiRefCount)
    {
        return 0;
    }
    ++m_uiRefCount;
    return this;
}

void EnergyBarClass::SetPropertyEnergyCost(float fCost)
{
    if (fCost > -m_fEnergyMin)
    {
        m_fEnergyMin = -fCost;
    }
}

void EnergyBar::AddEnergy(float fEnergy)
{
    m_fEnergy += fEnergy;
    if (m_fEnergy >= m_pClass->m_fEnergyOverheat)
    {
        m_bOverheat = 0;
        if (m_fEnergy > m_pClass->m_fEnergyMax)
        {
            m_fEnergy = m_pClass->m_fEnergyMax;
        }
    }
}

void EnergyBar::SetEnergy(float fEnergy)
{
    m_fEnergy = fEnergy;
    if (0.0f > fEnergy)
    {
        m_bOverheat = 1;
        if (m_pClass->m_fEnergyMin > fEnergy)
        {
            m_fEnergy = m_pClass->m_fEnergyMin;
        }
    }
    else if (fEnergy >= m_pClass->m_fEnergyOverheat)
    {
        m_bOverheat = 0;
        if (fEnergy > m_pClass->m_fEnergyMax)
        {
            m_fEnergy = m_pClass->m_fEnergyMax;
        }
    }
}

EnergyBar::~EnergyBar()
{
    m_uiRefCount = 0;
}

bool EnergyBar::SpendEnergy(float fEnergy)
{
    if (fEnergy <= 0.0f)
    {
        return true;
    }
    if (m_bOverheat)
    {
        return false;
    }
    m_fEnergy -= fEnergy;
    if (0.0f > m_fEnergy)
    {
        m_bOverheat = 1;
        if (m_pClass->m_fEnergyMin > m_fEnergy)
        {
            m_fEnergy = m_pClass->m_fEnergyMin;
        }
    }
    return true;
}

unsigned int EnergyBar::Release()
{
    if (!m_uiRefCount)
    {
        return 0;
    }
    if (m_uiRefCount == 1)
    {
        this->~EnergyBar();
        sMemoryPool.Free(this);
        return 0;
    }
    return --m_uiRefCount;
}
