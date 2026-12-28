#include "PblTime.h"

unsigned __int64 PblTime::ticksPerSecond;

PblTime::PblTime()
{
    LARGE_INTEGER Frequency;
    QueryPerformanceFrequency(&Frequency);
    ticksPerSecond = Frequency.QuadPart;
}

PblTime pblTime;

unsigned int sStartupWordSource;

unsigned int sStartupWordCopy = sStartupWordSource;
