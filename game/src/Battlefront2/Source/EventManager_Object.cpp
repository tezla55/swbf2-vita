#include "EventManager_Object.h"
#include "Character.h"
#include "LuaHelper.h"
#include "LuaFL/include/lauxlib.h"
#include "EventManager_LuaUser.h"
#include "NetGame.h"

#include "SkyDome.h"
#include "SkyStars.h"
#include "WeatherEffect.h"
#include "PebbleFL/Common/PblRef.h"
#include "RedEngineFL/Graphics/PC/pcRedIndexBuffer.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcInterfaceShader.h"
#include "RedEngineFL/Interface/RedBorderElement.h"
#include "RedEngineFL/Interface/RedHotSpot.h"
#include "RedEngineFL/Interface/RedTextElement.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "LuaCallbacks_PC.h"
#include "LuaCallbacks_Net.h"
#include "FLInputManager.h"
#include "PlayerProfile.h"
#include "RedEngineFL/input/RedKeyboard.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Interface/Red3DModelAnimator.h"
#include "RedEngineFL/Interface/Red3DModelElement.h"
#include "RedEngineFL/movie/RedFileAsync.h"
#include "SoundFL/source/sndstreamimaadpcmdecoder.h"
#include "BoundaryManager.h"
#include "CommandPost.h"
#include "EndDisplay.h"
#include "EventManager_CommandPost.h"
#include "EventManager_Team.h"
#include "FLEffect.h"
#include "GameObject.h"
#include "WeaponTowCable.h"
#include "HUDElementBarBitmap.h"
#include "HUDElementMap.h"
#include "HUDElementText.h"
#include "HUDEvent.h"
#include "HUDProceduralBarBitmap.h"
#include "LeafEffect.h"
#include "LoadUtil.h"
#include "LuaCallbacks_Sound.h"
#include "OrdnanceBeam.h"
#include "StatusDisplay.h"
#include "TargetManager.h"
#include "Team.h"
#include "VOHelper.h"
#include "VoiceOverManager.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Interface/RedBitmapElement.h"
#include "SoundFL/source/sndenginebase.h"
#include "SoundFL/source/sndstreambase.h"
#include "SoundFL/source/sndthreadupdate.h"
#include "SoundFL/source/win/sndengine.h"
#include "SoundFL/source/win/sndstream.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "FLJoystick.h"

namespace EventManager
{
namespace ObjectEvent
{
extern Event<GameObject, char> mCreate;
extern Event<GameObject, char> mInit;
extern Event<GameObject, DamageOwner> mDamage;
extern Event<GameObject, DamageOwner> mRepair;
extern Event<GameObject, DamageOwner> mHack;
extern Event<GameObject, DamageOwner> mKill;
extern Event<GameObject, DamageOwner> mHeadshot;
extern Event<GameObject, char> mRespawn;
extern Event<GameObject, char> mDelete;
extern Event<GameObject, int> mTeamChange;
extern Event<GameObject, float> mHealthChange;
extern Event<GameObject, float> mShieldChange;
void Cleanup();
}
}

namespace EventManager
{
namespace CommandPostEvent
{
extern Event<CommandPost, DamageOwner> mKill;
}
}
namespace EventManager
{
namespace CommandPostEvent
{
extern Event<CommandPost, char> mRespawn;
}
}
namespace EventManager
{
namespace ControllableEvent
{
extern Event<Controllable, int> mTeamChange;
}
}
namespace EventManager
{
namespace ObjectEvent
{
extern Event<GameObject, char> mCreate;
}
}
namespace EventManager
{
namespace ObjectEvent
{
extern Event<GameObject, char> mInit;
}
}
namespace EventManager
{
namespace ObjectEvent
{
extern Event<GameObject, DamageOwner> mDamage;
}
}
namespace EventManager
{
namespace ObjectEvent
{
extern Event<GameObject, DamageOwner> mRepair;
}
}
namespace EventManager
{
namespace ObjectEvent
{
extern Event<GameObject, DamageOwner> mHack;
}
}
namespace EventManager
{
namespace ObjectEvent
{
extern Event<GameObject, DamageOwner> mHeadshot;
}
}
namespace EventManager
{
namespace ObjectEvent
{
extern Event<GameObject, char> mDelete;
}
}
namespace EventManager
{
namespace ObjectEvent
{
extern Event<GameObject, float> mHealthChange;
}
}
namespace EventManager
{
namespace ObjectEvent
{
extern Event<GameObject, float> mShieldChange;
}
}

namespace EventManager
{

template <>
bool LuaPushItem<GameObject>(GameObject& object)
{
    lua_pushlightuserdata(LuaHelper::mState, &object);
    return true;
}

template <>
bool LuaPushItem<DamageOwner>(DamageOwner& owner)
{
    if (owner.mCharacter)
    {
        lua_pushnumber(LuaHelper::mState, (lua_Number)(owner.mCharacter - Character::sCharacters));
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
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

template class LuaCallback<GameObject, char>;
template class LuaCallback<GameObject, DamageOwner>;
template class LuaCallback<GameObject, int>;
template class LuaCallback<GameObject, float>;
template bool Event<GameObject, DamageOwner>::Callback::operator()(GameObject&, DamageOwner&);
template class Event<GameObject, char>::Filter<ObjectMatches<char> >;
template class Event<GameObject, char>::Filter<ObjectMatchesName<char> >;
template class Event<GameObject, char>::Filter<ObjectMatchesTeam<char> >;
template class Event<GameObject, char>::Filter<ObjectMatchesClass<char> >;
template class Event<GameObject, DamageOwner>::Filter<ObjectMatches<DamageOwner> >;
template class Event<GameObject, DamageOwner>::Filter<ObjectMatchesName<DamageOwner> >;
template class Event<GameObject, DamageOwner>::Filter<ObjectMatchesTeam<DamageOwner> >;
template class Event<GameObject, DamageOwner>::Filter<ObjectMatchesClass<DamageOwner> >;
template class Event<GameObject, int>::Filter<ObjectMatches<int> >;
template class Event<GameObject, int>::Filter<ObjectMatchesName<int> >;
template class Event<GameObject, int>::Filter<ObjectMatchesTeam<int> >;
template class Event<GameObject, int>::Filter<ObjectMatchesClass<int> >;
template class Event<GameObject, float>::Filter<ObjectMatches<float> >;
template class Event<GameObject, float>::Filter<ObjectMatchesName<float> >;
template class Event<GameObject, float>::Filter<ObjectMatchesTeam<float> >;
template class Event<GameObject, float>::Filter<ObjectMatchesClass<float> >;

}

namespace EventManager
{

void ObjectEvent::Cleanup()
{
    mCreate.Cleanup();
    mInit.Cleanup();
    mDamage.Cleanup();
    mRepair.Cleanup();
    mHack.Cleanup();
    mKill.Cleanup();
    mHeadshot.Cleanup();
    mRespawn.Cleanup();
    mDelete.Cleanup();
    mTeamChange.Cleanup();
    mHealthChange.Cleanup();
    mShieldChange.Cleanup();
}
}

namespace EventManager
{

template Event<GameObject, DamageOwner>::Callback::~Callback();
}

namespace EventManager
{

template Event<GameObject, int>::Callback::~Callback();
}

namespace EventManager
{

template Event<GameObject, float>::Callback::~Callback();
}

namespace EventManager
{

int DummyLuaCallback(lua_State* L);
namespace ObjectEvent
{
void Init();
}
namespace ObjectEvent
{
extern Event<GameObject, DamageOwner> mRepair;
extern Event<GameObject, DamageOwner> mHack;
extern Event<GameObject, DamageOwner> mHeadshot;
extern Event<GameObject, char> mDelete;
extern Event<GameObject, int> mTeamChange;
}

template <>
ObjectMatches<char> LuaGetItem<ObjectMatches<char> >(int)
{
    if (lua_type(LuaHelper::mState, 2) == LUA_TLIGHTUSERDATA)
    {
        return ObjectMatches<char>((GameObject*)lua_topointer(LuaHelper::mState, 2));
    }
    return ObjectMatches<char>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatches<DamageOwner> LuaGetItem<ObjectMatches<DamageOwner> >(int)
{
    if (lua_type(LuaHelper::mState, 2) == LUA_TLIGHTUSERDATA)
    {
        return ObjectMatches<DamageOwner>((GameObject*)lua_topointer(LuaHelper::mState, 2));
    }
    return ObjectMatches<DamageOwner>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatches<int> LuaGetItem<ObjectMatches<int> >(int)
{
    if (lua_type(LuaHelper::mState, 2) == LUA_TLIGHTUSERDATA)
    {
        return ObjectMatches<int>((GameObject*)lua_topointer(LuaHelper::mState, 2));
    }
    return ObjectMatches<int>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatches<float> LuaGetItem<ObjectMatches<float> >(int)
{
    if (lua_type(LuaHelper::mState, 2) == LUA_TLIGHTUSERDATA)
    {
        return ObjectMatches<float>((GameObject*)lua_topointer(LuaHelper::mState, 2));
    }
    return ObjectMatches<float>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatchesName<char> LuaGetItem<ObjectMatchesName<char> >(int)
{
    return ObjectMatchesName<char>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatchesName<DamageOwner> LuaGetItem<ObjectMatchesName<DamageOwner> >(int)
{
    return ObjectMatchesName<DamageOwner>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatchesName<int> LuaGetItem<ObjectMatchesName<int> >(int)
{
    return ObjectMatchesName<int>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatchesName<float> LuaGetItem<ObjectMatchesName<float> >(int)
{
    return ObjectMatchesName<float>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatchesTeam<char> LuaGetItem<ObjectMatchesTeam<char> >(int)
{
    return ObjectMatchesTeam<char>((int)luaL_checknumber(LuaHelper::mState, 2));
}

template <>
ObjectMatchesTeam<DamageOwner> LuaGetItem<ObjectMatchesTeam<DamageOwner> >(int)
{
    return ObjectMatchesTeam<DamageOwner>((int)luaL_checknumber(LuaHelper::mState, 2));
}

template <>
ObjectMatchesTeam<int> LuaGetItem<ObjectMatchesTeam<int> >(int)
{
    return ObjectMatchesTeam<int>((int)luaL_checknumber(LuaHelper::mState, 2));
}

template <>
ObjectMatchesTeam<float> LuaGetItem<ObjectMatchesTeam<float> >(int)
{
    return ObjectMatchesTeam<float>((int)luaL_checknumber(LuaHelper::mState, 2));
}

template <>
ObjectMatchesClass<char> LuaGetItem<ObjectMatchesClass<char> >(int)
{
    return ObjectMatchesClass<char>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatchesClass<DamageOwner> LuaGetItem<ObjectMatchesClass<DamageOwner> >(int)
{
    return ObjectMatchesClass<DamageOwner>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatchesClass<int> LuaGetItem<ObjectMatchesClass<int> >(int)
{
    return ObjectMatchesClass<int>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
ObjectMatchesClass<float> LuaGetItem<ObjectMatchesClass<float> >(int)
{
    return ObjectMatchesClass<float>(luaL_checklstring(LuaHelper::mState, 2, 0));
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

void ObjectEvent::Init()
{
    mCreate.Init();
    RegisterUnregisterLuaCallback(mCreate, DummyLuaCallback);
    RegisterRegisterLuaCallback(mCreate, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatches<char> >(mCreate, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesName<char> >(mCreate, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesTeam<char> >(mCreate, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesClass<char> >(mCreate, DummyLuaCallback);

    mInit.Init();
    RegisterUnregisterLuaCallback(mInit, DummyLuaCallback);
    RegisterRegisterLuaCallback(mInit, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatches<char> >(mInit, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesName<char> >(mInit, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesTeam<char> >(mInit, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesClass<char> >(mInit, DummyLuaCallback);

    mDamage.Init();
    RegisterUnregisterLuaCallback(mDamage, DummyLuaCallback);
    RegisterRegisterLuaCallback(mDamage, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatches<DamageOwner> >(mDamage, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesName<DamageOwner> >(mDamage, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesTeam<DamageOwner> >(mDamage, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesClass<DamageOwner> >(mDamage, DummyLuaCallback);

    mRepair.Init();
    RegisterUnregisterLuaCallback(mRepair, DummyLuaCallback);
    RegisterRegisterLuaCallback(mRepair, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatches<DamageOwner> >(mRepair, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesName<DamageOwner> >(mRepair, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesTeam<DamageOwner> >(mRepair, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesClass<DamageOwner> >(mRepair, DummyLuaCallback);

    mHack.Init();
    RegisterUnregisterLuaCallback(mHack, DummyLuaCallback);
    RegisterRegisterLuaCallback(mHack, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatches<DamageOwner> >(mHack, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesName<DamageOwner> >(mHack, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesTeam<DamageOwner> >(mHack, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesClass<DamageOwner> >(mHack, DummyLuaCallback);

    mKill.Init();
    RegisterUnregisterLuaCallback(mKill, DummyLuaCallback);
    RegisterRegisterLuaCallback(mKill, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatches<DamageOwner> >(mKill, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesName<DamageOwner> >(mKill, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesTeam<DamageOwner> >(mKill, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesClass<DamageOwner> >(mKill, DummyLuaCallback);

    mHeadshot.Init();
    RegisterUnregisterLuaCallback(mHeadshot, DummyLuaCallback);
    RegisterRegisterLuaCallback(mHeadshot, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatches<DamageOwner> >(mHeadshot, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesName<DamageOwner> >(mHeadshot, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesTeam<DamageOwner> >(mHeadshot, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, DamageOwner, ObjectMatchesClass<DamageOwner> >(mHeadshot, DummyLuaCallback);

    mRespawn.Init();
    RegisterUnregisterLuaCallback(mRespawn, DummyLuaCallback);
    RegisterRegisterLuaCallback(mRespawn, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatches<char> >(mRespawn, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesName<char> >(mRespawn, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesTeam<char> >(mRespawn, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesClass<char> >(mRespawn, DummyLuaCallback);

    mDelete.Init();
    RegisterUnregisterLuaCallback(mDelete, DummyLuaCallback);
    RegisterRegisterLuaCallback(mDelete, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatches<char> >(mDelete, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesName<char> >(mDelete, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesTeam<char> >(mDelete, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, char, ObjectMatchesClass<char> >(mDelete, DummyLuaCallback);

    mTeamChange.Init();
    RegisterUnregisterLuaCallback(mTeamChange, DummyLuaCallback);
    RegisterRegisterLuaCallback(mTeamChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, int, ObjectMatches<int> >(mTeamChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, int, ObjectMatchesName<int> >(mTeamChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, int, ObjectMatchesTeam<int> >(mTeamChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, int, ObjectMatchesClass<int> >(mTeamChange, DummyLuaCallback);

    mHealthChange.Init();
    RegisterUnregisterLuaCallback(mHealthChange, DummyLuaCallback);
    RegisterRegisterLuaCallback(mHealthChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, float, ObjectMatches<float> >(mHealthChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, float, ObjectMatchesName<float> >(mHealthChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, float, ObjectMatchesTeam<float> >(mHealthChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, float, ObjectMatchesClass<float> >(mHealthChange, DummyLuaCallback);

    mShieldChange.Init();
    RegisterUnregisterLuaCallback(mShieldChange, DummyLuaCallback);
    RegisterRegisterLuaCallback(mShieldChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, float, ObjectMatches<float> >(mShieldChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, float, ObjectMatchesName<float> >(mShieldChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, float, ObjectMatchesTeam<float> >(mShieldChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<GameObject, float, ObjectMatchesClass<float> >(mShieldChange, DummyLuaCallback);
}

template int UnregisterLuaCallback<GameObject, char>(lua_State*);
template int UnregisterLuaCallback<GameObject, int>(lua_State*);
template int UnregisterLuaCallback<GameObject, float>(lua_State*);
template int RegisterLuaCallback<GameObject, int>(lua_State*);
template int RegisterLuaCallback<GameObject, float>(lua_State*);
template int RegisterLuaCallback<GameObject, int, ObjectMatches<int> >(lua_State*);
template int RegisterLuaCallback<GameObject, int, ObjectMatchesName<int> >(lua_State*);
template int RegisterLuaCallback<GameObject, int, ObjectMatchesTeam<int> >(lua_State*);
template int RegisterLuaCallback<GameObject, int, ObjectMatchesClass<int> >(lua_State*);
template int RegisterLuaCallback<GameObject, float, ObjectMatches<float> >(lua_State*);
template int RegisterLuaCallback<GameObject, float, ObjectMatchesName<float> >(lua_State*);
template int RegisterLuaCallback<GameObject, float, ObjectMatchesTeam<float> >(lua_State*);
template int RegisterLuaCallback<GameObject, float, ObjectMatchesClass<float> >(lua_State*);
template int RegisterLuaCallback<GameObject, char>(lua_State*);
template int RegisterLuaCallback<GameObject, char, ObjectMatches<char> >(lua_State*);
template int RegisterLuaCallback<GameObject, char, ObjectMatchesName<char> >(lua_State*);
template int RegisterLuaCallback<GameObject, char, ObjectMatchesTeam<char> >(lua_State*);
template int RegisterLuaCallback<GameObject, char, ObjectMatchesClass<char> >(lua_State*);
template void Event<GameObject, char>::Unregister(Callback&);
template void Event<GameObject, int>::Unregister(Callback&);
template void Event<GameObject, float>::Unregister(Callback&);
template Event<GameObject, char>::Filter<ObjectMatches<char> >*
Event<GameObject, char>::GetFilter(ObjectMatches<char>&, Callback*);
template Event<GameObject, char>::Filter<ObjectMatchesName<char> >*
Event<GameObject, char>::GetFilter(ObjectMatchesName<char>&, Callback*);
template Event<GameObject, char>::Filter<ObjectMatchesTeam<char> >*
Event<GameObject, char>::GetFilter(ObjectMatchesTeam<char>&, Callback*);
template Event<GameObject, char>::Filter<ObjectMatchesClass<char> >*
Event<GameObject, char>::GetFilter(ObjectMatchesClass<char>&, Callback*);
template Event<GameObject, int>::Filter<ObjectMatches<int> >*
Event<GameObject, int>::GetFilter(ObjectMatches<int>&, Callback*);
template Event<GameObject, int>::Filter<ObjectMatchesName<int> >*
Event<GameObject, int>::GetFilter(ObjectMatchesName<int>&, Callback*);
template Event<GameObject, int>::Filter<ObjectMatchesTeam<int> >*
Event<GameObject, int>::GetFilter(ObjectMatchesTeam<int>&, Callback*);
template Event<GameObject, int>::Filter<ObjectMatchesClass<int> >*
Event<GameObject, int>::GetFilter(ObjectMatchesClass<int>&, Callback*);
template Event<GameObject, float>::Filter<ObjectMatches<float> >*
Event<GameObject, float>::GetFilter(ObjectMatches<float>&, Callback*);
template Event<GameObject, float>::Filter<ObjectMatchesName<float> >*
Event<GameObject, float>::GetFilter(ObjectMatchesName<float>&, Callback*);
template Event<GameObject, float>::Filter<ObjectMatchesTeam<float> >*
Event<GameObject, float>::GetFilter(ObjectMatchesTeam<float>&, Callback*);
template Event<GameObject, float>::Filter<ObjectMatchesClass<float> >*
Event<GameObject, float>::GetFilter(ObjectMatchesClass<float>&, Callback*);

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

namespace EventManager
{

}

namespace EventManager
{

}

namespace EventManager
{

template bool Event<GameObject, char>::Callback::operator()(GameObject&, char&);
}

namespace EventManager
{

template bool Event<GameObject, float>::Callback::operator()(GameObject&, float&);
}

namespace EventManager
{
namespace ObjectEvent
{

Event<GameObject, char> mCreate("ObjectCreate");

Event<GameObject, char> mInit("ObjectInit");

Event<GameObject, DamageOwner> mDamage("ObjectDamage");

Event<GameObject, DamageOwner> mRepair("ObjectRepair");

Event<GameObject, DamageOwner> mHack("ObjectHack");

Event<GameObject, DamageOwner> mKill("ObjectKill");

Event<GameObject, DamageOwner> mHeadshot("ObjectHeadshot");

Event<GameObject, char> mRespawn("ObjectRespawn");

Event<GameObject, char> mDelete("ObjectDelete");

Event<GameObject, int> mTeamChange("TeamChange");

Event<GameObject, float> mHealthChange("HealthChange");

Event<GameObject, float> mShieldChange("ShieldChange");

}
}
