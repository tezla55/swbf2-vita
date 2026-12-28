
extern "C" {
void Stage2Log(const char* fmt, ...);
double Stage2NowMs();
void Stage2AddSimMs(double ms);
void Stage2AddHarnMs(double ms);
void Stage2Frame(float deltaTime, float missionTime);
void Stage2CountSoldierSpawn();
void Stage2CountSoldierDeath();
void Stage2CountDamage();
void Stage2FreeFallback(void* block, void* ra0, void* ra1);
void Stage4StatusSetMission(const char* mission);
void Stage4StatusEvent(const char* what);
}
extern bool g_bNoRender;
#include "GameMemory.h"

#include "LuaMemory.h"
#include "RedEngineFL/Memory/RedMemory.h"

namespace GameMemory
{

int ApplicationHeap;

int GamespyHeap;

int RunTimeHeap;

int TempLoadHeap;

int LuaHeap;

int ArtistHeap;

int TEMP_GamespyHeap;
}

char* gArenaStart;

char* gArenaEnd;

char* GamespyHeapstart;

char* GamespyHeapend;

char* g_Heap3Start;

void* gTempHeapBlock;
namespace GameMemory
{

int gTempGamespyBlock;
}

char* gArtistHeapStart;

static inline char* AlignHeapStart(const void* pAddress)
{
    return (char*)(((unsigned int)pAddress + (GameMemory::kHeapStartAlignment - 1)) &
                   ~(GameMemory::kHeapStartAlignment - 1));
}

void GameMemory::InitApplicationMemory(char* pStart, char* pEnd)
{
    gArenaStart = pStart;
    gArenaEnd = pEnd;
    gArenaStart = (char*)RedInitHeap(pStart, pEnd, 9);

    if (ApplicationHeap)
    {
        RedDestroyHeap(ApplicationHeap);
        ApplicationHeap = 0;
    }

    char* pAppEnd = gArenaStart + kApplicationHeapSize;
    ApplicationHeap = RedCreateHeap(gArenaStart, pAppEnd, kHeapAlignment, "Application");

    GamespyHeapstart = pAppEnd;
    GamespyHeapend = pAppEnd + kGamespyHeapSize;
    GamespyHeap = RedCreateHeap(pAppEnd, pAppEnd + kGamespyHeapSize, kHeapAlignment, "Gamespy");

    g_Heap3Start = GamespyHeapend;
    RedSetCurrentHeap(ApplicationHeap);
}

void GameMemory::BuildHeaps(bool bMission)
{
    Stage2Log("BUILDHEAPS enter mission=%d temp=%d runtime=%d lua=%d artist=%d app=%d gamespy=%d arena=%p..%p",
              (int)bMission, TempLoadHeap, RunTimeHeap, LuaHeap, ArtistHeap,
              ApplicationHeap, GamespyHeap, gArenaStart, gArenaEnd);
    if (TempLoadHeap)
    {
        RedMarkHeapPermanent(TempLoadHeap, false);
        RedDestroyHeap(TempLoadHeap);
        TempLoadHeap = 0;
    }

    if (RunTimeHeap)
    {
        RedMarkHeapPermanent(RunTimeHeap, false);
        if (TEMP_GamespyHeap)
        {
            RedDestroyHeap(TEMP_GamespyHeap);
            TEMP_GamespyHeap = 0;
            GameMemory::gTempGamespyBlock = 0;
        }
        RedDestroyHeap(RunTimeHeap);
        RunTimeHeap = 0;
    }

    if (LuaHeap)
    {
        RedMarkHeapPermanent(LuaHeap, false);
        RedDestroyHeap(LuaHeap);
        LuaHeap = 0;
    }

    if (ArtistHeap)
    {
        RedMarkHeapPermanent(ArtistHeap, false);
        RedDestroyHeap(ArtistHeap);
        ArtistHeap = 0;
    }

    char* pLuaStart = AlignHeapStart(g_Heap3Start);
    char* pLuaEnd = pLuaStart + kLuaHeapSize;
    LuaHeap = RedCreateHeap(pLuaStart, pLuaEnd, kLuaHeapAlignment, "Lua");

    char* pArtistStart = AlignHeapStart(pLuaEnd);
    gArtistHeapStart = pArtistStart;
    ArtistHeap = RedCreateHeap(pArtistStart, pArtistStart + kArtistHeapSize, kHeapAlignment, "Artist");

    char* pRunTimeStart = AlignHeapStart(pArtistStart + kArtistHeapSize);
    RunTimeHeap = RedCreateHeap(pRunTimeStart, gArenaEnd, kHeapAlignment, "Runtime");
    RedSetCurrentHeap(RunTimeHeap);

    Stage2Log("BUILDHEAPS heaps created lua=%d artist=%d runtime=%d", LuaHeap, ArtistHeap, RunTimeHeap);
    LuaMemory::CreatePools(bMission);
    Stage2Log("BUILDHEAPS CreatePools ok");

    gTempHeapBlock = RedAllocFromHeap(RunTimeHeap, kTempLoadBlockSize, 1);
    TempLoadHeap = RedCreateHeap(gTempHeapBlock, (char*)gTempHeapBlock + kTempLoadHeapSize,
                                 kHeapAlignment, "Temp");
    RedSetTempHeap(TempLoadHeap);
    Stage2Log("BUILDHEAPS ok temp=%d", TempLoadHeap);
}

void GameMemory::ReleaseTempHeap()
{
    if (!gTempHeapBlock)
    {
        return;
    }

    if (TempLoadHeap)
    {
        RedDestroyHeap(TempLoadHeap);
        RedSetTempHeap(-1);
        TempLoadHeap = 0;
    }
    RedFreeToHeap(RunTimeHeap, gTempHeapBlock, 0);
    gTempHeapBlock = 0;
}
