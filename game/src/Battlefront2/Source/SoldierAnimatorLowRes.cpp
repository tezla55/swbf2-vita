#include <d3dx9math.h>
#include "SoldierAnimatorLowRes.h"

#include <math.h>
#include <stdio.h>

#include "Combo.h"
#include "EntitySoldier.h"
#include "SoldierAnimation.h"
#include "SoldierAnimationData.h"
#include "SoldierAnimatorClass.h"
#include "SoldierAnimType.h"
#include "GameLoop.h"
#include "NetGame.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Util/RedAnimation.h"
#include "Zephyr/Source/ZephyrAnim.h"
#include "Zephyr/Source/ZephyrAnimBank.h"
#include "Zephyr/Source/ZephyrSkeletonShared.h"

static const char* const HUMAN_LOWRES_BANK = "humanlz";

extern PblVector3 gVectorZero;

SoldierAnimatorLowResClass::PoseClass SoldierAnimatorLowResClass::s_PoseClasses[7] = {
    { "rifle_stand_idle_emote", 1 },
    { "rifle_crouch_idle_emote", 1 },
    { "rifle_crouch_idle_takeknee", 1 },
    { "rifle_jetpack_hover", 1 },
    { "rifle_diveforward", 1 },
    { "rifle_thrown_flail", 1 },
    { "", 1 },
};

SoldierAnimatorLowResClass::AnimClass SoldierAnimatorLowResClass::s_AnimClasses[2] = {
    { "rifle_stand_runforward", 0 },
    { "rifle_stand_death_backward", 0 },
};

SoldierAnimatorLowResClass::AnimPoolClass SoldierAnimatorLowResClass::s_AnimPoolClasses[2] = {
    { &s_AnimClasses[0], 1, 3, true },
    { &s_AnimClasses[1], 1, 8, false },
};

SoldierAnimatorLowResClass* SoldierAnimatorLowResClass::s_pHead;

SoldierAnimatorLowResClass* SoldierAnimatorLowResClass::s_pTail;

const RedPose* SoldierAnimatorLowRes::GetPose()
{
    return &mPose;
}

int SoldierAnimatorLowRes::GetFramesSinceUsed() const
{
    return 0;
}

bool SoldierAnimatorLowRes_UnsharedPool::GetRootMatrixAnimation(const EntitySoldier& soldier,
                                                                PblMatrix& kMatrix) const
{
    return false;
}

void SoldierAnimatorLowResClass::Create()
{
    s_pTail = s_pHead = new SoldierAnimatorLowResClass(HUMAN_LOWRES_BANK, NULL);
}

namespace
{
inline const ZephyrAnim* FindBankAnimation(const RedAnimation* pAnimation, unsigned int uiHash)
{
    if (!pAnimation->_pZephyrAnimBank)
    {
        return NULL;
    }
    return pAnimation->_pZephyrAnimBank->Find(uiHash);
}

struct HighResPoseClass
{
    SoldierAnimationBank::MAP eMap;
    unsigned char uiAnimIndex;
    unsigned short uiFrame;
};

}

void SoldierAnimatorLowResClass::PostLoad()
{
    int iNumPoses = SoldierAnimationBank::s_iNumAnimations + NUM_BASE_POSES;

    for (SoldierAnimatorLowResClass* pClass = s_pHead; pClass; pClass = pClass->m_pNext)
    {
        pClass->m_aPose = new Pose[iNumPoses];

        PblBitVector<32> kMask;
        SetupJointMask(pClass->m_pZephyrSkeletonShared, pClass->m_pZephyrSkeletonShared, kMask);

        char acName[256] = "_0";
        HighResPoseClass aHighResPoseClass[256];

        int iNumAnimations = 1;
        RedAnimation* apAnimation[11];
        for (int k = 1; k < 11; ++k)
        {
            apAnimation[k] = NULL;
        }
        apAnimation[0] = RedAnimation::Find(pClass->m_uiNameHash);
        if (!apAnimation[0])
        {
            apAnimation[0] = RedAnimation::Find(PblHash(pClass->m_uiNameHash, acName));
            for (iNumAnimations = 1; iNumAnimations < 10; ++iNumAnimations)
            {
                acName[1] = (char)('0' + iNumAnimations);
                apAnimation[iNumAnimations] = RedAnimation::Find(PblHash(pClass->m_uiNameHash, acName));
                if (!apAnimation[iNumAnimations])
                {
                    break;
                }
            }
        }

        int iPrefixLen = _snprintf(acName, sizeof(acName), "%s_", pClass->m_szName);
        int iSuffixSize = sizeof(acName) - iPrefixLen;

        int i;
        for (i = 0; i < NUM_BASE_POSES; ++i)
        {
            Pose* pPose = &pClass->m_aPose[i];
            {
                int iLen = iPrefixLen + _snprintf(&acName[iPrefixLen], iSuffixSize, s_PoseClasses[i].m_szName);
                char* pcEnd = &acName[iLen];
                _snprintf(pcEnd, 256 - iLen, "_full");
                unsigned int uiFullHash = PblTEMPHash(acName);
                *pcEnd = 0;
                unsigned int uiHash = PblTEMPHash(acName);
                pPose->m_pZephyrAnim = FindBankAnimation(apAnimation[0], uiHash);
                if (!pPose->m_pZephyrAnim)
                {
                    pPose->m_pZephyrAnim = FindBankAnimation(apAnimation[0], uiFullHash);
                    for (int k = 1; k < iNumAnimations && !pPose->m_pZephyrAnim; ++k)
                    {
                        pPose->m_pZephyrAnim = FindBankAnimation(apAnimation[k], uiHash);
                        if (!pPose->m_pZephyrAnim)
                        {
                            pPose->m_pZephyrAnim = FindBankAnimation(apAnimation[k], uiFullHash);
                        }
                    }
                }
            }
            if (!pPose->m_pZephyrAnim)
            {
                if (pClass->m_pParent)
                {
                    pPose->m_pZephyrAnim = pClass->m_pParent->m_aPose[i].m_pZephyrAnim;
                }
                if (!pPose->m_pZephyrAnim)
                {
                    pPose->m_pZephyrAnim =
                        pClass->m_aPose[i == POSE_CROUCH_TAKEKNEE ? POSE_CROUCH : POSE_STAND].m_pZephyrAnim;
                }
            }

            pPose->m_pAnimator = new SoldierAnimatorLowRes;
            pPose->m_pAnimator->Initialize(pClass->m_pZephyrSkeletonShared, kMask, &s_PoseClasses[i], pPose,
                                           (POSE)i);
        }

        for (; i < iNumPoses; ++i)
        {
            Pose* pPose = &pClass->m_aPose[i];
            {
                int iLen = iPrefixLen + _snprintf(&acName[iPrefixLen], iSuffixSize, SoldierAnimationBank::GetAnimationName((SoldierAnimationBank::ANIMATION)(i - NUM_BASE_POSES)));
                char* pcEnd = &acName[iLen];
                _snprintf(pcEnd, 256 - iLen, "_full");
                unsigned int uiFullHash = PblTEMPHash(acName);
                *pcEnd = 0;
                unsigned int uiHash = PblTEMPHash(acName);
                pPose->m_pZephyrAnim = FindBankAnimation(apAnimation[0], uiHash);
                if (!pPose->m_pZephyrAnim)
                {
                    pPose->m_pZephyrAnim = FindBankAnimation(apAnimation[0], uiFullHash);
                    for (int k = 1; k < iNumAnimations && !pPose->m_pZephyrAnim; ++k)
                    {
                        pPose->m_pZephyrAnim = FindBankAnimation(apAnimation[k], uiHash);
                        if (!pPose->m_pZephyrAnim)
                        {
                            pPose->m_pZephyrAnim = FindBankAnimation(apAnimation[k], uiFullHash);
                        }
                    }
                }
            }
            if (!pPose->m_pZephyrAnim && pClass->m_pParent)
            {
                pPose->m_pZephyrAnim = pClass->m_pParent->m_aPose[i].m_pZephyrAnim;
            }

            if (!pPose->m_pZephyrAnim)
            {
                pPose->m_pAnimator = NULL;
                continue;
            }

            pPose->m_pAnimator = new SoldierAnimatorLowRes;
            pPose->m_pAnimator->Initialize(pClass->m_pZephyrSkeletonShared, kMask, &s_PoseClasses[POSE_CUSTOM],
                                           pPose, (POSE)i);
        }

        for (int iPool = 0; iPool < NUM_BASE_ANIMPOOLS; ++iPool)
        {
            const AnimPoolClass* pPoolClass = &s_AnimPoolClasses[iPool];
            const ZephyrAnim** apZephyrAnim = new const ZephyrAnim*[pPoolClass->m_iNumAnims];

            const ZephyrAnim** apParentAnim;
            if (!pClass->m_pParent)
            {
                apParentAnim = NULL;
            }
            else if (pPoolClass->m_bLoop)
            {
                apParentAnim = pClass->m_pParent->m_AnimPool.m_apZephyrAnim;
            }
            else
            {
                apParentAnim = pClass->m_pParent->m_UnsharedAnimPool.m_apZephyrAnim;
            }

            for (int j = 0; j < pPoolClass->m_iNumAnims; ++j)
            {
                {
                    int iLen = iPrefixLen + _snprintf(&acName[iPrefixLen], iSuffixSize, pPoolClass->m_aAnims[j].m_szName);
                    char* pcEnd = &acName[iLen];
                    _snprintf(pcEnd, 256 - iLen, "_full");
                    unsigned int uiFullHash = PblTEMPHash(acName);
                    *pcEnd = 0;
                    unsigned int uiHash = PblTEMPHash(acName);
                    apZephyrAnim[j] = FindBankAnimation(apAnimation[0], uiHash);
                    if (!apZephyrAnim[j])
                    {
                        apZephyrAnim[j] = FindBankAnimation(apAnimation[0], uiFullHash);
                        for (int k = 1; k < iNumAnimations && !apZephyrAnim[j]; ++k)
                        {
                            apZephyrAnim[j] = FindBankAnimation(apAnimation[k], uiHash);
                            if (!apZephyrAnim[j])
                            {
                                apZephyrAnim[j] = FindBankAnimation(apAnimation[k], uiFullHash);
                            }
                        }
                    }
                }
                if (!apZephyrAnim[j])
                {
                    if (apParentAnim)
                    {
                        apZephyrAnim[j] = apParentAnim[j];
                    }
                    if (!apZephyrAnim[j])
                    {
                        apZephyrAnim[j] = pClass->m_aPose[POSE_STAND].m_pZephyrAnim;
                    }
                }
            }

            if (pPoolClass->m_bLoop)
            {
                AnimPool* pPool = &pClass->m_AnimPool;
                pPool->m_apZephyrAnim = apZephyrAnim;
                pPool->m_iLastUsed = 0;
                pPool->m_apAnimator = new SoldierAnimatorLowRes_Pool[pPoolClass->m_iPoolSize];
                for (int j = 0; j < pPoolClass->m_iPoolSize; ++j)
                {
                    pPool->m_apAnimator[j].Initialize(pClass->m_pZephyrSkeletonShared, kMask, pPoolClass, pPool,
                                                      (ANIMPOOL)iPool);
                }
            }
            else
            {
                UnsharedAnimPool* pPool = &pClass->m_UnsharedAnimPool;
                pPool->m_apZephyrAnim = apZephyrAnim;
                pPool->m_apAnimator = new SoldierAnimatorLowRes_UnsharedPool[pPoolClass->m_iPoolSize];
                for (int j = 0; j < pPoolClass->m_iPoolSize; ++j)
                {
                    pPool->m_apAnimator[j].Initialize(pClass->m_pZephyrSkeletonShared, kMask, pPoolClass, pPool,
                                                      (ANIMPOOL)iPool);
                }
            }
        }

        ZephyrSkeletonShared* pHighResSkeleton = NULL;
        pClass->m_pHighResAnimPool = NULL;
        pClass->m_aHighResPose = NULL;
        pClass->m_iNumHighResPoses = 0;

        for (int iMap = SoldierAnimationBank::NUM_STANDARD_MAPS; iMap < SoldierAnimationBank::s_iNumMaps; ++iMap)
        {
            SoldierAnimationBank::MAP eMap = (SoldierAnimationBank::MAP)iMap;
            SoldierAnimationBank::COMBO eCombo =
                SoldierAnimationBank::GetWeaponCombo(SoldierAnimationBank::GetMapWeapon(eMap));
            if (eCombo == SoldierAnimationBank::INVALID_COMBO)
            {
                continue;
            }

            SoldierAnimationBank::BANK eBank = SoldierAnimationBank::GetMapBank(eMap);
            if (SoldierAnimationBank::GetLowResBankNameHash(SoldierAnimationBank::GetBankLowResBank(eBank)) !=
                pClass->m_uiNameHash)
            {
                continue;
            }

            unsigned int uiBankHash = SoldierAnimationBank::GetBankNameHash(eBank);
            RedAnimation* pAnimation = RedAnimation::Find(uiBankHash);
            if (!pAnimation)
            {
                pAnimation = RedAnimation::Find(PblHash(uiBankHash, "_0"));
                if (!pAnimation)
                {
                    continue;
                }
            }

            if (!pHighResSkeleton)
            {
                pHighResSkeleton = pAnimation->GetZephyrSkeletonShared();
                SetupJointMask(pHighResSkeleton, pClass->m_pZephyrSkeletonShared, kMask);
                if (!pHighResSkeleton)
                {
                    continue;
                }
            }

            if (!pClass->m_pHighResAnimPool)
            {
                pClass->m_pHighResAnimPool = new HighResAnimPool;
                pClass->m_pHighResAnimPool->m_iPoolSize = 8;
                pClass->m_pHighResAnimPool->m_apAnimator =
                    new SoldierAnimatorLowRes_HighResPool[pClass->m_pHighResAnimPool->m_iPoolSize];
                for (int j = 0; j < pClass->m_pHighResAnimPool->m_iPoolSize; ++j)
                {
                    pClass->m_pHighResAnimPool->m_apAnimator[j].Initialize(pHighResSkeleton, kMask);
                }
            }

            const Combo* pCombo = Combo::Find(SoldierAnimationBank::GetComboNameHash(eCombo));
            if (!pCombo)
            {
                continue;
            }

            for (unsigned int uiState = 1; uiState < pCombo->GetNumStates(); ++uiState)
            {
                const Combo::State* pState = pCombo->GetState(uiState);
                if (pState->GetNumAttacks())
                {
                    {
                        unsigned char uiIdxA = pState->GetAnimIndex();
                        if (uiIdxA < 164)
                        {
                            const SoldierAnimationData* pDataA = SoldierAnimationData::Get(uiIdxA, SoldierAnimType::UPPER);
                            if (pDataA->IsLowResPose())
                            {
                                int iCountA = pClass->m_iNumHighResPoses;
                                int nA;
                                for (nA = 0; nA < iCountA; ++nA)
                                {
                                    if (aHighResPoseClass[nA].eMap == eMap && aHighResPoseClass[nA].uiAnimIndex == uiIdxA)
                                    {
                                        break;
                                    }
                                }
                                if (nA == iCountA &&
                                    SoldierAnimatorClass::Instance()->GetUpperBodyAnimation(eMap, uiIdxA) &&
                                    SoldierAnimatorClass::Instance()->GetUpperBodyAnimation(eMap, uiIdxA)->GetAnimation())
                                {
                                    aHighResPoseClass[nA].eMap = eMap;
                                    aHighResPoseClass[nA].uiAnimIndex = uiIdxA;
                                    aHighResPoseClass[nA].uiFrame = pDataA->GetLowResPoseFrame();
                                    pClass->m_iNumHighResPoses = nA + 1;
                                }
                            }
                        }
                    }
                }
                else if (const Combo::Deflect* pDeflect = pState->GetDeflect())
                {
                    {
                        unsigned char uiIdxB = pState->GetAnimIndex();
                        if (uiIdxB < 164)
                        {
                            const SoldierAnimationData* pDataB = SoldierAnimationData::Get(uiIdxB, SoldierAnimType::UPPER);
                            if (pDataB->IsLowResPose())
                            {
                                int iCountB = pClass->m_iNumHighResPoses;
                                int nB;
                                for (nB = 0; nB < iCountB; ++nB)
                                {
                                    if (aHighResPoseClass[nB].eMap == eMap && aHighResPoseClass[nB].uiAnimIndex == uiIdxB)
                                    {
                                        break;
                                    }
                                }
                                if (nB == iCountB &&
                                    SoldierAnimatorClass::Instance()->GetUpperBodyAnimation(eMap, uiIdxB) &&
                                    SoldierAnimatorClass::Instance()->GetUpperBodyAnimation(eMap, uiIdxB)->GetAnimation())
                                {
                                    aHighResPoseClass[nB].eMap = eMap;
                                    aHighResPoseClass[nB].uiAnimIndex = uiIdxB;
                                    aHighResPoseClass[nB].uiFrame = pDataB->GetLowResPoseFrame();
                                    pClass->m_iNumHighResPoses = nB + 1;
                                }
                            }
                        }
                    }
                    for (unsigned int j = 0; j < pDeflect->GetNumDeflectAnimations(); ++j)
                    {
                        {
                            unsigned char uiIdxC = pDeflect->GetDeflectAnimIndex(j);
                            if (uiIdxC < 164)
                            {
                                const SoldierAnimationData* pDataC = SoldierAnimationData::Get(uiIdxC, SoldierAnimType::UPPER);
                                if (pDataC->IsLowResPose())
                                {
                                    int iCountC = pClass->m_iNumHighResPoses;
                                    int nC;
                                    for (nC = 0; nC < iCountC; ++nC)
                                    {
                                        if (aHighResPoseClass[nC].eMap == eMap && aHighResPoseClass[nC].uiAnimIndex == uiIdxC)
                                        {
                                            break;
                                        }
                                    }
                                    if (nC == iCountC &&
                                        SoldierAnimatorClass::Instance()->GetUpperBodyAnimation(eMap, uiIdxC) &&
                                        SoldierAnimatorClass::Instance()->GetUpperBodyAnimation(eMap, uiIdxC)->GetAnimation())
                                    {
                                        aHighResPoseClass[nC].eMap = eMap;
                                        aHighResPoseClass[nC].uiAnimIndex = uiIdxC;
                                        aHighResPoseClass[nC].uiFrame = pDataC->GetLowResPoseFrame();
                                        pClass->m_iNumHighResPoses = nC + 1;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        if (pClass->m_iNumHighResPoses)
        {
            pClass->m_aHighResPose = new HighResPose[pClass->m_iNumHighResPoses];

            PoseClass kPoseClass;
            kPoseClass.m_szName = NULL;
            for (int j = 0; j < pClass->m_iNumHighResPoses; ++j)
            {
                HighResPose* pPose = &pClass->m_aHighResPose[j];
                kPoseClass.m_iFrame = aHighResPoseClass[j].uiFrame + 1;
                pPose->eMap = aHighResPoseClass[j].eMap;
                pPose->uiAnimIndex = aHighResPoseClass[j].uiAnimIndex;
                pPose->m_pZephyrAnim =
                    SoldierAnimatorClass::Instance()->GetUpperBodyAnimation(pPose->eMap, pPose->uiAnimIndex)
                        ->GetAnimation();
                pPose->m_pAnimator = new SoldierAnimatorLowRes;
                pPose->m_pAnimator->Initialize(pHighResSkeleton, kMask, &kPoseClass, pPose,
                                               (POSE)(POSE_HIGHRES + j));
            }
        }
    }
}

void SoldierAnimatorLowResClass::AddBank(const char* pcName, const char* pcParent)
{
    if (!pcParent)
    {
        pcParent = HUMAN_LOWRES_BANK;
    }

    unsigned int uiNameHash = PblHash(pcName);
    unsigned int uiParentHash = PblHash(pcParent);

    RedAnimation* pAnimation = RedAnimation::Find(uiNameHash);
    if (!pAnimation)
    {
        pAnimation = RedAnimation::Find(PblHash(uiNameHash, "_0"));
        if (!pAnimation)
        {
            return;
        }
    }

    ZephyrSkeletonShared* pSkeleton = pAnimation->GetZephyrSkeletonShared();
    if (!pSkeleton)
    {
        return;
    }

    SoldierAnimatorLowResClass* pParent = NULL;
    if (uiParentHash != 0x20fd0e45  )
    {
        for (SoldierAnimatorLowResClass* pClass = s_pHead; pClass; pClass = pClass->m_pNext)
        {
            if (pClass->m_pZephyrSkeletonShared == pSkeleton)
            {
                return;
            }
            if (pClass->m_uiNameHash == uiParentHash)
            {
                pParent = pClass;
            }
        }
    }

    SoldierAnimatorLowResClass* pClass = new SoldierAnimatorLowResClass(pcName, pParent);
    s_pTail->m_pNext = pClass;
    s_pTail = pClass;
}

void SoldierAnimatorLowResClass::Destroy()
{
    while (s_pHead)
    {
        SoldierAnimatorLowResClass* pNext = s_pHead->m_pNext;
        delete s_pHead;
        s_pHead = pNext;
    }
    s_pTail = NULL;
}

SoldierAnimatorLowRes* SoldierAnimatorLowResClass::GetAnimator(const EntitySoldier& soldier)
{
    ZephyrSkeletonShared* pSkeleton = soldier.mClass->mSpecialSkeletonLowRes;

    for (SoldierAnimatorLowResClass* pClass = s_pHead; pClass; pClass = pClass->m_pNext)
    {
        if (pClass->m_pZephyrSkeletonShared == pSkeleton)
        {
            return pClass->GetAnimatorLocal(soldier);
        }
    }

    return s_pHead->GetAnimatorLocal(soldier);
}

SoldierAnimatorLowResClass::SoldierAnimatorLowResClass(const char* pcName,
                                                       const SoldierAnimatorLowResClass* pParent)
    : m_pNext(NULL),
      m_pParent(pParent),
      m_aPose(NULL),
      m_pHighResAnimPool(NULL),
      m_aHighResPose(NULL),
      m_iNumHighResPoses(0)
{
    unsigned int uiNameHash = PblHash(pcName);

    RedAnimation* pAnimation = RedAnimation::Find(uiNameHash);
    if (!pAnimation)
    {
        pAnimation = RedAnimation::Find(PblHash(uiNameHash, "_0"));
    }

    ZephyrSkeletonShared* pSkeletonShared = pAnimation->GetZephyrSkeletonShared();
    m_pZephyrSkeletonShared = pSkeletonShared;
    strlcpy(m_szName, pcName, sizeof(m_szName) - 1);
    m_uiNameHash = uiNameHash;

    SetupJointTransformAnimationFlag(pSkeletonShared);
}

SoldierAnimatorLowResClass::~SoldierAnimatorLowResClass()
{
    int iNumPoses = SoldierAnimationBank::s_iNumAnimations + NUM_BASE_POSES;

    if (m_aPose)
    {
        for (int i = 0; i < iNumPoses; ++i)
        {
            delete m_aPose[i].m_pAnimator;
        }
        delete[] m_aPose;
    }

    delete[] m_AnimPool.m_apAnimator;
    delete[] m_AnimPool.m_apZephyrAnim;

    delete[] m_UnsharedAnimPool.m_apAnimator;
    delete[] m_UnsharedAnimPool.m_apZephyrAnim;

    if (m_pHighResAnimPool)
    {
        delete[] m_pHighResAnimPool->m_apAnimator;
        delete m_pHighResAnimPool;
    }

    if (m_aHighResPose)
    {
        for (int i = 0; i < m_iNumHighResPoses; ++i)
        {
            delete m_aHighResPose[i].m_pAnimator;
        }
        delete[] m_aHighResPose;
    }
}

SoldierAnimatorLowRes* SoldierAnimatorLowResClass::GetAnimatorLocal(const EntitySoldier& soldier)
{
    POSE ePose;
    ANIMPOOL eAnimPool = ANIMPOOL_POSE;
    unsigned char uiAnimIndex = soldier.m_uiWeaponAnimIndex;

    if (m_pHighResAnimPool && SoldierAnimType::IsWeaponMeleeAnimIndex(uiAnimIndex))
    {
        SoldierAnimationBank::MAP eMap = soldier.m_eSoldierAnimationMap;

        int i;
        for (i = 0; i < m_iNumHighResPoses; ++i)
        {
            if (m_aHighResPose[i].eMap == eMap && m_aHighResPose[i].uiAnimIndex == uiAnimIndex)
            {
                break;
            }
        }

        if (i < m_iNumHighResPoses)
        {
            if (soldier.mSoldierAnimatorLowRes)
            {
                soldier.mSoldierAnimatorLowRes->GetOwnerAnimator(soldier, (POSE)(POSE_HIGHRES + i), ANIMPOOL_POSE);
            }
            return m_aHighResPose[i].m_pAnimator;
        }

        SoldierAnimatorLowRes_HighResPool* pAnimator;
        if (soldier.mSoldierAnimatorLowRes)
        {
            pAnimator = (SoldierAnimatorLowRes_HighResPool*)(
                soldier.mSoldierAnimatorLowRes->GetOwnerAnimator(soldier, POSE_ANIMPOOL, ANIMPOOL_HIGHRES));
            if (pAnimator)
            {
                pAnimator->SetAnim(eMap, uiAnimIndex);
                return pAnimator;
            }
        }
        else
        {
            pAnimator = NULL;
        }

        int iOldest = 0;
        float fOldest = 0.0f;
        for (i = 0; i < m_pHighResAnimPool->m_iPoolSize; ++i)
        {
            pAnimator = &m_pHighResAnimPool->m_apAnimator[i];
            if (!pAnimator->m_pOwner)
            {
                break;
            }
            if (pAnimator->mZephyrPoseDyn.m_fCurT > fOldest)
            {
                fOldest = pAnimator->mZephyrPoseDyn.m_fCurT;
                iOldest = i;
            }
        }
        if (i == m_pHighResAnimPool->m_iPoolSize)
        {
            pAnimator = &m_pHighResAnimPool->m_apAnimator[iOldest];
        }

        pAnimator->m_pOwner = &soldier;
        pAnimator->ResetAnim(eMap, uiAnimIndex);
        return pAnimator;
    }

    switch (soldier.mState)
    {
    case SoldierState::STAND:
    {

        float fMinSpeed =
            (soldier.mSoldierAnimatorLowRes && soldier.mSoldierAnimatorLowRes->m_eAnimPool == ANIMPOOL_MOVE) ? 0.2f
                                                                                                                 : 0.3f;
        const PblVector3& vVelocity = soldier.GetVelocity();
        if (vVelocity.x * vVelocity.x + vVelocity.z * vVelocity.z > fMinSpeed * fMinSpeed)
        {
            ePose = POSE_ANIMPOOL;
            eAnimPool = ANIMPOOL_MOVE;
        }
        else
        {
            ePose = POSE_STAND;
        }
        break;
    }
    case SoldierState::CROUCH:
    {
        const PblVector3& vVelocity = soldier.GetVelocity();
        ePose = vVelocity.x * vVelocity.x + vVelocity.z * vVelocity.z > 0.09f ? POSE_CROUCH : POSE_CROUCH_TAKEKNEE;
        break;
    }
    case SoldierState::PRONE:
        ePose = POSE_CROUCH;
        break;
    case SoldierState::SPRINT:
        ePose = POSE_ANIMPOOL;
        eAnimPool = ANIMPOOL_MOVE;
        break;
    case SoldierState::JUMP:
    case SoldierState::JET_JUMP:
    case SoldierState::JET_HOVER:
        ePose = POSE_JET;
        break;
    case SoldierState::ROLL:
        ePose = POSE_ROLL;
        break;
    case SoldierState::FALL:
    case SoldierState::FLY:
    case SoldierState::TUMBLE:
    case SoldierState::BOUNCE:
        ePose = POSE_FLY;
        break;
    case SoldierState::DEAD:
        ePose = POSE_ANIMPOOL;
        eAnimPool = ANIMPOOL_DEATH;
        break;
    case SoldierState::PILOT_ANIMATION:
        if (soldier.m_ePilotAnimation == SoldierAnimationBank::INVALID_ANIMATION)
        {
            return NULL;
        }
        ePose = (POSE)(POSE_CUSTOM + soldier.m_ePilotAnimation);
        break;
    default:
        ePose = POSE_STAND;
        break;
    }

    if (ePose != POSE_ANIMPOOL)
    {
        if (soldier.mSoldierAnimatorLowRes)
        {
            soldier.mSoldierAnimatorLowRes->GetOwnerAnimator(soldier, ePose, ANIMPOOL_POSE);
        }
        return m_aPose[ePose].m_pAnimator;
    }

    SoldierAnimatorLowRes* pOwner = soldier.mSoldierAnimatorLowRes;
    const AnimPoolClass* pPoolClass = &s_AnimPoolClasses[eAnimPool];
    if (!pPoolClass->m_bLoop)
    {
        SoldierAnimatorLowRes_UnsharedPool* pAnimator = NULL;
        if (pOwner)
        {
            pAnimator = (SoldierAnimatorLowRes_UnsharedPool*)(
                pOwner->GetOwnerAnimator(soldier, POSE_ANIMPOOL, eAnimPool));
            if (pAnimator)
            {
                return pAnimator;
            }
        }

        int iOldest = 0;
        float fOldest = 0.0f;
        int i;
        for (i = 0; i < pPoolClass->m_iPoolSize; ++i)
        {
            pAnimator = &m_UnsharedAnimPool.m_apAnimator[i];
            if (!pAnimator->m_pOwner)
            {
                break;
            }
            if (pAnimator->mZephyrPoseDyn.m_fCurT > fOldest)
            {
                fOldest = pAnimator->mZephyrPoseDyn.m_fCurT;
                iOldest = i;
            }
        }
        if (i == pPoolClass->m_iPoolSize)
        {
            pAnimator = &m_UnsharedAnimPool.m_apAnimator[iOldest];
        }

        float fTime = soldier.mStateTimer;
        if (pOwner && pOwner->m_ePose == POSE_FLY)
        {
            fTime = 0.5f;
        }
        pAnimator->SetAnim(m_UnsharedAnimPool.m_apZephyrAnim[0], fTime);
        pAnimator->m_pOwner = &soldier;
        return pAnimator;
    }

    if (pOwner)
    {
        SoldierAnimatorLowRes* pAnimator =
            pOwner->GetOwnerAnimator(soldier, POSE_ANIMPOOL, eAnimPool);
        if (pAnimator)
        {
            return pAnimator;
        }
    }

    int iIndex = m_AnimPool.m_iLastUsed++;
    if (m_AnimPool.m_iLastUsed >= pPoolClass->m_iPoolSize)
    {
        m_AnimPool.m_iLastUsed %= pPoolClass->m_iPoolSize;
    }
    return &m_AnimPool.m_apAnimator[iIndex];
}

static const unsigned int s_auiNoRootJoints[2] = { 0xe6e47876  , 0x2b960099   };

static const unsigned int s_auiRootJoints[2] = { 0x16e27226  , 0 };

void SoldierAnimatorLowResClass::SetupJointTransformAnimationFlag(ZephyrSkeletonShared* pSkeleton)
{
    int idx = pSkeleton->GetJointIdxByCrc(0x7a89c91f  );
    if (idx < 0)
    {
        for (idx = 1; idx < (int)pSkeleton->m_uNumJoints; ++idx)
        {
            pSkeleton->SetJointTransformAnimationFlag(idx, false);
        }

        for (int t = 0; t < 2; ++t)
        {
            idx = pSkeleton->GetJointIdxByCrc(s_auiNoRootJoints[t]);
            pSkeleton->SetJointTransformAnimationFlag(idx, true);
        }
    }
    else
    {
        for (int t = 0; s_auiRootJoints[t]; ++t)
        {
            idx = pSkeleton->GetJointIdxByCrc(s_auiRootJoints[t]);
            pSkeleton->SetJointTransformAnimationFlag(idx, true);
        }
    }
}

void SoldierAnimatorLowResClass::SetupJointMask(const ZephyrSkeletonShared* pSkeleton,
                                                const ZephyrSkeletonShared* pSource,
                                                PblBitVector<32>& kMask)
{
    if (pSkeleton == pSource)
    {
        kMask.SetAll();
        return;
    }

    kMask.ClearAll();
    for (int i = 0; i < (int)pSource->m_uNumJoints; ++i)
    {
        int iJoint = (int)pSkeleton->m_kHashCRC2Joint.Find(pSource->m_pJoints[i].m_kCrc) - 1;
        if (iJoint >= 0)
        {
            kMask.SetBit(iJoint);
        }
    }
}

SoldierAnimatorLowRes::SoldierAnimatorLowRes()
    : m_ePose(SoldierAnimatorLowResClass::POSE_ANIMPOOL),
      m_eAnimPool(SoldierAnimatorLowResClass::ANIMPOOL_POSE)
{
}

SoldierAnimatorLowRes::~SoldierAnimatorLowRes()
{
}

void SoldierAnimatorLowRes::Initialize(const ZephyrSkeletonShared* pSkeleton, const PblBitVector<32>& kMask,
                                       const SoldierAnimatorLowResClass::PoseClass* pPoseClass,
                                       const SoldierAnimatorLowResClass::Pose* pPose,
                                       SoldierAnimatorLowResClass::POSE ePose)
{
    m_ePose = ePose;

    ZephyrPoseDyn<32> kPoseDyn;
    ZephyrPoseStatic<32> kPoseStatic;

    mZephyrSkeleton.Open(*pSkeleton, kPoseStatic);
    kPoseStatic.Open(mZephyrSkeleton);
    kPoseDyn.Open(mZephyrSkeleton);
    kPoseDyn.SetLoop(true);
    kPoseDyn.m_bInterpolate = false;
    kPoseDyn.SetAnimation(pPose->m_pZephyrAnim, 30.0f);

    if (pPose->m_pZephyrAnim)
    {
        kPoseDyn.SetCurTime(0.0f);

        int iNumFrames = pPose->m_pZephyrAnim->m_u16NumFrames;
        float fTime;
        if (iNumFrames <= 1 || pPoseClass->m_iFrame <= 1)
        {
            fTime = 0.0f;
        }
        else if (pPoseClass->m_iFrame < iNumFrames)
        {
            fTime = (float)(pPoseClass->m_iFrame - 1) / (float)iNumFrames;
        }
        else
        {
            fTime = 1.0f;
        }

        kPoseDyn.Update(fTime);
        kPoseStatic.Set(kPoseDyn, true);
    }

    mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity, kMask);
    mPose.ConvertFromZephyrPose(kPoseStatic);
    mZephyrSkeleton.Close();
}

bool SoldierAnimatorLowRes::GetRootMatrixAnimation(const EntitySoldier& soldier, PblMatrix& kMatrix) const
{
    if ((m_ePose == SoldierAnimatorLowResClass::POSE_CROUCH && !soldier.m_uiWeaponAnimIndex) ||
        m_ePose >= SoldierAnimatorLowResClass::POSE_HIGHRES)
    {
        const PblVector3& vVelocity = soldier.GetVelocity();
        const PblMatrix& kSoldier = soldier.GetMatrix();
        float fFront = DotProduct(vVelocity, kSoldier.GetZAxis());
        float fRight = DotProduct(vVelocity, kSoldier.GetXAxis());

        float fSpeedSq = fRight * fRight + fFront * fFront;
        if (fSpeedSq < 0.09f || fRight == 0.0f)
        {
            return false;
        }

        if (fFront < 0.0f)
        {
            fFront = -fFront;
            fRight = -fRight;
        }

        float fInvSpeed = 1.0f / sqrtf(fSpeedSq);
        PblVector3 vFront(fRight * fInvSpeed, 0.0f, fFront * fInvSpeed);

        kMatrix = PblMatrix(PblVector3(vFront.z, 0.0f, -vFront.x), gVectorUnitY, vFront, gVectorZero);
        return true;
    }

    switch (soldier.mState)
    {
    case SoldierState::FLY:
    case SoldierState::TUMBLE:
    {
        const PblVector3& vVelocity = soldier.GetVelocity();
        const PblMatrix& mOwner = soldier.GetMatrix();
        float fVelZ = DotProduct(vVelocity, mOwner.GetZAxis());
        float fVelX = DotProduct(vVelocity, mOwner.GetXAxis());
        PblVector3 vDir(fVelZ, 0.0f, -fVelX);
        float fVelSqr = fVelX * fVelX + fVelZ * fVelZ;
        float fVel;
        if (fVelSqr > 0.0001f)
        {
            fVel = sqrtf(fVelSqr);
            vDir /= fVel;
        }
        else
        {
            vDir = gVectorUnitX;
            fVel = 0.0f;
        }

        kMatrix.SetRotateArbitraryAxis(soldier.mStateTimer * Clamp(fVel * 2.0f, 2.0f, 6.0f), vDir);
        kMatrix.m[3][0] = 0.0f;
        kMatrix.m[3][1] = 0.0f;
        kMatrix.m[3][3] = 1.0f;
        if (soldier.mState == SoldierState::FLY)
        {
            kMatrix.m[3][2] = 1.0f;
        }
        else
        {
            kMatrix.m[3][2] = 0.0f;
        }
        return true;
    }

    case SoldierState::ROLL:
    {

        static PblVector3 s_vRollCenter(0.0f, 0.5f, 0.0f);

        const PblVector3& vVelocity = soldier.GetVelocity();
        const PblMatrix& mOwner = soldier.GetMatrix();
        const float fVelX = DotProduct(vVelocity, mOwner.GetXAxis());
        const float fVelZ = DotProduct(vVelocity, mOwner.GetZAxis());
        const float fYawAngle = atan2f(fVelX, fVelZ);

        kMatrix.SetRotateX(soldier.mStateTimer * 8.0f + 1.0f);
        kMatrix.SetTranslation(s_vRollCenter - kMatrix.ApplyRotation(s_vRollCenter));
        kMatrix.RotateY(fYawAngle);
        return true;
    }

    default:
        return false;
    }
}

SoldierAnimatorLowRes* SoldierAnimatorLowRes::GetOwnerAnimator(const EntitySoldier& soldier,
                                                               SoldierAnimatorLowResClass::POSE ePose,
                                                               SoldierAnimatorLowResClass::ANIMPOOL eAnimPool)
{
    if (ePose != m_ePose)
    {
        return NULL;
    }
    return this;
}

SoldierAnimatorLowRes_Pool::SoldierAnimatorLowRes_Pool()
    : m_iLastFrame(-1)
{
}

SoldierAnimatorLowRes_Pool::~SoldierAnimatorLowRes_Pool()
{
    mZephyrPoseDyn.Close();
    mZephyrPoseStatic.Close();
    mZephyrSkeleton.Close();
}

void SoldierAnimatorLowRes_Pool::Initialize(const ZephyrSkeletonShared* pSkeleton, const PblBitVector<32>& kMask,
                                            const SoldierAnimatorLowResClass::AnimPoolClass* pPoolClass,
                                            const SoldierAnimatorLowResClass::AnimPool* pPool,
                                            SoldierAnimatorLowResClass::ANIMPOOL eAnimPool)
{
    m_eAnimPool = eAnimPool;
    m_iLastFrame = -1;
    mZephyrJointMask = kMask;

    mZephyrSkeleton.Open(*pSkeleton, mZephyrPoseStatic);
    mZephyrPoseStatic.Open(mZephyrSkeleton);
    mZephyrPoseDyn.Open(mZephyrSkeleton);
    mPose.ConvertFromZephyrPose(mZephyrPoseStatic);

    mZephyrPoseDyn.SetLoop(pPoolClass->m_bLoop);
    mZephyrPoseDyn.m_bInterpolate = false;
    mZephyrPoseDyn.SetAnimation(pPool->m_apZephyrAnim[0], 30.0f);

    if (pPool->m_apZephyrAnim[0])
    {
        mZephyrPoseDyn.SetCurTime(0.0f);

        int iNumFrames = pPool->m_apZephyrAnim[0]->m_u16NumFrames;
        float fTime;
        if (iNumFrames > 1)
        {
            fTime = (float)(int)(this - pPool->m_apAnimator) * (float)(iNumFrames - 1) /
                    ((float)pPoolClass->m_iPoolSize * 30.0f);
        }
        else
        {
            fTime = 0.0f;
        }

        mZephyrPoseDyn.Update(fTime);
        mZephyrPoseStatic.Set(mZephyrPoseDyn, true);
    }

    mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity, kMask);
}

const RedPose* SoldierAnimatorLowRes_Pool::GetPose()
{
    int iFrame = RedRenderer::GetFrameNumber();
    float fElapsed = (NetGame::IsEnabled() || !GameLoop::IsGameOver()) ? GameLoop::sClientDeltaTime : 0.0f;

    if (iFrame != m_iLastFrame && fElapsed > 0.0f)
    {
        mZephyrPoseDyn.Update(fElapsed);
        mZephyrPoseStatic.Set(mZephyrPoseDyn, true);
        const PblBitVector<32>& kMask = mZephyrJointMask;
        mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity, kMask);
        m_iLastFrame = iFrame;
    }

    return &mPose;
}

SoldierAnimatorLowRes* SoldierAnimatorLowRes_Pool::GetOwnerAnimator(const EntitySoldier& soldier,
                                                                    SoldierAnimatorLowResClass::POSE ePose,
                                                                    SoldierAnimatorLowResClass::ANIMPOOL eAnimPool)
{
    if (ePose != SoldierAnimatorLowResClass::POSE_ANIMPOOL)
    {
        return NULL;
    }
    if (eAnimPool != m_eAnimPool)
    {
        return NULL;
    }
    return this;
}

bool SoldierAnimatorLowRes_Pool::GetRootMatrixAnimation(const EntitySoldier& soldier, PblMatrix& kMatrix) const
{
    if (m_eAnimPool != SoldierAnimatorLowResClass::ANIMPOOL_MOVE || soldier.m_uiWeaponAnimIndex)
    {
        return false;
    }

    float fSin, fCos;
    PblMath::SinCos(&fSin, &fCos, soldier.mLegAngle);

    PblVector3 vFront(fSin, 0.0f, fCos);
    PblVector3 vRight(fCos, 0.0f, -fSin);

    kMatrix = PblMatrix(vRight, gVectorUnitY, vFront, gVectorZero);
    return true;
}

SoldierAnimatorLowRes_UnsharedPool::SoldierAnimatorLowRes_UnsharedPool()
    : m_pOwner(NULL)
{
    mLastFrameUsed = RedRenderer::GetFrameNumber() - 10;
}

void SoldierAnimatorLowRes_UnsharedPool::Initialize(const ZephyrSkeletonShared* pSkeleton,
                                                    const PblBitVector<32>& kMask,
                                                    const SoldierAnimatorLowResClass::AnimPoolClass* pPoolClass,
                                                    const SoldierAnimatorLowResClass::UnsharedAnimPool* pPool,
                                                    SoldierAnimatorLowResClass::ANIMPOOL eAnimPool)
{
    m_eAnimPool = eAnimPool;
    m_iLastFrame = -1;
    mZephyrJointMask = kMask;

    mZephyrSkeleton.Open(*pSkeleton, mZephyrPoseStatic);
    mZephyrPoseStatic.Open(mZephyrSkeleton);
    mZephyrPoseDyn.Open(mZephyrSkeleton);
    mPose.ConvertFromZephyrPose(mZephyrPoseStatic);

    mZephyrPoseDyn.SetLoop(pPoolClass->m_bLoop);
    mZephyrPoseDyn.m_bInterpolate = false;
    mZephyrPoseDyn.SetAnimation(pPool->m_apZephyrAnim[0], 30.0f);

    if (pPool->m_apZephyrAnim[0])
    {
        mZephyrPoseDyn.SetCurTime(0.0f);
    }

    mLastFrameUsed = RedRenderer::GetFrameNumber() - 10;
}

SoldierAnimatorLowRes* SoldierAnimatorLowRes_UnsharedPool::GetOwnerAnimator(
    const EntitySoldier& soldier, SoldierAnimatorLowResClass::POSE ePose,
    SoldierAnimatorLowResClass::ANIMPOOL eAnimPool)
{
    if (m_pOwner == &soldier)
    {
        if (ePose == SoldierAnimatorLowResClass::POSE_ANIMPOOL && eAnimPool == m_eAnimPool)
        {
            mLastFrameUsed = RedRenderer::GetFrameNumber();
            return this;
        }
        m_pOwner = NULL;
    }
    return NULL;
}

int SoldierAnimatorLowRes_UnsharedPool::GetFramesSinceUsed() const
{
    return RedRenderer::GetFrameNumber() - mLastFrameUsed;
}

void SoldierAnimatorLowRes_UnsharedPool::SetAnim(const ZephyrAnim* pAnim, float fTime)
{
    mZephyrPoseDyn.SetAnimation(pAnim, 30.0f);
    if (pAnim)
    {
        mZephyrPoseDyn.SetCurTime(0.0f);
        mZephyrPoseDyn.Update(fTime);
    }
    m_iLastFrame = -1;
}

SoldierAnimatorLowRes_HighResPool::SoldierAnimatorLowRes_HighResPool()
    : m_eMap(SoldierAnimationBank::INVALID_MAP),
      m_uiAnimIndex(0)
{
}

void SoldierAnimatorLowRes_HighResPool::Initialize(const ZephyrSkeletonShared* pSkeleton,
                                                   const PblBitVector<32>& kMask)
{
    m_eMap = SoldierAnimationBank::INVALID_MAP;
    m_uiAnimIndex = 0;
    m_pOwner = NULL;
    m_eAnimPool = SoldierAnimatorLowResClass::ANIMPOOL_HIGHRES;
    mZephyrJointMask = kMask;

    mZephyrSkeleton.Open(*pSkeleton, mZephyrPoseStatic);
    mZephyrPoseStatic.Open(mZephyrSkeleton);
    mZephyrPoseDyn.Open(mZephyrSkeleton);
    mPose.ConvertFromZephyrPose(mZephyrPoseStatic);

    mZephyrPoseDyn.m_bInterpolate = false;
    mZephyrPoseDyn.SetLoop(false);
    mZephyrPoseDyn.SetAnimation(NULL, 30.0f);
}

void SoldierAnimatorLowRes_HighResPool::SetAnim(SoldierAnimationBank::MAP eMap, unsigned char uiAnimIndex)
{
    if (eMap != m_eMap || uiAnimIndex != m_uiAnimIndex)
    {
        ResetAnim(eMap, uiAnimIndex);
    }
}

void SoldierAnimatorLowRes_HighResPool::ResetAnim(SoldierAnimationBank::MAP eMap, unsigned char uiAnimIndex)
{
    m_eMap = eMap;
    m_uiAnimIndex = uiAnimIndex;
    const SoldierAnimation* pAnimation = SoldierAnimatorClass::Instance()->GetUpperBodyAnimation(eMap, uiAnimIndex);
    mZephyrPoseDyn.SetAnimation(pAnimation->GetAnimation(), 30.0f);
    if (pAnimation->GetAnimation())
    {
        mZephyrPoseDyn.SetCurTime(0.0f);
    }
    m_iLastFrame = -1;
}
