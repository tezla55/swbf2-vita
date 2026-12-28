#include "MotionBlurEffect.h"
#include "PebbleFL/Common/PblConfig.h"

MotionBlurEffect* MotionBlurEffect::s_pInstance;

float MotionBlurEffect::m_curBlurAmount[1];

int MotionBlurEffect::m_state[1];

void MotionBlurEffect::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new MotionBlurEffect();
    }
}

MotionBlurEffect::MotionBlurEffect()
    : FLEffect(0xF744F3B2u  , 9)
{
    Enable(true);
    SetRenderPriority(0x271B);
}

void MotionBlurEffect::Init()
{
    m_state[0] = 0;
    m_curBlurAmount[0] = 0.0f;
    PlatformInit();
}

bool MotionBlurEffect::IsReflected()
{
    return false;
}

void MotionBlurEffect::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}

MotionBlurEffect::~MotionBlurEffect()
{
}

void MotionBlurEffect::Cleanup()
{
    PlatformCleanup();
}

void MotionBlurEffect::ReadConfig(PblConfig& config)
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

void MotionBlurEffect::Start(int, float fBlurAmount, int iCamera)
{
    m_state[iCamera] = 1;
    m_curBlurAmount[iCamera] = fBlurAmount;
}

void MotionBlurEffect::Stop(int, int iCamera)
{
    m_state[iCamera] = 0;
    m_curBlurAmount[iCamera] = 0.0f;
}

void MotionBlurEffect::Update(float)
{
}

void MotionBlurEffect::Render(int value)
{
    if (!((unsigned int)value & 0x200000))
    {
        PlatformRender((unsigned int)value);
    }
}
