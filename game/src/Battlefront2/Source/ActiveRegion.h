#pragma once

#include <stddef.h>

#include "Thread.h"
#include "PebbleFL/Common/PblBitVector.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "RedEngineFL/Util/RedRegion.h"

struct lua_State;

namespace ActiveRegions
{

class ActiveRegion : public Thread
{
public:

    ActiveRegion(RedRegion& region);

    virtual ~ActiveRegion();

    virtual bool Update(float fDeltaTime);

    PblBitVector<600> GetPlayersInRegion();

    static void* operator new(unsigned int uSize) { return sMemoryPool.Allocate(uSize); }

    static void operator delete(void* pBlock) { sMemoryPool.Free(pBlock); }

    RedRegion& mRegion;
    PblBitVector<600> mPlayers;

    static MemoryPool sMemoryPool;
};
extern PblHashTable<ActiveRegion, 64> sMap;

void Cleanup();

void Init();

int Get(lua_State* L);
int Activate(lua_State* L);
int Deactivate(lua_State* L);
int Name(lua_State* L);
int IsInside(lua_State* L);
void Activate(RedRegion& region);
void __fastcall Deactivate(RedRegion* pRegion);
RedRegion* __fastcall Find(lua_State* L, int iIndex);

}

void* __fastcall InitRawListIterator(void** pCurrent, void* pEdx, const void* pSource);
