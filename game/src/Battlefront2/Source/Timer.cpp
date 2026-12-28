#include "Timer.h"
#include "NetGame.h"
#include "EventManager_Timer.h"
#include "HUDGameEvents.h"
#include "StringDB.h"

namespace EventManager
{
template <>
void Event<Timer, char>::Callback::Trigger(Timer& item, char& param);
}

PblHashTable<Timer, 64> Timer::sMap;

MemoryPool Timer::sMemoryPool("Timer", sizeof(Timer));

bool Timer::Update(float fDeltaTime)
{
    if (!NetGame::IsEnabled() || !NetGame::IsPreGame())
    {
        mTime -= mRate * fDeltaTime;
        if (mTime <= 0.0f)
        {
            DeactivateThread();
            EventManager::TimerEvent::mElapsed.Trigger(*this, EventManager::noContext);
        }
    }
    return true;
}

void Timer::Start()
{
    if (!IsThreadActive())
    {
        ActivateThread(10, PER_LOCAL_TURN);
    }
}

void Timer::Stop()
{
    if (IsThreadActive())
    {
        DeactivateThread();
    }
}

bool Timer::IsRunning() const
{
    return const_cast<Timer*>(this)->IsThreadActive();
}

Timer* Timer::Find(const char* pcName)
{
    return Timer::sMap.Find(PblHash(pcName));
}

Timer::~Timer()
{
    if (HUD::GameEvents::GetObjectiveTimer() == this)
    {
        HUD::GameEvents::SetObjectiveTimer(0);
    }
    sMap.Remove(mId);
    StringDB::Remove(mId);
}

Timer::Timer(const char* pcName)
{
    mId = PblHash(pcName);
    mTime = 0.0f;
    mRate = 1.0f;
    StringDB::Store(mId, pcName);
    sMap.Store(mId, this);
}

namespace EventManager
{

template <>
void Event<Timer, char>::Callback::Trigger(Timer& item, char& param)
{
    AddRef();
    if ((*this)(item, param))
    {
        Callback* pChild = (Callback*)mChild;
        if (pChild)
        {
            pChild->AddRef();
        }
        while (pChild)
        {
            if (!pChild->IsAlive())
            {
                pChild->Release();
                break;
            }
            Callback* pNext = (Callback*)pChild->mSibling;
            if (pNext)
            {
                pNext->AddRef();
            }
            pChild->Trigger(item, param);
            pChild->Release();
            pChild = pNext;
        }
    }
    Release();
}
}

void Timer::Clear()
{
    sMap.Clear();
}
