#include "EventManager_Team.h"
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
#include "EventManager_Object.h"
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
namespace TeamEvent
{
extern Event<Team, int> mTicketCountChange;
extern Event<Team, float> mTicketBleedChange;
extern Event<Team, int> mPointsChange;
void Cleanup();
}
}

namespace EventManager
{
namespace TeamEvent
{
extern Event<Team, int> mTicketCountChange;
}
}
namespace EventManager
{
namespace TeamEvent
{
extern Event<Team, float> mTicketBleedChange;
}
}
namespace EventManager
{
namespace TeamEvent
{
extern Event<Team, int> mPointsChange;
}
}

namespace EventManager
{

template <>
bool LuaPushItem<Team>(Team& team)
{
    lua_pushnumber(LuaHelper::mState, (lua_Number)team.GetNumber());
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

template class LuaCallback<Team, int>;
template class LuaCallback<Team, float>;
template class Event<Team, int>::Filter<TeamMatches<int> >;
template class Event<Team, float>::Filter<TeamMatches<float> >;
template bool Event<Team, float>::Callback::operator()(Team&, float&);
template int RegisterLuaCallback<Team, int>(lua_State*);

}

namespace EventManager
{

void TeamEvent::Cleanup()
{
    mTicketCountChange.Cleanup();
    mTicketBleedChange.Cleanup();
    mPointsChange.Cleanup();
}
}

namespace EventManager
{

template Event<Team, int>::Callback::~Callback();
}

namespace EventManager
{

template Event<Team, float>::Callback::~Callback();
}

namespace EventManager
{

int DummyLuaCallback(lua_State* L);
namespace TeamEvent
{
void Init();
}

template <>
TeamMatches<int> LuaGetItem<TeamMatches<int> >(int)
{
    return TeamMatches<int>((int)luaL_checknumber(LuaHelper::mState, 2));
}

template <>
TeamMatches<float> LuaGetItem<TeamMatches<float> >(int)
{
    return TeamMatches<float>((int)luaL_checknumber(LuaHelper::mState, 2));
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

void TeamEvent::Init()
{
    mTicketCountChange.Init();
    RegisterUnregisterLuaCallback(mTicketCountChange, DummyLuaCallback);
    RegisterRegisterLuaCallback(mTicketCountChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<Team, int, TeamMatches<int> >(mTicketCountChange, DummyLuaCallback);

    mTicketBleedChange.Init();
    RegisterUnregisterLuaCallback(mTicketBleedChange, DummyLuaCallback);
    RegisterRegisterLuaCallback(mTicketBleedChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<Team, float, TeamMatches<float> >(mTicketBleedChange, DummyLuaCallback);

    mPointsChange.Init();
    RegisterUnregisterLuaCallback(mPointsChange, DummyLuaCallback);
    RegisterRegisterLuaCallback(mPointsChange, DummyLuaCallback);
    RegisterRegisterLuaCallback<Team, int, TeamMatches<int> >(mPointsChange, DummyLuaCallback);
}

template int UnregisterLuaCallback<Team, int>(lua_State*);
template int RegisterLuaCallback<Team, float>(lua_State*);
template int RegisterLuaCallback<Team, int, TeamMatches<int> >(lua_State*);
template int UnregisterLuaCallback<Team, float>(lua_State*);
template int RegisterLuaCallback<Team, float, TeamMatches<float> >(lua_State*);
template void Event<Team, int>::Unregister(Callback&);
template void Event<Team, float>::Unregister(Callback&);
template Event<Team, int>::Filter<TeamMatches<int> >*
Event<Team, int>::GetFilter(TeamMatches<int>&, Callback*);
template Event<Team, float>::Filter<TeamMatches<float> >*
Event<Team, float>::GetFilter(TeamMatches<float>&, Callback*);

}

namespace EventManager
{

template bool Event<Team, int>::Callback::operator()(Team&, int&);
}

namespace EventManager
{

}

namespace EventManager
{

}

namespace EventManager
{
namespace TeamEvent
{

Event<Team, int> mTicketCountChange("TicketCountChange");

Event<Team, float> mTicketBleedChange("TicketBleedChange");

Event<Team, int> mPointsChange("TeamPointsChange");

}
}
