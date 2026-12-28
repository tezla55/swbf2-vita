#pragma once

#include <stddef.h>

#include "Thread.h"

namespace QOSDisplay
{
void Create();
void Destroy();
void InitClient();
void InitHost();
void Reset();
}

class QOSDisplayThread : public Thread
{
public:

    QOSDisplayThread();

    virtual bool Update(float fDeltaTime);
    virtual bool DisplayIcon(float fDeltaTime, int iUpdates, int iLag);

    float timer;
    int lastClientUpdateCount;
    unsigned int lastUpdates[64];
    unsigned int lastFills[64];
    unsigned int lastInBytes;
    unsigned int lastOutBytes;
};
