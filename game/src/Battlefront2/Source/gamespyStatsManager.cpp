#include <string.h>
#include <vector>
#include <new>
#include "GameMemory.h"
#include "NetPacket.h"
#include "R0Wire.h"
#include "RedEngineFL/Memory/RedMemory.h"

#include <string.h>
#include "GameLoop.h"
#include "LuaCallbacks_IFace.h"
#include "PebbleFL/Common/PblUnicode.h"

namespace StatsManager
{

void Update()
{
}

}

namespace StatsManager
{
extern int m_state;
}
extern unsigned char sStatsMatchData[0x40];
class NetPktGroup;

namespace StatsManager
{
void WriteStatsChallenge(int iPlayer, NetPktGroup& group);
void WriteStatsResponse(int iLocal, NetPktGroup& group);
void BeginMatch();
}

namespace StatsManager
{

void ReadStatsChallenge(int player, NetPktGroup& group)
{
    if (R0Wire::HostIsOld())
    {

        bool bPresent;
        group.Read(bPresent);
        if (bPresent)
        {
            unsigned int uLength;
            char text[256];
            group.ReadBits(uLength, 8);
            group.ReadBytes(text, uLength);
        }
    }
}
}

namespace StatsManager
{

void ReadStatsResponse(int player, NetPktGroup& group)
{
    if (R0Wire::PlayerIsOld(player))
    {
        bool bPresent;
        group.Read(bPresent);
        if (bPresent)
        {
            bool bAnswer;
            group.Read(bAnswer);
            if (bAnswer)
            {
                unsigned int uProfile;
                char text[33];
                group.ReadBits(uProfile, 32);
                group.ReadBytes(text, sizeof(text));
            }
        }
    }
}
}

namespace StatsManager
{

int GetState()
{
    return StatsManager::m_state;
}
}

void StatsManagerSetStoppedState()
{
    StatsManager::m_state = 2;
}

namespace StatsManager
{

bool ReadStatsGetResults(unsigned int iPlayer, LeaderBoardPlayerStatsT* pStats)
{
    memset(pStats, 0, sizeof(*pStats));
    pStats->factionStats[2].wins = 10;
    pStats->factionStats[2].losses = 10;
    return true;
}
}

namespace StatsManager
{

bool FindServicePlayerID()
{
    return false;
}
}

namespace StatsManager
{

int GetLeaderBoardId()
{
    return 1;
}
}

namespace StatsManager
{

bool ResetPlayer()
{
    return false;
}
}

void StatsManager::WriteStatsChallenge(int iPlayer, NetPktGroup& group)
{
    if (R0Wire::PlayerIsOld(iPlayer))
    {
        group.Write(false);
    }
}

void StatsManager::WriteStatsResponse(int, NetPktGroup& group)
{
    if (R0Wire::HostIsOld())
    {
        group.Write(false);
    }
}

void StatsManager::BeginMatch()
{
    strlcpy((char*)sStatsMatchData, GameLoop::mMissionScript, sizeof(sStatsMatchData));
}

namespace std
{
__declspec(noreturn) void __cdecl _Xbad_alloc();
__declspec(noreturn) void __cdecl _Xlength_error(const char*);
}

struct StatsLeaderboardNode
{
    StatsLeaderboardNode* _Next;
    StatsLeaderboardNode* _Prev;
    void* mPayloadFirst;
    void* mPayloadSecond;
};

struct StatsLeaderboardBucketVector
{
    void** mFirst;
    void** mLast;
    void** mEnd;
};

struct StatsLeaderboardContainer
{

    StatsLeaderboardContainer();
    ~StatsLeaderboardContainer();

    StatsLeaderboardNode* mListHead;
    unsigned int mListSize;
    StatsLeaderboardBucketVector mBuckets;
    unsigned int mBucketMask;
    unsigned int mBucketCount;
    float mMaxLoadFactor;
};

StatsLeaderboardContainer sStatsLeaderboard;

void ClearStatsLeaderboardList();
StatsLeaderboardContainer::~StatsLeaderboardContainer()
{
    if (mBuckets.mFirst)
    {
        ::operator delete(mBuckets.mFirst);
        mBuckets.mFirst = 0;
        mBuckets.mLast = 0;
        mBuckets.mEnd = 0;
    }
    ClearStatsLeaderboardList();
    ::operator delete(mListHead);
}
namespace StatsManager
{

int m_state = 1;
}

bool sStatsRequestBusy;

unsigned char sStatsMatchData[0x40];

StatsLeaderboardNode* AllocateStatsLeaderboardHead()
{
    StatsLeaderboardNode* pNode = (StatsLeaderboardNode*)
        ::operator new(sizeof(StatsLeaderboardNode));
    if (!pNode)
    {
        std::_Xbad_alloc();
    }

    pNode->_Next = pNode;
    StatsLeaderboardNode** ppPrev = &pNode->_Prev;
    if (ppPrev)
    {
        *ppPrev = pNode;
    }

    return pNode;
}

unsigned int GrowStatsBucketCapacity(const StatsLeaderboardBucketVector* pThis, unsigned int uiCount)
{
    unsigned int uiCapacity =
        (unsigned int)(pThis->mEnd - pThis->mFirst);

    if (0x3FFFFFFFu - uiCapacity / 2 < uiCapacity)
    {
        uiCapacity = 0;
    }
    else
    {
        uiCapacity += uiCapacity / 2;
    }

    if (uiCapacity < uiCount)
    {
        uiCapacity = uiCount;
    }

    return uiCapacity;
}

void FillStatsBucketRange(void** ppFirst, void** ppLast, void* const* ppVal)
{
    for (; ppFirst < ppLast; ++ppFirst)
    {
        *ppFirst = *ppVal;
    }
}

void FillStatsBucketCount(void** ppDest, unsigned int uiCount, void* const* ppVal)
{
    for (; uiCount != 0; uiCount--)
    {
        if (ppDest)
        {
            *ppDest = *ppVal;
        }
        ppDest++;
    }
}

void** CopyStatsBucketRange(void** ppFirst, void** ppLast, void** ppDest)
{
    for (; ppFirst != ppLast; ++ppFirst, ++ppDest)
    {
        if (ppDest)
        {
            *ppDest = *ppFirst;
        }
    }

    return ppDest;
}

void InsertStatsLeaderboardBuckets(StatsLeaderboardBucketVector* pThis, void*** pppResult,
                       void** ppWhere, void**  , void* const* ppVal)
{
    const unsigned int uiOff = (unsigned int)(ppWhere - pThis->mFirst);

    if ((unsigned int)(pThis->mEnd - pThis->mLast) < 0x10u)
    {

        const unsigned int uiSize =
            (unsigned int)(pThis->mLast - pThis->mFirst);
        if (0x3FFFFFFFu - uiSize < 0x10u)
        {
            std::_Xlength_error("vector<T> too long");
        }

        const unsigned int uiCapacity = GrowStatsBucketCapacity(pThis, uiSize + 0x10);

        void** ppNew = 0;
        if (uiCapacity != 0)
        {
            if (uiCapacity > 0x3FFFFFFFu)
            {
                std::_Xbad_alloc();
            }
            ppNew = (void**)::operator new(uiCapacity * 4);
            if (!ppNew)
            {
                std::_Xbad_alloc();
            }
        }

        FillStatsBucketCount(ppNew + uiOff, 0x10, ppVal);
        CopyStatsBucketRange(pThis->mFirst, ppWhere, ppNew);
        CopyStatsBucketRange(ppWhere, pThis->mLast, ppNew + uiOff + 0x10);

        const unsigned int uiNewSize = uiSize + 0x10;
        if (pThis->mFirst)
        {
            ::operator delete(pThis->mFirst);
        }

        pThis->mFirst = ppNew;
        pThis->mEnd = ppNew + uiCapacity;
        pThis->mLast = ppNew + uiNewSize;
    }
    else
    {
        void** ppOldEnd = pThis->mLast;

        void* pVal = *ppVal;

        if ((unsigned int)(ppOldEnd - ppWhere) < 0x10u)
        {

            CopyStatsBucketRange(ppWhere, ppOldEnd, ppWhere + 0x10);
            FillStatsBucketCount(ppOldEnd, 0x10 - (unsigned int)(ppOldEnd - ppWhere), &pVal);
            pThis->mLast += 0x10;
            FillStatsBucketRange(ppWhere, pThis->mLast - 0x10, &pVal);
        }
        else
        {

            pThis->mLast =
                CopyStatsBucketRange(ppOldEnd - 0x10, ppOldEnd, ppOldEnd);

            void** ppSrc = ppOldEnd - 0x10;
            while (ppWhere != ppSrc)
            {
                ppSrc--;
                ppSrc[0x10] = ppSrc[0];
            }

            FillStatsBucketRange(ppWhere, ppWhere + 0x10, &pVal);
        }
    }

    *pppResult = pThis->mFirst + uiOff;
}

void ClearStatsLeaderboardList()
{
    StatsLeaderboardNode* pHead = sStatsLeaderboard.mListHead;
    StatsLeaderboardNode* pNode = pHead->_Next;

    pHead->_Next = pHead;
    sStatsLeaderboard.mListHead->_Prev = sStatsLeaderboard.mListHead;
    sStatsLeaderboard.mListSize = 0;

    while (pNode != sStatsLeaderboard.mListHead)
    {
        StatsLeaderboardNode* pNext = pNode->_Next;
        ::operator delete(pNode);
        pNode = pNext;
    }
}

StatsLeaderboardContainer::StatsLeaderboardContainer()
{
    mListHead = 0;
    mListSize = 0;
    mListHead = AllocateStatsLeaderboardHead();

    mBuckets.mFirst = 0;
    mBuckets.mEnd = 0;
    mMaxLoadFactor = 1.0f;
    mBuckets.mLast = 0;

    void* pHead = mListHead;
    void** ppResult;
    InsertStatsLeaderboardBuckets(&mBuckets, &ppResult, 0, 0, &pHead);

    mBucketMask = 7;
    mBucketCount = 8;
}

namespace StatsManager
{

void Init()
{
    StatsManager::m_state = 1;
    sStatsRequestBusy = false;

    ClearStatsLeaderboardList();

    void* pHead = sStatsLeaderboard.mListHead;
    sStatsLeaderboard.mBuckets.mLast = sStatsLeaderboard.mBuckets.mFirst;

    void** ppResult;
    InsertStatsLeaderboardBuckets(&sStatsLeaderboard.mBuckets, &ppResult,
               sStatsLeaderboard.mBuckets.mFirst, &pHead, &pHead);

    sStatsLeaderboard.mBucketMask = 7;
    sStatsLeaderboard.mBucketCount = 8;
    memset(sStatsMatchData, 0, 0x40);
}
}

void StatsManagerSetStoppedState();

namespace StatsManager
{

void Stop()
{
    if (StatsManager::m_state == 7 || StatsManager::m_state == 3)
    {
        StatsManagerSetStoppedState();
    }
    else if (StatsManager::m_state == 0)
    {
        StatsManager::m_state = 1;
    }
    sStatsRequestBusy = false;

    ClearStatsLeaderboardList();

    void* pHead = sStatsLeaderboard.mListHead;
    sStatsLeaderboard.mBuckets.mLast = sStatsLeaderboard.mBuckets.mFirst;

    void** ppResult;
    InsertStatsLeaderboardBuckets(&sStatsLeaderboard.mBuckets, &ppResult,
               sStatsLeaderboard.mBuckets.mFirst, &pHead, &pHead);

    sStatsLeaderboard.mBucketMask = 7;
    sStatsLeaderboard.mBucketCount = 8;
    if (StatsManager::m_state == 1)
    {
        StatsManager::Init();
    }
}
}

bool sStatsHeapAllocated;

void* sStatsHeapBlockA;

void* sStatsHeapBlockB;

void* sStatsHeapBlockC;

void* sStatsHeapBlockD;

void* sStatsHeapBlockE;

void __fastcall FreeGamespyBlock(void* pBlock)
{
    RedFreeToHeap(GameMemory::GamespyHeap, pBlock, 0);
}

namespace StatsManager
{

void Cleanup()
{
    StatsManager::m_state = 1;
    sStatsRequestBusy = false;

    ClearStatsLeaderboardList();

    void* pHead = sStatsLeaderboard.mListHead;
    sStatsLeaderboard.mBuckets.mLast = sStatsLeaderboard.mBuckets.mFirst;

    void** ppResult;
    InsertStatsLeaderboardBuckets(&sStatsLeaderboard.mBuckets, &ppResult,
               sStatsLeaderboard.mBuckets.mFirst, &pHead, &pHead);

    sStatsLeaderboard.mBucketMask = 7;
    sStatsLeaderboard.mBucketCount = 8;

    if (sStatsHeapAllocated)
    {
        sStatsHeapAllocated = false;
        if (sStatsHeapBlockB)
        {
            FreeGamespyBlock(sStatsHeapBlockB);
            sStatsHeapBlockB = 0;
        }
        if (sStatsHeapBlockE)
        {
            FreeGamespyBlock(sStatsHeapBlockE);
            sStatsHeapBlockE = 0;
        }
        if (sStatsHeapBlockD)
        {
            FreeGamespyBlock(sStatsHeapBlockD);
            sStatsHeapBlockD = 0;
        }
        if (sStatsHeapBlockC)
        {
            FreeGamespyBlock(sStatsHeapBlockC);
            sStatsHeapBlockC = 0;
        }
        if (sStatsHeapBlockA)
        {
            FreeGamespyBlock(sStatsHeapBlockA);
            sStatsHeapBlockA = 0;
        }
    }
}
}

void __stdcall IgnoreStatsBucketArguments(int, int) {}

void* __fastcall ReturnStatsBucketPointer(void* pThis) { return pThis; }

void* __fastcall ReturnStatsVectorPointer(void* pThis) { return pThis; }

void __stdcall IgnoreStatsVectorArgument(int) {}

void __stdcall IgnoreStatsListArguments(int, int)
{
}

void* __fastcall ReturnStatsListPointer(void* pThis)
{
    return pThis;
}

std::vector<unsigned char> sStatsScratchBytes;
