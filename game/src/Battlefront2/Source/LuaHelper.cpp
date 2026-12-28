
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
#include <string.h>

#include "LuaHelper.h"
#include "LuaFL/include/lualib.h"
#include "LuaFL/include/lauxlib.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "LuaScript.h"
#include "LuaEvent.h"

namespace LuaHelper
{

lua_State* mState;

bool mbInitialized;

void InitState()
{
    if (mbInitialized)
    {
        return;
    }

    Stage2Log("LUA InitState: lua_open");
    mState = lua_open();
    Stage2Log("LUA InitState: base");

    luaopen_base(mState);
    Stage2Log("LUA base ok");
    luaopen_table(mState);
    Stage2Log("LUA table ok");
    luaopen_io(mState);
    Stage2Log("LUA io ok");
    luaopen_string(mState);
    Stage2Log("LUA string ok");
    luaopen_math(mState);
    Stage2Log("LUA math ok");
    luaopen_debug(mState);

    Stage2Log("LUA debug ok");
    mbInitialized = true;
}

void Register(char const* pcName, lua_CFunction pfnCallback, int iNumUpvalues)
{
    lua_pushcclosure(mState, pfnCallback, iNumUpvalues);

    lua_setglobal(mState, pcName);
}

}

static int mStackPos;

namespace LuaHelper
{

unsigned int m_uiOpenScriptNameHash;

void CleanupState()
{
    if (mbInitialized)
    {
        mbInitialized = false;
        mState = 0;
    }
}

bool OpenScript(char const* pcName)
{
    if (m_uiOpenScriptNameHash)
    {
        return false;
    }

    m_uiOpenScriptNameHash = PblHash(pcName);
    LuaScriptFactory* pFactory = LuaScriptFactory::Find(m_uiOpenScriptNameHash);
    if (!pFactory)
    {
        return false;
    }

    unsigned int uiLen = pFactory->GetScriptLen();
    const char* pcScript = pFactory->GetScript();
    if (!pcScript)
    {
        m_uiOpenScriptNameHash = 0;
        return false;
    }

    InitState();
    LuaEventManager::SetLuaState(mState);

    char acName[256];
    strlcpy(acName, pcName, sizeof(acName));
    strlcat(acName, ".lua", sizeof(acName));
    lua_dobuffer(mState, pcScript, uiLen, acName);
    pFactory->Purge();

    lua_setgcthreshold(mState, lua_getgccount(mState));
    return true;
}

bool CallProc(char const* pcName)
{
    return CallGlobalProc(pcName);
}

bool CloseScript()
{
    if (!m_uiOpenScriptNameHash)
    {
        return false;
    }
    m_uiOpenScriptNameHash = 0;
    return true;
}

bool PushRefProc(int iRef)
{
    lua_getref(mState, iRef);
    if (!lua_isfunction(mState, -1))
    {
        lua_pop(mState, 1);
        return false;
    }
    mStackPos = lua_gettop(mState);
    return true;
}

bool PushGlobalProc(char const* pcFunc)
{
    lua_pushstring(mState, pcFunc);
    lua_gettable(mState, LUA_GLOBALSINDEX);
    if (!lua_isfunction(mState, -1))
    {
        lua_pop(mState, 1);
        return false;
    }
    mStackPos = lua_gettop(mState);
    return true;
}

bool PushTableProc(char const* pcTable, char const* pcFunc)
{
    lua_pushstring(mState, pcTable);
    lua_gettable(mState, LUA_GLOBALSINDEX);
    if (!lua_istable(mState, -1))
    {
        lua_pop(mState, 1);
        return false;
    }

    lua_pushstring(mState, pcFunc);
    lua_gettable(mState, -2);
    if (!lua_isfunction(mState, -1))
    {
        lua_pop(mState, 2);
        return false;
    }

    lua_remove(mState, -2);
    mStackPos = lua_gettop(mState);
    return true;
}

bool PushTableProcWThis(char const* pcTable, char const* pcFunc)
{
    if (!PushTableProc(pcTable, pcFunc))
    {
        return false;
    }
    lua_pushstring(mState, pcTable);
    lua_gettable(mState, LUA_GLOBALSINDEX);
    return true;
}

int CallProc(int aReturns)
{
    int aNumArgs = GetTop() - mStackPos;
    int iResult = lua_pcall(mState, aNumArgs, aReturns, 0);
    if (iResult)
    {
#ifdef VITA
        static int s_iLogged = 0;
        if (s_iLogged < 200)
        {
            extern void R0LuaError(const char* pcMsg);
            ++s_iLogged;
            R0LuaError(lua_tostring(mState, -1));
        }
#endif
        lua_pop(mState, 1);
    }
    mStackPos = 0;
    return iResult;
}

bool CallGlobalProc(char const* pcFunc)
{
    if (!PushGlobalProc(pcFunc))
    {
        return false;
    }
    CallProc(0);
    return true;
}

bool CallGlobalProc(char const* pcFunc, float fArg)
{
    if (!PushGlobalProc(pcFunc))
    {
        return false;
    }
    PushFloat(fArg);
    CallProc(0);
    return true;
}

bool CallTableProcWThis(char const* pcTable, char const* pcFunc)
{
    if (!PushTableProcWThis(pcTable, pcFunc))
    {
        return false;
    }
    CallProc(0);
    return true;
}

bool CallTableProcWThis(char const* pcTable, char const* pcFunc, unsigned short const* pusArg)
{
    if (!PushTableProcWThis(pcTable, pcFunc))
    {
        return false;
    }
    PushString(pusArg);
    CallProc(0);
    return true;
}

void TableReadVal(char const* pcKey, float& fVal, bool aNilOk)
{
    PushString(pcKey);
    RawGetFromTable(-2);
    if (IsNumber(-1))
    {
        fVal = GetFloat(-1);
    }
    else
    {
        fVal = 0.0f;
        if (aNilOk)
        {
            IsNil(-1);
        }
    }
    Pop(1);
}

void TableReadVal(char const* pcKey, int& iVal, bool aNilOk)
{
    PushString(pcKey);
    RawGetFromTable(-2);
    if (IsNumber(-1))
    {
        iVal = LuaHelper::GetInt(-1);
    }
    else
    {
        iVal = 0;
        if (aNilOk)
        {
            IsNil(-1);
        }
    }
    Pop(1);
}

void TableReadVal(char const* pcKey, char* pcVal, unsigned int uSize, bool aNilOk)
{
    PushString(pcKey);
    RawGetFromTable(-2);
    memset(pcVal, 0, uSize);
    if (IsString(-1))
    {
        const char* Str = GetString(-1);
        strlcpy(pcVal, Str, uSize);
    }
    else
    {
        if (aNilOk)
        {
            IsNil(-1);
        }
    }
    Pop(1);
}

void TableWriteVal(char const* pcKey, float fVal)
{
    PushString(pcKey);
    PushFloat(fVal);
    RawSetToTable(-3);
}

void TableWriteVal(char const* pcKey, int iVal)
{
    PushString(pcKey);
    PushInt(iVal);
    RawSetToTable(-3);
}

void TableWriteVal(char const* pcKey, unsigned short const* pusVal)
{
    PushString(pcKey);
    PushString(pusVal);
    RawSetToTable(-3);
}

void TableWriteVal(char const* pcKey, char const* pcVal)
{
    PushString(pcKey);
    PushString(pcVal);
    RawSetToTable(-3);
}

void TableReadVal(char const* pcKey, bool& bVal)
{
    PushString(pcKey);
    RawGetFromTable(-2);
    bVal = GetBool(-1);
    Pop(1);
}

void TableWriteNil(char const* pcKey)
{
    PushString(pcKey);
    PushNil();
    RawSetToTable(-3);
}

}

void LuaHelper::PushString(unsigned short const* pusString)
{
    lua_pushlstring(mState, (const char*)pusString, PblUnicode::ustrlen(pusString) * 2 + 2);
}

namespace LuaHelper
{

bool CallGlobalProc(char const* pcFunc, bool bArg)
{
    if (!PushGlobalProc(pcFunc))
    {
        return false;
    }
    PushBool(bArg);
    CallProc(0);
    return true;
}
}

namespace LuaHelper
{

bool CallGlobalProc(char const* pcFunc, unsigned short const* pusArg)
{
    if (!PushGlobalProc(pcFunc))
    {
        return false;
    }
    PushString(pusArg);
    CallProc(0);
    return true;
}
}

bool LuaHelper::CallTableProcWThis(char const* pcTable, char const* pcFunc, float fArg)
{
    if (!PushTableProcWThis(pcTable, pcFunc))
    {
        return false;
    }
    PushFloat(fArg);
    CallProc(0);
    return true;
}

bool LuaHelper::CallTableProcWThis(char const* pcTable, char const* pcFunc, float fArg1, float fArg2)
{
    if (!PushTableProcWThis(pcTable, pcFunc))
    {
        return false;
    }
    PushFloat(fArg1);
    PushFloat(fArg2);
    CallProc(0);
    return true;
}

namespace LuaHelper
{

void TableWriteVal(char const* pcKey, bool bVal)
{
    PushString(pcKey);
    PushBool(bVal);
    RawSetToTable(-3);
}
}

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" int R0MissionLuaDo(const char* buf, unsigned n)
{
    lua_State* L = LuaHelper::mState;
    if (!L) return -99;
    const int rc = lua_dobuffer(L, buf, n, "@decomp_test.lua");
    lua_pushstring(L, "r0_msg");
    lua_gettable(L, LUA_GLOBALSINDEX);
    if (lua_isstring(L, -1)) Stage4Log("R0LUATEST msg: %s", lua_tostring(L, -1));
    lua_pop(L, 1);
    return rc;
}
