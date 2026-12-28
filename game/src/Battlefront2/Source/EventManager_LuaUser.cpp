#include <stdio.h>

#include "EventManager_LuaUser.h"
#include "EventManager_Character.h"
#include "NetGame.h"

#include "EventManager_Object.h"

namespace EventManager
{

template <>
bool LuaPushItem<LuaObject>(LuaObject& item)
{
    item.Push();
    return true;
}

template <>
LuaObjectMatches LuaGetItem<LuaObjectMatches>(int iIndex)
{
    return LuaObjectMatches(LuaHelper::mState, iIndex);
}

namespace LuaUserEvent
{

static int Trigger(lua_State*)
{
    Event<LuaObject, LuaObject>* pEvent =
        (Event<LuaObject, LuaObject>*)lua_topointer(LuaHelper::mState, lua_upvalueindex(1));
    LuaObject item(LuaHelper::mState, 1);
    LuaObject param(LuaHelper::mState, 2);
    pEvent->Trigger(item, param);
    return 0;
}
}

namespace LuaUserEvent
{

int Create(lua_State*)
{
    const char* pcName = luaL_checklstring(LuaHelper::mState, 1, 0);
    Event<LuaObject, LuaObject>* pEvent = new Event<LuaObject, LuaObject>((char*)pcName);
    RegisterUnregisterLuaCallback(*pEvent, DummyLuaCallback);
    RegisterRegisterLuaCallback(*pEvent, DummyLuaCallback);
    RegisterRegisterLuaCallback<LuaObject, LuaObject, LuaObjectMatches>(*pEvent, DummyLuaCallback);

    char acName[64];
    _snprintf(acName, sizeof(acName) - 1, "Trigger%s", pcName);
    acName[sizeof(acName) - 1] = 0;
    lua_pushlightuserdata(LuaHelper::mState, pEvent);
    LuaHelper::Register(acName, EventManager::LuaUserEvent::Trigger, 1);
    return 0;
}
}

template <class ITEM, class PARAM>
void Event<ITEM, PARAM>::Callback::Trigger(ITEM& item, PARAM& param)
{
    AddRef();
    if ((*this)(item, param))
    {
        Callback* pChild = (Callback*)mChild;
        if (pChild)
        {
            pChild->AddRef();
        }
        while (pChild)
        {
            if (!pChild->IsAlive())
            {
                pChild->Release();
                break;
            }
            Callback* pNext = (Callback*)pChild->mSibling;
            if (pNext)
            {
                pNext->AddRef();
            }
            pChild->Trigger(item, param);
            pChild->Release();
            pChild = pNext;
        }
    }
    Release();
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

template <class ITEM, class PARAM>
int RegisterLuaCallback(lua_State*)
{
    Event<ITEM, PARAM>* pEvent =
        (Event<ITEM, PARAM>*)lua_topointer(LuaHelper::mState, lua_upvalueindex(1));
    if (lua_isfunction(LuaHelper::mState, 1))
    {
        lua_pushvalue(LuaHelper::mState, 1);
        int iRef = luaL_ref(LuaHelper::mState, LUA_REGISTRYINDEX);
        LuaCallback<ITEM, PARAM>* pCallback = new LuaCallback<ITEM, PARAM>(iRef);
        pCallback->AttachToParent(&pEvent->mRoot);
        luaL_unref(LuaHelper::mState, LUA_REGISTRYINDEX, iRef);
        lua_pushlightuserdata(LuaHelper::mState, pCallback);
        pCallback->Release();
        return 1;
    }
    lua_pushnil(LuaHelper::mState);
    return 1;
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

template <class ITEM, class PARAM>
void RegisterRegisterLuaCallback(Event<ITEM, PARAM>& event, lua_CFunction pfnClient)
{
    char acName[64];
    _snprintf(acName, sizeof(acName) - 1, "On%s", event.mName);
    acName[sizeof(acName) - 1] = 0;
    lua_pushlightuserdata(LuaHelper::mState, &event);
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        LuaHelper::Register(acName, pfnClient, 0);
    }
    else
    {
        LuaHelper::Register(acName, RegisterLuaCallback<ITEM, PARAM>, 1);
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

template class Event<LuaObject, LuaObject>::Callback;
template class LuaCallback<LuaObject, LuaObject>;
template class Event<LuaObject, LuaObject>::Filter<LuaObjectMatches>;
template void Event<LuaObject, LuaObject>::Unregister(Callback&);
template Event<LuaObject, LuaObject>::Filter<LuaObjectMatches>*
Event<LuaObject, LuaObject>::GetFilter<LuaObjectMatches>(LuaObjectMatches&, Callback*);
template void RegisterUnregisterLuaCallback<LuaObject, LuaObject>(Event<LuaObject, LuaObject>&, lua_CFunction);
template void RegisterRegisterLuaCallback<LuaObject, LuaObject>(Event<LuaObject, LuaObject>&, lua_CFunction);
template void RegisterRegisterLuaCallback<LuaObject, LuaObject, LuaObjectMatches>(Event<LuaObject, LuaObject>&, lua_CFunction);

}

namespace EventManager
{

template Event<LuaObject, LuaObject>::Callback::~Callback();
}

namespace EventManager
{

int DummyLuaCallback(lua_State* L);
namespace LuaUserEvent
{
int Create(lua_State* L); void Init();
}

void LuaUserEvent::Init()
{
    LuaHelper::Register("CreateUserEvent", Create, 0);
}

}

namespace EventManager
{

}

namespace EventManager
{

}

namespace EventManager
{

}

namespace EventManager
{

}

namespace EventManager
{

}

namespace EventManager
{

}
