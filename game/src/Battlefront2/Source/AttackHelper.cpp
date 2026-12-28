#include <float.h>

#include "AttackHelper.h"
#include "AILowLevel.h"
#include "AIUtil.h"
#include "Aimer.h"
#include "Controllable.h"
#include "GameLoop.h"
#include "UnitAgent.h"
#include "UnitAttackPatterns.h"
#include "UnitController.h"

#include "GameObject.h"

#include "UnitThreatManager.h"

extern PblVector3 gVectorZero;

namespace AI
{

enum VOType
{
    VOT_AcquiredTarget = 1
};

namespace VOHelper
{

int Play(VOType eType, const GameObject* pSpeaker, const GameObject* pTarget, const GameObject* pOther, float fDelay);
}

}

namespace AIUtil
{

    PblVector3 GetHisVisionTargetPos(const Controllable* pMe, const GameObject* pObj);

    bool CanSeePosition(Controllable* pMe, const PblVector3& vPos, const GameObject* pObj);
}

namespace CombatUtil
{

    bool SelectCombatResponse(Controllable* pMe, const GameObject* pTarget,
                              AttackPatterns::State* pState, float* pTime,
                              bool* pbFlag, bool bA, bool bB);
}

namespace VisionManager
{

    int GetVisualPriority(const Controllable* pMe, const GameObject* pObj);
}

namespace CombatUtil
{
bool TestWpnConstraintsPos(Controllable* pMe, const PblVector3& vAim, const PblVector3& vPos);
}

namespace
{
    inline unsigned int GameObjectHandleId(const GameObject* pObject)
    {
        return pObject->GetHandleId();
    }

    inline AILowLevel& LowLevelOf(Controller* pCtrl)
    {
        return UnitControllerPtr(pCtrl)->mLowLevel;
    }
}

AttackHelper::AttackHelper(UnitAgent* pAgent)
    : mAgent(pAgent)
{
    Reset();
}

void AttackHelper::Reset()
{
    mTargetHandle = 0;
    mWaitingForTarget = false;
    mTargetVisible = false;
    mLastTimeSeen = -1000.0f;

    mCurPriority = (float)60000;
    ResetWaitDelay();
    mAllowEnemyUnseen = false;
}

void AttackHelper::SetTarget(GameObject const* pTarget)
{
    mTargetHandle = pTarget;
    if (pTarget)
    {
        AI::VOHelper::Play(AI::VOT_AcquiredTarget, GetMe()->GetGameObject(), 0, pTarget, 0.0f);
    }
}

void AttackHelper::SetTargetInfo(GameObject const* pTarget, PblVector3 const& vPos)
{
    mTargetVisible = true;
    mLastKnownTargetPos = vPos;
    mLastTimeSeen = GameLoop::GetMissionTime();
    mCurPriority = (float)VisionManager::GetVisualPriority(GetMe(), pTarget);
    mWaitingForTarget = false;
}

bool AttackHelper::UpdateTarget()
{
    const GameObject* pVisible = mAgent->mCtrl->mThreatManager.GetVisibleObject();
    const GameObject* pOldTarget = AIUtil::GetAlivePtr(mTargetHandle, false);
    const GameObject* pTarget = pOldTarget;
    if (pTarget && !GetMe()->GetGameObject()->IsMyEnemy(pTarget))
    {
        SetTarget(pVisible);
        pTarget = AIUtil::GetAlivePtr(mTargetHandle, false);
    }
    if (!pTarget || pTarget != pVisible)
    {
        SetTarget(pVisible);
        pTarget = AIUtil::GetAlivePtr(mTargetHandle, false);
    }
    if (pTarget && pTarget == pVisible)
    {
        SetTargetInfo(pTarget, mAgent->mCtrl->mThreatManager.GetVisibleObjectPos());
    }
    else
    {
        mTargetVisible = false;
    }
    return pOldTarget != AIUtil::GetAlivePtr(mTargetHandle, false);
}

void AttackHelper::Aim()
{
    const GameObject* pTarget = AIUtil::GetAlivePtr(mTargetHandle, false);
    if (GetVisibleTarget())
    {
        AILowLevel& lowLevel = LowLevelOf(GetMe()->mCtrl);
        lowLevel.SetTarget(pTarget);
    }
    else if (pTarget)
    {
        AILowLevel& lowLevelClear = LowLevelOf(GetMe()->mCtrl);
        lowLevelClear.SetTarget(0);
        AILowLevel& lowLevelAim = LowLevelOf(GetMe()->mCtrl);
        lowLevelAim.SetAimPoint(mLastKnownTargetPos);
    }
    else
    {
        AILowLevel& lowLevelClear = LowLevelOf(GetMe()->mCtrl);
        lowLevelClear.SetTarget(0);
    }
}

void AttackHelper::Fire()
{
    bool bImmediate = false;
    bool bUponAim = false;
    const GameObject* pTarget = AIUtil::GetAlivePtr(mTargetHandle, false);
    if (pTarget)
    {
        if (mTargetVisible)
        {
            bImmediate = false;
            bUponAim = true;
        }
        else
        {
            const Aimer* pAimer = GetMe()->GetCurAimer();
            PblVector3 vLead;
            vLead = mLastKnownTargetPos;
            if (pAimer)
            {
                pAimer->GetLeadPos(mLastKnownTargetPos, gVectorZero, &vLead);
            }
            if (CombatUtil::TestWpnConstraintsPos(GetMe(), vLead, mLastKnownTargetPos) && TargetIsHiding())
            {
                bImmediate = AIUtil::CanSeePosition(GetMe(), mLastKnownTargetPos, pTarget) ? true : false;
            }
        }
    }
    AILowLevel& lowLevel = LowLevelOf(GetMe()->mCtrl);
    lowLevel.SetFireRequest(bImmediate, bUponAim);
}

bool AttackHelper::TargetIsHiding() const
{
    PblVector3 vPos = AIUtil::GetHisVisionTargetPos(GetMe(), AIUtil::GetAlivePtr(mTargetHandle, false));
    if (SquaredLength(mLastKnownTargetPos - vPos) < 9.0f)
    {
        return true;
    }
    return false;
}

void AttackHelper::SelectBestWeapon()
{
    if (!GetMe()->GetWeaponPtr(0))
    {
        return;
    }
    const GameObject* pTarget = AIUtil::GetAlivePtr(mTargetHandle, false);
    if (!pTarget)
    {
        return;
    }
    AttackPatterns::State eState;
    float fTime;
    bool bFlag;
    CombatUtil::SelectCombatResponse(GetMe(), pTarget, &eState, &fTime, &bFlag, true, false);
}

void AttackHelper::Update()
{
    UpdateTarget();
    SelectBestWeapon();
    Aim();
    Fire();
}

Controllable const* AttackHelper::GetMe() const
{
    return mAgent->mCtrl->mOwner;
}

Controllable* AttackHelper::GetMe()
{
    return mAgent->mCtrl->mOwner;
}

bool AttackHelper::HasTarget() const
{
    const GameObject* target = AIUtil::GetAlivePtr(mTargetHandle, false);
    return target != 0;
}

GameObject const* AttackHelper::GetVisibleTarget() const
{
    return mTargetVisible ? AIUtil::GetAlivePtr(mTargetHandle, false) : 0;
}

PblVector3 const& AttackHelper::GetLastSeenTargetPos() const
{
    return mLastKnownTargetPos;
}

float AttackHelper::GetLastTimeSeen() const
{
    return mLastTimeSeen;
}

GameObject const* AttackHelper::GetTarget() const
{
    return AIUtil::GetAlivePtr(mTargetHandle, false);
}

void AttackHelper::SetVisibleTarget(GameObject const* pTarget)
{
    Reset();
    mTargetHandle = pTarget;
    PblVector3 vPos = AIUtil::GetHisVisionTargetPos(GetMe(), pTarget);
    SetTargetInfo(pTarget, vPos);
}

void AttackHelper::SetWaitDelay(float fDelay)
{
    mWaitDelay = fDelay;
    if (mWaitingForTarget)
    {
        ResetWaitOverTime();
    }
}

void AttackHelper::ResetWaitDelay()
{
    mWaitDelay = 3.0f;
    if (mWaitingForTarget)
    {
        ResetWaitOverTime();
    }
}

void AttackHelper::AllowEnemyUnseen(bool bAllow)
{
    mAllowEnemyUnseen = bAllow;
    if (mWaitingForTarget)
    {
        ResetWaitOverTime();
    }
}

void AttackHelper::ResetWaitOverTime()
{
    if (mAllowEnemyUnseen)
    {
        mWaitOverTime = FLT_MAX;
    }
    else
    {
        mWaitOverTime = GameLoop::GetMissionTime() + mWaitDelay;
    }
}

extern const unsigned char kBase64DecodeValue[128] = {
    127,127,127,127,127,127,127,127,127,127,127,127,127,127,127,127,
    127,127,127,127,127,127,127,127,127,127,127,127,127,127,127,127,
    127,127,127,127,127,127,127,127,127,127,127, 62,127,127,127, 63,
     52, 53, 54, 55, 56, 57, 58, 59, 60, 61,127,127,127, 64,127,127,
    127,  0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14,
     15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,127,127,127,127,127,
    127, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
     41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51,127,127,127,127,127
};

int __cdecl DecodeBase64(unsigned char* pOutput, unsigned int uiOutputCapacity, unsigned int* pOutputSize,
                       const unsigned char* pSource, unsigned int uiSourceSize)
{
    unsigned int i;
    unsigned int uiValid = 0;
    unsigned int uiPadding = 0;
    for (i = 0; i < uiSourceSize; ++i)
    {
        unsigned int uiSpaces = 0;
        while (i < uiSourceSize && pSource[i] == ' ')
        {
            ++i;
            ++uiSpaces;
        }

        if (i == uiSourceSize)
        {
            break;
        }

        if (uiSourceSize - i >= 2 && pSource[i] == '\r' && pSource[i + 1] == '\n')
        {
            continue;
        }
        if (pSource[i] == '\n')
        {
            continue;
        }

        if (uiSpaces != 0)
        {
            return -44;
        }
        if (pSource[i] == '=' && ++uiPadding > 2)
        {
            return -44;
        }
        if (pSource[i] > 127 || kBase64DecodeValue[pSource[i]] == 127)
        {
            return -44;
        }
        if (kBase64DecodeValue[pSource[i]] < 64 && uiPadding != 0)
        {
            return -44;
        }
        ++uiValid;
    }

    if (uiValid == 0)
    {
        *pOutputSize = 0;
        return 0;
    }

    const unsigned int uiNeeded = ((uiValid * 6 + 7) >> 3) - uiPadding;
    if (!pOutput || uiNeeded > uiOutputCapacity)
    {
        *pOutputSize = uiNeeded;
        return -42;
    }

    unsigned char* pWrite = pOutput;
    unsigned int nBytes = 3;
    unsigned int nQuartet = 0;
    unsigned int quartet = 0;
    for (; i > 0; --i, ++pSource)
    {
        if (*pSource == '\r' || *pSource == '\n' || *pSource == ' ')
        {
            continue;
        }

        nBytes -= (kBase64DecodeValue[*pSource] == 64);
        quartet = (quartet << 6) | (kBase64DecodeValue[*pSource] & 63);

        if (++nQuartet == 4)
        {
            nQuartet = 0;
            if (nBytes > 0)
            {
                *pWrite++ = (unsigned char)(quartet >> 16);
            }
            if (nBytes > 1)
            {
                *pWrite++ = (unsigned char)(quartet >> 8);
            }
            if (nBytes > 2)
            {
                *pWrite++ = (unsigned char)quartet;
            }
        }
    }
    *pOutputSize = (unsigned int)(pWrite - pOutput);
    return 0;
}
