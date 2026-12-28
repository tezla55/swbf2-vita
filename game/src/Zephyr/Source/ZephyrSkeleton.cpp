#include <d3dx9math.h>
#include "ZephyrSkeleton.h"
#include "ZephyrSkeletonShared.h"
#include "ZephyrPoseStatic.h"
#include "PebbleFL/Common/PblBitVector.h"

static const unsigned int kuiDummyRootHash = PblTEMPHash("DummyRoot");

template <int N>
ZephyrSkeleton<N>::ZephyrSkeleton()
{
    m_pShared = 0;
}

template <int N>
ZephyrSkeleton<N>::~ZephyrSkeleton()
{
    m_pShared = 0;
}

template <int N>
bool ZephyrSkeleton<N>::Open(const ZephyrSkeletonShared& kShared)
{
    m_pShared = const_cast<ZephyrSkeletonShared*>(&kShared);
    return true;
}

template <int N>
bool ZephyrSkeleton<N>::Open(const ZephyrSkeletonShared& kShared, const ZephyrPoseStatic<N>& kPoseFinal)
{
    m_pShared = const_cast<ZephyrSkeletonShared*>(&kShared);
    m_pPoseFinal = const_cast<ZephyrPoseStatic<N>*>(&kPoseFinal);
    return true;
}

template <int N>
void ZephyrSkeleton<N>::Close()
{
    m_pShared = 0;
}

template <int N>
void ZephyrSkeleton<N>::BuildWorldMatrices(const PblMatrix& kRootMatrix)
{
    const ZephyrTransform* pRoot = m_pPoseFinal->GetJointTransform(0);
    PblMatrix kLocal(pRoot->kQuat, PblVector3(0.0f, 0.0f, 0.0f));
    m_pWorldMatrices[0] = kLocal * kRootMatrix;

    char iChild = m_pShared->m_pJoints[0].m_iChild;
    if (iChild >= 0)
    {
        BuildWorldMatricesRecurseDown(iChild);
    }
}

template <int N>
void ZephyrSkeleton<N>::BuildWorldMatrices(const PblMatrix& kRootMatrix, PblBitVector<N>& kDirty)
{
    if (kDirty.IsBitSet(0))
    {
        const ZephyrTransform* pRoot = m_pPoseFinal->GetJointTransform(0);
        PblMatrix kLocal(pRoot->kQuat, PblVector3(0.0f, 0.0f, 0.0f));
        m_pWorldMatrices[0] = kLocal * kRootMatrix;
        kDirty.ClearBit(0);
    }

    char iChild = m_pShared->m_pJoints[0].m_iChild;
    if (iChild >= 0)
    {
        BuildWorldMatricesRecurseDown(iChild, kDirty);
    }
}

template <int N>
void ZephyrSkeleton<N>::BuildWorldMatrices(const PblMatrix& kRootMatrix, const PblBitVector<N>& kMask)
{
    PblBitVector<N> kDirty;
    kDirty.SetAll();

    const ZephyrTransform* pRoot = m_pPoseFinal->GetJointTransform(0);
    PblMatrix kLocal(pRoot->kQuat, PblVector3(0.0f, 0.0f, 0.0f));
    m_pWorldMatrices[0] = kLocal * kRootMatrix;
    kDirty.ClearBit(0);

    int iNumJoints = GetNumJoints();
    for (int i = 0; i < iNumJoints; i++)
    {
        if (kMask.IsBitSet(i) && kDirty.IsBitSet(i))
        {
            BuildWorldMatricesRecurseUp((char)i, kDirty);
        }
    }
}

template <int N>
void ZephyrSkeleton<N>::BuildWorldMatrices(const PblMatrix& kRootMatrix, int iJoint)
{
    const ZephyrTransform* pRoot = m_pPoseFinal->GetJointTransform(0);
    PblMatrix kLocal(pRoot->kQuat, PblVector3(0.0f, 0.0f, 0.0f));
    m_pWorldMatrices[0] = kLocal * kRootMatrix;

    if (iJoint)
    {
        BuildWorldMatricesRecurseUp((char)iJoint);
    }
}

template <int N>
void ZephyrSkeleton<N>::BuildWorldMatrices(const PblMatrix& kRootMatrix, int iJoint, PblBitVector<N>& kDirty)
{
    if (kDirty.IsBitSet(0))
    {
        const ZephyrTransform* pRoot = m_pPoseFinal->GetJointTransform(0);
        PblMatrix kLocal(pRoot->kQuat, PblVector3(0.0f, 0.0f, 0.0f));
        m_pWorldMatrices[0] = kLocal * kRootMatrix;
        kDirty.ClearBit(0);
    }

    if (iJoint)
    {
        BuildWorldMatricesRecurseUp((char)iJoint, kDirty);
    }
}

template <int N>
void ZephyrSkeleton<N>::BuildWorldMatricesRecurseDown(char iJoint)
{
    const ZephyrJointShared* pJoint = &m_pShared->m_pJoints[iJoint];
    if (pJoint->m_kCrc == kuiDummyRootHash)
    {
        m_pWorldMatrices[iJoint] = m_pWorldMatrices[pJoint->m_iParent];
    }
    else
    {
        const ZephyrTransform& kPose = *m_pPoseFinal->GetJointTransform(iJoint);
        const ZephyrTransform& kBase = pJoint->m_kBaseTransform;
        PblVector3 kTrans = (pJoint->mTransformFlags & 1) ? kPose.kTrans : kBase.kTrans;
        if (pJoint->mTransformFlags & 2)
        {
            kTrans *= pJoint->mScale;
        }

        PblMatrix kLocal(kPose.kQuat, kTrans);
        m_pWorldMatrices[iJoint] = kLocal * m_pWorldMatrices[pJoint->m_iParent];
    }

    if (pJoint->m_iSibling >= 0)
    {
        BuildWorldMatricesRecurseDown(pJoint->m_iSibling);
    }

    if (pJoint->m_iChild >= 0)
    {
        BuildWorldMatricesRecurseDown(pJoint->m_iChild);
    }
}

template <int N>
void ZephyrSkeleton<N>::BuildWorldMatricesRecurseDown(char iJoint, PblBitVector<N>& kDirty)
{
    const ZephyrJointShared* pJoint = &m_pShared->m_pJoints[iJoint];
    if (kDirty.IsBitSet(iJoint))
    {
        if (pJoint->m_kCrc == kuiDummyRootHash)
        {
            m_pWorldMatrices[iJoint] = m_pWorldMatrices[pJoint->m_iParent];
        }
        else
        {
            const ZephyrTransform& kPose = *m_pPoseFinal->GetJointTransform(iJoint);
            const ZephyrTransform& kBase = pJoint->m_kBaseTransform;
            PblVector3 kTrans = (pJoint->mTransformFlags & 1) ? kPose.kTrans : kBase.kTrans;
            if (pJoint->mTransformFlags & 2)
            {
                kTrans *= pJoint->mScale;
            }

            PblMatrix kLocal(kPose.kQuat, kTrans);
            m_pWorldMatrices[iJoint] = kLocal * m_pWorldMatrices[pJoint->m_iParent];
        }
        kDirty.ClearBit(iJoint);
    }

    if (pJoint->m_iSibling >= 0)
    {
        BuildWorldMatricesRecurseDown(pJoint->m_iSibling, kDirty);
    }

    if (pJoint->m_iChild >= 0)
    {
        BuildWorldMatricesRecurseDown(pJoint->m_iChild, kDirty);
    }
}

template <int N>
void ZephyrSkeleton<N>::BuildWorldMatricesRecurseUp(char iJoint)
{
    const ZephyrJointShared* pJoint = &m_pShared->m_pJoints[iJoint];
    if (pJoint->m_iParent)
    {
        BuildWorldMatricesRecurseUp(pJoint->m_iParent);
    }

    if (pJoint->m_kCrc == kuiDummyRootHash)
    {
        m_pWorldMatrices[iJoint] = m_pWorldMatrices[pJoint->m_iParent];
    }
    else
    {
        const ZephyrTransform& kPose = *m_pPoseFinal->GetJointTransform(iJoint);
        const ZephyrTransform& kBase = pJoint->m_kBaseTransform;
        PblVector3 kTrans = (pJoint->mTransformFlags & 1) ? kPose.kTrans : kBase.kTrans;
        if (pJoint->mTransformFlags & 2)
        {
            kTrans *= pJoint->mScale;
        }

        PblMatrix kLocal(kPose.kQuat, kTrans);
        m_pWorldMatrices[iJoint] = kLocal * m_pWorldMatrices[pJoint->m_iParent];
    }
}

template <int N>
void ZephyrSkeleton<N>::BuildWorldMatricesRecurseUp(char iJoint, PblBitVector<N>& kDirty)
{
    kDirty.ClearBit(iJoint);

    const ZephyrJointShared* pJoint = &m_pShared->m_pJoints[iJoint];
    if (kDirty.IsBitSet(pJoint->m_iParent))
    {
        BuildWorldMatricesRecurseUp(pJoint->m_iParent, kDirty);
    }

    if (pJoint->m_kCrc == kuiDummyRootHash)
    {
        m_pWorldMatrices[iJoint] = m_pWorldMatrices[pJoint->m_iParent];
    }
    else
    {
        const ZephyrTransform& kPose = *m_pPoseFinal->GetJointTransform(iJoint);
        const ZephyrTransform& kBase = pJoint->m_kBaseTransform;
        PblVector3 kTrans = (pJoint->mTransformFlags & 1) ? kPose.kTrans : kBase.kTrans;
        if (pJoint->mTransformFlags & 2)
        {
            kTrans *= pJoint->mScale;
        }

        PblMatrix kLocal(kPose.kQuat, kTrans);
        m_pWorldMatrices[iJoint] = kLocal * m_pWorldMatrices[pJoint->m_iParent];
    }
}

template class ZephyrSkeleton<32>;
template class ZephyrSkeleton<64>;
