#include <d3dx9math.h>

#include "EntityHover.h"
#include "VehicleCoverHelper.h"
#include "AILowLevel.h"
#include "AIUtil.h"
#include "AttackHelper.h"
#include "Character.h"
#include "CollisionObject.h"
#include "Controllable.h"
#include "Entity.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "HintManager.h"
#include "UnitAgent.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblRandom.h"

#include <float.h>
#include <math.h>
#include <stddef.h>

namespace CombatUtil
{
    float GetWeaponMaxRange(const Controllable* pMe);
}

namespace
{

    inline AILowLevel& GetLowLevel(UnitController* pCtrl)
    {
        return pCtrl->mLowLevel;
    }

    inline AttackHelper* GetAttackHelper(UnitAgent* pOwner)
    {
        return &pOwner->mAttackHelper;
    }

    inline CollisionObject* GetCollisionObject(GameObject* pObj)
    {
        return pObj->GetCollisionObject();
    }

    inline const CollisionObject* GetCollisionObject(const GameObject* pObj)
    {
        return pObj->GetCollisionObject();
    }
}

VehicleCoverHelper::VehicleCoverHelper(UnitAgent* pOwner)
    : HelperFsm(STATE_START, STATE_START), mOwner(pOwner)
{
    mHint = NULL;
}

bool VehicleCoverHelper::CheckForHintAndInit(const GameObject* pTarget)
{
    if (!GetMe()->GetEntity()->IsRtti(EntityHover::rttiHashEntityHover))
    {
        return false;
    }

    mVehicleCoverTarget.mObject = pTarget;
    mVehicleCoverTarget.mSavedHandleId = pTarget ? pTarget->GetHandleId() : 0;
    mHint = const_cast<VehicleCoverHint*>(FindHint());
    if (!mHint)
    {
        return false;
    }

    mHint->Reserve(GetMe()->GetGameObject());
    mNextHintCheck = GameLoop::GetMissionTime() + 5.0f;
    mNewHintCheck = (float)AIUtil::GetRandomInt(10, 20) + GameLoop::GetMissionTime();
    SetNextState(STATE_GOTO);
    FSMChangeState();
    return true;
}

void VehicleCoverHelper::EnterState()
{
    switch (mCurState)
    {
    case STATE_GOTO:
    {

        mHint->Reserve(GetMe()->GetGameObject());
        PblVector3 vMe = mOwner->GetMe()->GetMatrix().GetTranslation();
        const PblVector3& vHint = mHint->GetCollisionCenter();
        PblVector3 vDir = vHint - vMe;
        float fDist = Length(vDir);
        PblVector3 vNorm = Normalize(vDir);
        fDist += 4.0f;
        PblVector3 vDest = vNorm * fDist + vMe;
        GetLowLevel(GetCtrl()).SetNavigator_Goto(vDest, NULL, false, false);
        GetLowLevel(GetCtrl()).SetHeight(HEIGHT_WALK);
        GetLowLevel(GetCtrl()).mAllowHoverStrafe = true;
        GetAttackHelper(mOwner)->AllowEnemyUnseen(true);
        break;
    }
    case STATE_COVERED:
    {
        mTimer = (float)AIUtil::GetRandomInt(2, 4) + GameLoop::GetMissionTime();
        GetAttackHelper(mOwner)->AllowEnemyUnseen(true);
        mOwner->GetLowLevel().SetNavigator_Stationary();
        if (!GetAttackHelper(mOwner)->GetVisibleTarget())
        {

            const Character* pPlayer = mOwner->mCtrl->mLodHumanPlayer;
            if (pPlayer && pPlayer->GetControllable() && pPlayer->GetControllable()->GetGameObject() &&
                (PblRandom::GetGlobalInt() & 3) == 1)
            {
                mOwner->GetLowLevel().HeadLook_Object(pPlayer->GetControllable()->GetGameObject(),
                                                      0.2f, 1.0f, 0.3f);
            }
        }
        break;
    }
    case STATE_POP_UP:
        mTimer = (float)AIUtil::GetRandomInt(2, 6) + GameLoop::GetMissionTime();
        mOwner->GetLowLevel().SetAlert();
        break;
    case STATE_STEP_OUT:
    {

        mTimer = (float)AIUtil::GetRandomInt(4, 7) + GameLoop::GetMissionTime();
        const PblVector3& vZ = mHint->GetZAxis();
        PblVector3 vSide = CrossProduct(vZ, gVectorUnitY);
        int iSide = mHint->GetRandomSidestep() == BaseHint::STEP_LEFT ? -1 : 1;
        float fRadius = GetCollisionObject(GetMe()->GetGameObject())->GetCollisionRadius();
        float fDist = AIUtil::GetRandomFloat(fRadius * 2.0f, fRadius * 3.0f) * (float)iSide;
        PblVector3 vDest = mHint->GetCollisionCenter() + fDist * vSide;
        GetLowLevel(GetCtrl()).SetNavigator_Goto(vDest, NULL, false, false);
        GetLowLevel(GetCtrl()).mAllowHoverStrafe = true;
        GetLowLevel(GetCtrl()).SetHeight(HEIGHT_WALK);
        mOwner->GetLowLevel().SetAlert();
        GetAttackHelper(mOwner)->SetWaitDelay(10.0f);
        break;
    }
    }
}

void VehicleCoverHelper::ExitState()
{
    switch (mCurState)
    {
    case STATE_GOTO:
    case STATE_COVERED:
        mOwner->mAttackHelper.AllowEnemyUnseen(false);
        break;
    case STATE_STEP_OUT:
        mOwner->mAttackHelper.ResetWaitDelay();
        break;
    }
}

void VehicleCoverHelper::UpdateState(float dt)
{
    if (mCurState == 100)
    {
        return;
    }

    if (GameLoop::GetMissionTime() > mNextHintCheck)
    {
        mNextHintCheck = GameLoop::GetMissionTime() + 5.0f;
        if (IsHintSuitable(mHint) == FLT_MAX)
        {
            mHint->Unreserve(GetMe()->GetGameObject());
            mHint = const_cast<VehicleCoverHint*>(FindHint());
            if (mHint)
            {
                mHint->Reserve(GetMe()->GetGameObject());
                SetNextState(STATE_GOTO);
            }
            else
            {
                SetNextState(100);
            }
            return;
        }
    }

    if (GameLoop::GetMissionTime() > mNewHintCheck)
    {
        mNewHintCheck = (float)AIUtil::GetRandomInt(10, 20) + GameLoop::GetMissionTime();
        const VehicleCoverHint* pHint = FindHint();
        if (pHint)
        {
            mHint = const_cast<VehicleCoverHint*>(pHint);
            mHint->Reserve(GetMe()->GetGameObject());
            SetNextState(STATE_GOTO);
            return;
        }
    }

    switch (mCurState)
    {
    case STATE_GOTO:
        if (GetLowLevel(GetCtrl()).IsAtDest())
        {
            SetNextState(STATE_COVERED);
            break;
        }
        GetMe()->GetGameObject();
        mHint->Reserve(GetMe()->GetGameObject());
        GetLowLevel(GetCtrl()).mAllowHoverStrafe = true;
        break;
    case STATE_COVERED:
        GetMe()->GetGameObject();
        mHint->Reserve(GetMe()->GetGameObject());
        if (GameLoop::GetMissionTime() > mTimer)
        {
            if (mHint->HasSidestep())
            {
                SetNextState(STATE_STEP_OUT);
            }
            else
            {
                SetNextState(STATE_POP_UP);
            }
        }
        break;
    case STATE_POP_UP:
        GetMe()->GetGameObject();
        mHint->Reserve(GetMe()->GetGameObject());
        if (GameLoop::GetMissionTime() > mTimer - 2.0f && !GetAttackHelper(mOwner)->GetVisibleTarget() &&
            (PblRandom::GetGlobalInt() & 3) == 1)
        {
            bool bRight;
            if (mHint->HasSidestep())
            {
                bRight = mHint->GetRandomSidestep() == BaseHint::STEP_RIGHT;
            }
            else
            {
                bRight = (PblRandom::GetGlobalInt() & 1) != 0;
            }
            mOwner->GetLowLevel().HeadLook_Glance(bRight, 0.2f, PblRandom::GetGlobalFloat(), 0.3f);
        }
        if (GameLoop::GetMissionTime() > mTimer)
        {
            SetNextState(STATE_COVERED);
        }
        break;
    case STATE_STEP_OUT:
        GetMe()->GetGameObject();
        mHint->Reserve(GetMe()->GetGameObject());
        GetLowLevel(GetCtrl()).mAllowHoverStrafe = true;
        if (GetLowLevel(GetCtrl()).IsAtDest())
        {
            GetLowLevel(GetCtrl()).SetNavigator_Stationary();
        }
        if (GameLoop::GetMissionTime() > mTimer)
        {
            SetNextState(STATE_GOTO);
        }
        break;
    }

    if (HELPERFaceTarget())
    {
        if (GetAttackHelper(mOwner)->GetVisibleTarget())
        {
            mOwner->GetLowLevel().SetHeading(GetAttackHelper(mOwner)->GetVisibleTarget());
        }
        else
        {

            Controllable* pMe = GetMe();
            const PblVector3& vZ = mHint->GetZAxis();
            PblVector3 vAhead(vZ.x * 30.0f, vZ.y * 30.0f, vZ.z * 30.0f);
            const PblVector3& vPos = pMe->GetMatrix().GetTranslation();
            PblVector3 vLook(vAhead.x + vPos.x, vPos.y + vAhead.y, vPos.z + vAhead.z);
            mOwner->GetLowLevel().SetHeading(vLook, 0.0f);
        }
    }
    else
    {
        mOwner->GetLowLevel().SetHeadingDefault();
    }
}

void VehicleCoverHelper::HELPERClean()
{
    ExitState();
}

bool VehicleCoverHelper::HELPERFaceTarget() const
{
    if (mCurState == STATE_GOTO)
    {
        PblVector3 vMe = GetMe()->GetMatrix().GetTranslation();
        PblVector3 vHint = mHint->GetCollisionCenter();
        float fRadius = GetCollisionObject(GetMe()->GetGameObject())->GetCollisionRadius() + 1.0f;
        bool bFacing = !(SquaredLengthXZ(vHint - vMe) > fRadius * fRadius);
        return bFacing;
    }
    return true;
}

const Controllable* VehicleCoverHelper::GetMe() const
{
    return mOwner->GetMe();
}

Controllable* VehicleCoverHelper::GetMe()
{
    return mOwner->GetMe();
}

UnitController* VehicleCoverHelper::GetCtrl()
{
    return mOwner->mCtrl;
}

const UnitController* VehicleCoverHelper::GetCtrl() const
{
    return mOwner->mCtrl;
}

float VehicleCoverHelper::GetMaxHintDist() const
{
    if (GetMe()->GetCurWpn())
    {
        float fRange = CombatUtil::GetWeaponMaxRange(GetMe());
        return fRange > 100.0f ? 100.0f : fRange;
    }
    return 100.0f;
}

const VehicleCoverHint* VehicleCoverHelper::FindHint() const
{
    float fMaxDist = GetMaxHintDist();
    const BaseHint* pHints[30];
    int iCount = HintManager::RequestVehicleCoverHints(GetCtrl(), GetMe()->GetMatrix().GetTranslation(),
                                                       (int)fMaxDist, 30, pHints);
    return SelectHint(iCount, pHints);
}

const VehicleCoverHint* VehicleCoverHelper::SelectHint(int iCount, const BaseHint** ppHints) const
{
    const GameObject* pMe = GetMe()->GetGameObject();
    float fBest = FLT_MAX;
    const VehicleCoverHint* pBest = NULL;
    if (iCount > 0)
    {
        const BaseHint** ppLast = &ppHints[iCount - 1];
        do
        {
            --iCount;
            int i = AIUtil::GetRandomInt(0, iCount);
            const VehicleCoverHint* pHint = (const VehicleCoverHint*)ppHints[i];
            if (AIUtil::IsHintAvailable(pMe, pHint))
            {
                float fScore = IsHintSuitable(pHint);
                if (fScore < fBest)
                {
                    fBest = fScore;
                    pBest = pHint;
                }
            }
            ppHints[i] = *ppLast;
            --ppLast;
        } while (iCount > 0);
    }
    return pBest;
}

float VehicleCoverHelper::IsHintSuitable_Combat(const VehicleCoverHint* pHint) const
{
    PblVector3 me = GetMe()->GetMatrix().GetTranslation();
    PblVector3 enemy = GetAttackHelper(mOwner)->GetLastSeenTargetPos();
    PblVector3 enemyDirXZ = enemy - me;
    enemyDirXZ.y = 0.0f;
    PblVector3 hint = pHint->GetCollisionCenter();
    const float THRESHOLD = PblMath::Cos(1.0471976f);
    PblVector3 hintFromEnemyDirXZ = hint - enemy;

    if (DotProduct(hintFromEnemyDirXZ, enemyDirXZ) < 0.0f)
    {
        PblVector3 enemyNormFromHintXZ = AIUtil::GetSafeNormalXZ(enemy - hint);
        if (DotProduct(pHint->GetZAxis(), enemyNormFromHintXZ) > THRESHOLD)
        {
            float maxDist = GetMaxHintDist();
            float hintFromEnemyDirXZSq = SquaredLengthXZ(hintFromEnemyDirXZ);
            if (maxDist * maxDist > hintFromEnemyDirXZSq && hintFromEnemyDirXZSq > 0.0f)
            {
                float score = SquaredLengthXZ(hint - me) * 2.25f + hintFromEnemyDirXZSq;
                return score;
            }
        }
    }
    return FLT_MAX;
}

float VehicleCoverHelper::IsHintSuitable(const VehicleCoverHint* pHint) const
{
    return IsHintSuitable_Combat(pHint);
}
