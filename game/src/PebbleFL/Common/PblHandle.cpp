#include "PblHandle.h"

static unsigned int sNextHandleId = 1;

PblHandled::PblHandled()
{
    mHandleId = sNextHandleId++;
    if (sNextHandleId == 0)
    {
        sNextHandleId = 1;
    }
}

unsigned int PblHandled::SetNextHandleId(unsigned int uId)
{
    unsigned int uOld = sNextHandleId;
    sNextHandleId = uId;
    return uOld;
}
