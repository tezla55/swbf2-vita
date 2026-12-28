#include "sndglobals.h"

#include "PebbleFL/Common/PblRandom.h"
#include "PebbleFL/Common/PblVector.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace Snd
{

static void __cdecl PrintDebugMessageDefault(char const*)
{
}

PblRandom sndRandom;

namespace Globals
{

void* (__cdecl* smAlloc)(size_t) = 0;

void (__cdecl* smFree)(void*) = 0;

void* (__cdecl* smTempAlloc)(size_t) = 0;

void (__cdecl* smTempFree)(void*) = 0;

void* (__cdecl* smAllocPerm)(size_t) = 0;

void (__cdecl* smFreePerm)(void*) = 0;

void (__cdecl* smWarningFunction)(char const*) = PrintDebugMessageDefault;

::PblVector3 smNullVector;

::PblVector3 smUpVector(0.0f, 1.0f, 0.0f);

::PblVector3 smFrontVector(0.0f, 0.0f, 1.0f);

}

void* __cdecl Alloc(unsigned int uiSize)
{
    return Globals::smAlloc(uiSize);
}

void* __cdecl AllocPerm(unsigned int uiSize)
{
    return Globals::smAllocPerm(uiSize);
}

void* __cdecl AllocTemp(unsigned int uiSize)
{
    return Globals::smTempAlloc(uiSize);
}

int __cdecl ConvertLinearToLog(float fLinear)
{
    if (1.0e-5f > fLinear)
    {
        return -10000;
    }

    int iLog = (int)((float)log10((double)fLinear) * 2000.0f);
    if (iLog > 0)
    {
        iLog = 0;
    }

    return iLog;
}

void __cdecl Free(void* p)
{
    Globals::smFree(p);
}

void __cdecl FreePerm(void* p)
{
    Globals::smFreePerm(p);
}

void __cdecl FreeTemp(void* p)
{
    Globals::smTempFree(p);
}

bool __cdecl IsBase2(unsigned int uiValue)
{
    while ((uiValue & 1) == 0)
    {
        uiValue >>= 1;
    }

    return uiValue == 1;
}

void __cdecl PrintDebugMessage(char const* pcFormat, ...)
{
    char acMessage[0x800];
    va_list args;

    va_start(args, pcFormat);
    _vsnprintf(acMessage, 0x7fe, pcFormat, args);
    va_end(args);

    strcat(acMessage, "\n");
    Globals::smWarningFunction(acMessage);
}

}
