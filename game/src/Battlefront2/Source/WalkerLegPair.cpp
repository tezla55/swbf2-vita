#include <math.h>
#include "PebbleFL/Common/PblVector.h"

#include "WalkerLegPair.h"
#include "WalkerAnimation.h"
#include "EntityWalker.h"
#include "CollisionManager.h"
#include "CollisionModel.h"
#include "Zephyr/Source/ZephyrSkeleton.h"
#include "Zephyr/Source/ZephyrSkeletonShared.h"
#include "Zephyr/Source/ZephyrPoseStatic.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"

MemoryPool WalkerLegPair::sMemoryPool("WalkerLegPair", sizeof(WalkerLegPair));

float WalkerLegPair::GetTurnState()
{
    return mBlend->GetTurnState();
}

void WalkerLegPair::SetFrameState(float fState)
{
    mBlend->SetFrameState(fState);
}

void WalkerLegPair::ResetTurnState()
{
    mBlend->ResetTurnState();
}

float WalkerLegPair::GetStateLimit()
{
    return mBlend->GetStateLimit();
}

WalkerLegPair::WalkerLegPair(EntityWalker* pParent, const WalkerLegPairInfo& info)
    : mParent(pParent)
{
    mBlend = new WalkerBlend(3, mParent->mZephyrSkeleton);

    mFootContact[Left] = false;
    mFootContact[Right] = false;
    mFootIntersection[Left] = 0.0f;
    mFootIntersection[Right] = 0.0f;
    mIdleBlendFoot = FootCount;
    mLastIdleBlend = 0.0f;

    mFootIndices[Left] = info.mFootIndices[Left];
    mFootIndices[Right] = info.mFootIndices[Right];
    mFootCollisionBody[Left] = info.mFootCollisionBody[Left];
    mFootCollisionBody[Right] = info.mFootCollisionBody[Right];

    mMainMask.ClearAll();
    mMainMask.Or(info.mLegMasks[Left]);
    mMainMask.Or(info.mLegMasks[Right]);
    mBlend->SetJointMask(0, mMainMask);

    mTopMask.ClearAll();
    mTopMask.Or(info.mLegTopMasks[Left]);
    mTopMask.Or(info.mLegTopMasks[Right]);
    mBlend->SetJointMask(1, mTopMask);
    mBlend->SetJointMask(2, mTopMask);

    mLegJoints[Left] = info.mLegJoints[Left];
    mLegAdjustments[Left] = PblQuaternion(1.0f, 0.0f, 0.0f, 0.0f);
    mLegJoints[Right] = info.mLegJoints[Right];
    mLegAdjustments[Right] = PblQuaternion(1.0f, 0.0f, 0.0f, 0.0f);
    mBlendFactor = 0.0f;
}

void WalkerLegPair::BuildBlendLookupTable()
{
    float fBlend = 0.0f;
    float* pEntry = mBlendLookupTable;
    mBlend->mUnits[0]->mWeight = 1.0f;
    mBlend->mUnits[2]->mWeight = 0.0f;
    mBlend->mUnits[0]->mMask.SetAll();
    mBlend->mUnits[1]->mMask.SetAll();
    mBlend->mUnits[2]->mMask.SetAll();

    const CollisionModel* pModel = mParent->GetCollisionModel();
    do
    {
        mBlend->mUnits[1]->mWeight = fBlend;
        mBlend->Blend(mParent->mZephyrPoseStatic);
        mParent->mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
        *pEntry++ = pModel->GetWorldMatrix(mFootCollisionBody[Left], gMatrixIdentity,
                                           mParent->GetPose()).m[3][1];
        fBlend += 0.125f;
    } while (fBlend <= 1.0f);

    const float fBase = mBlendLookupTable[0];
    for (int i = 0; i < 9; ++i)
    {
        mBlendLookupTable[i] -= fBase;
    }

    mBlend->mUnits[1]->mWeight = 0.0f;
    mBlend->Blend(mParent->mZephyrPoseStatic);
    mParent->mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
    mBlend->mUnits[0]->mMask.SetAll();
    mBlend->mUnits[1]->mMask.SetAll();
    mBlend->mUnits[2]->mMask.SetAll();
}

WalkerLegPair::~WalkerLegPair()
{
    delete mBlend;
}

void WalkerLegPair::InitDone()
{
    BuildBlendLookupTable();
    mLegTransform[Left] = PblMatrix(reinterpret_cast<const _D3DXMATRIXA16*>(
        mParent->mZephyrSkeleton.GetWorldMatrix(mLegJoints[Left])));
    mLegTransform[Right] = PblMatrix(reinterpret_cast<const _D3DXMATRIXA16*>(
        mParent->mZephyrSkeleton.GetWorldMatrix(mLegJoints[Right])));

    PblVector3 vMid =
        (mParent->GetCollisionModel()->GetLocalMatrix(GetFootCollisionBodyId(Left), mParent->GetPose()).GetTranslation() +
         mParent->GetCollisionModel()->GetLocalMatrix(GetFootCollisionBodyId(Right), mParent->GetPose()).GetTranslation()) * 0.5f;
    mLocalZOffset = vMid.z;
}

bool WalkerLegPair::FootTerrainCollision(const CollisionResult* pResult)
{
    const int iCollider = pResult->mColliderId;
    int i;
    for (i = 0; i < FootCount; ++i)
    {
        if (mFootCollisionBody[i] == iCollider)
        {
            break;
        }
    }
    if (i == FootCount)
    {
        return false;
    }
    mFootContact[i] = true;
    return true;
}

void WalkerLegPair::SetTerrainHeight(int iIndex, float fHeight)
{
    for (int i = 0; i < FootCount; ++i)
    {
        if (mFootCollisionBody[i] == iIndex)
        {
            mFootTerrainHeight[i] = fHeight;
            return;
        }
    }
}

void WalkerLegPair::SetupGroundCollision(const PblMatrix& mMatrix, float fPitch, const PblVector3* const pFeet)
{
    float fLegLength = mParent->mClass->mLegRayHitLength;
    PblVector3 vOrigin = mMatrix.GetTranslation();
    float fBaseHeight = -sinf(fPitch * 2.0f) * mLocalZOffset;
    vOrigin.AddY(fBaseHeight);

    for (int i = 0; i < FootCount; ++i)
    {
        PblVector3 vStart = vOrigin;
        vStart += mMatrix.GetXAxis() * pFeet[i].x;
        vStart += mMatrix.GetZAxis() * pFeet[i].z;
        vStart.AddY(fLegLength);
        CollisionObject* pHitObject;
        float fHit = CollisionManager::RayHit(vStart, PblVector3(0.0f, -1.0f, 0.0f), fLegLength * 2.0f, pHitObject,
                                              NULL, NULL, 0, 0x90, false);
        mFootHeight[i] = (1.0f - fHit * 2.0f) * fLegLength;
    }

    mFootHeightDifference = mFootHeight[Left] - mFootHeight[Right];
    float fBlend = Clamp(mFootHeightDifference * -0.6f, -1.0f, 1.0f);
    mBlendFactor = Interpolate(mBlendFactor, fBlend, 0.4f);

    if (mParent->mClass->mOrientRoll)
    {
        mPushValue = (mFootHeight[Right] + mFootHeight[Left]) * 0.5f;
    }
    else
    {
        float fLow = Min(mFootHeight[Left], mFootHeight[Right]);
        mPushValue = fLow;
        float fHigh = Max(mFootHeight[Left], mFootHeight[Right]);
        float fHalf = fLegLength * 0.5f;
        if (fHigh > fHalf)
        {
            float fT = Min((fHigh - fHalf) / (fLegLength * 0.4f), 1.0f);
            mPushValue = Interpolate(fLow, fHigh, fT);
        }
    }
}

void WalkerLegPair::Update(float fDt)
{
    mBlend->Update(fDt);
}

void WalkerLegPair::ApplyBlend()
{
    AdjustBlending();
    mBlend->Blend(mParent->mZephyrPoseStatic);
}

void WalkerLegPair::CorrectJoints()
{
    PblQuaternion kAdjust(mParent->mPitchOffset.mCos, -mParent->mPitchOffset.mSin, 0.0f, 0.0f);
    AdjustLeg(Left, kAdjust);
    AdjustLeg(Right, kAdjust);
}

void WalkerLegPair::RestoreJoints()
{
    for (int i = 0; i < FootCount; ++i)
    {
        PblQuaternion& kQuat = mParent->mZephyrPoseStatic.m_pJoints[(unsigned short)mLegJoints[i]].kQuat;
        kQuat = kQuat * mLegAdjustments[i].Inverse();
    }
}

void WalkerLegPair::UpdateDone()
{
    mFootContact[Left] = false;
    mFootContact[Right] = false;
}

void WalkerLegPair::StateChanged(int iState)
{
    mBlend->SetJointMask(0, mMainMask);
    mBlend->SetJointMask(1, mTopMask);
    mBlend->SetJointMask(2, mTopMask);
}

void WalkerLegPair::AdjustLeg(eFoot eWhich, const PblQuaternion& kAdjust)
{
    int iJoint = mLegJoints[eWhich];
    if (iJoint < 0)
    {
        return;
    }

    PblQuaternion& kJoint = mParent->mZephyrPoseStatic.m_pJoints[(unsigned short)iJoint].kQuat;
    PblQuaternion kRot = kJoint;
    for (char iParent = mParent->mZephyrSkeleton.m_pShared->m_pJoints[iJoint].m_iParent; iParent;
         iParent = mParent->mZephyrSkeleton.m_pShared->m_pJoints[iParent].m_iParent)
    {
        const PblQuaternion& kParentRot = mParent->mZephyrPoseStatic.m_pJoints[(unsigned short)iParent].kQuat;
        kRot = kParentRot * kRot;
    }

    mLegAdjustments[eWhich] = kRot.Inverse() * kAdjust * kRot;
    kJoint = kJoint * mLegAdjustments[eWhich];
}

void WalkerLegPair::AdjustBlending()
{
    if (mBlend->mCount > 1)
    {
        if (mBlendFactor < 0.0f)
        {
            mBlend->mUnits[0]->mWeight = 1.0f;
            mBlend->mUnits[1]->mWeight = -mBlendFactor;
            mBlend->mUnits[2]->mWeight = 0.0f;
            return;
        }
        if (mBlendFactor > 0.0f)
        {
            mBlend->mUnits[0]->mWeight = 1.0f;
            mBlend->mUnits[1]->mWeight = 0.0f;
            mBlend->mUnits[2]->mWeight = mBlendFactor;
            return;
        }
    }
    mBlend->mUnits[0]->mWeight = 1.0f;
    mBlend->mUnits[1]->mWeight = 0.0f;
    mBlend->mUnits[2]->mWeight = 0.0f;
}
