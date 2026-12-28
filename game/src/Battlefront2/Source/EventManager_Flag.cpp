#include "EventManager_Flag.h"
#include "LuaHelper.h"
#include "Controllable.h"
#include "Entity.h"
#include "LuaFL/include/lauxlib.h"
#include "EventManager_LuaUser.h"
#include "NetGame.h"

namespace EventManager
{
namespace FlagEvent
{
extern Event<FlagItem, Character> mPickUp;
extern Event<FlagItem, Character> mDrop;
extern Event<FlagItem, Character> mReturn;
extern Event<FlagItem, Character> mCapture;
extern Event<FlagItem, char> mReset;
void Cleanup();
}
}

namespace EventManager
{
namespace FlagEvent
{
extern Event<FlagItem, Character> mPickUp;
}
}
namespace EventManager
{
namespace FlagEvent
{
extern Event<FlagItem, Character> mDrop;
}
}
namespace EventManager
{
namespace FlagEvent
{
extern Event<FlagItem, Character> mReturn;
}
}
namespace EventManager
{
namespace FlagEvent
{
extern Event<FlagItem, Character> mCapture;
}
}
namespace EventManager
{
namespace FlagEvent
{
extern Event<FlagItem, char> mReset;
}
}

namespace EventManager
{

template <>
bool LuaPushItem<FlagItem>(FlagItem& flag)
{
    lua_pushlightuserdata(LuaHelper::mState, &flag);
    return true;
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

template bool Event<FlagItem, Character>::Callback::operator()(FlagItem&, Character&);
template bool Event<FlagItem, char>::Callback::operator()(FlagItem&, char&);
template class LuaCallback<FlagItem, Character>;
template class LuaCallback<FlagItem, char>;
template class Event<FlagItem, Character>::Filter<CharacterMatchesName>;
template class Event<FlagItem, Character>::Filter<CharacterMatchesTeam>;
template class Event<FlagItem, Character>::Filter<CharacterMatchesClass>;

}

namespace EventManager
{

void FlagEvent::Cleanup()
{
    mPickUp.Cleanup();
    mDrop.Cleanup();
    mReturn.Cleanup();
    mCapture.Cleanup();
    mReset.Cleanup();
}
}

namespace EventManager
{

template Event<FlagItem, char>::Callback::~Callback();
}

namespace EventManager
{

int DummyLuaCallback(lua_State* L);
namespace FlagEvent
{
void Init();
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

void FlagEvent::Init()
{
    mPickUp.Init();
    RegisterUnregisterLuaCallback(mPickUp, DummyLuaCallback);
    RegisterRegisterLuaCallback(mPickUp, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesName>(mPickUp, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesTeam>(mPickUp, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesClass>(mPickUp, DummyLuaCallback);

    mDrop.Init();
    RegisterUnregisterLuaCallback(mDrop, DummyLuaCallback);
    RegisterRegisterLuaCallback(mDrop, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesName>(mDrop, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesTeam>(mDrop, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesClass>(mDrop, DummyLuaCallback);

    mReturn.Init();
    RegisterUnregisterLuaCallback(mReturn, DummyLuaCallback);
    RegisterRegisterLuaCallback(mReturn, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesName>(mReturn, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesTeam>(mReturn, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesClass>(mReturn, DummyLuaCallback);

    mCapture.Init();
    RegisterUnregisterLuaCallback(mCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback(mCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesName>(mCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesTeam>(mCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback<FlagItem, Character, CharacterMatchesClass>(mCapture, DummyLuaCallback);

    mReset.Init();
    RegisterUnregisterLuaCallback(mReset, DummyLuaCallback);
    RegisterRegisterLuaCallback(mReset, DummyLuaCallback);
}

template int UnregisterLuaCallback<FlagItem, Character>(lua_State*);
template int UnregisterLuaCallback<FlagItem, char>(lua_State*);
template int RegisterLuaCallback<FlagItem, char>(lua_State*);
template int RegisterLuaCallback<FlagItem, Character>(lua_State*);
template int RegisterLuaCallback<FlagItem, Character, CharacterMatchesName>(lua_State*);
template int RegisterLuaCallback<FlagItem, Character, CharacterMatchesTeam>(lua_State*);
template int RegisterLuaCallback<FlagItem, Character, CharacterMatchesClass>(lua_State*);
template void Event<FlagItem, Character>::Unregister(Callback&);
template void Event<FlagItem, char>::Unregister(Callback&);
template Event<FlagItem, Character>::Filter<CharacterMatchesName>*
Event<FlagItem, Character>::GetFilter(CharacterMatchesName&, Callback*);
template Event<FlagItem, Character>::Filter<CharacterMatchesTeam>*
Event<FlagItem, Character>::GetFilter(CharacterMatchesTeam&, Callback*);
template Event<FlagItem, Character>::Filter<CharacterMatchesClass>*
Event<FlagItem, Character>::GetFilter(CharacterMatchesClass&, Callback*);

}

namespace EventManager
{
namespace FlagEvent
{

Event<FlagItem, Character> mPickUp("FlagPickUp");

Event<FlagItem, Character> mDrop("FlagDrop");

Event<FlagItem, Character> mReturn("FlagReturn");

Event<FlagItem, Character> mCapture("FlagCapture");

Event<FlagItem, char> mReset("FlagReset");

}
}
