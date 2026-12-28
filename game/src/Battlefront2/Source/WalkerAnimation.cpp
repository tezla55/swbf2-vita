#include <string.h>
#include <new>
#include "WalkerAnimation.h"

#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Util/RedAnimation.h"
#include "Zephyr/Source/ZephyrAnim.h"
#include "Zephyr/Source/ZephyrAnimBank.h"
#include "Zephyr/Source/ZephyrAnimJoint.h"
#include "Zephyr/Source/ZephyrPoseStatic.h"

MemoryPool WalkerBlend::sMemoryPool("WalkerBlend", sizeof(WalkerBlend));

MemoryPool WalkerBlendUnit::sMemoryPool("WalkerBlendUnit", sizeof(WalkerBlendUnit));

WalkerBlend::WalkerBlend(int iTotal, ZephyrSkeleton<64>& rSkeleton)
    : m_bReversed(false),
      m_bFullWalkAnim(false),
      m_bBlendTransitions(false),
      mCount(0),
      mTotal(iTotal),
      mTime(0.0f),
      mSpeed(0.0f)
{
    memset(mUnits, 0, sizeof(mUnits));

    for (int i = 0; i < mTotal; ++i)
    {
        mUnits[i] = new WalkerBlendUnit;
        mUnits[i]->mPose.Open(rSkeleton);
        if (m_bReversed)
        {
            mUnits[i]->mPose.PlayAnimBackward();
        }
        else
        {
            mUnits[i]->mPose.PlayAnimForward();
        }
        mUnits[i]->mWeight = 0.0f;
    }
    mUnits[0]->mWeight = 1.0f;

    mBlendDuration = 0.0f;
    mFrameBlendFactor = 1.0f;
    mBlendFactor = 1.0f;
}

WalkerBlend::~WalkerBlend()
{
    for (int i = 0; i < mTotal; ++i)
    {
        delete mUnits[i];
    }
}

void WalkerBlend::EnableTransitionBlending(bool bEnable)
{
    m_bBlendTransitions = bEnable;
    if (!bEnable)
    {
        mBlendDuration = 0.0f;
        mFrameBlendFactor = 1.0f;
        mBlendFactor = 1.0f;
    }
}

void WalkerBlend::Reverse()
{
    m_bReversed = !m_bReversed;
    if (m_bReversed)
    {
        for (int i = 0; i < mCount; ++i)
        {
            mUnits[i]->mPose.m_bPlayingBackward = true;
        }
    }
    else
    {
        for (int i = 0; i < mCount; ++i)
        {
            mUnits[i]->mPose.m_bPlayingBackward = false;
        }
    }
}

void WalkerBlend::Blend(ZephyrPoseStatic<64>& rPose)
{
    if (mFrameBlendFactor <= 0.0f)
    {
        return;
    }

    WalkerBlendUnit* pUnit = mUnits[0];
    if (mFrameBlendFactor < 1.0f)
    {
        rPose.Blend(pUnit->mPose, pUnit->mMask, mFrameBlendFactor);
    }
    else
    {
        rPose.Set(pUnit->mPose, pUnit->mMask, false);
    }

    for (int i = 1; i < mCount; ++i)
    {
        pUnit = mUnits[i];
        if (pUnit->mWeight > 0.0f)
        {
            rPose.Blend(pUnit->mPose, pUnit->mMask, pUnit->mWeight * mFrameBlendFactor);
        }
    }
}

void WalkerBlend::Update(float fDt)
{
    if (m_bReversed)
    {
        mTime = mTime - fDt;
    }
    else
    {
        mTime = fDt + mTime;
    }

    for (int i = 0; i < mCount; ++i)
    {
        mUnits[i]->mPose.Update(fDt);
    }

    if (m_bBlendTransitions && mBlendDuration > 0.0f)
    {
        float fOld = mBlendFactor;
        float fNew = fDt / mBlendDuration + fOld;
        if (fNew >= 1.0f)
        {
            mBlendFactor = 1.0f;
            mFrameBlendFactor = 1.0f;
            mBlendDuration = 0.0f;
        }
        else
        {
            mFrameBlendFactor = (fNew - fOld) / (1.0f - fOld);
            mBlendFactor = fNew;
        }
    }
}

const PblVector3 WalkerBlend::GetMovement() const
{
    return mUnits[0]->mPose.GetRootTransDelta();
}

const ZephyrAnim* GetWalkerAnimation(const RedAnimation* const* ppAnims, int iNumAnims, unsigned int uiHash)
{
    const ZephyrAnim* pAnim = 0;
    for (int i = 0; i < iNumAnims && !pAnim; ++i)
    {
        ZephyrAnimBank* pBank = ppAnims[i]->_pZephyrAnimBank;
        pAnim = pBank ? pBank->Find(uiHash) : 0;
    }
    return pAnim;
}

WalkerAnimation::WalkerAnimation(const RedAnimation* const* ppAnims, int iNumAnims, unsigned int uiHash)
    : m_bHasTiltAnims(false), m_bFullWalkAnim(false), mSpeed(0.0f), mTimeTotal(0.0f)
{
    mAnimations = new const ZephyrAnim*[1];
    mAnimations[0] = GetWalkerAnimation(ppAnims, iNumAnims, uiHash);
    mSpeed = 0.0f;
    mTimeTotal = 0.0f;
    if (mAnimations[0])
    {
        int iNumFrames = mAnimations[0]->m_u16NumFrames;
        if (iNumFrames > 1)
        {

            mTimeTotal = (float)(iNumFrames - 1) * (1.0f / 30.0f);
            PblVector3 kTrans;
            mAnimations[0]->m_pkJoints->GetTranslationUncached(kTrans, (unsigned short)(iNumFrames - 1));
            mSpeed = kTrans.z / mTimeTotal;
        }
    }
}

const ZephyrAnim* GetWalkerAnimation(const RedAnimation* const* ppAnims, int iNumAnims, const char* pszName);

WalkerAnimation::WalkerAnimation(const RedAnimation* const* ppAnims, int iNumAnims, const char* pszNames, bool bFullWalkAnim)
    : m_bHasTiltAnims(false), m_bFullWalkAnim(bFullWalkAnim), mSpeed(0.0f), mTimeTotal(0.0f)
{
    int iCount = 0;
    char acName[52];
    char* pcName = acName;
    const ZephyrAnim* pAnims[3] = { 0, 0, 0 };
    do
    {
        if (*pszNames == '\0' || *pszNames == ' ')
        {
            *pcName = '\0';
            pcName = acName;
            pAnims[iCount++] = GetWalkerAnimation(ppAnims, iNumAnims, acName);
            if (*pszNames == '\0')
            {
                break;
            }
        }
        *pcName++ = *pszNames++;
    } while (iCount < 3);

    if (pAnims[0] && pAnims[1] && pAnims[2])
    {
        mAnimations = new const ZephyrAnim*[3];
        memcpy(mAnimations, pAnims, sizeof(pAnims));
        m_bHasTiltAnims = true;
    }
    else
    {
        mAnimations = new const ZephyrAnim*[1];
        mAnimations[0] = pAnims[0];
    }

    mSpeed = 0.0f;
    mTimeTotal = 0.0f;
    if (mAnimations[0])
    {
        int iNumFrames = mAnimations[0]->m_u16NumFrames;
        if (iNumFrames > 1)
        {
            mTimeTotal = (float)(iNumFrames - 1) * (1.0f / 30.0f);
            PblVector3 kTrans;
            mAnimations[0]->m_pkJoints->GetTranslationUncached(kTrans, (unsigned short)(iNumFrames - 1));
            mSpeed = kTrans.z / mTimeTotal;
        }
    }
}

WalkerAnimation::~WalkerAnimation()
{
    delete[] mAnimations;
}

void WalkerAnimation::Setup(WalkerBlend& rBlend, float fTime, float fBlendDuration, bool bLoop, bool bReversed)
{
    rBlend.mTime = fTime;
    const float fSpeed = mSpeed;
    rBlend.mSpeed = fSpeed;
    rBlend.m_bReversed = bReversed;
    rBlend.m_bFullWalkAnim = m_bFullWalkAnim;
    if (bReversed)
    {
        rBlend.mSpeed = fSpeed * -1.0f;
    }
    rBlend.mBlendDuration = fBlendDuration;
    if (fBlendDuration > 0.0f)
    {
        rBlend.mFrameBlendFactor = 0.0f;
        rBlend.mBlendFactor = 0.0f;
    }
    else
    {
        rBlend.mFrameBlendFactor = 1.0f;
        rBlend.mBlendFactor = 1.0f;
    }

    const ZephyrAnim* pAnim = mAnimations[0];
    if (!pAnim)
    {
        rBlend.mCount = 0;
        rBlend.mTimeTotal = 0.0f;
        return;
    }

    const float fTimeTotal = mTimeTotal;
    rBlend.mTimeTotal = fTimeTotal;
    if (bReversed)
    {
        fTime = fTimeTotal - fTime;
        rBlend.mTime = fTime;
    }
    rBlend.mCount = 1;

    ZephyrPoseDyn<64>& rPose = rBlend.mUnits[0]->mPose;
    rPose.SetLoop(bLoop);
    if (bReversed)
    {
        rPose.PlayAnimBackward();
    }
    else
    {
        rPose.PlayAnimForward();
    }
    rPose.SetAnimation(pAnim, 30.0f);
    rPose.SetCurTime(ComputeTime(fTime));
    rPose.Update(0.0f);
}

float WalkerAnimation::ComputeTime(float fTime)
{
    return 30.0f / (float)(mAnimations[0]->m_u16NumFrames - 1) * fTime;
}

void WalkerAnimationIdle::Setup(WalkerBlend& rBlend, float fTime, float fBlendDuration, bool bLoop, bool bReversed)
{
    if (!mAnimations[1] || !mAnimations[2])
    {
        WalkerAnimation::Setup(rBlend, fTime, fBlendDuration, bLoop, bReversed);
        return;
    }

    rBlend.mTime = fTime;
    const float fSpeed = mSpeed;
    rBlend.mSpeed = fSpeed;
    rBlend.m_bReversed = bReversed;
    rBlend.m_bFullWalkAnim = m_bFullWalkAnim;
    if (bReversed)
    {
        rBlend.mSpeed = fSpeed * -1.0f;
    }
    rBlend.mBlendDuration = fBlendDuration;
    if (fBlendDuration > 0.0f)
    {
        rBlend.mFrameBlendFactor = 0.0f;
        rBlend.mBlendFactor = 0.0f;
    }
    else
    {
        rBlend.mFrameBlendFactor = 1.0f;
        rBlend.mBlendFactor = 1.0f;
    }

    if (!mAnimations[0])
    {
        rBlend.mCount = 0;
        rBlend.mTimeTotal = 0.0f;
        return;
    }

    const float fTimeTotal = mTimeTotal;
    rBlend.mTimeTotal = fTimeTotal;
    if (bReversed)
    {
        fTime = fTimeTotal - fTime;
        rBlend.mTime = fTime;
    }
    rBlend.mCount = m_bHasTiltAnims ? 3 : 1;

    for (int i = 0; i < rBlend.mCount; ++i)
    {
        ZephyrPoseDyn<64>& rPose = rBlend.mUnits[i]->mPose;
        rPose.SetLoop(bLoop);
        if (bReversed)
        {
            rPose.PlayAnimBackward();
        }
        else
        {
            rPose.PlayAnimForward();
        }
        rPose.SetAnimation(mAnimations[i], 30.0f);
        rPose.SetCurTime(ComputeTime(fTime));
        rPose.Update(0.0f);
    }
}

float WalkerBlend::GetTurnState()
{
    mTurnState = (float)(mUnits[0]->mPose.m_kAnim.m_pkAnim->m_u16NumFrames - 1) * mUnits[0]->mPose.m_fCurT;
    return mTurnState;
}

void WalkerBlend::SetFrameState(float fState)
{
    if (m_bReversed)
    {
        if (mTurnState > fState)
        {
            return;
        }
    }
    else
    {
        if (fState > mTurnState)
        {
            return;
        }
    }
    for (int i = 0; i < mCount; ++i)
    {
        mUnits[i]->mPose.SetFrameNumFloat(fState);
        mUnits[i]->mPose.Update(0.0f);
    }
}

void WalkerBlend::ResetTurnState()
{
    for (int i = 0; i < mCount; ++i)
    {
        mUnits[i]->mPose.SetFrameNumFloat(mTurnState);
        mUnits[i]->mPose.Update(0.0f);
    }
}

float WalkerBlend::GetStateLimit()
{
    return (float)(mUnits[0]->mPose.m_kAnim.m_pkAnim->m_u16NumFrames - 1);
}

const ZephyrAnim* GetWalkerAnimation(const RedAnimation* const* ppAnims, int iNumAnims, const char* pszName)
{
    const unsigned int uiHash = PblTEMPHash(pszName);
    const ZephyrAnim* pAnim = 0;
    for (int i = 0; i < iNumAnims && !pAnim; ++i)
    {
        ZephyrAnimBank* pBank = ppAnims[i]->_pZephyrAnimBank;
        pAnim = pBank ? pBank->Find(uiHash) : 0;
    }
    return pAnim;
}
