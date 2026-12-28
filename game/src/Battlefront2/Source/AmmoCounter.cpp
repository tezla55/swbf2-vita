#include "AmmoCounter.h"

#include <float.h>
#include <limits.h>
#include <stdio.h>

#include "RedEngineFL/Memory/RedMemoryPool.h"

MemoryPool AmmoCounter::sMemoryPool("AmmoCounter", sizeof(AmmoCounter));

bool AmmoCounterClass::SetProperty(unsigned int uiHash, const char* pcValue)
{
    if (uiHash != 0x7bff9ec9  )
    {
        return false;
    }

    if (sscanf(pcValue, "%d", &mRoundsPerClip))
    {
        if (mRoundsPerClip > 0)
        {
            mAmmoPerRound = 1.0f / ((float)mRoundsPerClip + 0.0001f);
            return true;
        }
        mRoundsPerClip = 0x7fffffff;
        mAmmoPerRound = 0.0f;
    }
    return true;
}

int AmmoCounter::GetMaxNumRounds() const
{
    if (m_pClass->mRoundsPerClip == INT_MAX || mMaxClips == FLT_MAX)
    {
        return INT_MAX;
    }
    return (int)((float)m_pClass->mRoundsPerClip * mMaxClips);
}

int AmmoCounter::GetNumRounds() const
{
    if (m_pClass->mRoundsPerClip == INT_MAX || mNumClips == FLT_MAX)
    {
        return INT_MAX;
    }
    return (int)((mCurClip + mNumClips) * (float)m_pClass->mRoundsPerClip);
}

bool AmmoCounter::CanExpendRounds(float fRounds) const
{
    return mCurClip >= m_pClass->mAmmoPerRound * fRounds;
}

void AmmoCounter::ExpendRounds(float fRounds)
{
    mCurClip -= m_pClass->mAmmoPerRound * fRounds;
    if (m_pClass->mAmmoPerRound > mCurClip)
    {
        mCurClip = 0.0f;
    }
}

void AmmoCounter::AddClips(float fClips)
{
    float fMaxClips = mMaxClips - (float)!IsClipEmpty();
    mNumClips += fClips;
    if (mNumClips > fMaxClips)
    {
        mNumClips = fMaxClips;
    }
}

void AmmoCounter::UnloadClip()
{
    if (mNumClips != FLT_MAX)
    {
        mNumClips += mCurClip;
    }
    mCurClip = 0.0f;
}

void AmmoCounter::UnloadClip_Unlimitted()
{
    mCurClip = 0.0f;
}

void AmmoCounter::LoadClip_Unlimitted()
{
    mCurClip = 1.0f;
}

AmmoCounter::AmmoCounter(const AmmoCounterClass* pClass, int iNumClips)
{
    m_pClass = pClass;
    float fClips = (iNumClips == 0x7fffffff) ? FLT_MAX : (float)iNumClips;
    mDefaultMaxClips = fClips;
    mMaxClips = fClips;
    m_uiRefCount = 1;
    mNumClips = fClips;
    mCurClip = 0.0f;
    LoadClip();
}

AmmoCounter* AmmoCounter::AddRef()
{
    if (!m_uiRefCount)
    {
        return 0;
    }
    ++m_uiRefCount;
    return this;
}

void AmmoCounter::LoadClip()
{
    if (mNumClips == FLT_MAX)
    {
        mCurClip = 1.0f;
    }
    else
    {
        float fClip = mCurClip + mNumClips;
        if (fClip >= 1.0f)
        {
            mNumClips -= 1.0f - mCurClip;
            mCurClip = 1.0f;
        }
        else
        {
            mCurClip = fClip;
            mNumClips = 0.0f;
        }
    }
}

AmmoCounter::~AmmoCounter()
{
    m_uiRefCount = 0;
}

unsigned int AmmoCounter::Release()
{
    if (!m_uiRefCount)
    {
        return 0;
    }
    if (m_uiRefCount == 1)
    {
        this->~AmmoCounter();
        sMemoryPool.Free(this);
        return 0;
    }
    return --m_uiRefCount;
}
