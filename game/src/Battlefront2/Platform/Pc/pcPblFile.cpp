#include <windows.h>

#include <string.h>

#include "PebbleFL/Common/PblFile.h"

#include "SoundFL/source/sndfile.h"

#include "RedEngineFL/Memory/RedMemory.h"
#include "Battlefront2/Source/GameMemory.h"
#include "Battlefront2/Source/NetGame.h"

namespace RedMissionLog
{
    bool Enabled();
}

volatile int _fileOpCompleted;

void(__cdecl* PblFile::_blockCallbackFunc)(void) = 0;

static void PblFile_SetHeap(bool bSet)
{

    static int heap = -1;

    if (bSet)
    {
        int iHeap;
        if (RedMissionLog::Enabled() || NetGame::IsJournal())
        {
            iHeap = __RedDebugHeap;
        }
        else if (GameMemory::TempLoadHeap == 0 || GameMemory::TempLoadHeap == -1)
        {
            iHeap = GameMemory::RunTimeHeap;
        }
        else
        {
            iHeap = GameMemory::TempLoadHeap;
        }
        heap = RedSetCurrentHeap(iHeap);
    }
    else if (heap != -1)
    {
        RedSetCurrentHeap(heap);
        heap = -1;
    }
}

void PblFile::SetBlockCallback(void(__cdecl* pFunc)(void))
{

    _blockCallbackFunc = pFunc;
}

static void FileOpComplete(Snd::File*, void* pResult, bool bSuccess)
{
    if (pResult)
    {
        *(bool*)pResult = bSuccess;
    }
    _fileOpCompleted = 1;
}

static void FileOpWait()
{

    void(__cdecl* pBlockFunc)(void) = PblFile::_blockCallbackFunc;

    if (_fileOpCompleted == 0)
    {
        HANDLE hThread = GetCurrentThread();
        int nPriority = GetThreadPriority(hThread);
        if (pBlockFunc == 0)
        {
            SetThreadPriority(hThread, THREAD_PRIORITY_BELOW_NORMAL);
        }
        while (_fileOpCompleted == 0)
        {
            if (pBlockFunc)
            {
                pBlockFunc();
            }
            Sleep(0);
        }
        SetThreadPriority(hThread, nPriority);
    }
    else if (pBlockFunc)
    {
        pBlockFunc();
    }
}

PblFile::PblFile()
{

    _iPos = 0;
    _bIsOpen = false;
    _bAsynchronous = false;
    _bOSBuffer = false;
    _bBuffer = false;
    _bIsMemFile = false;
    _Buffer = 0;
}

PblFile::~PblFile()
{
    if (_bIsOpen)
    {
        Close();
    }
}

bool PblFile::Open(const char* pcFileName, bool bAsynchronous, bool bOSBuffer, bool bBuffer)
{
    _bAsynchronous = bAsynchronous;
    PblFile_SetHeap(true);
    if (_bAsynchronous)
    {
        _Buffer = (char*)new Snd::File(FileOpComplete, &_bIsOpen);
        if (_Buffer)
        {
            _fileOpCompleted = 0;
            ((Snd::File*)_Buffer)->Open(pcFileName, 1, bBuffer ? 0x20000 : 0, 0x800, 4);
            FileOpWait();
            if (_bIsOpen)
            {
                ((Snd::File*)_Buffer)->SetFileOpCompleteFunc(FileOpComplete, 0);
                PblFile_SetHeap(false);
                return true;
            }
            delete (Snd::File*)_Buffer;
        }
    }
    else
    {
        _Buffer = (char*)new Snd::FilePlatform();
        if (_Buffer)
        {
            _bIsOpen = ((Snd::FilePlatform*)_Buffer)->Open(pcFileName, (bOSBuffer ? 8 : 0) | 1,
                                                           bBuffer ? 0x20000 : 0, 0x800, 4);
            if (_bIsOpen)
            {
                PblFile_SetHeap(false);
                return true;
            }
            delete (Snd::FilePlatform*)_Buffer;
        }
    }
    _Buffer = 0;
    PblFile_SetHeap(false);
    return false;
}

bool PblFile::OpenCreate(const char* pcFileName, bool bAsynchronous, bool bOSBuffer, bool bBuffer)
{

    PblFile_SetHeap(true);
    _bAsynchronous = false;
    _Buffer = (char*)new Snd::FilePlatform();
    if (_Buffer)
    {
        _bIsOpen = ((Snd::FilePlatform*)_Buffer)->Open(pcFileName, 0x0F, 0, 0x800, 4);
    }
    if (!_bIsOpen)
    {
        delete (Snd::FilePlatform*)_Buffer;
        _Buffer = 0;
    }
    PblFile_SetHeap(false);
    return _bIsOpen;
}

void PblFile::Close()
{
    PblFile_SetHeap(true);
    if (_bAsynchronous)
    {
        if (_Buffer)
        {
            ((Snd::File*)_Buffer)->Close();
            delete (Snd::File*)_Buffer;
            _Buffer = 0;
        }
    }
    else if (_Buffer)
    {
        ((Snd::FilePlatform*)_Buffer)->Close();
        delete (Snd::FilePlatform*)_Buffer;
        _Buffer = 0;
    }
    _bIsOpen = false;
    PblFile_SetHeap(false);
}

void PblFile::Delete(const char* pcFileName)
{
    DeleteFileA(pcFileName);
}

bool PblFile::Exists(const char* pcFileName)
{
    WIN32_FIND_DATAA FindFileData;
    HANDLE hFindFile = FindFirstFileA(pcFileName, &FindFileData);
    if (hFindFile == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    FindClose(hFindFile);
    return true;
}

int PblFile::GetSize()
{
    if (_bIsMemFile)
    {
        return MemGetSize();
    }
    if (_Buffer)
    {
        if (_bAsynchronous)
        {
            return ((Snd::File*)_Buffer)->GetSize();
        }
        return ((Snd::FilePlatform*)_Buffer)->GetSize();
    }
    return 0;
}

char PblFile::Read8()
{
    char cValue;
    ReadData(&cValue, 1);
    return cValue;
}

short PblFile::Read16()
{
    short sValue;
    ReadData(&sValue, 2);
    return sValue;
}

int PblFile::Read32()
{
    int iValue;
    ReadData(&iValue, 4);
    return iValue;
}

float PblFile::ReadFloat()
{
    float fValue;
    ReadData(&fValue, 4);
    return fValue;
}

void PblFile::ReadData(void* pBuffer, int iNumBytes)
{
    if (_bIsMemFile)
    {
        MemRead(pBuffer, iNumBytes);
        return;
    }
    if (_bAsynchronous)
    {
        _fileOpCompleted = 0;
        ((Snd::File*)_Buffer)->Read(pBuffer, iNumBytes);
        FileOpWait();
    }
    else
    {
        ((Snd::FilePlatform*)_Buffer)->Read(pBuffer, iNumBytes);
    }
}

void PblFile::WriteData(void* pBuffer, int iNumBytes)
{
    if (_bIsMemFile)
    {
        MemWrite(pBuffer, iNumBytes);
        return;
    }

    ((Snd::FilePlatform*)_Buffer)->Write(pBuffer, iNumBytes);
}

void PblFile::WriteString(const char* pcText)
{
    int iLength = 0;
    for (const char* pc = pcText; *pc; ++pc)
    {
        ++iLength;
    }
    WriteData((void*)pcText, iLength);
}

void PblFile::Seek(int iOffset, SeekType eFrom)
{
    if (_bIsMemFile)
    {
        MemSeek(iOffset, eFrom);
        return;
    }
    if (_bAsynchronous)
    {
        switch (eFrom)
        {
        case SeekFromHere:
            ((Snd::File*)_Buffer)->Seek(Tell() + iOffset);
            break;
        case SeekFromStart:
            ((Snd::File*)_Buffer)->Seek(iOffset);
            break;
        case SeekFromEnd:
            ((Snd::File*)_Buffer)->Seek(((Snd::File*)_Buffer)->GetSize() - iOffset);
            break;
        }
    }
    else
    {
        switch (eFrom)
        {
        case SeekFromHere:
            ((Snd::FilePlatform*)_Buffer)->Seek(Tell() + iOffset);
            break;
        case SeekFromStart:
            ((Snd::FilePlatform*)_Buffer)->Seek(iOffset);
            break;
        case SeekFromEnd:
            ((Snd::FilePlatform*)_Buffer)->Seek(
                ((Snd::FilePlatform*)_Buffer)->GetSize() - iOffset);
            break;
        }
    }
}

int PblFile::Tell() const
{
    if (_bIsMemFile)
    {
        return MemTell();
    }
    if (_bAsynchronous)
    {
        return ((Snd::File*)_Buffer)->GetPos();
    }
    return ((Snd::FilePlatform*)_Buffer)->GetPos();
}

namespace RedMissionLog
{

    bool mEnabled;
}

bool RedMissionLog::Enabled()
{
    return RedMissionLog::mEnabled;
}
