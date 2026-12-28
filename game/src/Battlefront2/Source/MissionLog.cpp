#include <string.h>

#include "MissionLog.h"

int mLastPrintTime;

unsigned int mNumFrames;

float mFrameTimes[16];

namespace MissionLog
{

void Init()
{
    mLastPrintTime = 0;
    mNumFrames = 0;
    memset(mFrameTimes, 0, sizeof(mFrameTimes));
}

}
