#include "RedEngineFL/Util/RedCommandConsole.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "CommandPost.h"
#include "GameObject.h"
#include "RedEngineFL/Util/RedConsole.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedAutoSettings.h"

int __cdecl DumpHardware(RedConsole* pConsole, unsigned int uiArgc, char const* pcArgs);

int __cdecl DumpHardware(RedConsole* pConsole, unsigned int, char const*)
{
    D3DADAPTER_IDENTIFIER9 identifier = RedRenderer::pcGetAdaptorIdentifier();
    pConsole->PrintfMsg("Vendor Id 0x%X\n", identifier.VendorId);
    pConsole->PrintfMsg("Device Id 0x%X\n", identifier.DeviceId);
    if (RedAutoSettings::DeviceOptionsFound())
    {
        pConsole->PrintfMsg("Device match found in device.def ... override options used \n");
    }
    else
    {
        pConsole->PrintfMsg("No match found in device.def ... override options not used! \n");
    }

    if (RedAutoSettings::IsAthlonProcessor())
    {
        int effectiveSpeed = RedAutoSettings::GetEffectiveProcessorSpeed();
        pConsole->PrintfMsg("Processor Speed %d Mhz (Athlon ~%d Mhz)\n",
                            RedAutoSettings::GetProcessorSpeed(), effectiveSpeed);
    }
    else
    {
        pConsole->PrintfMsg("Processor Speed %d Mhz\n", RedAutoSettings::GetProcessorSpeed());
    }
    return 1;
}

RedCommandConsole ABDumpHardware("Hardware", DumpHardware);
