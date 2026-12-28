#include "SnipeHelper.h"

#include "AILowLevel.h"
#include "AIUtil.h"
#include "AttackHelper.h"
#include "CollisionObject.h"
#include "ConnectivityGraph.h"
#include "Controllable.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "HintManager.h"
#include "UnitAgent.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblHeap.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblMatrix.h"

bool SnipeHelper::HELPERGrenadeEventInterrupt() const
{
    return true;
}

namespace AI
{

enum AIAffil
{
    AFFIL_ENEMY = 1,
    AFFIL_NEUTRAL = 2,
    AFFIL_ALLY = 4,
    AFFIL_ALLYNEUTRAL = 6,
    AFFIL_ALL = 7
};
}

namespace TeamManager
{

    int GetObjectsInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                          int iMax, const GameObject* pIgnore, AI::AIAffil eAffil);

    int GetApproxObjectsAlongLine(const PblVector3& vStart, const PblVector3& vEnd, float fRadius,
                                  GameObject** const ppObjects, int iMax, const GameObject* pIgnore,
                                  AI::AIAffil eAffil);
}

static float FOV_ANGLE = 2.70526028f;

namespace
{

    inline const CollisionObject* GetCollisionObject(const GameObject* pObj)
    {
        return (const CollisionObject*)pObj;
    }

    inline float DistSq(const PblVector3& a, const PblVector3& b)
    {
        float fX = a.x - b.x;
        float fY = a.y - b.y;
        float fZ = a.z - b.z;
        return fX * fX + fY * fY + fZ * fZ;
    }
}

SnipeHelper::SnipeHelper(UnitAgent* pOwner)
    : HelperFsm(STATE_START, STATE_START)
    , mOwner(pOwner)
{
    mNextHintCheckTime = 0.0f;
}

bool SnipeHelper::LookForSnipeHintAndInit()
{
    if (mCurState == 0 || mCurState == STATE_START || mCurState == 100)
    {
        if (AIUtil::IsSniperGuy(GetMe()->GetGameObject()))
        {
            if (AIUtil::IsSnipeHintNearby(GetMe()->GetGameObject(), *this, (const SnipeHint**)&mHint,
                                          &mNextHintCheckTime))
            {
                HELPERInit(mHint);
                return true;
            }
        }
    }
    return false;
}

void SnipeHelper::HELPERInit(const SnipeHint* pHint)
{
    mHint = const_cast<SnipeHint*>(pHint);
    mHint->Reserve(GetMe()->GetGameObject());
    mOverrideDefaultFacePos = false;
    mHeight = HEIGHT_STAND;
    SetNextState(STATE_GOTO);
    FSMChangeState();
}

void SnipeHelper::EnterState()
{
    switch (mCurState)
    {
    case STATE_GOTO:
        mOwner->GetLowLevel().SetNavigator_Goto(mHint->GetCollisionCenter(), NULL, true, false);
        break;
    case STATE_SNIPE:
        mHeight = mHint->GetRandomPrimaryStance();
        mCheckTime = 0.0f;
        mSnipeTimer = AIUtil::GetRandomFloat(60.0f, 120.0f) + GameLoop::GetMissionTime();
        break;
    }
}

void SnipeHelper::ExitState()
{
    mOverrideDefaultFacePos = false;
    mHeight = HEIGHT_STAND;
    mOverrideFaceTarget = false;
}

void SnipeHelper::UpdateState(float dt)
{
    switch (mCurState)
    {
    case STATE_GOTO:
        mHint->Reserve(GetMe()->GetGameObject());
        if (mOwner->GetLowLevel().IsNavigatorInProgress())
        {
            break;
        }
        if (DistSq(GetMe()->GetMatrix().GetTranslation(), mHint->GetCollisionCenter()) < 4.0f)
        {
            SetNextState(STATE_SNIPE);
        }
        else
        {
            SetNextState(100);
        }
        break;

    case STATE_SNIPE:
    {
        if (GameLoop::GetMissionTime() > mSnipeTimer)
        {
            SetNextState(100);
            return;
        }

        if (GameLoop::GetMissionTime() > mCheckTime)
        {
            mCheckTime = GameLoop::GetMissionTime() + 15.0f;
            if (!IsHintSuitable(mHint, NULL))
            {
                mHint = const_cast<SnipeHint*>(FindSnipeHint());
                if (mHint)
                {
                    mHint->Reserve(GetMe()->GetGameObject());
                    SetNextState(STATE_GOTO);
                }
                else
                {
                    SetNextState(100);
                }
                break;
            }
        }

        mHint->Reserve(GetMe()->GetGameObject());
        PblVector3 vZ = AIUtil::GetSafeNormal(mHint->GetZAxis());
        PblVector3 vMyPos = GetMe()->GetMatrix().GetTranslation();

        PblVector3 vTarget;
        if (GetAttackHelper()->GetVisibleTarget())
        {
            vTarget = GetAttackHelper()->GetVisibleTarget()->GetMatrix().GetTranslation();
        }
        else if (GetAttackHelper()->HasTarget())
        {
            vTarget = GetAttackHelper()->GetLastSeenTargetPos();
        }
        else
        {
            vTarget = PblVector3(vZ.x * 10.0f + vMyPos.x, vZ.y * 10.0f + vMyPos.y, vZ.z * 10.0f + vMyPos.z);
        }

        if (IsWithinSnipeFOV(vTarget))
        {
            mDefaultFacePos = PblVector3(vZ.x * 10.0f + vMyPos.x, vZ.y * 10.0f + vMyPos.y, vZ.z * 10.0f + vMyPos.z);
            mOverrideFaceTarget = false;
            mOverrideDefaultFacePos = true;
        }
        else
        {
            mOverrideFaceTarget = true;
            mOwner->GetLowLevel().SetHeight(mHeight);
            mOwner->GetLowLevel().SetHeading(
                PblVector3(vZ.x * 10.0f + vMyPos.x, vZ.y * 10.0f + vMyPos.y, vZ.z * 10.0f + vMyPos.z), 0.0f);
        }
        GetMe()->SetWpnDistFactor(2.0f);
        break;
    }
    }

    if (!HELPERGetOverrideFaceTarget())
    {
        ControllableHeight eHeight = HELPERGetHeight();
        if (HELPERGetOverrideDefaultFacePos())
        {
            mOwner->FaceTarget(eHeight, HELPERGetDefaultFacePos());
        }
        else
        {
            mOwner->FaceTarget(eHeight);
        }
    }
}

bool SnipeHelper::IsWithinSnipeFOV(const PblVector3& vPos) const
{
    PblVector3 vZ = AIUtil::GetSafeNormal(mHint->GetZAxis());
    PblVector3 vMyPos = GetMe()->GetMatrix().GetTranslation();
    PblVector3 vDir = AIUtil::GetSafeNormal(PblVector3(vPos.x - vMyPos.x, vPos.y - vMyPos.y, vPos.z - vMyPos.z));
    return vDir.x * vZ.x + vZ.y * vDir.y + vZ.z * vDir.z > PblMath::Cos(FOV_ANGLE * 0.5f);
}

bool SnipeHelper::IsHintSuitable(const SnipeHint* pHint, const Team* pTeam) const
{

    if (AIUtil::IsEndGame(0))
    {
        return false;
    }

    float fDist = AIUtil::gSnipeSuitabilityDist;
    const GameObject* pMe = GetMe()->GetGameObject();
    PblVector3 vHintPos = pHint->GetCollisionCenter();
    const PblVector3& vZ = pHint->GetZAxis();
    PblVector3 vPos = vZ * fDist + vHintPos;

    GameObject* apObjects[1200];
    int iCount = TeamManager::GetObjectsInRange(vPos, fDist, apObjects, 1200, pMe, AI::AFFIL_ENEMY);
    for (int i = 0; i < iCount; ++i)
    {
        if (AIUtil::IsValidEnemy(pMe, apObjects[i]))
        {
            break;
        }
    }
    return true;
}

const SnipeHint* SnipeHelper::FindSnipeHint() const
{
    const GameObject* pMe = GetMe()->GetGameObject();
    PblVector3 vMyPos = GetMe()->GetMatrix().GetTranslation();

    PblHeap<const BaseHint*, float>::RECORD aPool[21];
    PblHeap<const BaseHint*, float> heap(20, 0.0f, aPool);

    const BaseHint* apHints[20];
    int iCount = HintManager::RequestSnipeHints(mOwner->mCtrl, vMyPos, 100, 20, apHints);
    for (int i = 0; i < iCount; ++i)
    {
        heap.Push(apHints[i], -DistSq(vMyPos, apHints[i]->GetCollisionCenter()));
    }

    int iObjects;
    int iTried = 0;
    while (!heap.IsEmpty())
    {
        const SnipeHint* pHint = (const SnipeHint*)heap.Get(0);
        heap.Pop();

        if (!AIUtil::IsHintAvailable(pMe, pHint))
        {
            continue;
        }
        if (iTried++ > 10)
        {
            break;
        }
        if (!IsHintSuitable(pHint, NULL))
        {
            continue;
        }

        PblVector3 vHintPos = pHint->GetCollisionCenter();
        GameObject* apObjects[1200];
        iObjects = TeamManager::GetApproxObjectsAlongLine(vMyPos, vHintPos, 12.0f, apObjects, 1200,
                                                          pMe, AI::AFFIL_ENEMY);
        bool bBlocked = false;
        for (int j = 0; j < iObjects; ++j)
        {
            if (AIUtil::IsValidEnemy(pMe, apObjects[j]))
            {
                bBlocked = true;
                break;
            }
        }
        if (bBlocked)
        {
            continue;
        }

        ConnectivityGraph* pGraph =
            ConnectivityGraphManager::GetWorldGraph((ConnectivityGraph::ProhibitFlag)AIUtil::GetAIType(pMe));
        if (!pGraph ||
            pGraph->CanGetThereFromHere_QuickButNotSoPerfectlyAccurateTest(mOwner->mCtrl, pHint->GetCollisionCenter()))
        {
            return pHint;
        }
    }
    return NULL;
}

const SnipeHint* SnipeHelper::HELPERFindSnipeHint() const
{
    return FindSnipeHint();
}

bool SnipeHelper::HELPERGetOverrideDefaultFacePos() const
{
    return mOverrideDefaultFacePos;
}

bool SnipeHelper::HELPERGetOverrideFaceTarget() const
{
    return mOverrideFaceTarget;
}

const PblVector3& SnipeHelper::HELPERGetDefaultFacePos() const
{
    return mDefaultFacePos;
}

ControllableHeight SnipeHelper::HELPERGetHeight() const
{
    return mHeight;
}

bool SnipeHelper::HELPERDamagedInterrupt(bool b, const PblVector3& vPos) const
{
    return !(mCurState == STATE_SNIPE && b && IsWithinSnipeFOV(vPos));
}

bool SnipeHelper::HELPERSeeEnemyInterrupt(const GameObject* pEnemy) const
{
    if (!pEnemy || mCurState != STATE_SNIPE)
    {
        return true;
    }
    if (IsWithinSnipeFOV(pEnemy->GetMatrix().GetTranslation()))
    {
        return false;
    }
    bool bClose = SquaredLength(pEnemy->GetMatrix().GetTranslation() - GetMe()->GetMatrix().GetTranslation()) < 1600.0f;
    return bClose;
}

bool SnipeHelper::HELPERHearEnemyInterrupt(const GameObject* pEnemy) const
{
    return mCurState != STATE_SNIPE || !IsWithinSnipeFOV(pEnemy->GetMatrix().GetTranslation());
}

bool SnipeHelper::HELPERVehicleNearbyInterrupt(const GameObject* pVehicle) const
{
    return false;
}

template void PblHeap<const BaseHint*, float>::Pop();

void SnipeHelper::HELPERClean()
{
    ExitState();
    mCurState = 100;
    mNextState = 100;
}
