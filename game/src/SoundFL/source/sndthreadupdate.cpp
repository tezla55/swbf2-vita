#include <windows.h>
#include <stdlib.h>

#include "sndthreadupdate.h"

#include "sndglobals.h"

extern "C" { extern int g_r0SndPassLog; unsigned R0SndPassBegin(void); void R0SndMark(int iSlot); void R0SndObj(int iObject); void R0SndPassEnd(unsigned uBegin, int iObjects); }

namespace Snd
{

ThreadUpdate::Object::Object()
{
    mUpdate = 0;
    mDestructing = 0;
}

ThreadUpdate::Object::~Object()
{
    if (mUpdate)
    {
        mUpdate->RemoveObject(this);
    }

}

ThreadUpdate* ThreadUpdate::Object::GetThreadUpdate() const
{
    return mUpdate;
}

ThreadUpdate::ThreadUpdate(unsigned int uiPriority, unsigned int uiStackSize)
    : mThread(UpdateObjects, uiPriority, uiStackSize)
{

    mSleepTime = 10;
    mUpdating = false;
    mStopUpdating = false;
    mPausing = false;
    mCompleteCallback = Complete;
    mCompleteCallbackData = 0;
}

ThreadUpdate::~ThreadUpdate()
{
}

void ThreadUpdate::AddObject(Object* pObject)
{
    if (mAccess.IsValid())
    {
        mAccess.Wait();
        mUpdating = false;
        mStopUpdating = false;
    }

    if (mUpdateList.IsEmpty())
    {
        mUpdating = false;

        if (!mAccess.Create(0, 1))
        {
            PrintDebugMessage("Unable to create semaphore : out of system resources!");
            exit(0);
        }

        if (!mThread.Start(this))
        {
            PrintDebugMessage("Unable to start thread : out of system resources!");
            exit(0);
        }
    }

    mUpdateList.AddLast(&pObject->mNode);
    pObject->mUpdate = this;

    if (mAccess.IsValid())
    {
        mPausing = false;
        mUpdating = true;
        mAccess.Signal();
    }
}

void ThreadUpdate::RemoveObject(Object* pObject)
{
    if (mAccess.IsValid())
    {
        mAccess.Wait();
        mUpdating = false;
        mStopUpdating = false;
    }

    pObject->mNode.Remove();
    pObject->mUpdate = 0;

    if (mUpdateList.IsEmpty())
    {
        Semaphore done;
        if (!done.Create(0, 1))
        {
            PrintDebugMessage("Unable to create semaphore out of system resources!");
            exit(0);
        }

        mCompleteCallbackData = &done;

        if (mAccess.IsValid())
        {
            mPausing = false;
            mUpdating = true;
            mAccess.Signal();
        }

        done.Wait();
        done.Destroy();
        mCompleteCallbackData = 0;
    }
    else if (mAccess.IsValid())
    {
        mPausing = false;
        mUpdating = true;
        mAccess.Signal();
    }
}

void ThreadUpdate::Exit()
{
    PblListSingle::Node* pNode = mUpdateList.mHead.GetNext();
    while (pNode != &mUpdateList.mHead)
    {

        RemoveObject((Object*)pNode->GetObjectA(&mUpdateList, offsetof(Object, mNode)));
        pNode = mUpdateList.mHead.GetNext();
    }
}

void __cdecl ThreadUpdate::Complete(ThreadUpdate* pThis, void* pData)
{
    (void)pThis;

    Semaphore* pDone = (Semaphore*)pData;
    if (pDone)
    {
        pDone->Signal();
    }
}

void ThreadUpdate::Pause(bool bDeferred)
{
    if (!mAccess.IsValid())
    {
        return;
    }

    if (bDeferred)
    {
        mPausing = true;
        mStopUpdating = true;
        return;
    }

    mAccess.Wait();
    mUpdating = false;
    mStopUpdating = false;
}

void ThreadUpdate::Resume()
{
    if (!mAccess.IsValid())
    {
        return;
    }

    mPausing = false;
    mUpdating = true;
    mAccess.Signal();
}

void ThreadUpdate::SetSleepTimeMs(unsigned int uiSleepTimeMs)
{
    mSleepTime = uiSleepTimeMs;
}

void __cdecl ThreadUpdate::UpdateObjects(void* pArg)
{
    ThreadUpdate* pThis = (ThreadUpdate*)pArg;
    int iObjects = -1;

    do
    {
        if (pThis->mUpdating)
        {
            if (g_r0SndPassLog) R0SndMark(4);
            pThis->mAccess.Wait();
            if (g_r0SndPassLog) R0SndMark(5);

            const unsigned uR0 = g_r0SndPassLog ? R0SndPassBegin() : 0;
            iObjects = 0;
            for (PblListSingle::Itor it(pThis->mUpdateList); it.GetNode() != pThis->mUpdateList.GetTerminator(); ++it)
            {
                Object* pObject = (Object*)it.GetNode()->GetObjectA(&pThis->mUpdateList, offsetof(Object, mNode));
                if (!pObject->mDestructing)
                {
                    if (g_r0SndPassLog) R0SndObj(-1);
                    pObject->UpdateObject();
                    if (g_r0SndPassLog) R0SndObj(iObjects);
                }
                ++iObjects;
            }
            if (g_r0SndPassLog) R0SndPassEnd(uR0, iObjects);

            if (pThis->mStopUpdating)
            {
                pThis->mStopUpdating = false;
                pThis->mUpdating = false;
            }

            pThis->mAccess.Signal();
        }

        Sleep(pThis->mSleepTime);
    } while (iObjects != 0);

    if (pThis->mAccess.IsValid())
    {
        pThis->mAccess.Destroy();
    }

    if (pThis->mCompleteCallback)
    {
        pThis->mCompleteCallback(pThis, pThis->mCompleteCallbackData);
    }
}

}
