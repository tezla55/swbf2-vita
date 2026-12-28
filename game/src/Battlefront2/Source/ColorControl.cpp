#include "ColorControl.h"

ColorControl* ColorControl::s_pInstance;

void ColorControl::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new ColorControl();
    }
}

ColorControl::ColorControl()
    : FLEffect(0x952BD04Du  , 9)
{
    PlatformEnable(true);
}

void ColorControl::Init()
{
    PlatformInit();
}

void ColorControl::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}

ColorControl::~ColorControl()
{
}

bool ColorControl::IsReflected()
{
    return false;
}

void ColorControl::Cleanup()
{
}

void ColorControl::ReadConfig(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        PlatformReadConfigData(data);
    }
}
