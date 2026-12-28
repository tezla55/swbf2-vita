#include "EventManager_Timer.h"
#include "LuaHelper.h"
#include "LuaFL/include/lauxlib.h"

namespace EventManager
{

template <>
bool LuaPushItem<int>(int& item)
{
    lua_pushnumber(LuaHelper::mState, (lua_Number)item);
    return true;
}

template <>
bool LuaPushItem<float>(float& item)
{
    lua_pushnumber(LuaHelper::mState, (lua_Number)item);
    return true;
}

int DummyLuaCallback(lua_State*)
{
    return 0;
}

}
