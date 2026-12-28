#include <stdio.h>

#include "EventManager_Character.h"
#include "Character.h"
#include "Controllable.h"
#include "Entity.h"
#include "NetGame.h"
#include "LuaFL/include/lauxlib.h"

#include "EventManager_CommandPost.h"

namespace EventManager
{

const char* Node::GetName()
{
    return 0;
}

template <>
bool LuaPushItem<AI::EventType>(AI::EventType& eType)
{
    lua_pushnumber(LuaHelper::mState, (lua_Number)eType);
    return true;
}

template <>
CharacterMatchesName<DamageOwner> LuaGetItem<CharacterMatchesName<DamageOwner> >(int iIndex)
{
    return CharacterMatchesName<DamageOwner>(luaL_checkstring(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesName<char> LuaGetItem<CharacterMatchesName<char> >(int iIndex)
{
    return CharacterMatchesName<char>(luaL_checkstring(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesName<GameObject> LuaGetItem<CharacterMatchesName<GameObject> >(int iIndex)
{
    return CharacterMatchesName<GameObject>(luaL_checkstring(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesName<AI::EventType> LuaGetItem<CharacterMatchesName<AI::EventType> >(int iIndex)
{
    return CharacterMatchesName<AI::EventType>(luaL_checkstring(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesTeam<DamageOwner> LuaGetItem<CharacterMatchesTeam<DamageOwner> >(int iIndex)
{
    return CharacterMatchesTeam<DamageOwner>((int)luaL_checknumber(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesTeam<char> LuaGetItem<CharacterMatchesTeam<char> >(int iIndex)
{
    return CharacterMatchesTeam<char>((int)luaL_checknumber(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesTeam<GameObject> LuaGetItem<CharacterMatchesTeam<GameObject> >(int iIndex)
{
    return CharacterMatchesTeam<GameObject>((int)luaL_checknumber(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesTeam<AI::EventType> LuaGetItem<CharacterMatchesTeam<AI::EventType> >(int iIndex)
{
    return CharacterMatchesTeam<AI::EventType>((int)luaL_checknumber(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesClass<DamageOwner> LuaGetItem<CharacterMatchesClass<DamageOwner> >(int iIndex)
{
    return CharacterMatchesClass<DamageOwner>(luaL_checkstring(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesClass<char> LuaGetItem<CharacterMatchesClass<char> >(int iIndex)
{
    return CharacterMatchesClass<char>(luaL_checkstring(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesClass<GameObject> LuaGetItem<CharacterMatchesClass<GameObject> >(int iIndex)
{
    return CharacterMatchesClass<GameObject>(luaL_checkstring(LuaHelper::mState, iIndex));
}

template <>
CharacterMatchesClass<AI::EventType> LuaGetItem<CharacterMatchesClass<AI::EventType> >(int iIndex)
{
    return CharacterMatchesClass<AI::EventType>(luaL_checkstring(LuaHelper::mState, iIndex));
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

namespace CharacterEvent
{

void Init()
{
    mDeath.Init();
    RegisterUnregisterLuaCallback(mDeath, DummyLuaCallback);
    RegisterRegisterLuaCallback(mDeath, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, DamageOwner, CharacterMatchesName<DamageOwner> >(mDeath, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, DamageOwner, CharacterMatchesTeam<DamageOwner> >(mDeath, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, DamageOwner, CharacterMatchesClass<DamageOwner> >(mDeath, DummyLuaCallback);

    mSpawn.Init();
    RegisterUnregisterLuaCallback(mSpawn, DummyLuaCallback);
    RegisterRegisterLuaCallback(mSpawn, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, char, CharacterMatchesName<char> >(mSpawn, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, char, CharacterMatchesTeam<char> >(mSpawn, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, char, CharacterMatchesClass<char> >(mSpawn, DummyLuaCallback);

    mChangeClass.Init();
    RegisterUnregisterLuaCallback(mChangeClass, DummyLuaCallback);
    RegisterRegisterLuaCallback(mChangeClass, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, char, CharacterMatchesName<char> >(mChangeClass, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, char, CharacterMatchesTeam<char> >(mChangeClass, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, char, CharacterMatchesClass<char> >(mChangeClass, DummyLuaCallback);

    mDispensePowerup.Init();
    RegisterUnregisterLuaCallback(mDispensePowerup, DummyLuaCallback);
    RegisterRegisterLuaCallback(mDispensePowerup, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesName<GameObject> >(mDispensePowerup, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesTeam<GameObject> >(mDispensePowerup, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesClass<GameObject> >(mDispensePowerup, DummyLuaCallback);

    mDispenseControllable.Init();
    RegisterUnregisterLuaCallback(mDispenseControllable, DummyLuaCallback);
    RegisterRegisterLuaCallback(mDispenseControllable, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesName<GameObject> >(mDispenseControllable, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesTeam<GameObject> >(mDispenseControllable, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesClass<GameObject> >(mDispenseControllable, DummyLuaCallback);

    mLandedFlyer.Init();
    RegisterUnregisterLuaCallback(mLandedFlyer, DummyLuaCallback);
    RegisterRegisterLuaCallback(mLandedFlyer, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesName<GameObject> >(mLandedFlyer, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesTeam<GameObject> >(mLandedFlyer, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesClass<GameObject> >(mLandedFlyer, DummyLuaCallback);

    mEnterVehicle.Init();
    RegisterUnregisterLuaCallback(mEnterVehicle, DummyLuaCallback);
    RegisterRegisterLuaCallback(mEnterVehicle, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesName<GameObject> >(mEnterVehicle, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesTeam<GameObject> >(mEnterVehicle, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, GameObject, CharacterMatchesClass<GameObject> >(mEnterVehicle, DummyLuaCallback);

    mIssueAICommand.Init();
    RegisterUnregisterLuaCallback(mIssueAICommand, DummyLuaCallback);
    RegisterRegisterLuaCallback(mIssueAICommand, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, AI::EventType, CharacterMatchesName<AI::EventType> >(mIssueAICommand, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, AI::EventType, CharacterMatchesTeam<AI::EventType> >(mIssueAICommand, DummyLuaCallback);
    RegisterRegisterLuaCallback<Character, AI::EventType, CharacterMatchesClass<AI::EventType> >(mIssueAICommand, DummyLuaCallback);

    mKillsChange.Init();
    mDeathsChange.Init();
    mScoreChange.Init();
}

void Cleanup()
{
    mDeath.Cleanup();
    mSpawn.Cleanup();
    mChangeClass.Cleanup();
    mDispensePowerup.Cleanup();
    mDispenseControllable.Cleanup();
    mLandedFlyer.Cleanup();
    mEnterVehicle.Cleanup();
    mIssueAICommand.Cleanup();
    mKillsChange.Cleanup();
    mDeathsChange.Cleanup();
    mScoreChange.Cleanup();
}

}

template bool Event<Character, int>::Callback::operator()(Character&, int&);

template <>
void Event<Character, AI::EventType>::Callback::Trigger(Character& item, AI::EventType& param)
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

template class LuaCallback<Character, DamageOwner>;
template class LuaCallback<Character, char>;
template class LuaCallback<Character, GameObject>;
template class LuaCallback<Character, AI::EventType>;
template class Event<Character, DamageOwner>::Filter<CharacterMatchesName<DamageOwner> >;
template class Event<Character, DamageOwner>::Filter<CharacterMatchesTeam<DamageOwner> >;
template class Event<Character, DamageOwner>::Filter<CharacterMatchesClass<DamageOwner> >;
template class Event<Character, char>::Filter<CharacterMatchesName<char> >;
template class Event<Character, char>::Filter<CharacterMatchesTeam<char> >;
template class Event<Character, char>::Filter<CharacterMatchesClass<char> >;
template class Event<Character, GameObject>::Filter<CharacterMatchesName<GameObject> >;
template class Event<Character, GameObject>::Filter<CharacterMatchesTeam<GameObject> >;
template class Event<Character, GameObject>::Filter<CharacterMatchesClass<GameObject> >;
template class Event<Character, AI::EventType>::Filter<CharacterMatchesName<AI::EventType> >;
template class Event<Character, AI::EventType>::Filter<CharacterMatchesTeam<AI::EventType> >;
template class Event<Character, AI::EventType>::Filter<CharacterMatchesClass<AI::EventType> >;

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
namespace CharacterEvent
{

Event<Character, DamageOwner> mDeath("CharacterDeath");

Event<Character, char> mSpawn("CharacterSpawn");

Event<Character, char> mChangeClass("CharacterChangeClass");

Event<Character, GameObject> mDispensePowerup("CharacterDispensePowerup");

Event<Character, GameObject> mDispenseControllable("CharacterDispenseControllable");

Event<Character, GameObject> mLandedFlyer("CharacterLandedFlyer");

Event<Character, GameObject> mEnterVehicle("CharacterEnterVehicle");

Event<Character, AI::EventType> mIssueAICommand("CharacterIssueAICommand");

Event<Character, int> mKillsChange("KillsChange");

Event<Character, int> mDeathsChange("DeathsChange");

Event<Character, int> mScoreChange("ScoreChange");

}
}
