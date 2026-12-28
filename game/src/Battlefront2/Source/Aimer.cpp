#include <d3dx9math.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Aimer.h"
#include "Character.h"
#include "CollisionObject.h"
#include "Controllable.h"
#include "GameObject.h"
#include "NetGame.h"
#include "UnitController.h"
#include "WeaponCannonInstance.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Graphics/RedPose.h"

MemoryPool Aimer::sMemoryPool("Aimer", sizeof(Aimer));

extern PblVector3 gVectorZero;

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

namespace AIUtil
{

    PblVector3 DumbDown(const GameObject* pObject, float fDeltaTime, Aimer* pAimer,
                        const PblVector3& vDir);
}

extern bool netIsLocalTurn;
extern bool netIsLateTurn;

namespace
{

    inline const CollisionObject* GetCollisionObject(const GameObject* pObject)
    {
        return &(const CollisionObject&)(*pObject);
    }

    inline const Controllable* GetControllable(const GameObject* pObject)
    {
        return pObject->GetControllable();
    }

    void PoseRemove(RedPose& pose, unsigned int uHash)
    {
        pose.Remove(uHash);
    }

    void PoseStore(RedPose& pose, unsigned int uHash, const PblMatrix* pMatrix)
    {
        pose.Store(uHash, pMatrix);
    }
}

template const PblMatrix* PblHashTable<const PblMatrix, 128>::Find(unsigned int) const;

template void PblHashTable<const PblMatrix, 128>::Store(unsigned int, const PblMatrix*);

template void PblHashTable<const PblMatrix, 128>::Remove(unsigned int);

int sCurBarrel;

AimerClass::AimerClass()
{
    memset(mBarrelInfo, 0, sizeof(mBarrelInfo));

    mNumBarrels = 0;
    mPitchMin = -0.7853982f;
    mPitchMax = 0.7853982f;
    mPitchRate = 1.0f;
    mYawMin = -0.5235988f;
    mYawMax = 0.5235988f;
    mYawRate = 2.0f;
    mShiftYaw = false;
    mRestDir.x = 0.0f;
    mRestDir.y = 0.0f;
    mRestDir.z = 1.0f;
    mOffsetPos.SetAll(0.0f);
    mOffsetRot = PblQuaternion(1.0f, 0.0f, 0.0f, 0.0f);
    mMountHash = 0;
    mParentHash = 0;
    mIsInert = false;
    mFireOutsideLimits = false;
    mHierarchyLevel = 0;
    mNextAimerClass = 0;

    sCurBarrel = 0;
}

AimerClass::~AimerClass()
{
    delete mNextAimerClass;
}

bool AimerClass::SetProperty(unsigned int uProperty, const char* pszValue, const RedModel* pModel, const char*)
{
    AimerClass* pClass = this;
    while (pClass->mNextAimerClass)
    {
        pClass = pClass->mNextAimerClass;
    }

    switch (uProperty)
    {
    case 0x2d6487bd:
        sscanf(pszValue, "%f %f", &pClass->mPitchMin, &pClass->mPitchMax);
        pClass->mPitchMin *= 0.017453292f;
        pClass->mPitchMax *= 0.017453292f;
        return true;

    case 0x1e534b12:
    {
        pClass->mBarrelInfo[sCurBarrel].mHash = PblTEMPHash(pszValue);
        pClass->mBarrelInfo[sCurBarrel].mFireHash = pClass->mBarrelInfo[sCurBarrel].mHash;
        if (pModel)
        {
            unsigned int uParent = pModel->GetParentBoneAndOffset(pClass->mBarrelInfo[sCurBarrel].mHash, pClass->mBarrelInfo[sCurBarrel].mOffset);
            pClass->mBarrelInfo[sCurBarrel].mParentHash = uParent;
            if (uParent && pClass->mMountHash)
            {
                while (uParent != pClass->mMountHash && (uParent = pModel->GetParentBone(uParent)) != 0)
                    ;
            }
        }
        pClass->mNumBarrels = Max(pClass->mNumBarrels, sCurBarrel + 1);
        return true;
    }

    case 0x2e5375da:
    case 0x4274fc96:
    {
        const unsigned int uFireHash = PblTEMPHash(pszValue);
        pClass->mBarrelInfo[sCurBarrel].mFireHash = uFireHash;
        if (pModel)
        {
            unsigned int uParent = pModel->GetParentBoneAndOffset(uFireHash, pClass->mBarrelInfo[sCurBarrel].mFireOffset);
            if (uParent && pClass->mMountHash)
            {
                while (uParent != pClass->mMountHash && (uParent = pModel->GetParentBone(uParent)) != 0)
                    ;
            }
        }
        pClass->mNumBarrels = Max(pClass->mNumBarrels, sCurBarrel + 1);
        return true;
    }

    case 0x3f38083c:
    {
        float fX, fY, fZ;
        sscanf(pszValue, "%f %f %f", &fX, &fY, &fZ);
        pClass->mRestDir.x = fX;
        pClass->mRestDir.y = fY;
        pClass->mRestDir.z = fZ;
        return true;
    }

    case 0x407e801e:
        pClass->mIsInert = atoi(pszValue) != 0;
        return true;

    case 0x444f8958:
        pClass->mFireOutsideLimits = atoi(pszValue) != 0;
        return true;

    case 0x4106141f:
        sscanf(pszValue, "%f", &pClass->mPitchRate);
        return true;

    case 0x486a6946:
        sscanf(pszValue, "%f", &pClass->mYawRate);
        return true;

    case 0x665d96ea:
        pClass->mNextAimerClass = new AimerClass;
        return true;

    case 0x5a29d1cb:
        sscanf(pszValue, "%f", &pClass->mBarrelInfo[sCurBarrel].mRecoil);
        pClass->mNumBarrels = Max(pClass->mNumBarrels, sCurBarrel + 1);
        return true;

    case 0xa9c3675c:
        sscanf(pszValue, "%f %f", &pClass->mYawMin, &pClass->mYawMax);
        pClass->mYawMin *= 0.017453292f;
        pClass->mYawMax *= 0.017453292f;

        pClass->mShiftYaw = pClass->mYawMin > 0.0f && pClass->mYawMin <= PblMath::fPi &&
                            pClass->mYawMax >= PblMath::fPi && pClass->mYawMax < PblMath::fPi * 2.0f;
        return true;

    case 0xc182abc2:
        pClass->mMountHash = PblTEMPHash(pszValue);
        if (pModel)
        {
            PblMatrix mOffset;
            pClass->mParentHash = pModel->GetParentBoneAndOffsetMatrix(pClass->mMountHash, mOffset);
            if (pClass->mParentHash)
            {
                pClass->mOffsetPos = mOffset[3];
                pClass->mOffsetRot = PblQuaternion(mOffset);
            }
            for (unsigned int uBone = pClass->mMountHash; uBone; uBone = pModel->GetParentBone(uBone))
            {
                ++pClass->mHierarchyLevel;
            }
        }
        return true;

    case 0xef095ea9:
    {
        float fLength;
        sscanf(pszValue, "%f", &fLength);
        BarrelInfo& barrel = pClass->mBarrelInfo[sCurBarrel];
        barrel.mFireOffset.z += fLength;
        barrel.mRecoil = fLength * 0.25f;
        pClass->mNumBarrels = Max(pClass->mNumBarrels, sCurBarrel + 1);
        return true;
    }

    case 0xe98f377c:
        ++sCurBarrel;
        return true;

    case 0x78ed58ee:
    case 0xe856b41e:
    {
        float fX, fY, fZ;
        sscanf(pszValue, "%f %f %f", &fX, &fY, &fZ);
        pClass->mOffsetPos.x = fX;
        pClass->mOffsetPos.y = fY;
        pClass->mOffsetPos.z = fZ;
        return true;
    }

    default:
        return false;
    }
}

Aimer::Aimer(AimerClass* pClass, const Controllable* pOwner, const PblMatrix* pParentMatrix,
             RedPose* pPose, Aimer* pNextAimer)
    : mClass(pClass)
    , mOwner(pOwner)
    , mParentMatrix(pParentMatrix)
    , mPose(pPose)
{
    mWithinLimitsFlag = true;
    mOffsetPos = mClass->mOffsetPos;

    mYaw = 0.0f;
    mPitch = 0.0f;
    if (mClass->mYawMin > 0.0f || mClass->mYawMax < 0.0f)
    {
        mYaw = (mClass->mYawMax + mClass->mYawMin) * 0.5f;
    }
    if (mClass->mPitchMin > 0.0f || mClass->mPitchMax < 0.0f)
    {
        mPitch = (mClass->mPitchMax + mClass->mPitchMin) * 0.5f;
    }
    mOmegaPitch = 0.0f;
    mOmegaYaw = 0.0f;

    PblVector3 v;
    D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3*>(&v), reinterpret_cast<const D3DXVECTOR3*>(&pClass->mRestDir), reinterpret_cast<const D3DXMATRIX*>(mParentMatrix));
    mDirection = v;
    mMountPos = mOffsetPos;
    mMountRot = mClass->mOffsetRot;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&v), reinterpret_cast<const D3DXVECTOR3*>(&mMountPos), reinterpret_cast<const D3DXMATRIX*>(mParentMatrix));
    mRootPos = v;
    mFirePos = (*mParentMatrix)[3];
    mOldRootPos.x = 0.0f;
    mOldRootPos.y = 0.0f;
    mOldRootPos.z = 0.0f;

    for (int i = 0; i < mClass->mNumBarrels; ++i)
    {
        mRecoil[i] = 0.0f;
    }
    mCurrentBarrel = 0;
    mWeapon = 0;

    if (!pNextAimer)
    {
        pNextAimer = this;
    }
    if (mClass->mNextAimerClass)
    {
        mNextAimer = new Aimer(mClass->mNextAimerClass, pOwner, pParentMatrix, pPose, pNextAimer);
    }
    else
    {
        mNextAimer = pNextAimer;
    }

    bDirect = false;
    mSkip = false;
    mSkipTime = 0.0f;
    mAngVel = gVectorZero;
}

const PblMatrix Aimer::GetMatrix() const
{
    const PblMatrix mMount = PblMatrix(mMountRot, mMountPos) * *mParentMatrix;
    return DirectionMatrix(mDirection, mMount[1], mMount[3]);
}

bool Aimer::HasSibling() const
{
    return mClass->mNextAimerClass != 0;
}

Aimer::~Aimer()
{
    if (HasSibling())
    {
        delete mNextAimer;
    }
}

void Aimer::SetSoldierInfo(const PblVector3& vFirePos, const PblVector3& vDirection)
{
    mFirePos = vFirePos;
    mRootPos = vFirePos;
    mDirection = vDirection;
    bDirect = true;
}

void Aimer::SetupPose(const PblMatrix& mParent, RedPose& pose, bool bRecurse) const
{
    if (mClass->mMountHash && mClass->mParentHash)
    {
        const PblMatrix* pParentBone = pose.Find(mClass->mParentHash);
        if (pParentBone)
        {
            PblMatrix mMount = PblMatrix(mClass->mOffsetRot, mOffsetPos) * *pParentBone;
            mMountPoseMatrix = DirectionMatrix(mParent.ApplyRotation(mDirection), mMount[1], mMount[3]);

            const PblMatrix* pOld = pose.Find(mClass->mMountHash);
            if (pOld != &mMountPoseMatrix)
            {
                if (pOld)
                {
                    pose.Remove(mClass->mMountHash);
                }
                pose.Store(mClass->mMountHash, &mMountPoseMatrix);
            }
        }
    }

    for (int i = 0; i < mClass->mNumBarrels; ++i)
    {
        if (mClass->mBarrelInfo[i].mHash && mClass->mBarrelInfo[i].mParentHash)
        {
            const PblMatrix* pParentBone = pose.Find(mClass->mBarrelInfo[i].mParentHash);
            if (pParentBone)
            {
                mBarrelPoseMatrix[i] = *pParentBone;
                PblVector3 vOffset = mClass->mBarrelInfo[i].mOffset;
                if (mRecoil[i] > 0.0f)
                {
                    vOffset.AddZ(-mClass->mBarrelInfo[i].mRecoil * mRecoil[i]);
                }
                mBarrelPoseMatrix[i].SetTranslation(mBarrelPoseMatrix[i].ApplyTransform(vOffset));

                const PblMatrix* pOld = pose.Find(mClass->mBarrelInfo[i].mHash);
                if (pOld != &mBarrelPoseMatrix[i])
                {
                    if (pOld)
                    {
                        pose.Remove(mClass->mBarrelInfo[i].mHash);
                    }
                    pose.Store(mClass->mBarrelInfo[i].mHash, &mBarrelPoseMatrix[i]);
                }
            }
        }
    }

    if (bRecurse && HasSibling())
    {
        mNextAimer->SetupPose(mParent, pose, true);
    }
}

bool Aimer::UpdateFire(Aimer*& pNextAimer, bool bFire)
{
    if (bFire)
    {
        mRecoil[mCurrentBarrel] = 1.0f;
    }

    const int iOldBarrel = mCurrentBarrel;
    bool bNext = false;
    if (++mCurrentBarrel >= mClass->mNumBarrels)
    {
        mCurrentBarrel = 0;
        Aimer* pAimer = this;
        do
        {
            pAimer = pAimer->mNextAimer;
        } while (pAimer->mClass->mIsInert && pAimer != this);
        bNext = true;
        pNextAimer = pAimer;
    }

    if (mCurrentBarrel != iOldBarrel)
    {
        const PblMatrix mMatrix = GetMatrix();
        mPrevFirePos = mFirePos;
        const AimerClass::BarrelInfo& barrel = mClass->mBarrelInfo[mCurrentBarrel];
        PblVector3 vOffset = barrel.mOffset + barrel.mFireOffset;
        PblVector3 vPos;
        D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vPos), reinterpret_cast<const D3DXVECTOR3*>(&vOffset), reinterpret_cast<const D3DXMATRIX*>(&mMatrix));
        mFirePos = vPos;
        mPrevFirePos = mFirePos - mPrevFirePos;
        return bNext;
    }

    mPrevFirePos = PblVector3(0.0f, 0.0f, 0.0f);
    return bNext;
}

bool Aimer::GetLeadPos(const PblVector3& vTarget, const PblVector3& vVelocity, PblVector3* pvLead) const
{
    *pvLead = vTarget;
    bool bResult = true;
    if (mWeapon)
    {
        const float fSpeed = mWeapon->GetOrdnanceVelocity();
        if (fSpeed > 0.0001f)
        {
            PblVector3 aTargetDir = vTarget - mRootPos;
            const float fGravity = mWeapon->GetOrdnanceGravity();
            if (fGravity == 0.0f)
            {
                float b = -DotProduct(vVelocity, aTargetDir);
                const float fDistSq = DotProduct(aTargetDir, aTargetDir);
                const float fDisc = b * b - (vVelocity.x * vVelocity.x + vVelocity.y * vVelocity.y
                                             + vVelocity.z * vVelocity.z - fSpeed * fSpeed) * fDistSq;
                if (fDisc > 0.0f)
                {
                    b += sqrtf(fDisc);
                }
                const float fTime = fDistSq / b;
                if (fTime > 0.0f)
                {
                    *pvLead += fTime * vVelocity;
                }
            }
            else
            {
                float a = aTargetDir.y * fGravity + fSpeed * fSpeed;
                const float fGravitySq = fGravity * fGravity;
                const float fDisc = a * a - (DotProduct(aTargetDir, aTargetDir)) * fGravitySq;
                if (fDisc > 0.0f)
                {
                    a -= sqrtf(fDisc);
                }
                else
                {
                    bResult = false;
                }
                const float fTimeSq = a * 2.0f / fGravitySq;
                if (fTimeSq > 0.0f)
                {
                    pvLead->AddY(-(fGravity * 0.5f * fTimeSq));
                    const float fTime = sqrtf(fTimeSq);
                    *pvLead += fTime * vVelocity;
                }
                else
                {
                    bResult = false;
                }
            }
        }
    }
    return bResult;
}

bool Aimer::Update(float fDeltaTime)
{
    if (bDirect || netIsLateTurn)
    {
        return true;
    }

    if (NetGame::IsEnabled() && NetGame::IsClient() && !netIsLocalTurn)
    {
        if (!mOwner)
        {
            return true;
        }
        const GameObject* pObject = 0;

        const Controllable* pOwner = mOwner;
        if (pOwner->GetPilot())
        {
            pObject = pOwner->GetPilot()->GetGameObject();
        }
        if (!pObject)
        {
            pObject = mOwner->GetGameObject();
        }
        if (NetGame::IsSkipped(pObject, fDeltaTime))
        {
            return true;
        }
    }

    if (mOwner->mPlayerId < 0)
    {
        if (mSkip)
        {
            mSkipTime = fDeltaTime;
            return true;
        }
        fDeltaTime += mSkipTime;
        mSkipTime = 0.0f;
    }

    const PblVector3 vAimPoint = mOwner->mTargetInfo.mAimPoint;

    PblMatrix mMount;
    if (mPose && mParentMatrix == &mOwner->GetGameObject()->GetMatrix()
        && mClass->mParentHash)
    {
        const PblMatrix* pParentBone = mPose->Find(mClass->mParentHash);
        if (pParentBone)
        {
            PblMatrix mOffset = PblMatrix(mClass->mOffsetRot, mOffsetPos);
            D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mMount), reinterpret_cast<const D3DXMATRIX*>(&mOffset), reinterpret_cast<const D3DXMATRIX*>(pParentBone));
            mMountPos = mMount[3];
            mMountRot = PblQuaternion(mMount);
        }
    }

    PblMatrix mRot = PblMatrix(mMountRot, mMountPos);
    D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mMount), reinterpret_cast<const D3DXMATRIX*>(&mRot), reinterpret_cast<const D3DXMATRIX*>(mParentMatrix));
    mRootPos = mMount[3];

    if (mWeapon)
    {
        PblHandle<const GameObject>& hTarget = mWeapon->mTarget;
        if (hTarget.mObject
            && hTarget.mObject->GetHandleId() != hTarget.mSavedHandleId)
        {
            hTarget.mObject = 0;
            hTarget.mSavedHandleId = 0;
        }
    }

    const PblVector3 vFireOffset = mFirePos - mRootPos;
    const float t = DotProduct(mDirection, vFireOffset);
    const PblVector3 vDelta = vAimPoint - (mFirePos - mDirection * t);
    PblVector3 vDir = Normalize(vDelta);

    const UnitController* pCtrl = UnitControllerPtr(mOwner);
    if (pCtrl)
    {
        const GameObject* pTarget = pCtrl->GetAttackHelperTarget();
        if (pCtrl->mLodState >= 4
            || (pTarget && GetControllable(pTarget) && GetControllable(pTarget)->mPlayerId >= 0))
        {
            vDir = AIUtil::DumbDown(mOwner->GetGameObject(), fDeltaTime, this, vDir);
        }
    }

    const PblVector3 vAxis = CrossProduct(mDirection, vDir);
    const float fOldPitch = mPitch;
    const float fOldYaw = mYaw;

    const float fPitchMax = mClass->mPitchRate * fDeltaTime;
    const float fPitch = Clamp(DotProduct(mMount.GetXAxis(), vAxis),
                               -fPitchMax, fPitchMax);
    mPitch = fOldPitch - fPitch;

    const float fYawMax = mClass->mYawRate * fDeltaTime;
    const float fYaw = Clamp(DotProduct(mMount.GetYAxis(), vAxis),
                             -fYawMax, fYawMax);
    mYaw = fOldYaw + fYaw;

    if (fabsf(fOldPitch - mPitch) < 0.0001f && fabsf(fOldYaw - mYaw) < 0.0001f)
    {
        if (SquaredLength(mRootPos - mOldRootPos) < 0.0001f)
        {
            return true;
        }
    }

    mOldRootPos = mRootPos;
    mWithinLimitsFlag = ClampDirection(mMount);

    if (mClass->mNumBarrels > 0)
    {
        for (int i = 0; i < mClass->mNumBarrels; ++i)
        {
            mRecoil[i] -= fDeltaTime * 4.0f;
        }

        const PblMatrix mAim = DirectionMatrix(mDirection, mMount[1], mRootPos);
        const AimerClass::BarrelInfo& barrel = mClass->mBarrelInfo[mCurrentBarrel];
        const PblVector3 vOffset = barrel.mFireOffset + barrel.mOffset;
        mFirePos = mAim.ApplyTransform(vOffset);
    }
    else
    {
        mFirePos = mRootPos;
    }

    if (mPose)
    {
        SetupPose(mOwner->GetGameObject()->GetMatrix().GetInverseFast(), *mPose, false);
    }
    return true;
}

bool Aimer::ClampDirection(const PblMatrix& mMatrix)
{
    bool bWithin = true;
    float fPitchMin = mClass->mPitchMin;
    float fPitchMax = mClass->mPitchMax;
    float fYawMin = mClass->mYawMin;
    float fYawMax = mClass->mYawMax;

    if (Character* pCharacter = mOwner->mCharacter)
    {
        if (Controllable* pUnit = pCharacter->GetControllable())
        {
            if (pUnit->GetControllableClass()->mControlsUnit)
            {
                pUnit->GetPitchYawLimits(fPitchMin, fPitchMax, fYawMin, fYawMax);
                if (mOwner->mPlayerId >= 0)
                {
                    return true;
                }
            }
        }
    }

    if (fPitchMin == fPitchMax)
    {
        mPitch = fPitchMin;
    }
    else if (fPitchMin > mPitch)
    {
        mPitch = fPitchMin;
        bWithin = false;
    }
    else if (mPitch > fPitchMax)
    {
        mPitch = fPitchMax;
        bWithin = false;
    }

    if (mClass->mShiftYaw && mYaw < 0.0f)
    {
        mYaw += 6.2831855f;
    }
    if (fYawMin == fYawMax)
    {
        mYaw = fYawMin;
    }
    if (fYawMin > mYaw)
    {
        mYaw = fYawMin;
        bWithin = false;
    }
    else if (mYaw > fYawMax)
    {
        mYaw = fYawMax;
        bWithin = false;
    }

    float fSinYaw, fCosYaw, fSinPitch, fCosPitch;
    PblMath::SinCos(&fSinYaw, &fCosYaw, mYaw);
    PblMath::SinCos(&fSinPitch, &fCosPitch, mPitch);
    const PblVector3 vLocal(fCosPitch * fSinYaw, fSinPitch, fCosPitch * fCosYaw);
    PblVector3 vDir;
    D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vLocal), reinterpret_cast<const D3DXMATRIX*>(&mMatrix));
    mDirection = vDir;
    return bWithin;
}

void Aimer::ActivatePhysics()
{
    ActivateThread(-20 - mClass->mHierarchyLevel, PER_LOCAL_TURN);
    if (HasSibling())
    {
        mNextAimer->ActivatePhysics();
    }
}

void Aimer::DeactivatePhysics()
{
    DeactivateThread();
    if (HasSibling())
    {
        mNextAimer->DeactivatePhysics();
    }
}

void Aimer::SetWeapon(Weapon* pWeapon)
{
    mWeapon = pWeapon;
    if (HasSibling())
    {
        mNextAimer->SetWeapon(pWeapon);
    }
}

void Aimer::SetSkip(bool bSkip)
{
    mSkip = bSkip;
}

void Aimer::ResetSkip()
{
    mSkip = false;
    mSkipTime = 0.0f;
}

const PblVector3& Aimer::GetAngVel() const
{
    return mAngVel;
}

void Aimer::SetAngVel(const PblVector3& vAngVel)
{
    mAngVel = vAngVel;
}

bool Aimer::WeaponShouldFire() const
{
    return mWithinLimitsFlag || mClass->mFireOutsideLimits;
}
