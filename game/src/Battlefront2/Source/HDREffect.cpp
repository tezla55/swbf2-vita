#include "HDREffect.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "PebbleFL/Common/PblConfig.h"

HDREffect* HDREffect::s_pInstance;

bool HDREffect::IsReflected()
{
    return false;
}

void HDREffect::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new HDREffect();
    }
}

void HDREffect::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}

HDREffect::HDREffect()
    : FLEffect(0xFEB6DBE1u  , 9)
{
    Enable(false);
    m_downSizeFactor = 0.25f;
    m_numBloomPasses = 5;
    m_maxTotalWeight = 1.2f;
    m_glowThreshold = 0.5f;
    m_glowFactor = 1.0f;
    SetRenderPriority(0x271A);
}

HDREffect::~HDREffect()
{
}

namespace FLRenderer
{
unsigned int GetViewportCount();
}

void HDREffect::Init()
{
    PlatformInit();
    if (FLRenderer::GetViewportCount() > 1)
    {
        Enable(false);
    }
}

void HDREffect::Enable(bool bEnable)
{
    FLEffect::Enable(bEnable);
    if (bEnable)
    {
        RedRenderer::SetLightingScale(0.5f);
    }
    else
    {
        RedRenderer::SetLightingScale(1.0f);
    }
}

void HDREffect::Cleanup()
{
    PlatformCleanup();
}

void HDREffect::ReadConfig(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0xAF8BB8CEu:
            Enable(data.GetUint32Arg(0) != 0);
            break;
        case 0x7E6C7187u:
            m_downSizeFactor = data.GetFloatArg(0);
            break;
        case 0xD4EF5803u:
            m_numBloomPasses = data.GetUint32Arg(0);
            break;
        case 0xEAFD07EDu:
            m_maxTotalWeight = data.GetFloatArg(0);
            break;
        case 0xB12C9B1Fu:
            m_glowThreshold = data.GetFloatArg(0);
            break;
        case 0xAC9EEE97u:
            m_glowFactor = data.GetFloatArg(0);
            break;
        }
    }
    if (FLRenderer::GetViewportCount() > 1)
    {
        Enable(false);
    }
    UpdateHDREnabled();
}

void HDREffect::UpdateHDREnabled()
{
    Enable(RedRenderer::pcGetRenderOptions().mEnableHDR);
}
