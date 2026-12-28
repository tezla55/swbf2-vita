#include "sndfile.h"

#include "PebbleFL/Common/PblHashTable.h"

extern "C" { extern int g_r0SndPassLog; extern unsigned g_r0SndPass[8]; unsigned R0ThreadProfNow(void); }

namespace Snd
{

bool File::smExitFileThread;

bool File::smFileSystemOpen;

Semaphore File::smQueuedFileOpListLock;

Thread File::smFileThread;

Semaphore File::smQueuedCommands;

PblListDoubleSorted File::smQueuedFileOpList(true);

PblListDoubleSorted File::smFileList(false);

bool File::SystemOpen(unsigned int uiPriority)
{
    if (!smFileSystemOpen)
    {
        smFileThread.Init(FileThread, uiPriority, 0x1000);
        smExitFileThread = false;

        if (!smQueuedCommands.Create(0, 0x7FFFFFFF))
        {
            return false;
        }

        if (!smQueuedFileOpListLock.Create(1, 1))
        {
            return false;
        }

        Semaphore startedSignal;
        if (!startedSignal.Create(0, 1))
        {
            smQueuedFileOpListLock.Destroy();
            return false;
        }

        if (smFileThread.Start(&startedSignal))
        {
            startedSignal.Wait();
            startedSignal.Destroy();
            smFileSystemOpen = true;
        }
        else
        {
            startedSignal.Destroy();
            smQueuedFileOpListLock.Destroy();
            return false;
        }
    }
    return true;
}

void File::SystemClose()
{

    smExitFileThread = true;
    smQueuedCommands.Signal();
    smFileSystemOpen = false;
}

File::File(void(__cdecl* pfnOpComplete)(File*, void*, bool), void* pCallbackData)
    : mOpCompleteFunc(pfnOpComplete), mCallbackData(pCallbackData), mFileOp(fileOp_nothing), mHashID(0),
      mAccessFlags(0), mBufferSize(0), mSectorSize(0), mAlignment(0)
{
    mLock.Create(1, 1);
}

File::File()
    : mOpCompleteFunc(0),
      mCallbackData(0),
      mFileOp(fileOp_nothing),
      mHashID(0),
      mAccessFlags(0),
      mBufferSize(0),
      mSectorSize(0),
      mAlignment(0)
{
    mLock.Create(1, 1);
}

File::~File()
{

    if (mFile.IsOpen())
    {
        Close();
    }
    mLock.Destroy();
}

File& File::operator=(File& rOther)
{

    mLock.Wait();
    mFile = rOther.mFile;
    mOpCompleteFunc = rOther.mOpCompleteFunc;
    mCallbackData = rOther.mCallbackData;
    mFilePos = rOther.mFilePos;
    mFileOp = rOther.mFileOp;
    mHashID = rOther.mHashID;
    mNode.mSortValue = rOther.mNode.mSortValue;
    mAccessFlags = rOther.mAccessFlags;
    mBufferSize = rOther.mBufferSize;
    mSectorSize = rOther.mSectorSize;
    mAlignment = rOther.mAlignment;
    mLock.Signal();
    return *this;
}

void File::Close()
{
    mLock.Wait();
    mFile.Close();
    mHashID = 0;
    mLock.Signal();
}

void File::CompleteFileOp()
{

    bool bOk;
    unsigned int uiDone;

    switch (mFileOp)
    {
    case fileOp_open:
        bOk = mFile.Open(mFileOpData.filename, mAccessFlags, mBufferSize, mSectorSize, mAlignment);
        if (bOk)
        {
            mHashID = PblHash(mFileOpData.filename);
        }
        else
        {
            mHashID = 0;
        }
        break;

    case fileOp_read:
        mFile.Seek(mFilePos);
        uiDone = mFile.Read(mFileOpData.dataBlock, mBlockSize);
        mFilePos += uiDone;
        bOk = uiDone == mBlockSize;
        mBlockSize = uiDone;
        break;

    case fileOp_write:
        mFile.Seek(mFilePos);
        uiDone = mFile.Write(mFileOpData.dataBlock, mBlockSize);
        mFilePos += uiDone;
        bOk = uiDone == mBlockSize;
        mBlockSize = uiDone;
        break;

    default:
        bOk = false;
        break;
    }

    mFileOp = fileOp_nothing;
    mOpCompleteFunc(this, mCallbackData, bOk);
    mBlockSize = 0;
    mLock.Signal();
}

void File::FileThread(void* pStartedSignal)
{
    ((Semaphore*)pStartedSignal)->Signal();

    while (!smExitFileThread)
    {
        smQueuedCommands.Wait();
        if (smExitFileThread)
        {
            break;
        }

        smQueuedFileOpListLock.Wait();

        PblListDoubleSorted::Node* pNode = smQueuedFileOpList.GetFirst();
        File* const pFile = (File*)pNode->GetObjectA(&smQueuedFileOpList, offsetof(File, mNode));
        if (pFile)
        {
            pFile->mNode.mNode.Remove();
            pFile->mLock.Wait();
        }

        smQueuedFileOpListLock.Signal();

        if (pFile)
        {
            pFile->CompleteFileOp();
        }
    }
}

unsigned int File::GetPos() const
{

    Semaphore& rLock = const_cast<Semaphore&>(mLock);
    rLock.Wait();
    unsigned int uiPos = mFilePos;
    rLock.Signal();
    return uiPos;
}

void File::Open(char const* pcFileName, unsigned int uiAccessFlags, unsigned int uiBufferSize,
                unsigned int uiSectorSize, unsigned int uiAlignment)
{

    mLock.Wait();
    mFileOpData.filename = (char*)pcFileName;
    mAccessFlags = uiAccessFlags;
    mBufferSize = uiBufferSize;
    mSectorSize = uiSectorSize;
    mFilePos = 0;
    mBlockSize = 0;
    mFileOp = fileOp_open;
    mAlignment = uiAlignment;
    CompleteFileOp();
}

bool File::InsertFile(File* pFile)
{
    smQueuedFileOpListLock.Wait();
    smQueuedFileOpList.Add(&pFile->mNode);
    smQueuedCommands.Signal();
    smQueuedFileOpListLock.Signal();
    return true;
}

void File::Read(void* pBuffer, unsigned int uiSize)
{
    struct R0Time
    {
        unsigned uStart;
        R0Time() : uStart(g_r0SndPassLog ? R0ThreadProfNow() : 0) {}
        ~R0Time() { if (g_r0SndPassLog) g_r0SndPass[3] += R0ThreadProfNow() - uStart; }
    } r0Time;
    mLock.Wait();
    mFileOpData.dataBlock = pBuffer;
    mBlockSize = uiSize;
    mFileOp = fileOp_read;

    if (mFile.IsDataBuffered(mFilePos, uiSize))
    {
        CompleteFileOp();
        return;
    }
    if (mFileOp == fileOp_open)
    {
        CompleteFileOp();
        return;
    }

    InsertFile(this);
    mLock.Signal();
}

void File::Seek(unsigned int uiPos)
{
    mLock.Wait();
    mFilePos = uiPos;
    mLock.Signal();
}

void File::SetPriority(unsigned int uiPriority)
{

    mLock.Wait();
    mNode.mSortValue = 1.0f - (float)uiPriority * 2.3283064e-10f;
    mLock.Signal();
}

}
