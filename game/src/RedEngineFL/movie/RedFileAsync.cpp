#include "RedFileAsync.h"
#include <windows.h>

RedFileAsync::RedFileAsync()
{
    mFileOpComplete = true;
    mOpenRetVal = false;
    mFile.SetFileOpCompleteFunc(FileOpComplete, this);
}

void RedFileAsync::Close()
{
    mFile.Close();
}

bool RedFileAsync::FileOperationComplete()
{
    return mFileOpComplete;
}

RedFileAsync::~RedFileAsync()
{
}

void __cdecl RedFileAsync::FileOpComplete(Snd::File* pFile, void* pData, bool bResult)
{
    RedFileAsync* pThis = (RedFileAsync*)pData;
    pThis->mOpenRetVal = bResult;
    pThis->mFileOpComplete = true;
}

unsigned int RedFileAsync::GetPos() const
{
    return mFile.GetPos();
}

bool RedFileAsync::Open(const char* const pFileName, unsigned int uiPriority, bool bBuffer)
{
    mFileOpComplete = false;
    mFile.SetPriority(uiPriority);
    mFile.Open(pFileName, 1, bBuffer ? 0x800 : 0, 0x800, 1);
    while (!mFileOpComplete)
    {
        Sleep(0);
    }
    return mOpenRetVal;
}

void RedFileAsync::Read(void* pBuffer, unsigned int uiSize)
{
    mFileOpComplete = false;
    mFile.Read(pBuffer, uiSize);
}

void RedFileAsync::Seek(unsigned int uiPos)
{
    mFile.Seek(uiPos);
}
