#include "LuaEvent.h"
#include "LuaFL/include/lua.h"

LuaEvent::List LuaEventManager::_ActiveEventList;

LuaEvent::List LuaEventManager::_InactiveEventList;

lua_State* LuaEventManager::_pLuaState;

LuaEvent LuaEventManager::_EventInstances[100];

LuaEventManager::LuaEventManager()
{
    for (int i = 0; i < 100; i++)
    {
        _InactiveEventList.Add(&_EventInstances[i]);
    }
    _pLuaState = 0;
}

LuaEventManager LuaEventManager::_Instance;

LuaEvent::LuaEvent()
{
    Reset();
}

void LuaEvent::Reset()
{
    _eEventType = EVENT_TYPE_UNDEFINED;
    _fRelativeTimer = 0.0f;
    _fProximitySq = 0.0f;
}

void LuaEvent::Deinit()
{
    DeactivateThread();
    LuaEventManager::DestroyEvent(this);
}

bool LuaEvent::Update(float fDeltaTime)
{
    if (_eEventType == EVENT_TYPE_RELATIVE_TIMER)
    {
        _fRelativeTimer -= fDeltaTime;
        if (_fRelativeTimer < 0.0f)
        {
            SendEvent();
        }
    }
    return true;
}

void LuaEvent::SendEvent()
{
    lua_State* pState = LuaEventManager::_pLuaState;
    if (!pState)
    {
        return;
    }

    lua_pushstring(pState, _pcFlagName);
    lua_gettable(pState, LUA_GLOBALSINDEX);
    if (lua_isstring(pState, 1))
    {
        const char szTrue[] = "true";
        lua_pushstring(pState, szTrue);
        lua_pushstring(pState, _pcFlagName);
        lua_insert(pState, -2);
        lua_settable(pState, LUA_GLOBALSINDEX);
    }
    Deinit();
    lua_pushstring(pState, _pcCallbackFunctionName);
    lua_gettable(pState, LUA_GLOBALSINDEX);
    lua_pcall(pState, 0, 0, 0);
}

void LuaEventManager::DestroyEvent(LuaEvent* pEvent)
{
    _ActiveEventList.Remove(pEvent);
    _InactiveEventList.Add(pEvent);
}
