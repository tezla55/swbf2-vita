#include "SaveFsm.h"
#include "PebbleFL/Common/PblUnicode.h"

#include "FLInputManager.h"

namespace SaveGameManager
{
    extern unsigned int mReqSaveFile2Data;
}
namespace SaveGameManager
{
    extern unsigned int mReqSaveFile2Size;
}
namespace SaveGameManager
{
    extern unsigned int mReqSaveFile1Data;
}
namespace SaveGameManager
{
    extern unsigned int mReqSaveFile1Size;
}

namespace SaveGameManager
{

static const float EPSILON = 0.0001f;

static unsigned short sNextFileName[260];

}

namespace SaveGameManager
{
void ResetFileList();
}

namespace SaveGameManager
{
    extern bool mForceNoSaveDevice;
}

namespace SaveGameManager
{

SaveFsm mSaveFsm;

bool CheckIfOkToExitMemoryMode()
{
    if (SaveGameManager::mForceNoSaveDevice)
    {
        return false;
    }
    return mSaveFsm.IsDeviceInsertted();
}

bool IsMemoryCardUnformatted()
{
    return mSaveFsm.IsMemoryCardUnformatted();
}

bool IsMemoryCardInsertted()
{
    return mSaveFsm.IsDeviceInsertted();
}

bool Input_Accept(int iAnswer)
{
    return mSaveFsm.InputAccept(iAnswer);
}

extern bool mMemoryMode;

void SetMemoryMode(bool bMemoryMode)
{
    mMemoryMode = bMemoryMode;
}

void StartQueue()
{
    mSaveFsm.EmptyQueue();
}

void QueueLoad(unsigned short const* pusFilename, unsigned int uiType, void* pDest, unsigned int uiSize)
{
    mSaveFsm.QueueFile(pusFilename, pDest, uiSize, uiType, QOP_LOAD);
}

void QueueSave(unsigned short const* pusFilename, unsigned int uiType, void* pSrc, unsigned int uiSize)
{
    mSaveFsm.QueueFile(pusFilename, pSrc, uiSize, uiType, QOP_SAVE);
}

void QueueDelete(unsigned short const* pusFilename, unsigned int uiType, bool bSilent)
{
    if (bSilent)
    {
        mSaveFsm.QueueFile(pusFilename, 0, 0, uiType, QOP_SILENTDELETE);
    }
    else
    {
        mSaveFsm.QueueFile(pusFilename, 0, 0, uiType, QOP_DELETE);
    }
}

void (*mOnDone)();

void StartInitialMemcardCheck(void (*pfnDone)())
{
    if (SaveGameManager::mForceNoSaveDevice)
    {
        pfnDone();
    }
    else
    {
        mOnDone = pfnDone;
        mSaveFsm.SetNextState(5);
    }
}

void FinishQueue(void (*pfnDone)())
{
    mOnDone = pfnDone;
    mSaveFsm.ProcessQueuedFiles();
}

void MarkMemoryCard()
{
    mSaveFsm.MarkMemoryCard();
}

bool CheckMemoryCardMark()
{
    return mSaveFsm.CheckMemoryCardMark();
}

bool CanCreateNewFile(int  )
{
    return true;
}

}

namespace SaveGameManager
{

void Update(float fDeltaTime)
{
    if (FLInputManager::s_instance.AnyMissing() == true)
    {
        return;
    }

    mSaveFsm.FSMUpdate(fDeltaTime + EPSILON, false);
    if (mSaveFsm.IsDone() && mOnDone)
    {
        void (*pfnOnDone)() = mOnDone;
        mOnDone = 0;
        pfnOnDone();
    }
}
}

namespace SaveGameManager
{

void StartPreOp(void (*pfnDone)(), bool bAllowFormat, unsigned int uiCheckFreeBytes,
                unsigned int uiCheckFreeFiles, unsigned short const* pusFailOpStr, bool bSilentFail,
                bool bNoFileList, bool bUseIMCMsg, bool bIsPreLoad)
{
    if (SaveGameManager::mForceNoSaveDevice)
    {
        pfnDone();
        return;
    }
    mOnDone = pfnDone;
    mSaveFsm.StartPreOp(bAllowFormat, uiCheckFreeBytes, uiCheckFreeFiles, pusFailOpStr,
                        bSilentFail, bNoFileList, bUseIMCMsg, bIsPreLoad);
}
}

namespace SaveGameManager
{

bool GetSuccess()
{
    if (SaveGameManager::mForceNoSaveDevice)
    {
        return true;
    }
    return mSaveFsm.GetSuccess();
}
}

namespace SaveGameManager
{

bool InMemoryMode()
{
    if (SaveGameManager::mForceNoSaveDevice)
    {
        return true;
    }
    return mMemoryMode;
}
}

namespace SaveGameManager
{

bool IsUniqueFilename(unsigned short const* pusFilename, int iType)
{
    if (!pusFilename[0])
    {
        return false;
    }

    ResetFileList();
    for (SaveFile* pFile = mSaveFsm.GetNextFile(); pFile; pFile = mSaveFsm.GetNextFile())
    {
        if (iType == pFile->GetType() &&
            !_wcsicmp((wchar_t const*)pFile->GetGameName(), (wchar_t const*)pusFilename))
        {
            return false;
        }
    }

    if (SaveGameManager::mForceNoSaveDevice && !pusFilename[0])
    {
        return false;
    }
    return true;
}
}

namespace SaveGameManager
{

int GetUniqueFilename(unsigned short* pusFilename, int iFileType, int iStart, unsigned int uiFilenameLen)
{
    unsigned short ausName[256];
    for (; iStart < 10000; ++iStart)
    {
        PblUnicode::usnprintf(ausName, 256, pusFilename, iStart);
        if (IsUniqueFilename(ausName, iFileType))
        {
            PblUnicode::ustrlcpy(pusFilename, ausName, uiFilenameLen);
            return iStart;
        }
    }
    return iStart;
}
}

namespace SaveGameManager
{

void ResetFileList()
{
    mSaveFsm.ResetFileIterator();
}
}

namespace SaveGameManager
{

unsigned short const* GetNextFileName(int iType, int* piArg)
{
    SaveFile* pFile = mSaveFsm.GetNextFile();
    while (pFile)
    {
        if (pFile->GetType() == iType)
        {
            PblUnicode::ustrlcpy(sNextFileName, pFile->GetGameName(), 260);
            if (piArg)
            {
                *piArg = 0;
            }
            return sNextFileName;
        }
        pFile = mSaveFsm.GetNextFile();
    }
    return 0;
}
}

namespace SaveGameManager
{

void Cleanup()
{
    SaveGameManager::mReqSaveFile2Data = 0;
    SaveGameManager::mReqSaveFile1Data = 0;
    SaveGameManager::mReqSaveFile2Size = 0;
    SaveGameManager::mReqSaveFile1Size = 0;
}

}

namespace SaveGameManager
{

bool mMemoryMode;
}
