#include "HeatShimmerEffect.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"

unsigned int HeatShimmerEffect::s_tessellationX = 1;

unsigned int HeatShimmerEffect::s_tessellationY = 1;

float HeatShimmerEffect::s_height;

float HeatShimmerEffect::s_scrollSpeed;

float HeatShimmerEffect::s_posY;

float HeatShimmerEffect::s_distortionScale;

PblTimeBase::Stamp HeatShimmerEffect::s_shimmerTimeStamp;

HeatShimmerEffect* HeatShimmerEffect::s_pInstance;

void HeatShimmerEffect::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new HeatShimmerEffect();
    }
}

HeatShimmerEffect::HeatShimmerEffect()
    : FLEffect(0xEAAAAE76u  , 5)
{
    Enable(false);
    SetRenderPriority(0x2710);
}

void HeatShimmerEffect::Init()
{
    s_height = 0.0f;
    s_posY = 10.0f;
    s_tessellationX = 5;
    s_tessellationY = 2;
    s_shimmerTimeStamp.Mark(RedRenderer::GetTimeBase());
    PlatformPreReadInit();
}

void HeatShimmerEffect::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}

HeatShimmerEffect::~HeatShimmerEffect()
{
}

void HeatShimmerEffect::Render(int value)
{
    if (!((unsigned int)value & 0x200000))
    {
        PlatformRender((unsigned int)value);
    }
}

bool HeatShimmerEffect::IsReflected()
{
    return false;
}

void HeatShimmerEffect::Cleanup()
{
    PlatformCleanup();
}

void HeatShimmerEffect::Update(float)
{
}

void HeatShimmerEffect::ReadConfig(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0x3654D7E0u:
            s_distortionScale = *(float*)&data.m_auiArgs[0];
            break;
        case 0x44FA1876u:
            s_posY = *(float*)&data.m_auiArgs[0];
            break;
        case 0x99000D04u:
            s_tessellationX = data.GetUint32Arg(0);
            s_tessellationY = data.m_uiNumArgs > 1 ? data.GetUint32Arg(1) : 2;
            break;
        case 0xAF8BB8CEu:
            break;
        case 0xB099CA7Cu:
            s_height = *(float*)&data.m_auiArgs[0];
            break;
        case 0xDFC96107u:
            s_scrollSpeed = *(float*)&data.m_auiArgs[0];
            break;
        default:
            PlatformReadConfigData(data);
            break;
        }
    }
    PlatformPostReadInit();
}
