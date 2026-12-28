#include "WaterEffect.h"
#include "ParticleEmitterObject.h"
#include "RedEngineFL/Application/RedWater.h"
#include "RedEngineFL/Util/RedRegion.h"
#include "PebbleFL/Common/PblConfig.h"
#include "TriggerRegionManager.h"

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

WaterEffect* WaterEffect::s_pInstance;

void WaterEffect::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new WaterEffect();
    }
}

void WaterEffect::Init()
{
    RedWater::Init();
    m_numWaterEffects = 0;
    for (unsigned int i = 0; i < 200; i++)
    {
        m_waterEffects[i] = new WaterEffectData;
    }
}

void WaterEffect::Cleanup()
{
    RedWater::Cleanup();

    for (unsigned int i = 0; i < m_numWaterEffects; i++)
    {
        if (m_waterEffects[i]->effect)
        {
            m_waterEffects[i]->effect->DeactivateEffect();
        }
    }

    for (unsigned int i = 0; i < 200; i++)
    {
        if (m_waterEffects[i])
        {
            delete m_waterEffects[i];
        }
    }
    m_numWaterEffects = 0;
}

void WaterEffect::ReadConfig(PblConfig& config)
{
    RedWater::ReadConfig(config);
    if (RedWater::m_waterMode == RedWater::WATER_MODE_OCEAN)
    {
        float fHeight = 0.0f;
        RedWater::GetWaterHeight(PblVector3(0.0f, 0.0f, 0.0f), fHeight);
        fHeight += 20.0f;

        RedRegionDesc desc;
        desc.mType = (PblRegion::Type)0;
        desc.mMatrix = DirectionMatrix(PblVector3(0.0f, 1.0f, 0.0f), PblVector3(1.0f, 0.0f, 0.0f),
                                       PblVector3(0.0f, fHeight, 0.0f));
        desc.mNameId = 0x6EBDE457u  ;
        desc.mTypeId = 0xCCCB0055u  ;
        new RedRegion(desc);
        TriggerRegionManager::sInstance->AddSinkRegion("water_sink_region");
    }
}

void WaterEffect::Update(float fDeltaTime)
{
    for (unsigned int i = 0; i < m_numWaterEffects;)
    {
        if (m_waterEffects[i]->effect)
        {
            i++;
            continue;
        }
        WaterEffectData* pData = m_waterEffects[i];
        m_waterEffects[i] = m_waterEffects[m_numWaterEffects - 1];
        m_numWaterEffects--;
        m_waterEffects[m_numWaterEffects] = pData;
    }

    for (unsigned int i = 0; i < m_numWaterEffects; i++)
    {
        float fHeight;
        RedWater::GetWaterHeight(m_waterEffects[i]->worldPos, fHeight);
        m_waterEffects[i]->worldPos.y = fHeight + 0.02f;
    }
}

void WaterEffect::Render(int)
{
}

bool WaterEffect::IsReflected()
{
    return false;
}

void WaterEffect::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}

void WaterEffect::AddWaterEffect(unsigned int uiEffect, const PblVector3& vPos)
{
    if (s_pInstance)
    {
        s_pInstance->_AddWaterEffect(uiEffect, vPos, PblVector3(0.0f, 0.0f, 1.0f));
    }
}

void WaterEffect::AddDirectionalWaterEffect(unsigned int uiEffect, const PblVector3& vPos,
                                            const PblVector3& vDir)
{
    if (s_pInstance)
    {
        s_pInstance->_AddWaterEffect(uiEffect, vPos, vDir);
    }
}

void WaterEffect::_AddWaterEffect(unsigned int uiEffect, const PblVector3& vPos, const PblVector3& vDir)
{
    WaterEffect* pWater = s_pInstance;
    if (pWater->m_numWaterEffects >= 200)
    {
        return;
    }

    FLEffectClass* pClass = FLEffect::Get(uiEffect);
    if (!pClass)
    {
        return;
    }
    PblHandle<ParticleEmitterObject> hEmitter;
    hEmitter = PblHandle<ParticleEmitterObject>(reinterpret_cast<ParticleEmitterObject*>(pClass->BuildEffect()));
    if (!hEmitter)
    {
        return;
    }

    pWater->m_waterEffects[pWater->m_numWaterEffects]->effect = hEmitter;
    pWater->m_waterEffects[pWater->m_numWaterEffects]->worldPos = vPos;
    pWater->m_waterEffects[pWater->m_numWaterEffects]->worldPos.y += 0.02f;
    hEmitter->AttachEffectToVector(&pWater->m_waterEffects[pWater->m_numWaterEffects]->worldPos, vDir, true);
    hEmitter->mReflectionEnable = false;
    ++pWater->m_numWaterEffects;
}
