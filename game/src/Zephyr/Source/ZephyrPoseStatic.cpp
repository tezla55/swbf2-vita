#include "ZephyrPoseStatic.h"
#include "ZephyrPoseDyn.h"
#include "ZephyrSkeletonShared.h"
#include "PebbleFL/Common/PblBitVector.h"

extern "C" int g_r0ScenePld;
template <int N>
static inline __attribute__((always_inline)) void R0PrefetchJoint(const ZephyrPoseDyn<N>& kPose, int i)
{
    const int iIdx = kPose.GetAnimJointIdx((unsigned short)i);
    if (!g_r0ScenePld || iIdx < 0 || !kPose.m_kAnim.m_pkAnim)
    {
        return;
    }
    const char* const pcQuat = (const char*)&kPose.m_kAnim.m_pkJointQuatStates[iIdx];
    const char* const pcTran = (const char*)&kPose.m_kAnim.m_pkJointTranStates[iIdx];
    const char* const pcJoint = (const char*)&kPose.m_kAnim.m_pkAnim->m_pkJoints[iIdx];
    __builtin_prefetch(pcQuat);
    __builtin_prefetch(pcQuat + sizeof(ZephyrAnimJoint::DecompQuatState) - 1);
    __builtin_prefetch(pcTran);
    __builtin_prefetch(pcTran + sizeof(ZephyrAnimJoint::DecompTranState) - 1);
    __builtin_prefetch(pcJoint);
    __builtin_prefetch(pcJoint + sizeof(ZephyrAnimJoint) - 1);
}

static inline const ZephyrTransform& GetBaseTransform(const ZephyrJointShared* pJoint)
{
    return pJoint->m_kBaseTransform;
}

template <int N>
ZephyrPoseStatic<N>::ZephyrPoseStatic()
{
    m_pSkel = 0;
}

template <int N>
ZephyrPoseStatic<N>::~ZephyrPoseStatic()
{
    Close();
}

template <int N>
void ZephyrPoseStatic<N>::Open(const ZephyrSkeleton<N>& kSkel)
{
    Close();

    m_pSkel = const_cast<ZephyrSkeleton<N>*>(&kSkel);
}

template <int N>
void ZephyrPoseStatic<N>::Close()
{
}

template <int N>
void ZephyrPoseStatic<N>::Set(const ZephyrPoseDyn<N>& kPose, bool bUseDefault)
{
    for (int i = 0; i < m_pSkel->GetNumJoints(); i++)
    {
        if (i + 2 < m_pSkel->GetNumJoints())
        {
            R0PrefetchJoint(kPose, i + 2);
        }
        short iAnimIdx = kPose.GetAnimJointIdx((unsigned short)i);
        if (iAnimIdx >= 0)
        {
            kPose.GetJointTransform(m_pJoints[i], iAnimIdx);
        }
        else
        {

            if (bUseDefault)
            {
                m_pJoints[i] = GetBaseTransform(m_pSkel->GetJointShared(i));
            }
        }
    }
}

template <int N>
void ZephyrPoseStatic<N>::Set(const ZephyrPoseDyn<N>& kPose, const PblBitVector<N>& kMask, bool bUseDefault)
{
    for (int i = 0; i < m_pSkel->GetNumJoints(); i++)
    {
        if (i + 2 < m_pSkel->GetNumJoints() && kMask.IsBitSet(i + 2))
        {
            R0PrefetchJoint(kPose, i + 2);
        }
        if (!kMask.IsBitSet(i))
        {
            continue;
        }

        short iAnimIdx = kPose.GetAnimJointIdx((unsigned short)i);
        if (iAnimIdx >= 0)
        {
            kPose.GetJointTransform(m_pJoints[i], iAnimIdx);
        }
        else
        {
            if (bUseDefault)
            {
                m_pJoints[i] = GetBaseTransform(m_pSkel->GetJointShared(i));
            }
        }
    }
}

template <int N>
void ZephyrPoseStatic<N>::SetBasePose()
{
    for (int i = 0; i < m_pSkel->GetNumJoints(); i++)
    {
        m_pJoints[i] = GetBaseTransform(m_pSkel->GetJointShared(i));
    }
}

template <int N>
void ZephyrPoseStatic<N>::Blend(const ZephyrPoseDyn<N>& kPose, float fWeight)
{
    ZephyrTransform kT;

    for (int i = 0; i < m_pSkel->GetNumJoints(); i++)
    {
        if (i + 2 < m_pSkel->GetNumJoints())
        {
            R0PrefetchJoint(kPose, i + 2);
        }
        short iAnimIdx = kPose.GetAnimJointIdx((unsigned short)i);
        if (iAnimIdx < 0)
        {

            continue;
        }

        if (!m_pJoints[i].IsValid())
        {
            kPose.GetJointTransform(m_pJoints[i], iAnimIdx);
            continue;
        }

        kPose.GetJointTransform(kT, iAnimIdx);

        m_pJoints[i].kQuat = Interpolate(m_pJoints[i].kQuat, kT.kQuat, fWeight);
        m_pJoints[i].kTrans = Interpolate(m_pJoints[i].kTrans, kT.kTrans, fWeight);
    }
}

template <int N>
void ZephyrPoseStatic<N>::Blend(const ZephyrPoseDyn<N>& kPose, const PblBitVector<N>& kMask, float fWeight)
{
    ZephyrTransform kT;

    for (int i = 0; i < m_pSkel->GetNumJoints(); i++)
    {
        if (i + 2 < m_pSkel->GetNumJoints() && kMask.IsBitSet(i + 2))
        {
            R0PrefetchJoint(kPose, i + 2);
        }
        if (!kMask.IsBitSet(i))
        {
            continue;
        }

        short iAnimIdx = kPose.GetAnimJointIdx((unsigned short)i);
        if (iAnimIdx < 0)
        {
            continue;
        }

        if (!m_pJoints[i].IsValid())
        {
            kPose.GetJointTransform(m_pJoints[i], iAnimIdx);
            continue;
        }

        kPose.GetJointTransform(kT, iAnimIdx);

        m_pJoints[i].kQuat = Interpolate(m_pJoints[i].kQuat, kT.kQuat, fWeight);
        m_pJoints[i].kTrans = Interpolate(m_pJoints[i].kTrans, kT.kTrans, fWeight);
    }
}

template class ZephyrPoseStatic<32>;
template class ZephyrPoseStatic<64>;
