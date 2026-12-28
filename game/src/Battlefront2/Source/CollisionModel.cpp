#include "CollisionModel.h"
#include "PebbleFL/Common/PblVector.h"

#include "CollisionBody.h"
#include "CollisionObject.h"
#include "RedEngineFL/Graphics/RedPose.h"

#include <d3dx9math.h>
#ifdef __ARM_NEON
#include <arm_neon.h>

static inline float32x4_t R0RowMul(float32x4_t v, const PblMatrix& b)
{
    const float* p = &b.m[0][0];
    return vmlaq_lane_f32(vmlaq_lane_f32(vmlaq_lane_f32(vmulq_lane_f32(vld1q_f32(p), vget_low_f32(v), 0),
                                                        vld1q_f32(p + 4), vget_low_f32(v), 1),
                                         vld1q_f32(p + 8), vget_high_f32(v), 0),
                          vld1q_f32(p + 12), vget_high_f32(v), 1);
}
#endif
extern "C" { extern int g_r0CpuOld, g_r0CpuVerify, g_r0SimFast; extern unsigned g_r0VfPair, g_r0VfPairBad; unsigned g_r0VfBox = 0, g_r0VfBoxBad = 0, g_r0VfBoxCut = 0; }

static inline void R0PldBody(const CollisionBody* pBody, bool bAxes)
{
    const CollisionBodyPrimitive* p = (const CollisionBodyPrimitive*)pBody;
    if (bAxes)
    {
        __builtin_prefetch(&p->mMatrix.m[0][0]);
        __builtin_prefetch(&p->mMatrix.m[2][0]);
    }
    __builtin_prefetch(&p->mMatrix.m[3][0]);
    __builtin_prefetch(&p->mParentHashName);
    __builtin_prefetch(&p->mPrimitive.mType);
}

static inline bool R0RayMissesBox(const CollisionBodyPrimitive* pBody, const PblVector3& vStart, const PblVector3& vDir, float fLength)
{
    const PblMatrix& m = pBody->mMatrix;
    const float dx = vStart.x - m.m[3][0], dy = vStart.y - m.m[3][1], dz = vStart.z - m.m[3][2];
    const float aExt[3] = { pBody->mPrimitive.mWidth, pBody->mPrimitive.mHeight, pBody->mPrimitive.mDepth };
    for (int i = 0; i < 3; ++i)
    {
        float s = dx * m.m[i][0] + dy * m.m[i][1] + dz * m.m[i][2];
        float r = (vDir.x * m.m[i][0] + vDir.y * m.m[i][1] + vDir.z * m.m[i][2]) * fLength;
        if (s < 0.0f) { s = -s; r = -r; }
        const float fGap = s - aExt[i];
        const float fMargin = 0.01f + 0.0005f * (s + __builtin_fabsf(r));
        if (fGap > fMargin && (r >= 0.0f || fGap + r > fMargin)) return true;
    }
    return false;
}

static inline float R0BodyRadius(const CollisionBody* pBody)
{
    const CollisionPrimitive& p = ((const CollisionBodyPrimitive*)pBody)->mPrimitive;
    if (p.mType == CollisionPrimitive::AXIS_ALIGNED_CYLINDER || p.mType == CollisionPrimitive::CYLINDER)
    {
        return ((const CollisionBodyPrimitive*)pBody)->GetRadius();
    }
    return p.mRadius;
}

CollisionResult CollisionModel::sCollisionResult;

CollisionResult CollisionModel::sHostCollisionResult;

CollisionResult CollisionModel::sClientCollisionResult;

CollisionMask CollisionModel::sHostCollisionMask[64];

CollisionMask (*CollisionModel::sCollisionMask)[64] = &CollisionModel::sHostCollisionMask;

void CollisionModel::EnterClient()
{
    sCollisionMask = &sClientCollisionMask;
    sHostCollisionResult = sCollisionResult;
    sCollisionResult = sClientCollisionResult;
}

void CollisionModel::LeaveClient()
{
    sCollisionMask = &sHostCollisionMask;
    sClientCollisionResult = sCollisionResult;
    sCollisionResult = sHostCollisionResult;
}

static inline bool IsEmpty(const CollisionMask& mask)
{
    return mask.mMask[0] == 0 && mask.mMask[1] == 0;
}

static inline const PblVector3 Translation(const PblMatrix& m)
{
    return PblVector3(m.m[3][0], m.m[3][1], m.m[3][2]);
}

CollisionModel::CollisionModel()
{
    mNumBodies = 0;

    mTerrainMask.ClearAll();
    mStaticMask.ClearAll();
    mRigidMask.ClearAll();
    mSoftMask.ClearAll();
    mOrdnanceMask.ClearAll();
    mTowCableMask.ClearAll();
    mTargetableMask.ClearAll();
    mFlyingOrdnanceMask.ClearAll();

    mDenyFlyerLand = false;
    mDeathOnFlyerLand = false;
    mIsFlyerFlag = false;
    mUseVehicleCollisionAgainstFlyers = false;
}

CollisionModel::~CollisionModel()
{
    while (mNumBodies != 0)
    {
        --mNumBodies;
        CollisionBody* pBody = mBody[mNumBodies];
        if (pBody)
        {
            delete pBody;
        }
    }
}

void CollisionModel::ClearAll(bool bDeleteBodies)
{
    if (bDeleteBodies)
    {
        while (mNumBodies != 0)
        {
            --mNumBodies;
            CollisionBody* pBody = mBody[mNumBodies];
            if (pBody)
            {
                delete pBody;
            }
        }
    }
    else
    {
        mNumBodies = 0;
    }

    mTerrainMask.ClearAll();
    mStaticMask.ClearAll();
    mRigidMask.ClearAll();
    mSoftMask.ClearAll();
    mOrdnanceMask.ClearAll();
    mTowCableMask.ClearAll();
    mTargetableMask.ClearAll();
    mFlyingOrdnanceMask.ClearAll();
}

bool CollisionModel::AddBody(CollisionBody* pBody)
{
    if (mNumBodies == 64)
    {
        return false;
    }

    mBody[mNumBodies] = pBody;
    if (pBody && pBody->mMask)
    {
        unsigned char ucMask = pBody->mMask;
        if (ucMask & 0x01)
        {
            mSoftMask.SetId(mNumBodies);
        }
        if (ucMask & 0x02)
        {
            mRigidMask.SetId(mNumBodies);
        }
        if (ucMask & 0x04)
        {
            mStaticMask.SetId(mNumBodies);
        }
        if (ucMask & 0x08)
        {
            mTerrainMask.SetId(mNumBodies);
        }
        if (ucMask & 0x10)
        {
            mOrdnanceMask.SetId(mNumBodies);
        }
        if (ucMask & 0x20)
        {
            mFlyingOrdnanceMask.SetId(mNumBodies);
        }
    }
    else
    {
        mTerrainMask.SetId(mNumBodies);
        mStaticMask.SetId(mNumBodies);
        mRigidMask.SetId(mNumBodies);
        mSoftMask.SetId(mNumBodies);
        mOrdnanceMask.SetId(mNumBodies);
    }
    ++mNumBodies;
    return true;
}

int CollisionModel::GetNumBodies() const
{
    return mNumBodies;
}

bool CollisionModel::CheckForCollision_SSSC(CollisionObject* pCollider, CollisionObject* pReceiver,
                                            Restrictor* pRestrictor, CollisionOptimizationInfo* pInfo) const
{
    if (pCollider->GetPose() || pReceiver->GetPose())
    {
        return CheckForCollision(pCollider, pReceiver, pRestrictor, pInfo);
    }

    const PblMatrix& colliderMatrix = pCollider->GetMatrix();
    const PblMatrix& receiverMatrix = pReceiver->GetMatrix();
    const CollisionModel* pOtherModel = pReceiver->mCollisionModel;
    bool bUseIgnores = pInfo && pInfo->ignoreMasks;
    bool bUseBodyCache = pInfo && pInfo->bodyMatrices;
    bool bUseOtherCache = pInfo && pInfo->otherModelMatrices;

    const bool bFastPos = g_r0SimFast && !g_r0CpuOld && !bUseOtherCache;
    float aFar[64][4];
    unsigned aKnown[2] = { 0, 0 };

    for (unsigned char i = 0; i < mNumBodies; ++i)
    {
        const CollisionMask& mask = (*sCollisionMask)[i];
        if (IsEmpty(mask))
        {
            continue;
        }

        sCollisionResult.mColliderId = i;
        CollisionBody* pBody = mBody[i];
        const PblMatrix* pMatrix;
        PblMatrix matrix;
        if (bUseBodyCache)
        {
            if (pInfo->refreshMatrices[i])
            {
                pInfo->bodyMatrices[i] = pBody->mMatrix * colliderMatrix;
                pInfo->refreshMatrices[i] = false;
            }
            pMatrix = &pInfo->bodyMatrices[i];
        }
        else
        {
            matrix = pBody->mMatrix * colliderMatrix;
            pMatrix = &matrix;
        }

        const int iAhead = g_r0SimFast ? pOtherModel->mNumBodies : 0;
        if (!(aKnown[0] | aKnown[1])) for (int k = 0; k < iAhead && k < 3; ++k) R0PldBody(pOtherModel->mBody[k], false);
        for (unsigned char j = 0; j < pOtherModel->mNumBodies; ++j)
        {
            if (!(*sCollisionMask)[i].IsSet(j))
            {
                continue;
            }
            if (bUseIgnores && pInfo->ignoreMasks[j].IsSet(i))
            {
                continue;
            }

            if (bFastPos)
            {
                const unsigned uBit = 1u << (j & 31);
                const CollisionBody* pFarBody = pOtherModel->mBody[j];
                float* pFar = aFar[j];
                if (!(aKnown[j >> 5] & uBit))
                {
                    if (j + 3 < iAhead) R0PldBody(pOtherModel->mBody[j + 3], false);
                    if (pFarBody->bIsMesh)
                    {
                        pFar = 0;
                    }
                    else
                    {
                        const float* t = &pFarBody->mMatrix.m[3][0];
                        const PblMatrix& r = receiverMatrix;
                        pFar[0] = t[0] * r.m[0][0] + t[1] * r.m[1][0] + t[2] * r.m[2][0] + t[3] * r.m[3][0];
                        pFar[1] = t[0] * r.m[0][1] + t[1] * r.m[1][1] + t[2] * r.m[2][1] + t[3] * r.m[3][1];
                        pFar[2] = t[0] * r.m[0][2] + t[1] * r.m[1][2] + t[2] * r.m[2][2] + t[3] * r.m[3][2];
                        pFar[3] = R0BodyRadius(pFarBody);
                        aKnown[j >> 5] |= uBit;
                    }
                }
                if (pFar)
                {
                    const PblVector3 vOther(pFar[0], pFar[1], pFar[2]);
                    if (__builtin_expect(g_r0CpuVerify, 0))
                    {
                        const PblMatrix full = pFarBody->mMatrix * receiverMatrix;
                        ++g_r0VfPair;
                        if (full.GetTranslation() != vOther || pFar[3] != ((const CollisionBodyPrimitive*)pFarBody)->GetRadius()) ++g_r0VfPairBad;
                    }
                    const float fDist2 = SquaredLength(pMatrix->GetTranslation() - vOther);
                    const float fRadiusBody = R0BodyRadius(pBody);
                    float fReach = pFar[3] + fRadiusBody;
                    if (fDist2 > fReach * fReach)
                    {
                        fReach = fRadiusBody * 1.5f + pFar[3];
                        if (fDist2 > fReach * fReach && bUseIgnores)
                        {
                            pInfo->ignoreMasks[j].SetId(i);
                        }
                        continue;
                    }
                }
            }
            else if (j + 3 < iAhead) R0PldBody(pOtherModel->mBody[j + 3], false);
            CollisionBody* pOther = pOtherModel->mBody[j];
            const PblMatrix* pOtherMatrix;
            PblMatrix otherMatrix;

            if (!bFastPos && !g_r0CpuOld && !bUseOtherCache && !pOther->bIsMesh)
            {
                const float* t = &pOther->mMatrix.m[3][0];
                const PblMatrix& r = receiverMatrix;
                PblVector3 vOther(t[0] * r.m[0][0] + t[1] * r.m[1][0] + t[2] * r.m[2][0] + t[3] * r.m[3][0],
                                  t[0] * r.m[0][1] + t[1] * r.m[1][1] + t[2] * r.m[2][1] + t[3] * r.m[3][1],
                                  t[0] * r.m[0][2] + t[1] * r.m[1][2] + t[2] * r.m[2][2] + t[3] * r.m[3][2]);
                float fDist2 = SquaredLength(pMatrix->GetTranslation() - vOther);
                float fRadiusOther = R0BodyRadius(pOther);
                float fRadiusBody = R0BodyRadius(pBody);
                if (__builtin_expect(g_r0CpuVerify, 0))
                {
                    const PblMatrix full = pOther->mMatrix * receiverMatrix;
                    ++g_r0VfPair;
                    if (full.GetTranslation() != vOther) ++g_r0VfPairBad;
                }
                float fReach = fRadiusOther + fRadiusBody;
                if (fDist2 > fReach * fReach)
                {
                    fReach = fRadiusBody * 1.5f + fRadiusOther;
                    if (fDist2 > fReach * fReach && bUseIgnores)
                    {
                        pInfo->ignoreMasks[j].SetId(i);
                    }
                    continue;
                }
            }
            if (bUseOtherCache)
            {
                pOtherMatrix = &pInfo->otherModelMatrices[j];
            }
            else
            {
                otherMatrix = pOther->mMatrix * receiverMatrix;
                pOtherMatrix = &otherMatrix;
            }

            if (!pOther->bIsMesh)
            {
                float fDist2 = SquaredLength(pMatrix->GetTranslation() - pOtherMatrix->GetTranslation());
                float fReach = ((CollisionBodyPrimitive*)pOther)->GetRadius() +
                               ((CollisionBodyPrimitive*)pBody)->GetRadius();
                if (fDist2 > fReach * fReach)
                {
                    fReach = ((CollisionBodyPrimitive*)pBody)->GetRadius() * 1.5f +
                             ((CollisionBodyPrimitive*)pOther)->GetRadius();
                    if (fDist2 > fReach * fReach && bUseIgnores)
                    {
                        pInfo->ignoreMasks[j].SetId(i);
                    }
                    continue;
                }
            }

            sCollisionResult.mReceiverId = j;
            aKnown[0] = aKnown[1] = 0;
            if (pOther->ReceiveCollision(*pMatrix, ((CollisionBodyPrimitive*)pBody)->mPrimitive, pCollider,
                                         *pOtherMatrix, pReceiver, pRestrictor))
            {
                for (int k = 0; k < CollisionObject::kNumLastCollided; ++k)
                {
                    if (pCollider->mLastCollidedObjs[k] == pReceiver)
                    {
                        return true;
                    }
                }
                pCollider->mLastCollidedObjs[2] = pCollider->mLastCollidedObjs[1];
                pCollider->mLastCollidedObjs[1] = pCollider->mLastCollidedObjs[0];
                pCollider->mLastCollidedObjs[0] = pReceiver;
                return true;
            }
        }
    }
    return false;
}

bool CollisionModel::CheckForCollision(CollisionObject* pCollider, CollisionObject* pReceiver,
                                       Restrictor* pRestrictor, CollisionOptimizationInfo* pInfo) const
{
    const CollisionModel* pOtherModel = pReceiver->mCollisionModel;
    bool bUseIgnores = pInfo && pInfo->ignoreMasks;
    bool bUseBodyCache = pInfo && pInfo->bodyMatrices;

    for (unsigned char i = 0; i < mNumBodies; ++i)
    {
        if (IsEmpty((*sCollisionMask)[i]) || mBody[i]->bIsMesh)
        {
            continue;
        }

        sCollisionResult.mColliderId = i;
        const PblMatrix* pMatrix;
        PblMatrix matrix;
        if (bUseBodyCache)
        {
            if (pInfo->refreshMatrices[i])
            {
                pInfo->bodyMatrices[i] = mBody[i]->GetWorldMatrix(pCollider->GetMatrix(), pCollider->GetPose());
                pInfo->refreshMatrices[i] = false;
            }
            pMatrix = &pInfo->bodyMatrices[i];
        }
        else
        {
            matrix = mBody[i]->GetWorldMatrix(pCollider->GetMatrix(), pCollider->GetPose());
            pMatrix = &matrix;
        }

        CollisionBody* pBody = mBody[i];
        for (unsigned char j = 0; j < pOtherModel->mNumBodies; ++j)
        {
            if (!(*sCollisionMask)[i].IsSet(j))
            {
                continue;
            }
            if (bUseIgnores && pInfo->ignoreMasks[j].IsSet(i))
            {
                continue;
            }

            sCollisionResult.mReceiverId = j;
            CollisionBody* pOther = pOtherModel->mBody[j];
            if (pOther->bIsMesh)
            {
                PblMatrix otherMatrix = pOtherModel->mBody[j]->GetWorldMatrix(pReceiver->GetMatrix(), pReceiver->GetPose());
                if (pOtherModel->mBody[j]->ReceiveCollision(*pMatrix, ((CollisionBodyPrimitive*)pBody)->mPrimitive, pCollider,
                                                            otherMatrix, pReceiver, pRestrictor))
                {
                    for (int k = 0; k < CollisionObject::kNumLastCollided; ++k)
                    {
                        if (pCollider->mLastCollidedObjs[k] == pReceiver)
                        {
                            return true;
                        }
                    }
                    pCollider->mLastCollidedObjs[2] = pCollider->mLastCollidedObjs[1];
                    pCollider->mLastCollidedObjs[1] = pCollider->mLastCollidedObjs[0];
                    pCollider->mLastCollidedObjs[0] = pReceiver;
                    return true;
                }
            }
            else
            {
#ifdef __ARM_NEON

                if (!g_r0CpuOld)
                {
                    float32x4_t vRow = vld1q_f32(&pOther->mMatrix.m[3][0]);
                    const RedPose* pPose = pReceiver->GetPose();
                    if (pPose && pOther->mParentHashName)
                    {
                        const PblMatrix* pParent = pPose->Find(pOther->mParentHashName);
                        if (pParent)
                        {
                            vRow = R0RowMul(vRow, *pParent);
                        }
                    }
                    float aRow[4];
                    vst1q_f32(aRow, R0RowMul(vRow, pReceiver->GetMatrix()));
                    PblVector3 vOther(aRow[0], aRow[1], aRow[2]);
                    if (__builtin_expect(g_r0CpuVerify, 0))
                    {
                        const PblMatrix full = pOther->GetWorldMatrix(pReceiver->GetMatrix(), pReceiver->GetPose());
                        ++g_r0VfPair;
                        if (full.GetTranslation() != vOther) ++g_r0VfPairBad;
                    }
                    float fDist2 = SquaredLength(vOther - pMatrix->GetTranslation());
                    float fRadiusOther = ((CollisionBodyPrimitive*)pOther)->GetRadius();
                    float fRadiusBody = ((CollisionBodyPrimitive*)pBody)->GetRadius();
                    float fReach = fRadiusOther + fRadiusBody;
                    if (fDist2 > fReach * fReach)
                    {
                        fReach = fRadiusBody * 1.5f + fRadiusOther;
                        if (fDist2 > fReach * fReach && bUseIgnores)
                        {
                            pInfo->ignoreMasks[j].SetId(i);
                        }
                        continue;
                    }
                }
#endif
                PblMatrix otherMatrix = pOther->GetWorldMatrix(pReceiver->GetMatrix(), pReceiver->GetPose());
                float fDist2 = SquaredLength(otherMatrix.GetTranslation() - pMatrix->GetTranslation());
                float fReach = ((CollisionBodyPrimitive*)pOther)->GetRadius() +
                               ((CollisionBodyPrimitive*)pBody)->GetRadius();
                if (fDist2 > fReach * fReach)
                {
                    fReach = ((CollisionBodyPrimitive*)pBody)->GetRadius() * 1.5f +
                             ((CollisionBodyPrimitive*)pOther)->GetRadius();
                    if (fDist2 > fReach * fReach && bUseIgnores)
                    {
                        pInfo->ignoreMasks[j].SetId(i);
                    }
                    continue;
                }

                PblMatrix bodyMatrix = *pMatrix;
                if (pOther->ReceiveCollision(bodyMatrix, ((CollisionBodyPrimitive*)pBody)->mPrimitive, pCollider,
                                             otherMatrix, pReceiver, pRestrictor))
                {
                    for (int k = 0; k < CollisionObject::kNumLastCollided; ++k)
                    {
                        if (pCollider->mLastCollidedObjs[k] == pReceiver)
                        {
                            return true;
                        }
                    }
                    pCollider->mLastCollidedObjs[2] = pCollider->mLastCollidedObjs[1];
                    pCollider->mLastCollidedObjs[1] = pCollider->mLastCollidedObjs[0];
                    pCollider->mLastCollidedObjs[0] = pReceiver;
                    return true;
                }
            }
        }
    }
    return false;
}

const CollisionResult* CollisionModel::CollideTerrain(CollisionObject* pObject, const PblMatrix& matrix,
                                                      const RedPose* pPose) const
{
    for (unsigned char i = 0; i < mNumBodies; ++i)
    {
        if (!(*sCollisionMask)[i].IsEmpty())
        {
            PblMatrix world = mBody[i]->GetWorldMatrix(matrix, pPose);
            if (mBody[i]->CollideTerrain(world, sCollisionResult.mSeparationNormal, sCollisionResult.mOverlap,
                                         sCollisionResult.mCollisionPosition))
            {
                pObject->SetTerrainHeight(i, -sCollisionResult.mOverlap);
                sCollisionResult.mColliderId = i;
                sCollisionResult.mReceiverId = 0;
                return &sCollisionResult;
            }
            pObject->SetTerrainHeight(i, -sCollisionResult.mOverlap);
        }
    }
    return NULL;
}

int CollisionModel::GetMaskId(unsigned int uiName) const
{
    for (int i = 0; i < mNumBodies; ++i)
    {
        if (mBody[i]->mName == uiName)
        {
            return i;
        }
    }
    return -1;
}

const float CollisionModel::GetHeightFromMaskID(int id) const
{
    if (id >= 0 && id < mNumBodies)
    {
        return mBody[id]->GetHeight();
    }
    return 0.0f;
}

unsigned int CollisionModel::GetParentNameFromMaskId(int id) const
{
    if (id >= 0 && id < mNumBodies)
    {
        return mBody[id]->mParentHashName;
    }
    return 0;
}

bool CollisionModel::PrepareCollision(CollisionObject*, const CollisionModel*, CollisionObject*,
                                      const CollisionMask& colliderMask, const CollisionMask& receiverMask) const
{
    for (int i = 0; i < mNumBodies; ++i)
    {
        if (colliderMask.IsSet(i))
        {
            (*sCollisionMask)[i] = receiverMask;
        }
        else
        {
            (*sCollisionMask)[i].ClearAll();
        }
    }
    return true;
}

static inline bool R0CutBox(CollisionBody* pBody, const RedPose* pPose, const PblVector3& vStart, const PblVector3& vDir, float fLength)
{
    if (pBody->bIsMesh || (pPose && pBody->mParentHashName)) return false;
    const CollisionBodyPrimitive* p = (const CollisionBodyPrimitive*)pBody;
    if (p->mPrimitive.mType != CollisionPrimitive::BOX || !R0RayMissesBox(p, vStart, vDir, fLength)) return false;
    if (__builtin_expect(g_r0CpuVerify, 0))
    {
        ++g_r0VfBox;
        PblVector3 vN;
        if (pBody->RayHit(pPose, vStart, vDir, fLength, &vN, 0.0f) < 1.0f || pBody->RayTest(pPose, vStart, vDir, fLength)) ++g_r0VfBoxBad;
    }
    return true;
}

float CollisionModel::RayHit(const PblMatrix& matrix, const RedPose* pPose, const PblVector3& vStart,
                             const PblVector3& vDir, float fLength, PblVector3* pNormal, int* pBodyId,
                             bool bOrdnance, float fRadius) const
{
    PblMatrix inverse = matrix.GetInverseFast();
    PblVector3 vLocalStart;
    PblVector3 vLocalDir;
    D3DXVec3TransformCoord((D3DXVECTOR3*)&vLocalStart, (const D3DXVECTOR3*)&vStart, (const D3DXMATRIX*)&inverse);
    D3DXVec3TransformNormal((D3DXVECTOR3*)&vLocalDir, (const D3DXVECTOR3*)&vDir, (const D3DXMATRIX*)&inverse);

    const bool bFast = g_r0SimFast && !(fRadius > 0.0f);
    if (bFast) for (int k = 0; k < mNumBodies && k < 2; ++k) R0PldBody(mBody[k], true);
    float fHit = 1.0f;
    PblVector3 vNormal;
    for (int i = 0; i < mNumBodies; ++i)
    {
        if (bOrdnance && !mOrdnanceMask.IsSet(i))
        {
            continue;
        }

        if (bFast)
        {
            if (i + 2 < mNumBodies) R0PldBody(mBody[i + 2], true);
            if (R0CutBox(mBody[i], pPose, vLocalStart, vLocalDir, fLength)) continue;
        }
        float fBodyHit = mBody[i]->RayHit(pPose, vLocalStart, vLocalDir, fLength, &vNormal, fRadius);
        if (fBodyHit < 1.0f)
        {
            fLength = fBodyHit * fLength;
            fHit = fBodyHit * fHit;
            if (pBodyId)
            {
                *pBodyId = i;
            }
            if (pNormal)
            {
                *pNormal = vNormal;
            }
        }
    }

    if (fHit < 1.0f && pNormal)
    {
        D3DXVec3TransformNormal((D3DXVECTOR3*)&vNormal, (const D3DXVECTOR3*)pNormal, (const D3DXMATRIX*)&matrix);
        *pNormal = vNormal;
    }
    return fHit;
}

bool CollisionModel::RayTest(const PblMatrix& matrix, const RedPose* pPose, const PblVector3& vStart,
                             const PblVector3& vDir, float fLength) const
{
    PblMatrix inverse = matrix.GetInverseFast();
    PblVector3 vLocalStart;
    PblVector3 vLocalDir;
    D3DXVec3TransformCoord((D3DXVECTOR3*)&vLocalStart, (const D3DXVECTOR3*)&vStart, (const D3DXMATRIX*)&inverse);
    D3DXVec3TransformNormal((D3DXVECTOR3*)&vLocalDir, (const D3DXVECTOR3*)&vDir, (const D3DXMATRIX*)&inverse);

    if (g_r0SimFast) for (int k = 0; k < mNumBodies && k < 2; ++k) R0PldBody(mBody[k], true);
    for (int i = 0; i < mNumBodies; ++i)
    {
        if (g_r0SimFast)
        {
            if (i + 2 < mNumBodies) R0PldBody(mBody[i + 2], true);
            if (R0CutBox(mBody[i], pPose, vLocalStart, vLocalDir, fLength)) continue;
        }
        if (mBody[i]->RayTest(pPose, vLocalStart, vLocalDir, fLength))
        {
            return true;
        }
    }
    return false;
}

void CollisionModel::RegisterCollision(int iCollider, int iReceiver)
{
    (*sCollisionMask)[iCollider].ClearId(iReceiver);
}

int CollisionModel::GetTargetBodyID(const PblVector3& vPos, const PblVector3& vDir, const PblMatrix& matrix,
                                    const RedPose* pPose) const
{
    int iBest = -1;
    float fBest = 0.0f;
    for (int i = 0; i < mNumBodies; ++i)
    {
        if (!mTargetableMask.IsSet(i))
        {
            continue;
        }

        PblMatrix world = mBody[i]->GetWorldMatrix(matrix, pPose);
        PblVector3 vTo(world.m[3][0] - vPos.x, world.m[3][1] - vPos.y, world.m[3][2] - vPos.z);
        PblVector3 vNorm;
        D3DXVec3Normalize((D3DXVECTOR3*)&vNorm, (const D3DXVECTOR3*)&vTo);
        vTo = vNorm;
        float fDot = vDir.y * vTo.y + vDir.x * vTo.x + vDir.z * vTo.z;
        if (fDot > fBest)
        {
            fBest = fDot;
            iBest = i;
        }
    }
    return iBest;
}

PblVector3 CollisionModel::GetTargetPoint(const PblVector3& vPos, const PblVector3& vDir, const PblMatrix& matrix,
                                          const RedPose* pPose) const
{
    PblVector3 vPoint = matrix.GetTranslation();
    float fBest = 0.0f;
    for (int i = 0; i < mNumBodies; ++i)
    {
        if (!mTargetableMask.IsSet(i))
        {
            continue;
        }

        PblMatrix world = mBody[i]->GetWorldMatrix(matrix, pPose);
        PblVector3 vTo(world.m[3][0] - vPos.x, world.m[3][1] - vPos.y, world.m[3][2] - vPos.z);
        vTo = Normalize(vTo);
        float fDot = DotProduct(vDir, vTo);
        if (fDot > fBest)
        {
            fBest = fDot;
            vPoint = world.GetTranslation();
        }
    }
    return vPoint;
}

const PblMatrix& CollisionModel::GetBodyMatrix(int id) const
{
    if (id < mNumBodies && id >= 0)
    {
        return mBody[id]->mMatrix;
    }
    return gMatrixIdentity;
}

PblMatrix CollisionModel::GetWorldMatrix(int id, const PblMatrix& matrix, const RedPose* pPose) const
{
    if (id < mNumBodies && id >= 0)
    {
        return mBody[id]->GetWorldMatrix(matrix, pPose);
    }
    return matrix;
}

PblMatrix CollisionModel::GetLocalMatrix(int id, const RedPose* pPose) const
{
    if (id < mNumBodies && id >= 0)
    {
        return mBody[id]->GetLocalMatrix(pPose);
    }
    return gMatrixIdentity;
}

const CollisionMask& CollisionModel::GetCollisionMask(const CollisionObjectType& eType) const
{
    switch (eType)
    {
    case COLL_STATIC:
        return mStaticMask;
    case COLL_ASTEROID:
    case COLL_RIGID:
        return mRigidMask;
    case COLL_SPECIAL:
        return mFlyingOrdnanceMask;
    case COLL_TERRAIN:
        return mTerrainMask;
    case COLL_ORDNANCE:
        return mOrdnanceMask;
    case COLL_TOWCABLE:
        return mTowCableMask;
    case COLL_TARGETABLE:
        return mTargetableMask;
    default:
        return mSoftMask;
    }
}

void CollisionModel::SetCollisionMask(const CollisionObjectType& eType, const CollisionMask& mask)
{
    switch (eType)
    {
    case COLL_ASTEROID:
    case COLL_RIGID:
        mRigidMask = mask;
        break;
    case COLL_STATIC:
        mStaticMask = mask;
        break;
    case COLL_TERRAIN:
        mTerrainMask = mask;
        break;
    case COLL_ORDNANCE:
        mOrdnanceMask = mask;
        break;
    case COLL_TOWCABLE:
        mTowCableMask = mask;
        break;
    case COLL_TARGETABLE:
        mTargetableMask = mask;
        break;
    default:
        mSoftMask = mask;
        break;
    }
}

CollisionBody* CollisionModel::SetBody(int id, CollisionBody* pBody)
{
    if (id >= mNumBodies || id < 0)
    {
        return 0;
    }
    CollisionBody* pOld = mBody[id];
    mBody[id] = pBody;
    return pOld;
}

CollisionBody* CollisionModel::GetBody(int id)
{
    if (id >= mNumBodies || id < 0)
    {
        return 0;
    }
    return mBody[id];
}

CollisionMask CollisionModel::sClientCollisionMask[64];
