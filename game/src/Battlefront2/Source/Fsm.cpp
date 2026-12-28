#include "Fsm.h"

Fsm::Fsm()
{
    mCurState = 0;
    mNextState = 0;
}

Fsm::~Fsm()
{
}

void Fsm::Kill()
{
    ExitState();
    mCurState = 100;
}

bool Fsm::IsDone() const
{
    return mCurState == 100;
}

void Fsm::FSMUpdate(float dt, bool b)
{
    if (b)
    {
        if (mCurState != 0 && mCurState != 100)
        {
            UpdateState(dt);
        }
        return;
    }

    int iCount = 0;
    do
    {
        while (mNextState != 0)
        {
            ExitState();
            mCurState = mNextState;
            mNextState = 0;
            EnterState();
            if (++iCount > 40)
            {
                break;
            }
        }

        if (iCount > 40)
        {
            break;
        }

        if (mCurState != 0 && mCurState != 100)
        {
            UpdateState(dt);
            dt = 0.000001f;
        }
    } while (mNextState != 0);
}

void Fsm::SetNextState(int state)
{
    mNextState = state;
}

HelperFsm::HelperFsm(int iCurState, int iNextState)
{
    mCurState = iCurState;
    mNextState = iNextState;
}

void HelperFsm::SetNextState(int state)
{
    mNextState = state;
}

void HelperFsm::FSMChangeState()
{
    while (mNextState != 0)
    {
        ExitState();
        mCurState = mNextState;
        mNextState = 0;
        EnterState();
    }
}
