#include "sndqueue.h"

namespace Snd
{

void QueueLockBase::Empty(QueueBase* const pQueue, unsigned int uiElementSize,
                          void* const pElements, unsigned short usCapacity,
                          bool(__cdecl* const pfnCallback)(void*, void*), void* const pData)
{
    pQueue->Empty(uiElementSize, pElements, usCapacity, pfnCallback, pData);
    mLock = pQueue->mTail;
}

}

namespace Snd
{

QueueLockBase::QueueLockBase()
{
    mLock = 0;
}

QueueLockBase::~QueueLockBase()
{
}
}
