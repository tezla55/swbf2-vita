#include "Thread.h"
#include "NetGame.h"

#include "stage4_prof.h"
#include "r0_jobs.h"
extern "C" int g_r0SimFast;
#ifdef STAGE4_PROF
extern "C" unsigned R0ThreadProfNow(void);
extern "C" void R0ThreadProfAdd(const void* pTable, unsigned uUs);
#endif

extern ThreadGroup sHostFrameThreadList;
extern ThreadGroup sHostTurnThreadList;
extern ThreadGroup sClientFrameThreadList;
extern ThreadGroup sClientTurnThreadList;
extern ThreadGroup sClientLocalTurnThreadList;
extern ThreadGroup* sFrameThreadList;
extern ThreadGroup* sTurnThreadList;
extern bool gThreadIsEven;

namespace FrameUpdate
{
void Update();
}

ThreadGroup::ThreadGroup(int iPriority)
    : mPriority(iPriority)
    , mNext(this)
    , mPrev(this)
{
}

ThreadGroup::~ThreadGroup()
{
    Remove();
    mThreads.Clear();
}

void ThreadGroup::Clear()
{
    while (mNext != this)
    {
        delete mNext;
    }
    mThreads.Clear();
}

void ThreadGroup::AddBefore(ThreadGroup* pNext)
{
    mNext = pNext;
    mPrev = pNext->mPrev;
    mPrev->mNext = this;
    mNext->mPrev = this;
}

void ThreadGroup::Remove()
{
    mNext->mPrev = mPrev;
    mNext->mPrev->mNext = mNext;
}

ThreadGroup* ThreadGroup::FindCreate(int iPriority)
{
    ThreadGroup* pGroup = mNext;
    while (iPriority > pGroup->mPriority)
    {
        pGroup = pGroup->mNext;
    }

    if (iPriority < pGroup->mPriority)
    {
        ThreadGroup* pNew = new ThreadGroup(iPriority);
        pNew->AddBefore(pGroup);
        return pNew;
    }
    return pGroup;
}

void ThreadGroup::Update(float fDeltaTime)
{
    Thread::sExecutingThread = mThreads.Begin();
    while (Thread* pThread = Thread::sExecutingThread)
    {
        ++Thread::sExecutingThread;
        R0WarmPut((const char*)pThread - 64, 28);
        if (g_r0SimFast) if (Thread* pNext = Thread::sExecutingThread) __builtin_prefetch(pNext);
#ifdef STAGE4_PROF
        if (__builtin_expect(g_r0RProf, 0))
        {

            const void* pTable = *(const void* const*)pThread;
            const unsigned uStart = R0ThreadProfNow();
            const bool bAlive = pThread->Update(fDeltaTime);
            R0ThreadProfAdd(pTable, R0ThreadProfNow() - uStart);
            if (!bAlive)
            {
                delete pThread;
            }
            continue;
        }
#endif
        if (!pThread->Update(fDeltaTime))
        {
            delete pThread;
        }
    }
}

void ThreadGroup::UpdateAll(float fDeltaTime)
{
    for (ThreadGroup* pGroup = mNext; pGroup != this; pGroup = pGroup->mNext)
    {
        pGroup->Update(fDeltaTime);
    }
}

Thread::Thread()
{
}

Thread::~Thread()
{
    DeactivateThread();
}

void Thread::ActivateThread(int iOrder, ThreadType eThreadType)
{
    ThreadGroup* pGroup = sTurnThreadList;
    bool bClientTurnList = pGroup == &sClientTurnThreadList;
    if (eThreadType == PER_FRAME)
    {
        pGroup = sFrameThreadList;
    }
    else if (NetGame::IsEnabled() && bClientTurnList && eThreadType != PER_TURN)
    {
        pGroup = &sClientLocalTurnThreadList;
    }

    pGroup = pGroup->FindCreate(-iOrder);
    pGroup->mThreads.Add(&mThreadListNode, this, (int)this);
}

void Thread::DeactivateThread()
{
    if (!IsThreadActive())
    {
        return;
    }

    if (sExecutingThread && this == sExecutingThread)
    {
        ++sExecutingThread;
    }

    mThreadListNode._pList->Remove(&mThreadListNode);
}

void Thread::UpdateAll(float fDeltaTime, bool bFrame, bool bLocalTurn)
{
    ThreadGroup* pLocalGroup = 0;
    ThreadGroup* pGroup;
    if (bFrame)
    {
        pGroup = sFrameThreadList;
    }
    else
    {
        gThreadIsEven = !gThreadIsEven;
        if (NetGame::IsEnabled() && NetGame::IsClient() && bLocalTurn)
        {
            pLocalGroup = &sClientLocalTurnThreadList;
        }
        pGroup = sTurnThreadList;
    }

    if (pGroup || pLocalGroup)
    {
        FrameUpdate::Update();
        if (pGroup)
        {
            pGroup->UpdateAll(fDeltaTime);
            FrameUpdate::Update();
        }
        if (pLocalGroup)
        {
            pLocalGroup->UpdateAll(fDeltaTime);
            FrameUpdate::Update();
        }
    }
}

template void PblOrderedList<Thread, int>::Add(PblOrderedList<Thread, int>::Node*, Thread*, int);

template void PblOrderedList<Thread, int>::Clear();

ThreadGroup sHostFrameThreadList(0x7FFFFFFF);

ThreadGroup sHostTurnThreadList(0x7FFFFFFF);

ThreadGroup sClientFrameThreadList(0x7FFFFFFF);

ThreadGroup sClientTurnThreadList(0x7FFFFFFF);

ThreadGroup sClientLocalTurnThreadList(0x7FFFFFFF);

ThreadGroup* sFrameThreadList = &sHostFrameThreadList;

ThreadGroup* sTurnThreadList = &sHostTurnThreadList;

bool gThreadIsEven = true;

bool sHostThreadIsEven = true;

bool sClientThreadIsEven = true;

Thread::ThreadList::Itor Thread::sExecutingThread(sFrameThreadList->mThreads);

void Thread::Reset()
{
    sHostFrameThreadList.Clear();
    sHostTurnThreadList.Clear();
    sClientFrameThreadList.Clear();
    sClientLocalTurnThreadList.Clear();
    sClientTurnThreadList.Clear();
}

void Thread::EnterClient()
{
    sHostThreadIsEven = gThreadIsEven;
    sFrameThreadList = &sClientFrameThreadList;
    sTurnThreadList = &sClientTurnThreadList;
    gThreadIsEven = sClientThreadIsEven;
}

void Thread::LeaveClient()
{
    sClientThreadIsEven = gThreadIsEven;
    sFrameThreadList = &sHostFrameThreadList;
    sTurnThreadList = &sHostTurnThreadList;
    gThreadIsEven = sHostThreadIsEven;
}
