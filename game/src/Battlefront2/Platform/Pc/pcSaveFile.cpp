#include "pcSaveFile.h"

#include <stdio.h>
#include <windows.h>

#include "PebbleFL/Common/PblUnicode.h"

void SaveFile::SplitMetagameFilename(unsigned short const* pusFilename,
                                     unsigned short* pusName,
                                     unsigned short* pusDate,
                                     char* pcShortDate,
                                     unsigned int uiGameDateLen,
                                     unsigned int uiShortDateLen)
{
    (void)pcShortDate;
    (void)uiShortDateLen;

    const unsigned int uiLen = PblUnicode::ustrlen(pusFilename);

    if (pusName)
    {
        PblUnicode::ustrncpy(pusName, pusFilename, uiLen - 7);
        pusName[uiLen - 8] = 0;
    }

    if (pusDate)
    {
        int iYear, iMonth, iDay, iHour, iMinute, iSecond;
        StringToTime(&pusFilename[uiLen - 8], iYear, iMonth, iDay, iHour, iMinute,
                     iSecond);

        char acDate[64];
        _snprintf(acDate, 64, "%04d-%02d-%02d %02d:%02d.%02d", iYear, iMonth, iDay,
                  iHour, iMinute, iSecond);
        PblUnicode::ustrncnv(pusDate, acDate, uiGameDateLen);
    }
}

SaveFile::SaveFile()
{
    SetFileInfo((const unsigned short*)L"", 0);
    mFileHandle = 0;
}

void SaveFile::SetFileInfo(unsigned short const* pusFileName, int iType)
{
    PblUnicode::ustrncpy(mFileName, pusFileName, sizeof(mFileName) / sizeof(mFileName[0]));
    PblUnicode::ustrlcpy(mGameName, pusFileName, sizeof(mGameName) / sizeof(mGameName[0]));
    mType = iType;
}

unsigned short const* SaveFile::GetGameName()
{
    return mGameName;
}

int SaveFile::GetType()
{
    return mType;
}

void SaveFile::MakeMetagameFilename(unsigned short* pusDest, unsigned short const* pusSource,
                                     unsigned int uiFilenameLen)
{
    unsigned short ausStamp[16];
    SYSTEMTIME localTime;
    PblUnicode::ustrncpy(pusDest, pusSource, uiFilenameLen);
    GetLocalTime(&localTime);
    SaveFile::TimeToString(ausStamp, localTime.wYear, localTime.wMonth, localTime.wDay,
               localTime.wHour, localTime.wMinute, localTime.wSecond, 16);
    PblUnicode::ustrlcat(pusDest, ausStamp, uiFilenameLen);
}
