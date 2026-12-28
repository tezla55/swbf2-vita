#include "ShadowEffect.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Application/pc/pcRenderStateHelpers.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Application/pc/pcShadowQuadRenderable.h"
#include "PebbleFL/Common/PblConfig.h"
#include "RedEngineFL/Graphics/PC/pcRedStencilShadow.h"

ShadowEffect* ShadowEffect::s_pInstance;

void ShadowEffect::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new ShadowEffect();
    }
}

ShadowEffect::ShadowEffect()
    : FLEffect(0x3A43C561u  , 3)
{
    Enable(true);
    m_blurEnable = false;
    m_shadowIntensity = 0.5f;
}

namespace FLRenderer
{
unsigned int GetViewportCount();
}

void ShadowEffect::Init()
{
    bool bSplitScreen = FLRenderer::GetViewportCount() > 1;
    s_pInstance->Enable(!bSplitScreen);
}

void ShadowEffect::Enable(bool bEnable)
{
    FLEffect::Enable(bEnable);
    RedShadowMap::_bShadowMapEnable = bEnable;
    RedStencilShadow::s_bShadowsEnabled = bEnable;
}

ShadowEffect::~ShadowEffect()
{
}

void ShadowEffect::Cleanup()
{
}

void ShadowEffect::ReadConfig(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0x1ED46057u:
            m_blurEnable = data.GetUint32Arg(0) != 0;
            break;
        case 0x8563E50Au:
        {
            float fIntensity = *(float*)&data.m_auiArgs[0];
            if (fIntensity < 0.0f)
            {
                fIntensity = 0.0f;
            }
            else if (fIntensity > 1.0f)
            {
                fIntensity = 1.0f;
            }
            m_shadowIntensity = fIntensity;
            break;
        }
        case 0xAF8BB8CEu:
            Enable(data.GetUint32Arg(0) != 0);
            break;
        }
    }
    bool bSplitScreen = FLRenderer::GetViewportCount() > 1;
    s_pInstance->Enable(!bSplitScreen);
}

void ShadowEffect::Render(int)
{
    RedRenderer::SetShadowIntensity(m_shadowIntensity);
    pcShadowQuadRenderable::Instance()->EnableBlur(m_blurEnable);
}

void ShadowEffect::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}
