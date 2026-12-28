#include "ScopeBlurEffect.h"

ScopeBlurEffect* ScopeBlurEffect::s_pInstance;

int ScopeBlurEffect::m_alpha[1];

void ScopeBlurEffect::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new ScopeBlurEffect();
    }
}

ScopeBlurEffect::ScopeBlurEffect()
    : FLEffect(0xF35CF5C6u  , 9)
{
    Enable(true);
    m_alpha[0] = 0;
}

void ScopeBlurEffect::Init()
{
    PlatformInit();
}

bool ScopeBlurEffect::IsReflected()
{
    return false;
}

void ScopeBlurEffect::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}

ScopeBlurEffect::~ScopeBlurEffect()
{
}

void ScopeBlurEffect::Cleanup()
{
    PlatformCleanup();
}

void ScopeBlurEffect::ReadConfig(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        if (data.GetId() == 0xAF8BB8CEu  )
        {
            Enable(data.GetUint32Arg(0) != 0);
        }
        else
        {
            PlatformReadConfigData(data);
        }
    }
}
