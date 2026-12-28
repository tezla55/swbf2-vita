#include <d3dx9math.h>

#include "RedPose.h"
#include "RedSkeleton.h"
#include "Zephyr/Source/ZephyrPoseStatic.h"
#include "Zephyr/Source/ZephyrSkeletonShared.h"

extern "C" { int R0UbOn(void); void R0UbNote(int kind, unsigned a, unsigned b); }

extern "C" int g_r0SimFast;
class PblMatrix;
extern PblMatrix gMatrixIdentity;
#define _IdentityMatrix (gMatrixIdentity)

void RedPose::BindToSkeleton(RedSkeleton const* pSkeleton) const
{
    m_pSkeleton = pSkeleton;
}

void RedPose::GetHardSkinMatrices(PblMatrix* pMatrices, unsigned char const* pIndices,
                                  unsigned int uiCount) const
{
    const unsigned int uiUbNumBones = m_pSkeleton ? m_pSkeleton->m_uiNumBones : 0u;
    for (unsigned int i = 0; i < uiCount; ++i)
    {
        if (R0UbOn() && pIndices[i] >= uiUbNumBones)
        {
            R0UbNote(6, pIndices[i], uiUbNumBones);
            pMatrices[i] = _IdentityMatrix;
            continue;
        }
        pMatrices[i] = _GetBoneMatrix(pIndices[i]);
    }
}

void RedPose::GetSkinMatrices(PblMatrix* pMatrices, unsigned char const* pIndices,
                              unsigned int uiCount) const
{
    const unsigned int uiUbNumBones = m_pSkeleton ? m_pSkeleton->m_uiNumBones : 0u;
    for (unsigned int i = 0; i < uiCount; ++i)
    {
        unsigned int uiBone = pIndices[i];
        if (R0UbOn() && uiBone >= uiUbNumBones)
        {
            R0UbNote(5, uiBone, uiUbNumBones);
            pMatrices[i] = _IdentityMatrix;
            continue;
        }
        PblMatrix const& rBone = _GetBoneMatrix(uiBone);
        if (&rBone != &_IdentityMatrix)
        {
            pMatrices[i] = m_pSkeleton->m_amDefaultPoseInv[uiBone] * rBone;
        }
        else
        {
            pMatrices[i] = m_pSkeleton->m_amDefaultPoseInv[uiBone];
        }
    }
}

PblMatrix const& RedPose::_GetBoneMatrix(int iBone) const
{
    PblMatrix const* pMatrix = Find(m_pSkeleton->m_auiNameHash[iBone]);
    return pMatrix ? *pMatrix : _IdentityMatrix;
}

template <int N>
unsigned int RedPose::ConvertFromZephyrPose(const ZephyrSkeleton<N>& kSkel)
{
    unsigned int uiNumJoints = kSkel.m_pShared->m_uNumJoints;
    for (unsigned int i = 0; i < uiNumJoints; ++i)
    {
        unsigned int uiCrc = kSkel.m_pShared->m_pJoints[i].m_kCrc;

        if (g_r0SimFast)
        {
            const PblMatrix* pWorld = &kSkel.m_pWorldMatrices[i];
            const int iBefore = GetNumEntries();
            Store(uiCrc, pWorld);
            if (GetNumEntries() == iBefore && Find(uiCrc) != pWorld)
            {
                Remove(uiCrc);
                Store(uiCrc, pWorld);
            }
            continue;
        }
        if (Find(uiCrc))
        {
            Remove(uiCrc);
        }
        Store(uiCrc, &kSkel.m_pWorldMatrices[i]);
    }
    return uiNumJoints;
}

template unsigned int RedPose::ConvertFromZephyrPose<32>(const ZephyrSkeleton<32>& kSkel);
template unsigned int RedPose::ConvertFromZephyrPose<64>(const ZephyrSkeleton<64>& kSkel);

template <int N>
unsigned int RedPose::ConvertFromZephyrPose(const ZephyrPoseStatic<N>& kPose)
{
    return ConvertFromZephyrPose(*kPose.GetSkeleton());
}

template unsigned int RedPose::ConvertFromZephyrPose<32>(const ZephyrPoseStatic<32>& kPose);
