#include "BlurEffect.h"

BlurEffect* BlurEffect::s_pInstance;

void BlurEffect::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new BlurEffect();
    }
}

BlurEffect::BlurEffect()
    : FLEffect(0x6BFBD198u  , 7)
{
    Enable(false);
    m_pFilterShader = 0;
    m_pClearShader = 0;
}

void BlurEffect::Init()
{
    PlatformInit();
}

void BlurEffect::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}

BlurEffect::~BlurEffect()
{
}

bool BlurEffect::IsReflected()
{
    return false;
}

void BlurEffect::Cleanup()
{
    PlatformCleanup();
}

void BlurEffect::ReadConfig(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        if (data.GetId() != 0xAF8BB8CEu  )
        {
            PlatformReadConfigData(data);
        }
        else
        {
            Enable(data.GetUint32Arg(0) != 0);
        }
    }
}
