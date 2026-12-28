#include "LuaScript.h"

#include "GameMemory.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "LoadDisplay.h"
#include "LuaHelper.h"
#include "LuaFL/include/lauxlib.h"
extern "C" {
void Stage2Log(const char* fmt, ...);
}

LuaScriptFactory::List LuaScriptFactory::_GlobalList;

int LuaScriptFactory::sScriptMemUsage;

LuaScriptFactory::LuaScriptFactory() : mNameHash(0), mDataLen(0), mData(0)
{
}

void LuaScriptFactory::Read(PblFileChunk& chunk)
{
    LuaScriptFactory* pFactory = new LuaScriptFactory;
    pFactory->_Read(chunk);
    Stage2Log("ADDON lua factory name=0x%08x len=%d", pFactory->mNameHash, pFactory->mDataLen);
    _GlobalList.Add(pFactory);
}

void LuaScriptFactory::_Read(PblFileChunk& chunk)
{
    char acName[256];
    acName[0] = 0;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case 0x454D414Eu:
            child.ReadString(acName, 256);
            mNameHash = PblHash(acName);
            break;

        case 0x59444F42u:
        {
            const int iSize = child.GetSize();
            mData = (char*)RedAllocFromHeap(GameMemory::RunTimeHeap, iSize + 1, 1);
            child._pFile->ReadData(mData, iSize);
            sScriptMemUsage += iSize;
            mDataLen = iSize;
            break;
        }
        }
    }
}

void LuaScriptFactory::List::Add(LuaScriptFactory* pFactory)
{
    PblList<LuaScriptFactory>::Add(&pFactory->_Node, pFactory);
}

void LuaScriptFactory::Purge()
{
    if (mData)
    {
        sScriptMemUsage -= mDataLen;
        RedFreeToHeap(GameMemory::RunTimeHeap, mData, 0);
        mData = 0;
        mDataLen = 0;
    }
}

LuaScriptFactory* LuaScriptFactory::List::Find(unsigned int uiNameHash) const
{
    for (Itor it(*this); (LuaScriptFactory*)it != 0; ++it)
    {
        if (it->mNameHash == uiNameHash)
        {
            return it;
        }
    }
    return 0;
}

LuaScript::LuaScript()
{
}

unsigned int LuaScript::LoadScript(const char* pcName)
{
    char acChunkName[256];
    strlcpy(acChunkName, pcName, 256);
    strlcat(acChunkName, ".lua", 256);

    if (LoadDisplay::sInstance)
    {
        LoadDisplay::sInstance->Update();
    }

#ifdef VITA
    {
        extern int R0ConUiReplace(lua_State* L, const char* pcName);
        extern void R0ConUiAfterScript(lua_State* L, const char* pcName);
        if (R0ConUiReplace(LuaHelper::mState, pcName))
        {
            R0ConUiAfterScript(LuaHelper::mState, pcName);
            LuaScriptFactory* pPc = LuaScriptFactory::_GlobalList.Find(PblHash(pcName));
            if (pPc) pPc->Purge();
            lua_setgcthreshold(LuaHelper::mState, lua_getgccount(LuaHelper::mState));
            return 0;
        }
    }
#endif
    LuaScriptFactory* pFactory = LuaScriptFactory::_GlobalList.Find(PblHash(pcName));
    Stage2Log("ADDON lua load %s hash=0x%08x found=%d", pcName, PblHash(pcName), pFactory ? 1 : 0);
    if (pFactory)
    {
        unsigned int uiResult = lua_dobuffer(LuaHelper::mState, pFactory->mData,
                                             pFactory->mDataLen, acChunkName);
#ifdef VITA
        {
            extern void R0ConUiAfterScript(lua_State* L, const char* pcName);
            R0ConUiAfterScript(LuaHelper::mState, pcName);
        }
#endif
        pFactory->Purge();
        lua_setgcthreshold(LuaHelper::mState, lua_getgccount(LuaHelper::mState));
        return uiResult;
    }
    return 0;
}

void LuaScriptFactory::List::Remove(LuaScriptFactory* pFactory)
{
    PblList<LuaScriptFactory>::Remove(&pFactory->_Node);
}

unsigned int LuaScript::RemoveScript(const char* pcName)
{
    LuaScriptFactory* pFactory = LuaScriptFactory::_GlobalList.Find(PblHash(pcName));
    LuaScriptFactory::_GlobalList.Remove(pFactory);
    return 0;
}

void LuaScriptFactory::Cleanup()
{
    _GlobalList.Clear();
    sScriptMemUsage = 0;
}

void LuaScriptFactory::PurgeUnused()
{
    for (PblList<LuaScriptFactory>::Itor it(_GlobalList); (LuaScriptFactory*)it != (LuaScriptFactory*)_GlobalList.End(); ++it)
    {
        if (it->mData)
        {
            it->Purge();
        }
    }
}

template void PblList<LuaScriptFactory>::Clear();
