#include <string.h>

#include "PblJournal.h"

PblJournal sJournalInstance;
namespace PblProfile
{

bool mPausedFlag;
}

namespace PblProfile
{

bool IsPaused()
{
    return PblProfile::mPausedFlag;
}
}

namespace PblProfile
{

void SetPaused(bool bValue)
{
    PblProfile::mPausedFlag = bValue;
}
}

PblJournal* PblJournal::Get(PblJournalType  )
{
    return &sJournalInstance;
}

void JournalString(char* pcString, int iMax)
{
    int iLength = (int)strlen(pcString);
    if (iLength > iMax)
    {
        iLength = iMax;
    }
    pcString[iLength] = '\0';
}

void __cdecl JournalBytes(char* bytes, int len)
{
}
