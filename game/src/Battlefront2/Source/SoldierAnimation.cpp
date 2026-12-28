#include "SoldierAnimation.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "Zephyr/Source/ZephyrAnim.h"
#include "Zephyr/Source/ZephyrPoseDyn.h"
#include "SoldierAnimationData.h"

MemoryPool SoldierAnimation::sMemoryPool("SoldierAnimation", sizeof(SoldierAnimation));

unsigned short SoldierAnimation::GetAnimationNumFrames() const
{
    return m_pZephyrAnim ? m_pZephyrAnim->GetNumFrames() : 0;
}

SoldierAnimation::SoldierAnimation(const ZephyrAnim* pAnim, const SoldierAnimationData* pAnimData, SCOPE eScope)
{
    Init(pAnim, pAnimData, eScope);
}

void SoldierAnimation::Init(const ZephyrAnim* pAnim, const SoldierAnimationData* pAnimData, SCOPE eScope)
{
    m_pZephyrAnim = pAnim;
    m_pAnimData = pAnimData;
    m_uiData = (unsigned int)eScope << 30;
}

bool SoldierAnimation::IsLooping() const
{
    return m_pAnimData->IsLooping();
}

void SoldierAnimation::SetupDynamicPose(ZephyrPoseDyn<32>& pose, float fTime) const
{
    if (m_pZephyrAnim != pose.m_kAnim.m_pkAnim)
    {
        pose.SetAnimation(m_pZephyrAnim, 30.0f);
        pose.SetCurTime(0.0f);
        pose.SetLoop(m_pAnimData->IsLooping());
        if (fTime <= 0.0f)
        {
            pose.Update(0.0f);
        }
    }
    if (fTime > 0.0f)
    {
        pose.Update(fTime);
    }
}
