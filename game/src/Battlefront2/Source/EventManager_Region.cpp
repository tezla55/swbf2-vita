#include <stdio.h>

#include "EventManager_Region.h"
#include "ActiveRegion.h"
#include "Controllable.h"
#include "Entity.h"
#include "NetGame.h"
#include "LuaFL/include/lauxlib.h"

namespace EventManager
{

template <>
bool LuaPushItem<RedRegion>(RedRegion& region)
{
    lua_pushlightuserdata(LuaHelper::mState, &region);
    return true;
}

template <>
bool LuaPushItem<Character>(Character& character)
{
    lua_pushnumber(LuaHelper::mState, (lua_Number)(&character - Character::sCharacters));
    return true;
}

template <>
RegionMatches LuaGetItem<RegionMatches>(int iIndex)
{
    if (lua_islightuserdata(LuaHelper::mState, iIndex))
    {
        return RegionMatches((RedRegion*)lua_topointer(LuaHelper::mState, iIndex));
    }
    return RegionMatches(luaL_checkstring(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesName LuaGetItem<CharacterMatchesName>(int iIndex)
{
    return CharacterMatchesName(luaL_checkstring(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesTeam LuaGetItem<CharacterMatchesTeam>(int iIndex)
{
    return CharacterMatchesTeam((int)luaL_checknumber(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesClass LuaGetItem<CharacterMatchesClass>(int iIndex)
{
    return CharacterMatchesClass(luaL_checkstring(LuaHelper::mState, iIndex));
}

template <class ITEM, class PARAM>
LuaCallback<ITEM, PARAM>::LuaCallback(int iRef)
{
    mFunction = -1;
    if (LuaHelper::PushRefProc(iRef))
    {
        mFunction = luaL_ref(LuaHelper::mState, LUA_REGISTRYINDEX);
    }
}

template <class ITEM, class PARAM>
bool LuaCallback<ITEM, PARAM>::operator()(ITEM& item, PARAM& param)
{
    if (mFunction == -1 || !LuaHelper::PushRefProc(mFunction))
    {
        return false;
    }

    if (!LuaPushItem(item))
    {
        lua_pop(LuaHelper::mState, 1);
        return false;
    }

    if (!LuaPushItem(param))
    {
        lua_pop(LuaHelper::mState, 2);
        return false;
    }

    LuaHelper::CallProc(0);
    return true;
}

template <class ITEM, class PARAM>
int UnregisterLuaCallback(lua_State*)
{
    Event<ITEM, PARAM>* pEvent =
        (Event<ITEM, PARAM>*)lua_topointer(LuaHelper::mState, lua_upvalueindex(1));
    if (lua_islightuserdata(LuaHelper::mState, 1))
    {
        typename Event<ITEM, PARAM>::Callback* pCallback =
            (typename Event<ITEM, PARAM>::Callback*)lua_topointer(LuaHelper::mState, 1);
        if (pCallback)
        {
            pEvent->Unregister(*pCallback);
        }
    }
    return 0;
}

template <class ITEM, class PARAM, class PREDICATE>
int RegisterLuaCallback(lua_State*)
{
    Event<ITEM, PARAM>* pEvent =
        (Event<ITEM, PARAM>*)lua_topointer(LuaHelper::mState, lua_upvalueindex(1));
    if (lua_isfunction(LuaHelper::mState, 1))
    {
        lua_pushvalue(LuaHelper::mState, 1);
        int iRef = luaL_ref(LuaHelper::mState, LUA_REGISTRYINDEX);
        PREDICATE predicate = LuaGetItem<PREDICATE>(2);
        typename Event<ITEM, PARAM>::template Filter<PREDICATE>* pFilter =
            pEvent->GetFilter(predicate);
        LuaCallback<ITEM, PARAM>* pCallback = new LuaCallback<ITEM, PARAM>(iRef);
        pCallback->AttachToParent(pFilter ? (Node*)pFilter : (Node*)&pEvent->mRoot);
        luaL_unref(LuaHelper::mState, LUA_REGISTRYINDEX, iRef);
        pFilter->Release();
        lua_pushlightuserdata(LuaHelper::mState, pCallback);
        pCallback->Release();
        return 1;
    }
    lua_pushnil(LuaHelper::mState);
    return 1;
}

template <class ITEM, class PARAM, class P1, class P2>
int RegisterLuaCallback(lua_State*)
{
    Event<ITEM, PARAM>* pEvent =
        (Event<ITEM, PARAM>*)lua_topointer(LuaHelper::mState, lua_upvalueindex(1));
    if (lua_isfunction(LuaHelper::mState, 1))
    {
        lua_pushvalue(LuaHelper::mState, 1);
        int iRef = luaL_ref(LuaHelper::mState, LUA_REGISTRYINDEX);
        P1 predicate1 = LuaGetItem<P1>(2);
        typename Event<ITEM, PARAM>::template Filter<P1>* pFilter1 =
            pEvent->GetFilter(predicate1);
        P2 predicate2 = LuaGetItem<P2>(3);
        typename Event<ITEM, PARAM>::template Filter<P2>* pFilter2 =
            pEvent->GetFilter(predicate2, pFilter1);
        LuaCallback<ITEM, PARAM>* pCallback = new LuaCallback<ITEM, PARAM>(iRef);
        pCallback->AttachToParent(pFilter2 ? (Node*)pFilter2 : (Node*)&pEvent->mRoot);
        luaL_unref(LuaHelper::mState, LUA_REGISTRYINDEX, iRef);
        pFilter1->Release();
        pFilter2->Release();
        lua_pushlightuserdata(LuaHelper::mState, pCallback);
        pCallback->Release();
        return 1;
    }
    lua_pushnil(LuaHelper::mState);
    return 1;
}

template <class ITEM, class PARAM>
void RegisterUnregisterLuaCallback(Event<ITEM, PARAM>& event, lua_CFunction pfnClient)
{
    char acName[64];
    _snprintf(acName, sizeof(acName) - 1, "Release%s", event.mName);
    acName[sizeof(acName) - 1] = 0;
    lua_pushlightuserdata(LuaHelper::mState, &event);
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        LuaHelper::Register(acName, pfnClient, 0);
    }
    else
    {
        LuaHelper::Register(acName, UnregisterLuaCallback<ITEM, PARAM>, 1);
    }
}

template <class ITEM, class PARAM, class PREDICATE>
void RegisterRegisterLuaCallback(Event<ITEM, PARAM>& event, lua_CFunction pfnClient)
{
    char acName[64];
    _snprintf(acName, sizeof(acName) - 1, "On%s%s", event.mName, PREDICATE::GetName());
    acName[sizeof(acName) - 1] = 0;
    lua_pushlightuserdata(LuaHelper::mState, &event);
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        LuaHelper::Register(acName, pfnClient, 0);
    }
    else
    {
        LuaHelper::Register(acName, RegisterLuaCallback<ITEM, PARAM, PREDICATE>, 1);
    }
}

template <class ITEM, class PARAM, class P1, class P2>
void RegisterRegisterLuaCallback(Event<ITEM, PARAM>& event, lua_CFunction pfnClient)
{
    char acName[64];
    _snprintf(acName, sizeof(acName) - 1, "On%s%s%s", event.mName, P1::GetName(), P2::GetName());
    acName[sizeof(acName) - 1] = 0;
    lua_pushlightuserdata(LuaHelper::mState, &event);
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        LuaHelper::Register(acName, pfnClient, 0);
    }
    else
    {
        LuaHelper::Register(acName, RegisterLuaCallback<ITEM, PARAM, P1, P2>, 1);
    }
}

namespace RegionEvent
{

void Init()
{
    mEnterRegion.Init();
    RegisterUnregisterLuaCallback(mEnterRegion, DummyLuaCallback);
    RegisterRegisterLuaCallback<RedRegion, Character, RegionMatches>(mEnterRegion, DummyLuaCallback);
    RegisterRegisterLuaCallback<RedRegion, Character, RegionMatches, CharacterMatchesName>(mEnterRegion, DummyLuaCallback);
    RegisterRegisterLuaCallback<RedRegion, Character, RegionMatches, CharacterMatchesTeam>(mEnterRegion, DummyLuaCallback);
    RegisterRegisterLuaCallback<RedRegion, Character, RegionMatches, CharacterMatchesClass>(mEnterRegion, DummyLuaCallback);

    mLeaveRegion.Init();
    RegisterUnregisterLuaCallback(mLeaveRegion, DummyLuaCallback);
    RegisterRegisterLuaCallback<RedRegion, Character, RegionMatches>(mLeaveRegion, DummyLuaCallback);
    RegisterRegisterLuaCallback<RedRegion, Character, RegionMatches, CharacterMatchesName>(mLeaveRegion, DummyLuaCallback);
    RegisterRegisterLuaCallback<RedRegion, Character, RegionMatches, CharacterMatchesTeam>(mLeaveRegion, DummyLuaCallback);
    RegisterRegisterLuaCallback<RedRegion, Character, RegionMatches, CharacterMatchesClass>(mLeaveRegion, DummyLuaCallback);

    ActiveRegions::Init();
}

void Cleanup()
{
    ActiveRegions::Cleanup();
    mEnterRegion.Cleanup();
    mLeaveRegion.Cleanup();
}

}

template class LuaCallback<RedRegion, Character>;
template class Event<RedRegion, Character>::Filter<RegionMatches>;
template class Event<RedRegion, Character>::Filter<CharacterMatchesName>;
template class Event<RedRegion, Character>::Filter<CharacterMatchesTeam>;
template class Event<RedRegion, Character>::Filter<CharacterMatchesClass>;
template Event<RedRegion, Character>::Filter<RegionMatches>*
Event<RedRegion, Character>::GetFilter<RegionMatches>(RegionMatches&, Callback*);
template Event<RedRegion, Character>::Filter<CharacterMatchesName>*
Event<RedRegion, Character>::GetFilter<CharacterMatchesName>(CharacterMatchesName&, Callback*);
template Event<RedRegion, Character>::Filter<CharacterMatchesTeam>*
Event<RedRegion, Character>::GetFilter<CharacterMatchesTeam>(CharacterMatchesTeam&, Callback*);
template Event<RedRegion, Character>::Filter<CharacterMatchesClass>*
Event<RedRegion, Character>::GetFilter<CharacterMatchesClass>(CharacterMatchesClass&, Callback*);

}

namespace EventManager
{
namespace RegionEvent
{

Event<RedRegion, Character> mEnterRegion("EnterRegion");

Event<RedRegion, Character> mLeaveRegion("LeaveRegion");

}
}
