#include <string.h>

#include "StringDB.h"
#include "RedEngineFL/Memory/engineAlloc.h"

namespace StringDB
{

PblHashTable<char, 4096> mMap;

char* mPool;

char* mNext;

int mPoolSize;

void Init()
{
    mMap.Clear();

    mPoolSize = 0x8000;

    mPool = new char[0x8000];
    memset(mPool, 0, 0x8000);
    mNext = mPool;
}

void Cleanup()
{
    mMap.Clear();

    operator delete(mPool);
    mPool = 0;
    mNext = 0;
}

bool Remove(unsigned int uiHash)
{
    if (!mMap.Find(uiHash))
    {
        return false;
    }
    mMap.Remove(uiHash);
    return true;
}

const char* Store(unsigned int uiHash, const char* pcText)
{
    if (!uiHash)
    {
        return 0;
    }
    const char* pcFound = mMap.Find(uiHash);
    if (pcFound)
    {
        return pcFound;
    }
    unsigned int uiLen = strlen(pcText);
    char* pcCopy = mNext;
    memcpy(pcCopy, pcText, uiLen + 1);
    pcCopy[uiLen + 1] = 0;
    mMap.Store(uiHash, pcCopy);
    mNext += uiLen + 1;
    return pcCopy;
}

const char* Find(unsigned int uiHash)
{
    return mMap.Find(uiHash);
}

}
