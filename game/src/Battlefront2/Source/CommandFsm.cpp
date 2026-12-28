#include "CommandFsm.h"
#include "UnitMobileController.h"
#include "PebbleFL/Common/PblMath.h"

CommandFsm::CommandFsm()
{
    mCurCmd = CmdInfo();
    mForceCommand = false;
    mCommandDone = true;
    mCmdCount = 0;
}

void CommandFsm::ApplyNextCommand()
{
    --mCmdCount;
    mCurCmd = mCmdQueue[0];
    for (int i = 0; i < mCmdCount; i++)
    {
        mCmdQueue[i] = mCmdQueue[i + 1];
    }
    mCommandDone = false;
}

bool CommandFsm::IsNewCommand()
{
    bool bNew = mCommandDone && mCmdCount > 0;
    bNew |= mForceCommand;
    return bNew;
}

void CommandFsm::FSMUpdate(float dt, bool b)
{
    if (b)
    {
        if (!IsNewCommand())
        {
            Fsm::FSMUpdate(dt, true);
        }
        return;
    }

    do
    {
        if (IsNewCommand())
        {
            ApplyNextCommand();
            mForceCommand = false;
            ApplyNextState();
        }
        Fsm::FSMUpdate(dt, false);
    } while (IsNewCommand());
}

void CommandFsm::ForceCommand(const CmdInfo& cmd)
{
    mForceCommand = true;
    mCmdCount = 1;
    mCmdQueue[0] = cmd;
}

void CommandFsm::QueueCommand(const CmdInfo& cmd)
{
    if (mCmdCount < 5)
    {
        mCmdQueue[mCmdCount++] = cmd;
    }
}

void CommandFsm::RemoveQueuedCommands(int what)
{
    int kept = 0;
    int count = mCmdCount < 5 ? mCmdCount : 5;
    for (int i = 0; i < count; i++)
    {
        if (mCmdQueue[i].mWhat == 0)
        {
            break;
        }
        if (mCmdQueue[i].mWhat != what)
        {
            mCmdQueue[kept++] = mCmdQueue[i];
        }
    }
    mCmdCount = kept;
}

void CommandFsm::PrependQueueCommand(const CmdInfo& cmd)
{
    if (mForceCommand)
    {
        return;
    }

    mCmdCount = Min(mCmdCount + 1, 5);
    for (int i = mCmdCount - 1; i > 0; i--)
    {
        mCmdQueue[i] = mCmdQueue[i - 1];
    }
    mCmdQueue[0] = cmd;
    mForceCommand = true;
}

void CommandFsm::PrependQueueCommands(const CmdInfo& cmdA, const CmdInfo& cmdB)
{
    if (mForceCommand)
    {
        return;
    }

    mCmdCount = Min(mCmdCount + 2, 5);
    for (int i = mCmdCount - 1; i > 1; i--)
    {
        mCmdQueue[i] = mCmdQueue[i - 2];
    }
    mCmdQueue[0] = cmdB;
    mCmdQueue[1] = cmdA;
    mForceCommand = true;
}
