#include "ScreenFilterEffect.h"
#include "GameState.h"

namespace FLRenderer
{

unsigned int GetCurrentViewport();
}

ScreenFilterEffect* ScreenFilterEffect::s_pInstance;

void ScreenFilterEffect::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new ScreenFilterEffect();
    }
}

ScreenFilterEffect::ScreenFilterEffect()
    : FLEffect(0xE32EAA23u, 9)
{
    Enable(true);
}

void ScreenFilterEffect::Init()
{
    m_data[0].uiState = 0;
    m_filterTimeStamp.Mark(&GameState::_TimeBase);
    PlatformInit();
}

void ScreenFilterEffect::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}

ScreenFilterEffect::~ScreenFilterEffect()
{
}

void ScreenFilterEffect::Render(int value)
{
    if (!((unsigned int)value & 0x200000) && m_data[FLRenderer::GetCurrentViewport()].uiState)
    {
        PlatformRender((unsigned int)value);
    }
}

bool ScreenFilterEffect::IsReflected()
{
    return false;
}

void ScreenFilterEffect::Cleanup()
{
    PlatformCleanup();
}

void ScreenFilterEffect::ReadConfig(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        if (data.GetId() == 0xAF8BB8CEu  )
        {
            Enable(data.GetUint32Arg(0) != 0);
        }
    }
}

void ScreenFilterEffect::TimedFilter(int iViewport, float fDuration, float fFadeInTime,
                                     float fFadeOutTime, RedColor color, unsigned int uiTextureHash)
{
    if (fFadeInTime >= 0.0f)
    {
        m_data[iViewport].uiState = 2;
        m_data[iViewport].fIntensity = 0.0f;
    }
    else
    {
        m_data[iViewport].uiState = 1;
        m_data[iViewport].fIntensity = 1.0f;
    }
    float fNow = m_filterTimeStamp.GetElapsed();
    m_data[iViewport].fStartFadeInTime = fNow;
    m_data[iViewport].uiTextureHash = uiTextureHash;
    m_data[iViewport].fStopFadeInTime = fNow + fFadeInTime;
    m_data[iViewport].fStopFadeOutTime = fNow + fDuration;
    m_data[iViewport].filterColor = color;
    m_data[iViewport].fStartFadeOutTime = m_data[iViewport].fStopFadeOutTime - fFadeOutTime;
}

void ScreenFilterEffect::Update(float)
{
    float fNow = m_filterTimeStamp.GetElapsed();
    FilterData& data = m_data[0];
    if (!data.uiState)
    {
        return;
    }
    if (data.uiState == 1 && data.fStartFadeOutTime > 0.0f && fNow >= data.fStartFadeOutTime)
    {
        data.fIntensity = 1.0f;
        data.uiState = 4;
    }
    else if (data.uiState == 2)
    {
        if (fNow >= data.fStopFadeInTime)
        {
            data.fIntensity = 1.0f;
            data.uiState = 1;
        }
        else
        {
            data.fIntensity = (fNow - data.fStartFadeInTime) / (data.fStopFadeInTime - data.fStartFadeInTime);
        }
    }
    else if (data.uiState == 4)
    {
        if (fNow >= data.fStopFadeOutTime)
        {
            data.fIntensity = 0.0f;
            data.uiState = 0;
        }
        else
        {
            data.fIntensity = 1.0f - (fNow - data.fStartFadeOutTime) / (data.fStopFadeOutTime - data.fStartFadeOutTime);
        }
    }
}
