#pragma once

#include "Thread.h"
#include "PebbleFL/Common/PblHandle.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"

class Timer : public Thread, public PblHandled
{
public:

    Timer(const char* pcName);
    virtual ~Timer();
    virtual bool Update(float fDeltaTime);

    const char* GetName();

    static void operator delete(void* pBlock) { sMemoryPool.Free(pBlock); }

    static void* operator new(unsigned int uSize) { return sMemoryPool.Allocate(uSize); }

    void SetRate(float fRate) { mRate = fRate; }

    void SetTime(float fTime) { mTime = fTime; }

    float GetTime() const { return mTime; }

    float GetRate() const { return mRate; }

    bool IsRunning() const;

    void Start();
    void Stop();

    static void Clear();

    static Timer* Find(const char* pcName);

    unsigned int mId;
    float mTime;
protected:
    float mRate;
public:
    static PblHashTable<Timer, 64> sMap;
    static MemoryPool sMemoryPool;
};
