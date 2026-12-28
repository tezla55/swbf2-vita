#include <windows.h>

#include "sndsemaphore.h"

namespace Snd
{

Semaphore::~Semaphore()
{
    if (IsValid())
    {
        Destroy();
    }
}

bool Semaphore::Create(unsigned int uiInitialCount, unsigned int uiMaximumCount)
{
    if (IsValid())
    {
        Destroy();
    }

    if (SemaphoreBase::Create(uiInitialCount, uiMaximumCount))
    {
        mSemaphore = CreateSemaphoreA(0, uiInitialCount, uiMaximumCount, 0);
    }

    return IsValid();
}

void Semaphore::Destroy()
{
    CloseHandle(mSemaphore);
    mSemaphore = 0;
    SemaphoreBase::Destroy();
}

bool Semaphore::IsValid()
{
    return SemaphoreBase::IsValid() && mSemaphore != 0;
}

void Semaphore::Signal()
{
    ReleaseSemaphore(mSemaphore, 1, 0);
}

void Semaphore::Wait()
{
    WaitForSingleObject(mSemaphore, INFINITE);
}

}
