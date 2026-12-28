#include "EventManager_CommandPost.h"
#include "LuaHelper.h"
#include "LuaFL/include/lauxlib.h"
#include "EventManager_LuaUser.h"
#include "NetGame.h"

#include "EventManager_Flag.h"
#include "Controllable.h"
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
#include "EventManager_Object.h"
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
namespace CommandPostEvent
{
extern Event<CommandPost, unsigned __int64> mBeginNeutralize;
extern Event<CommandPost, unsigned __int64> mAbortNeutralize;
extern Event<CommandPost, unsigned __int64> mFinishNeutralize;
extern Event<CommandPost, unsigned __int64> mBeginCapture;
extern Event<CommandPost, unsigned __int64> mAbortCapture;
extern Event<CommandPost, unsigned __int64> mFinishCapture;
extern Event<CommandPost, DamageOwner> mKill;
extern Event<CommandPost, char> mRespawn;
void Cleanup();
}
}

namespace EventManager
{
namespace CommandPostEvent
{
extern Event<CommandPost, unsigned __int64> mBeginNeutralize;
}
}
namespace EventManager
{
namespace CommandPostEvent
{
extern Event<CommandPost, unsigned __int64> mAbortNeutralize;
}
}
namespace EventManager
{
namespace CommandPostEvent
{
extern Event<CommandPost, unsigned __int64> mFinishNeutralize;
}
}
namespace EventManager
{
namespace CommandPostEvent
{
extern Event<CommandPost, unsigned __int64> mBeginCapture;
}
}
namespace EventManager
{
namespace CommandPostEvent
{
extern Event<CommandPost, unsigned __int64> mAbortCapture;
}
}
namespace EventManager
{
namespace CommandPostEvent
{
extern Event<CommandPost, unsigned __int64> mFinishCapture;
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

template <>
bool LuaPushItem<CommandPost>(CommandPost& post)
{
    if (!post.mName)
    {
        return false;
    }
    lua_pushstring(LuaHelper::mState, post.mName);
    return true;
}

template <>
bool LuaPushItem<unsigned __int64>(unsigned __int64& mask)
{
    lua_newtable(LuaHelper::mState);
    int iCount = 0;
    for (int i = 0; i < 64; ++i)
    {
        if (mask & ((unsigned __int64)1 << i))
        {
            lua_pushnumber(LuaHelper::mState, (lua_Number)++iCount);
            lua_pushnumber(LuaHelper::mState, (lua_Number)i);
            lua_rawset(LuaHelper::mState, -3);
        }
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

template class LuaCallback<CommandPost, unsigned __int64>;
template class LuaCallback<CommandPost, DamageOwner>;
template class LuaCallback<CommandPost, char>;
template bool Event<CommandPost, unsigned __int64>::Callback::operator()(CommandPost&, unsigned __int64&);
template bool Event<CommandPost, DamageOwner>::Callback::operator()(CommandPost&, DamageOwner&);
template class Event<CommandPost, unsigned __int64>::Filter<PostMatchesName<unsigned __int64> >;
template class Event<CommandPost, unsigned __int64>::Filter<PostMatchesTeam<unsigned __int64> >;
template class Event<CommandPost, DamageOwner>::Filter<PostMatchesName<DamageOwner> >;
template class Event<CommandPost, DamageOwner>::Filter<PostMatchesTeam<DamageOwner> >;
template class Event<CommandPost, char>::Filter<PostMatchesName<char> >;
template class Event<CommandPost, char>::Filter<PostMatchesTeam<char> >;
template int RegisterLuaCallback<CommandPost, unsigned __int64>(lua_State*);
template int RegisterLuaCallback<CommandPost, DamageOwner>(lua_State*);
template int RegisterLuaCallback<CommandPost, char>(lua_State*);

}

namespace EventManager
{

template <>
bool LuaPushItem<char>(char&)
{
    return true;
}
}

namespace EventManager
{

void CommandPostEvent::Cleanup()
{
    mBeginNeutralize.Cleanup();
    mAbortNeutralize.Cleanup();
    mFinishNeutralize.Cleanup();
    mBeginCapture.Cleanup();
    mAbortCapture.Cleanup();
    mFinishCapture.Cleanup();
    mKill.Cleanup();
    mRespawn.Cleanup();
}
}

namespace EventManager
{

template Event<CommandPost, unsigned __int64>::Callback::~Callback();
}

namespace EventManager
{

template Event<CommandPost, DamageOwner>::Callback::~Callback();
}

namespace EventManager
{

template Event<CommandPost, char>::Callback::~Callback();
}

namespace EventManager
{

int DummyLuaCallback(lua_State* L);
namespace CommandPostEvent
{
void Init();
}

template <>
PostMatchesName<unsigned __int64> LuaGetItem<PostMatchesName<unsigned __int64> >(int)
{
    return PostMatchesName<unsigned __int64>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
PostMatchesName<DamageOwner> LuaGetItem<PostMatchesName<DamageOwner> >(int)
{
    return PostMatchesName<DamageOwner>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
PostMatchesName<char> LuaGetItem<PostMatchesName<char> >(int)
{
    return PostMatchesName<char>(luaL_checklstring(LuaHelper::mState, 2, 0));
}

template <>
PostMatchesTeam<unsigned __int64> LuaGetItem<PostMatchesTeam<unsigned __int64> >(int)
{
    return PostMatchesTeam<unsigned __int64>((int)luaL_checknumber(LuaHelper::mState, 2));
}

template <>
PostMatchesTeam<DamageOwner> LuaGetItem<PostMatchesTeam<DamageOwner> >(int)
{
    return PostMatchesTeam<DamageOwner>((int)luaL_checknumber(LuaHelper::mState, 2));
}

template <>
PostMatchesTeam<char> LuaGetItem<PostMatchesTeam<char> >(int)
{
    return PostMatchesTeam<char>((int)luaL_checknumber(LuaHelper::mState, 2));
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

void CommandPostEvent::Init()
{
    mBeginNeutralize.Init();
    RegisterUnregisterLuaCallback(mBeginNeutralize, DummyLuaCallback);
    RegisterRegisterLuaCallback(mBeginNeutralize, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesName<unsigned __int64> >(mBeginNeutralize, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesTeam<unsigned __int64> >(mBeginNeutralize, DummyLuaCallback);

    mAbortNeutralize.Init();
    RegisterUnregisterLuaCallback(mAbortNeutralize, DummyLuaCallback);
    RegisterRegisterLuaCallback(mAbortNeutralize, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesName<unsigned __int64> >(mAbortNeutralize, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesTeam<unsigned __int64> >(mAbortNeutralize, DummyLuaCallback);

    mFinishNeutralize.Init();
    RegisterUnregisterLuaCallback(mFinishNeutralize, DummyLuaCallback);
    RegisterRegisterLuaCallback(mFinishNeutralize, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesName<unsigned __int64> >(mFinishNeutralize, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesTeam<unsigned __int64> >(mFinishNeutralize, DummyLuaCallback);

    mBeginCapture.Init();
    RegisterUnregisterLuaCallback(mBeginCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback(mBeginCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesName<unsigned __int64> >(mBeginCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesTeam<unsigned __int64> >(mBeginCapture, DummyLuaCallback);

    mAbortCapture.Init();
    RegisterUnregisterLuaCallback(mAbortCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback(mAbortCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesName<unsigned __int64> >(mAbortCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesTeam<unsigned __int64> >(mAbortCapture, DummyLuaCallback);

    mFinishCapture.Init();
    RegisterUnregisterLuaCallback(mFinishCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback(mFinishCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesName<unsigned __int64> >(mFinishCapture, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesTeam<unsigned __int64> >(mFinishCapture, DummyLuaCallback);

    mKill.Init();
    RegisterUnregisterLuaCallback(mKill, DummyLuaCallback);
    RegisterRegisterLuaCallback(mKill, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, DamageOwner, PostMatchesName<DamageOwner> >(mKill, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, DamageOwner, PostMatchesTeam<DamageOwner> >(mKill, DummyLuaCallback);

    mRespawn.Init();
    RegisterUnregisterLuaCallback(mRespawn, DummyLuaCallback);
    RegisterRegisterLuaCallback(mRespawn, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, char, PostMatchesName<char> >(mRespawn, DummyLuaCallback);
    RegisterRegisterLuaCallback<CommandPost, char, PostMatchesTeam<char> >(mRespawn, DummyLuaCallback);
}

template int UnregisterLuaCallback<CommandPost, unsigned __int64>(lua_State*);
template int UnregisterLuaCallback<CommandPost, char>(lua_State*);
template int RegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesName<unsigned __int64> >(lua_State*);
template int RegisterLuaCallback<CommandPost, unsigned __int64, PostMatchesTeam<unsigned __int64> >(lua_State*);
template int RegisterLuaCallback<CommandPost, char, PostMatchesName<char> >(lua_State*);
template int RegisterLuaCallback<CommandPost, char, PostMatchesTeam<char> >(lua_State*);
template void Event<CommandPost, unsigned __int64>::Unregister(Callback&);
template void Event<CommandPost, char>::Unregister(Callback&);
template Event<CommandPost, unsigned __int64>::Filter<PostMatchesName<unsigned __int64> >*
Event<CommandPost, unsigned __int64>::GetFilter(PostMatchesName<unsigned __int64>&, Callback*);
template Event<CommandPost, unsigned __int64>::Filter<PostMatchesTeam<unsigned __int64> >*
Event<CommandPost, unsigned __int64>::GetFilter(PostMatchesTeam<unsigned __int64>&, Callback*);
template Event<CommandPost, char>::Filter<PostMatchesName<char> >*
Event<CommandPost, char>::GetFilter(PostMatchesName<char>&, Callback*);
template Event<CommandPost, char>::Filter<PostMatchesTeam<char> >*
Event<CommandPost, char>::GetFilter(PostMatchesTeam<char>&, Callback*);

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

template bool Event<CommandPost, char>::Callback::operator()(CommandPost&, char&);
}

namespace EventManager
{
namespace CommandPostEvent
{

Event<CommandPost, unsigned __int64> mBeginNeutralize("BeginNeutralize");

Event<CommandPost, unsigned __int64> mAbortNeutralize("AbortNeutralize");

Event<CommandPost, unsigned __int64> mFinishNeutralize("FinishNeutralize");

Event<CommandPost, unsigned __int64> mBeginCapture("BeginCapture");

Event<CommandPost, unsigned __int64> mAbortCapture("AbortCapture");

Event<CommandPost, unsigned __int64> mFinishCapture("FinishCapture");

Event<CommandPost, DamageOwner> mKill("CommandPostKill");

Event<CommandPost, char> mRespawn("CommandPostRespawn");

}
}
