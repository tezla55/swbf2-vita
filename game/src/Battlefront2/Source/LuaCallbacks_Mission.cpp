#include "PebbleFL/Common/PblMath.h"
#include "AmmoCounter.h"
#include <d3dx9math.h>
#include "LuaCallbacks_Mission.h"
#include "LuaHelper.h"
#include "EnergyBar.h"

#include <stdlib.h>
#include <string.h>

#include "LuaFL/include/lauxlib.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include "AIUtil.h"
#include "AIDifficulty.h"
#include "BonusManager.h"
#include "CameraManager.h"
#include "CollisionManager.h"
#include "ChaseCamera.h"
#include "Character.h"
#include "Controllable.h"
#include "Damageable.h"
#include "FirstPerson.h"
#include "FLEffect.h"
#include "GameLoop.h"
#include "GameCamera.h"
#include "GameMemory.h"
#include "GameState.h"
#include "HeroMessageDisplay.h"
#include "LoadUtil.h"
#include "LuaCallbacks_Options.h"
#include "LuaScript.h"
#include "MapCamera.h"
#include "MissionPlayList.h"
#include "NetGame.h"
#include "PlayerProfile.h"
#include "PlayerStats.h"
#include "SoldierAnimatorLowRes.h"
#include "SpawnManager.h"
#include "SpaceAssault.h"
#include "Team.h"
#include "TriggerRegionManager.h"
#include "WeaponCannonInstance.h"
#include "Weapon.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "CombatUtil.h"
#include "AIGoalManager.h"
#include "CommandPost.h"
#include "ConnectivityGraph.h"
#include "PathFinder.h"
#include "AIGoal.h"
#include "Entity.h"
#include "EntityGeometry.h"
#include "EntitySoldier.h"
#include "EntityWalker.h"
#include "EntityHover.h"
#include "EntityFlyer.h"
#include "GameModel.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Graphics/RedPose.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"
#include "RedEngineFL/Application/RedPath.h"
#include "EntityCarrier.h"
#include "Asteroid.h"
#include "EndDisplay.h"
#include "FlagItem.h"
#include "FishEffect.h"
#include "BirdEffect.h"
#include "GameObject.h"
#include "MissionTimer.h"
#include "Timer.h"
#include "HUDGameEvents.h"
#include "HUDElementMap.h"
#include "ProceduralAnimation.h"
#include "VisionManager.h"
#include "TargetManager.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Application/pc/pcRedDebug.h"
#include "HUDEvent.h"
#include "StringDB.h"
#include "PebbleFL/Common/PblRegion.h"
#include "EntityPath.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "PebbleFL/Common/PblRandom.h"
#include "PebbleFL/Common/PblHermite.h"
#include <math.h>
namespace PopupText
{
    void __fastcall ShowPopup(int iType, unsigned int uTextId);
}

extern float sNotifyRadius;
extern int WORLD_EXTENTS;
namespace ParticleSystem
{
    void SetMaxDistanceBias(float fBias);
}

namespace PopupText
{
    extern int gNumHints; extern unsigned int gHints[64];
}

namespace PopupText
{

static void AddHint(unsigned int uHint)
{
    if (PopupText::gNumHints < 64)
    {
        PopupText::gHints[PopupText::gNumHints++] = uHint;
    }
}
}

namespace VehicleManager
{

static void SetNotifyRadius(float fRadius)
{
    sNotifyRadius = fRadius;
}
}

void* GetRegion(lua_State* L, int iIndex)
{
    if (lua_type(LuaHelper::mState, iIndex) == LUA_TLIGHTUSERDATA)
    {
        return (void*)lua_topointer(LuaHelper::mState, iIndex);
    }
    return PblRegion::Find(PblHash(luaL_checklstring(LuaHelper::mState, iIndex, 0)));
}

void EndDisplay::SetEndMovie(const char* pcFirst, const char* pcSecond)
{
    strlcpy(mMovieFileName, pcFirst, sizeof(mMovieFileName));
    strlcpy(mMovieIdName, pcSecond, sizeof(mMovieIdName));
}

void HUD::ElementMap::SetNorth(float fNorth, bool bFlipNorth)
{
    HUD::ElementMap::sNorth = fNorth;
    HUD::ElementMap::sFlipNorth = bFlipNorth;
}

HUD::ElementMap* HUD::ElementMap::FindByIndex(int iIndex)
{
    int i = 0;
    for (PblListSingle::Node* pNode = HUD::ElementMap::sMapList.mHead.mNext;
         pNode != &HUD::ElementMap::sMapList.mHead; pNode = pNode->mNext, ++i)
    {
        HUD::ElementMap* pMap = (HUD::ElementMap*)pNode->GetObjectA(&HUD::ElementMap::sMapList,
                                                                     offsetof(HUD::ElementMap, mMapNode));
        if (i == iIndex)
        {
            return pMap;
        }
    }
    return 0;
}

void CollisionManager::SetMaxCollisionDistance(float fDistance)
{
    if (CollisionManager::sInstance)
    {
        CollisionManager::sInstance->mMaxCollisionDistanceSq = fDistance * fDistance;
    }
}

const char* Timer::GetName()
{
    return StringDB::Find(mId);
}

unsigned int Hash16(unsigned short const* pusString);

extern bool netHeroesEnabled;
extern int netHeroRuleRespawn;
extern int netHeroRuleRespawnVal;
extern bool netHeroUnlocked[3];
extern bool netHeroFirstUnlocked[3];
namespace PblBuildType
{
    extern bool gDemoBuild;
}
extern int netHeroRuleTeam;
extern int netHeroRuleUnlock;
extern int netHeroRulePlayer;
namespace PblBuildType
{
    extern bool gDemoHost;
}
namespace PblBuildType
{
    extern bool gDemoNoInputRebind;
}
namespace PblBuildType
{
    extern bool gFinalBuild;
}
extern bool gMapDisplayAll;
extern bool sMissionActive;

namespace AIDebug
{
    bool OnlyOneAI();
}

inline void CameraManager::SetChaseCameraPosition(const PblVector3& vPos, int iCam)
{
    mChaseCamera[iCam]->SetPosition(vPos);
}

namespace PathFinder
{
    Obstacle* FindBarrierByName(unsigned int uName);
}

static void* sTempHeapBlock;

namespace Lua_Callbacks
{

    int gTeamSetReinforcementMult;
}

namespace Lua_Callbacks
{

static const CallbackEntryT sMissionCallbacks[220] =
{
    { "FindEntityClass", FindEntityClass },
    { "SetPS2ModelMemory", SetPS2ModelMemory },
    { "SetWorldExtents", SetWorldExtents },
    { "StealArtistHeap", StealArtistHeap },
    { "ReadDataFile", ReadDataFile },
    { "ReadDataFileInGame", ReadDataFileInGame },
    { "SetupTempHeap", SetupTempHeap },
    { "ClearTempHeap", ClearTempHeap },
    { "AddCameraShot", AddCameraShot },
    { "SetCameraRotation", SetCameraRotation },
    { "SetCameraPosition", SetCameraPosition },
    { "MoveCameraToEntity", MoveCameraToEntity },
    { "GetMapCameraPosition", GetMapCameraPosition },
    { "SetMapCameraPosition", SetMapCameraPosition },
    { "SetMapCameraOffset", SetMapCameraOffset },
    { "SetMapCameraPitch", SetMapCameraPitch },
    { "SetMapCameraZoom", SetMapCameraZoom },
    { "GetMapCameraZoom", GetMapCameraZoom },
    { "SnapMapCamera", SnapMapCamera },
    { "SetState", SetState },
    { "SetHistorical", SetHistorical },
    { "SetTeamName", SetTeamName },
    { "SetTeamAggressiveness", SetTeamAggressiveness },
    { "SetMinFlyHeight", SetMinFlyHeight },
    { "SetMaxFlyHeight", SetMaxFlyHeight },
    { "SetMinPlayerFlyHeight", SetMinPlayerFlyHeight },
    { "SetMaxPlayerFlyHeight", SetMaxPlayerFlyHeight },
    { "SetUberMode", SetUberMode },
    { "SetAllowBlindJetJumps", SetAllowBlindJetJumps },
    { "SetStationaryWaitTime", SetStationaryWaitTime },
    { "SetTeamIcon", SetTeamIcon },
    { "SetTeamAsEnemy", SetTeamAsEnemy },
    { "SetTeamAsNeutral", SetTeamAsNeutral },
    { "SetTeamAsFriend", SetTeamAsFriend },
    { "SetUnitCount", SetUnitCount },
    { "GetUnitCount", GetUnitCount },
    { "SetReinforcementCount", SetReinforcementCount },
    { "GetReinforcementCount", GetReinforcementCount },
    { "AddReinforcements", AddReinforcements },
    { "SetTeamPoints", SetTeamPoints },
    { "GetTeamPoints", GetTeamPoints },
    { "AddTeamPoints", AddTeamPoints },
    { "AddFlagCapturePoints", AddFlagCapturePoints },
    { "AddAssaultDestroyPoints", AddAssaultDestroyPoints },
    { "AddSpaceAssaultDestroyPoints", AddSpaceAssaultDestroyPoints },
    { "GetTeamFactionId", GetTeamFactionId },
    { "AddUnitClass", AddUnitClass },
    { "SetHeroClass", SetHeroClass },
    { "EnableSPHeroRules", EnableSPHeroRules },
    { "SetHeroUnlockRule", SetHeroUnlockRule },
    { "SetHeroTeamRule", SetHeroTeamRule },
    { "SetHeroPlayerRule", SetHeroPlayerRule },
    { "SetHeroRespawnRule", SetHeroRespawnRule },
    { "EnableSPScriptedHeroes", EnableSPScriptedHeroes },
    { "UnlockHeroForTeam", UnlockHeroForTeam },
    { "AcceptHero", AcceptHero },
    { "ShowAllUnitsOnMinimap", ShowAllUnitsOnMinimap },
    { "ShowTeamPoints", ShowTeamPoints },
    { "ActivateBonus", ActivateBonus },
    { "SetBleedRate", SetBleedRate },
    { "GetBleedRate", GetBleedRate },
    { "SetCarrierClass", SetCarrierClass },
    { "SetSpawnDelay", SetSpawnDelay },
    { "SetSpawnDelayTeam", SetSpawnDelayTeam },
    { "SetUrbanEnvironment", SetDenseEnvironment },
    { "SetDenseEnvironment", SetDenseEnvironment },
    { "SetAttackerSnipeRange", SetAttackerSnipeRange },
    { "SetDefenderSnipeRange", SetDefenderSnipeRange },
    { "SetStayInTurrets", SetStayInTurrets },
    { "SetMemoryPoolSize", SetMemoryPoolSize },
    { "SetNumBirdTypes", SetNumBirdTypes },
    { "SetBirdType", SetBirdType },
    { "SetBirdFlockMinHeight", SetBirdFlockMinHeight },
    { "SetNumFishTypes", SetNumFishTypes },
    { "SetFishType", SetFishType },
    { "FillAsteroidRegion", FillAsteroidRegion },
    { "FillAsteroidPath", FillAsteroidPath },
    { "AddDeathRegion", AddDeathRegion },
    { "AddLandingRegion", AddLandingRegion },
    { "RemoveRegion", RemoveRegion },
    { "ClearWalkers", ClearWalkers },
    { "AddWalkerType", AddWalkerType },
    { "SetAIVehicleNotifyRadius", SetAIVehicleNotifyRadius },
    { "SetAIViewMultiplier", SetAIViewMultiplier },
    { "AISnipeSuitabilityDist", AISnipeSuitabilityDist },
    { "SetGroundFlyerMap", SetGroundFlyerMap },
    { "EnableAIAutoBalance", EnableAIAutoBalance },
    { "DisableAIAutoBalance", DisableAIAutoBalance },
    { "SetAIDifficulty", SetAIDifficulty },
    { "AddMissionObjective", AddMissionObjective },
    { "ActivateObjective", ActivateObjective },
    { "CompleteObjective", CompleteObjective },
    { "AddMissionHint", AddMissionHint },
    { "SetFlagGameplayType", SetFlagGameplayType },
    { "SpaceAssaultEnable", SpaceAssaultEnable },
    { "SpaceAssaultAddCriticalSystem", SpaceAssaultAddCriticalSystem },
    { "SpaceAssaultLinkCriticalSystems", SpaceAssaultLinkCriticalSystems },
    { "SpaceAssaultSetupTeamNumbers", SpaceAssaultSetupTeamNumbers },
    { "SpaceAssaultSetupBitmaps", SpaceAssaultSetupBitmaps },
    { "SpaceAssaultGetScoreLimit", SpaceAssaultGetScoreLimit },
    { "IsCampaign", IsCampaign },
    { "GetWorldFilename", GetWorldFilename },
    { "ShowMessageText", ShowMessageText },
    { "ShowPopup", ShowPopup },
    { "ShowObjectiveTextPopup", ShowObjectiveTextPopup },
    { "ShowTimer", ShowTimer },
    { "ShowSelectionTextPopup", ShowSelectionTextPopup },
    { "BroadcastVoiceOver", BroadcastVoiceOver },
    { "ScriptCB_PlayerSuicide", ScriptCB_PlayerSuicide },
    { "SetMaxCollisionDistance", SetMaxCollisionDistance },
    { "SetParticleLODBias", SetParticleLODBias },
    { "MapAddRegionMarker", MapAddRegionMarker },
    { "MapRemoveRegionMarker", MapRemoveRegionMarker },
    { "MapAddEntityMarker", MapAddEntityMarker },
    { "MapRemoveEntityMarker", MapRemoveEntityMarker },
    { "MapAddClassMarker", MapAddClassMarker },
    { "MapRemoveClassMarker", MapRemoveClassMarker },
    { "MapHideCommandPosts", MapHideCommandPosts },
    { "EnableBuildingLockOn", EnableBuildingLockOn },
    { "FindTimer", FindTimer },
    { "CreateTimer", CreateTimer },
    { "DestroyTimer", DestroyTimer },
    { "StartTimer", StartTimer },
    { "StopTimer", StopTimer },
    { "SetTimerValue", SetTimerValue },
    { "GetTimerValue", GetTimerValue },
    { "SetTimerRate", SetTimerRate },
    { "GetTimerRate", GetTimerRate },
    { "GetTimerName", GetTimerName },
    { "SetDefeatTimer", SetDefeatTimer },
    { "SetMissionTimer", SetMissionTimer },
    { "SetVictoryTimer", SetVictoryTimer },
    { "GetObjectPtr", GetObjectPtr },
    { "ActivateObject", ActivateObject },
    { "DeactivateObject", DeactivateObject },
    { "SetObjectTeam", SetObjectTeam },
    { "GetObjectTeam", GetObjectTeam },
    { "IsObjectAlive", IsObjectAlive },
    { "GetObjectHealth", GetObjectHealth },
    { "GetObjectShield", GetObjectShield },
    { "GetObjectLastHitWeaponClass", GetObjectLastHitWeaponClass },
    { "KillObject", KillObject },
    { "RespawnObject", RespawnObject },
    { "GetEntityPtr", GetEntityPtr },
    { "GetEntityName", GetEntityName },
    { "GetEntityClass", GetEntityClass },
    { "GetEntityClassName", GetEntityClassName },
    { "SetEntityMatrix", SetEntityMatrix },
    { "GetEntityMatrix", GetEntityMatrix },
    { "SetProperty", SetProperty },
    { "CreateEntity", CreateEntity },
    { "DeleteEntity", DeleteEntity },
    { "GetEntityClassPtr", GetEntityClassPtr },
    { "SetClassProperty", SetClassProperty },
    { "EntityFlyerTakeOff", EntityFlyerTakeOff },
    { "EntityFlyerLand", EntityFlyerLand },
    { "EntityFlyerInitAsFlying", EntityFlyerInitAsFlying },
    { "EntityFlyerInitAsLanded", EntityFlyerInitAsLanded },
    { "EnterVehicle", EnterVehicle },
    { "ExitVehicle", ExitVehicle },
    { "EnableFlyerPath", EnableFlyerPath },
    { "GetPathPoint", GetPathPoint },
    { "GetNumTeamMembersAlive", GetNumTeamMembersAlive },
    { "CreateMatrix", CreateMatrix },
    { "GetWorldPosition", GetWorldPosition },
    { "GetScreenPosition", GetScreenPosition },
    { "PlayAnimation", PlayAnimation },
    { "PauseAnimation", PauseAnimation },
    { "RewindAnimation", RewindAnimation },
    { "PlayAnimationFromTo", PlayAnimationFromTo },
    { "SetAnimationStartPoint", SetAnimationStartPoint },
    { "GetTeamSize", GetTeamSize },
    { "GetTeamClassCount", GetTeamClassCount },
    { "GetTeamMember", GetTeamMember },
    { "GetCharacterTeam", GetCharacterTeam },
    { "SelectCharacterTeam", SelectCharacterTeam },
    { "IsCharacterHuman", IsCharacterHuman },
    { "BatchChangeTeams", BatchChangeTeams },
    { "AllowAISpawn", AllowAISpawn },
    { "GetCharacterClass", GetCharacterClass },
    { "SelectCharacterClass", SelectCharacterClass },
    { "SpawnCharacter", SpawnCharacter },
    { "GetCharacterUnit", GetCharacterUnit },
    { "GetCharacterVehicle", GetCharacterVehicle },
    { "GetCharacterRemote", GetCharacterRemote },
    { "GetCharacterControllable", GetCharacterControllable },
    { "GetCommandPostCaptureRegion", GetCommandPostCaptureRegion },
    { "GetCommandPostBleedValue", GetCommandPostBleedValue },
    { "GetCommandPostTeam", GetCommandPostTeam },
    { "MissionVictory", MissionVictory },
    { "MissionDefeat", MissionDefeat },
    { "SetMissionEndMovie", SetMissionEndMovie },
    { "ClearAIGoals", ClearAIGoals },
    { "DeleteAIGoal", DeleteAIGoal },
    { "AddAIGoal", AddAIGoal },
    { "TogglePlanningGraphArcs", TogglePlanningGraphArcs },
    { "BlockPlanningGraphArcs", BlockPlanningGraphArcs },
    { "UnblockPlanningGraphArcs", UnblockPlanningGraphArcs },
    { "ToggleBarriers", ToggleBarriers },
    { "EnableBarriers", EnableBarriers },
    { "DisableBarriers", DisableBarriers },
    { "ForceAIOutOfVehicles", ForceAIOutOfVehicles },
    { "AICanCaptureCP", AICanCaptureCP },
    { "SetAIDamageThreshold", SetAIDamageThreshold },
    { "TranslateAICommand", TranslateAICommand },
    { "AddShieldStrength", AddShieldStrength },
    { "SetMapNorthAngle", SetMapNorthAngle },
    { "ForceHumansOntoTeam1", ForceHumansOntoTeam1 },
    { "CanCharacterInteractWithFlag", CanCharacterInteractWithFlag },
    { "GetFlagCarrier", GetFlagCarrier },
    { "Print3D", Print3D },
    { "DisableSmallMapMiniMap", DisableSmallMapMiniMap },
    { "CreateEffect", CreateEffect },
    { "RemoveEffect", RemoveEffect },
    { "AttachEffectToObject", AttachEffectToObject },
    { "AttachEffectToMatrix", AttachEffectToMatrix },
    { "GetEffectMatrix", GetEffectMatrix },
    { "SetEffectMatrix", SetEffectMatrix },
    { "IsEffectActive", IsEffectActive },
    { "SetEffectActive", SetEffectActive },
};

int SetPS2ModelMemory(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 1 && lua_isnumber(LuaHelper::mState, 1))
    {
        LuaHelper::GetInt(1);
    }
    return 0;
}

}

unsigned int RedGetHeapSize(int heap);

void RedMoveHeapEnd(int heap, int iDelta);
extern "C" HeapObj* heapobj;

namespace ObjectiveManager
{
    void AddObjective(unsigned int uName, unsigned int uText, int iTeam);
}
namespace ObjectiveManager
{
    void SetObjectiveState(unsigned int uName, int iState);
}

static Timer* GetTimer(lua_State* L, int iIndex)
{
    if (lua_type(LuaHelper::mState, iIndex) == LUA_TLIGHTUSERDATA)
    {
        return (Timer*)lua_topointer(LuaHelper::mState, iIndex);
    }
    if (lua_isstring(LuaHelper::mState, iIndex))
    {
        return Timer::Find(LuaHelper::GetString(iIndex));
    }
    return 0;
}

unsigned int FlagItem::GetRtti()
{
    return rttiHashFlagItem;
}

template <class T>
static T* _GetEntity(lua_State* L, int iIndex)
{
    Entity* pEntity;
    if (lua_type(LuaHelper::mState, iIndex) == LUA_TLIGHTUSERDATA)
    {
        pEntity = (Entity*)lua_topointer(LuaHelper::mState, iIndex);
    }
    else
    {
        pEntity = EntityEx::Find(PblHash(LuaHelper::GetString(iIndex)));
    }
    if (pEntity && pEntity->IsRtti(T::GetRtti()))
    {
        return (T*)pEntity;
    }
    return 0;
}

template <class T>
static T* _GetEntityClass(lua_State* L, int iIndex)
{
    T* pClass;
    if (lua_type(LuaHelper::mState, iIndex) == LUA_TLIGHTUSERDATA)
    {
        pClass = (T*)lua_topointer(LuaHelper::mState, iIndex);
    }
    else
    {
        pClass = T::Find(PblHash(luaL_checklstring(LuaHelper::mState, iIndex, 0)));
    }
    if (pClass && pClass->IsRtti(T::rttiHashEntityClass))
    {
        return pClass;
    }
    return 0;
}

namespace LuaHelper
{
template <class T>
void PushObject(const T& object)
{
    void* pUserdata = lua_newuserdata(mState, sizeof(T));
    memcpy(pUserdata, &object, sizeof(T));
}
template void PushObject<PblMatrix>(const PblMatrix& object);
}

namespace Lua_Callbacks
{

int StealArtistHeap(lua_State* L)
{
    int iSize = (int)luaL_checknumber(LuaHelper::mState, 1);
    if (RedGetHeapSize(GameMemory::ArtistHeap) > (unsigned int)iSize)
    {
        RedMoveHeapEnd(GameMemory::ArtistHeap, -iSize);
    }
    return 0;
}

int ReadDataFile(lua_State* L)
{
    int iArgs = lua_gettop(LuaHelper::mState);
    if (iArgs > 0 && lua_isstring(LuaHelper::mState, 1) && iArgs < 256)
    {
        const char* pcFile = LuaHelper::GetString(1);
        unsigned int uiHashes[256];
        const char* pcNames[256];
        unsigned int uiCount = 0;
        for (int i = 2; i <= iArgs; ++i)
        {
            if (lua_isstring(LuaHelper::mState, i))
            {
                const char* pcName = LuaHelper::GetString(i);
                pcNames[uiCount] = pcName;
                uiHashes[uiCount++] = PblHash(pcName);
            }
            else if (lua_type(LuaHelper::mState, i) == LUA_TTABLE)
            {
                lua_pushnil(LuaHelper::mState);
                while (lua_next(LuaHelper::mState, i))
                {
                    const char* pcName = LuaHelper::GetString(-1);
                    pcNames[uiCount] = pcName;
                    uiHashes[uiCount++] = PblHash(pcName);
                    lua_settop(LuaHelper::mState, -2);
                }
            }
        }
        if (uiCount)
        {
            LoadUtil::ReadDataFile(pcFile, 0, 0, uiHashes, uiCount, pcNames);
        }
        else
        {
            LoadUtil::ReadDataFile(pcFile, 0, 0, 0, 0, 0);
        }

        if (!_stricmp(pcFile, "ingame.lvl"))
        {
            FirstPerson::Init();
            SoldierAnimatorLowResClass::Create();
            if (PblBuildType::gDemoBuild)
            {
                lua_pushboolean(LuaHelper::mState, true);
                LuaHelper::SetGlobal("gDemoBuild");
                if (PblBuildType::gDemoNoInputRebind)
                {
                    lua_pushboolean(LuaHelper::mState, true);
                    LuaHelper::SetGlobal("gNoControllerChanges");
                }
                lua_pushboolean(LuaHelper::mState, PblBuildType::gDemoHost);
                LuaHelper::SetGlobal("gDemoHost");
            }
            if (PblBuildType::gFinalBuild)
            {
                lua_pushboolean(LuaHelper::mState, true);
                LuaHelper::SetGlobal("gFinalBuild");
            }
            LuaScript::LoadScript("game_interface");
            MissionPlayList::PushToLua();
            LuaScriptFactory::PurgeUnused();
        }
    }
    return 0;
}

int ReadDataFileInGame(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState))
    {
        const char* pcFile = LuaHelper::GetString(1);
        LoadUtil::ReadDataFileOnHeap(pcFile, -1, 0, 0, 0, 0, 0);
    }
    return 0;
}

int SetupTempHeap(lua_State* L)
{
    int iSize = LuaHelper::GetInt(1);
    sTempHeapBlock = RedAllocFromHeap(GameMemory::RunTimeHeap, iSize, 1);
    GameMemory::TempLoadHeap =
        RedCreateHeap(sTempHeapBlock, (char*)sTempHeapBlock + iSize - 256, 16, "Temp");
    RedSetTempHeap(GameMemory::TempLoadHeap);
    return 0;
}

int ClearTempHeap(lua_State* L)
{
    if (sTempHeapBlock)
    {
        if (GameMemory::TempLoadHeap)
        {
            RedDestroyHeap(GameMemory::TempLoadHeap);
            RedSetTempHeap(-1);
            GameMemory::TempLoadHeap = 0;
        }
        RedFreeToHeap(GameMemory::RunTimeHeap, sTempHeapBlock, 0);
        sTempHeapBlock = 0;
    }
    return 0;
}

int AddCameraShot(lua_State* L)
{
    float fS = LuaHelper::GetFloat(1);
    float fQX = LuaHelper::GetFloat(2);
    float fQY = LuaHelper::GetFloat(3);
    float fQZ = LuaHelper::GetFloat(4);
    float fX = LuaHelper::GetFloat(5);
    float fY = LuaHelper::GetFloat(6);
    float fZ = LuaHelper::GetFloat(7);
    CameraManager::Instance()->AddCameraShot(PblQuaternion(fS, fQX, fQY, fQZ), PblVector3(fX, fY, fZ));
    return 0;
}

int SetCameraRotation(lua_State* L)
{
    float rotS = LuaHelper::GetFloat(1);
    float rotX = LuaHelper::GetFloat(2);
    float rotY = LuaHelper::GetFloat(3);
    float rotZ = LuaHelper::GetFloat(4);
    CameraManager::sInstance->mChaseCamera[0]->SetRotation(PblQuaternion(rotS, rotX, rotY, rotZ));
    return 0;
}

int SetCameraPosition(lua_State* L)
{
    float fX = LuaHelper::GetFloat(1);
    float fY = LuaHelper::GetFloat(2);
    float fZ = LuaHelper::GetFloat(3);
    CameraManager::Instance()->SetChaseCameraPosition(PblVector3(fX, fY, fZ), 0);
    return 0;
}

int GetMapCameraPosition(lua_State* L)
{
    const PblMatrix mTarget = CameraManager::Instance()->GetMapCamera(0)->mTarget;
    lua_pushnumber(LuaHelper::mState, mTarget.m[3][0]);
    lua_pushnumber(LuaHelper::mState, mTarget.m[3][1]);
    lua_pushnumber(LuaHelper::mState, mTarget.m[3][2]);
    return 3;
}

int SetMapCameraPosition(lua_State* L)
{
    MapCamera* pCamera = CameraManager::Instance()->GetMapCamera(0);
    PblMatrix mMatrix = pCamera->mTarget;
    mMatrix.SetTranslation(PblVector3(LuaHelper::GetFloat(1), LuaHelper::GetFloat(2), LuaHelper::GetFloat(3)));
    pCamera->SetMatrix(mMatrix);
    return 0;
}

int SetMapCameraOffset(lua_State* L)
{
    float fZ = LuaHelper::GetFloat(4);
    float fY = LuaHelper::GetFloat(3);
    float fX = LuaHelper::GetFloat(2);
    MapCamera::SetOffset((MapCamera::ZoomLevel)LuaHelper::GetInt(1), PblVector3(fX, fY, fZ));
    return 0;
}

int SetMapCameraPitch(lua_State* L)
{
    float fPitch = LuaHelper::GetFloat(2);
    MapCamera::SetPitch((MapCamera::ZoomLevel)LuaHelper::GetInt(1), fPitch);
    return 0;
}

int SetMapCameraZoom(lua_State* L)
{
    CameraManager::Instance()->GetMapCamera(0)->SetZoomLevel(
        (MapCamera::ZoomLevel)LuaHelper::GetInt(1));
    return 0;
}

int GetMapCameraZoom(lua_State* L)
{
    MapCamera* pCamera = CameraManager::Instance()->GetMapCamera(0);
    lua_pushnumber(LuaHelper::mState, (float)pCamera->GetZoomLevel());
    lua_pushnumber(LuaHelper::mState, (float)pCamera->GetZoomDir());
    lua_pushnumber(LuaHelper::mState, pCamera->GetZoomRatio());
    return 3;
}

int SnapMapCamera(lua_State* L)
{
    CameraManager::Instance()->GetMapCamera(0)->Snap();
    return 0;
}

int SetState(lua_State* L)
{
    GameState::SetState(PblHash(LuaHelper::GetString(1)));
    return 0;
}

int SetHistorical(lua_State* L)
{
    SpawnManager::Instance()->SetHistorical(true);
    return 0;
}

int SetTeamName(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    Team::sTeams[iTeam]->SetSide(LuaHelper::GetString(2));
    return 0;
}

int SetTeamAggressiveness(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    Team::sTeams[iTeam]->SetAggressiveness(LuaHelper::GetFloat(2));
    return 0;
}

int SetMinFlyHeight(lua_State* L)
{
    AIUtil::gMinFlyHeight = LuaHelper::GetFloat(1);
    return 0;
}

int SetMaxFlyHeight(lua_State* L)
{
    AIUtil::gMaxFlyHeight = LuaHelper::GetFloat(1);
    return 0;
}

int SetMinPlayerFlyHeight(lua_State* L)
{
    AIUtil::gMinPlayerFlyHeight = LuaHelper::GetFloat(1);
    return 0;
}

int SetMaxPlayerFlyHeight(lua_State* L)
{
    AIUtil::gMaxPlayerFlyHeight = LuaHelper::GetFloat(1);
    return 0;
}

int SetUberMode(lua_State* L)
{
    AIUtil::sUberMode = LuaHelper::GetFloat(1) != 0.0f;
    return 0;
}

int SetAllowBlindJetJumps(lua_State* L)
{
    AIUtil::gAIAllowBlindJetJumps = LuaHelper::GetFloat(1) != 0.0f;
    return 0;
}

int SetStationaryWaitTime(lua_State* L)
{
    AIUtil::gStationaryWaitTime = LuaHelper::GetFloat(1);
    return 0;
}

int SetTeamIcon(lua_State* L)
{
    int iArgs = lua_gettop(LuaHelper::mState);
    int iTeam = LuaHelper::GetInt(1);
    const char* pcIcon = LuaHelper::GetString(2);
    const char* pcConquestIcon = iArgs >= 3 ? LuaHelper::GetString(3) : 0;
    const char* pcCTFIcon = iArgs >= 4 ? LuaHelper::GetString(4) : 0;
    Team* pTeam = Team::sTeams[iTeam];
    pTeam->SetIcon(PblHash(pcIcon));
    if (pcConquestIcon)
    {
        pTeam->SetConquestIcon(PblHash(pcConquestIcon));
    }
    if (pcCTFIcon)
    {
        pTeam->SetCTFIcon(PblHash(pcCTFIcon));
    }
    return 0;
}

int SetTeamAsEnemy(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    int iOtherTeam = LuaHelper::GetInt(2);
    Team::sTeams[iTeam]->SetAffiliation(iOtherTeam, -1);
    return 0;
}

int SetTeamAsNeutral(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    int iOtherTeam = LuaHelper::GetInt(2);
    Team::sTeams[iTeam]->SetAffiliation(iOtherTeam, 0);
    return 0;
}

int SetTeamAsFriend(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    int iOtherTeam = LuaHelper::GetInt(2);
    Team::sTeams[iTeam]->SetAffiliation(iOtherTeam, 1);
    return 0;
}

int SetUnitCount(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    int iCount = LuaHelper::GetInt(2);
    if (AIDebug::OnlyOneAI())
    {
        iCount = iTeam < 3;
    }
    SpawnManager::Instance()->SetUnitCount(iTeam, iCount);
    return 0;
}

int GetUnitCount(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    if (AIDebug::OnlyOneAI())
    {
        if (iTeam < 3)
        {
            lua_pushnumber(LuaHelper::mState, 1.0f);
        }
        else
        {
            lua_pushnumber(LuaHelper::mState, 0.0f);
        }
    }
    else
    {
        lua_pushnumber(LuaHelper::mState, (float)SpawnManager::Instance()->GetUnitCount(iTeam));
    }
    return 1;
}

int SetReinforcementCount(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    int iCount = LuaHelper::GetInt(2);
    if (iCount < 0)
    {
        iCount = 0x7fffffff;
    }
    else if (!(Lua_Callbacks::gTeamSetReinforcementMult & (1u << iTeam)))
    {
        const char* pcMode = strrchr(GameLoop::mMissionScript, '_');
        if (pcMode)
        {
            if (!_stricmp(pcMode, "_con"))
            {
                iCount = iCount * gCONReinforcementMult[gCurRules] / 100;
            }
            else if (!_stricmp(pcMode, "_dm") || !_stricmp(pcMode, "_tdm"))
            {
                iCount = iCount * gDMReinforcementMult[gCurRules] / 100;
            }
        }
        Lua_Callbacks::gTeamSetReinforcementMult |= 1u << iTeam;
    }
    Team::sTeams[iTeam]->mMaxReinforcements = iCount;
    Team::sTeams[iTeam]->SetCurReinforcements(iCount);
    return 0;
}

int GetReinforcementCount(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    lua_pushnumber(LuaHelper::mState, (float)Team::sTeams[iTeam]->GetCurReinforcements());
    return 1;
}

int AddReinforcements(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    int iCount = LuaHelper::GetInt(2);
    Team::sTeams[iTeam]->AddReinforcements(iCount);
    return 0;
}

int SetTeamPoints(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    int iPoints = LuaHelper::GetInt(2);
    Team::sTeams[iTeam]->SetPoints(iPoints);
    return 0;
}

int GetTeamPoints(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    lua_pushnumber(LuaHelper::mState, (float)Team::sTeams[iTeam]->GetPoints());
    return 1;
}

int AddTeamPoints(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    int iPoints = LuaHelper::GetInt(2);
    Team::sTeams[iTeam]->AddPoints(iPoints);
    return 0;
}

int AddFlagCapturePoints(lua_State* L)
{
    Character* pCharacter = Character::GetPtr(LuaHelper::GetInt(1));
    if (pCharacter)
    {
        Character::GetPlayerStats(pCharacter).AddFlagCapture();
    }
    return 0;
}

int AddAssaultDestroyPoints(lua_State* L)
{
    Character* pCharacter = Character::GetPtr(LuaHelper::GetInt(1));
    if (pCharacter)
    {
        Character::GetPlayerStats(pCharacter).PointsProcess(0x20, 0);
    }
    return 0;
}

int AddSpaceAssaultDestroyPoints(lua_State* L)
{
    if (lua_isnoneornil(LuaHelper::mState, 1))
    {
        return 0;
    }
    int iCharacter = LuaHelper::GetInt(1);
    const char* pcSystem = LuaHelper::GetString(2);
    Character* pCharacter = Character::GetPtr(iCharacter);
    if (pCharacter)
    {
        Character::GetPlayerStats(pCharacter).PointsProcess(0x20, PblHash(pcSystem));
    }
    return 0;
}

int GetTeamFactionId(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    lua_pushnumber(LuaHelper::mState, (float)Team::sTeams[iTeam]->GetSide());
    return 1;
}

int AddUnitClass(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    const char* pcClass = LuaHelper::GetString(2);
    int iMinUnits = lua_isnumber(LuaHelper::mState, 3) ? LuaHelper::GetInt(3) : 0;
    int iMaxUnits = lua_isnumber(LuaHelper::mState, 4) ? LuaHelper::GetInt(4) : 0x7fffffff;
    if (AIDebug::OnlyOneAI())
    {
        if (iTeam < 3 && !Team::sTeams[iTeam]->GetClassCount())
        {
            iMinUnits = 1;
            iMaxUnits = 1;
        }
        else
        {
            iMinUnits = 0;
            iMaxUnits = 0;
        }
    }
    Team* pTeam = Team::sTeams[iTeam];
    int iSlot = -1;
    if (pTeam)
    {
        GameObjectClass* pClass = pTeam->FindClass(pcClass);
        if (pClass)
        {
            pTeam->SetClassUnitCounts(pClass, iMinUnits, iMaxUnits);
            iSlot = pTeam->GetClassIndex(pClass);
        }
        else
        {
            iSlot = pTeam->GetClassCount();
            pTeam->AddClass(pcClass, iMinUnits, iMaxUnits);
        }
    }
    lua_pushnumber(LuaHelper::mState, (float)iSlot);
    return 1;
}

int SetHeroClass(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    const char* pcClass = LuaHelper::GetString(2);
    if (!AIDebug::OnlyOneAI())
    {
        Team::sTeams[iTeam]->AddSpecialClass(PblHash(pcClass));
    }
    return 0;
}

int SetHeroUnlockRule(lua_State* L)
{
    return 0;
}

int SetHeroTeamRule(lua_State* L)
{
    if (!NetGame::IsEnabled())
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
        if (!pProfile || pProfile->mGameOptions.mbHerosEnabled)
        {
            switch (PblHash(LuaHelper::GetString(1)))
            {
            case 0x9ec703f1:
                netHeroRuleTeam = 4;
                break;
            case 0xba2719ef:
                netHeroRuleTeam = 1;
                break;
            case 0xea81eea2:
                netHeroRuleTeam = 3;
                break;
            }
        }
    }
    return 0;
}

int SetHeroPlayerRule(lua_State* L)
{
    if (!NetGame::IsEnabled())
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
        if (!pProfile || pProfile->mGameOptions.mbHerosEnabled)
        {
            switch (PblHash(LuaHelper::GetString(1)))
            {
            case 0x082ba9d5:
                netHeroRulePlayer = 1;
                break;
            case 0x5fb6bb4f:
                netHeroRulePlayer = 2;
                break;
            case 0x2471dd69:
                netHeroRulePlayer = 3;
                break;
            case 0xc01e36e1:
                netHeroRulePlayer = 4;
                break;
            case 0xa97b828b:
                netHeroRulePlayer = 5;
                break;
            case 0x76bdd7f5:
                netHeroRulePlayer = 6;
                break;
            case 0x144f0c62:
                netHeroRulePlayer = 7;
                break;
            case 0xe614fa73:
                netHeroRulePlayer = 8;
                break;
            }
        }
    }
    return 0;
}

int SetHeroRespawnRule(lua_State* L)
{
    if (!NetGame::IsEnabled())
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
        if (!pProfile || pProfile->mGameOptions.mbHerosEnabled)
        {
            const char* pcRule = LuaHelper::GetString(1);
            if (PblHash(pcRule) == 0x0ac95089  )
            {
                netHeroRuleRespawn = 1;
            }
            else
            {
                netHeroRuleRespawn = 2;
                netHeroRuleRespawnVal = atoi(pcRule);
            }
        }
    }
    return 0;
}

int EnableSPHeroRules(lua_State* L)
{
    return 0;
}

int EnableSPScriptedHeroes(lua_State* L)
{
    if (!NetGame::IsEnabled())
    {
        netHeroesEnabled = true;
        netHeroRuleUnlock = 7;
        netHeroRuleRespawn = 1;
        netHeroRuleRespawnVal = -1;
    }
    return 0;
}

int UnlockHeroForTeam(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    bool bNet = NetGame::IsEnabled();
    netHeroUnlocked[iTeam] = true;
    netHeroFirstUnlocked[iTeam] = true;
    if (!bNet)
    {
        HeroMessageDisplay::PlayHeroSoundUnlock(iTeam);
    }
    return 0;
}

int AcceptHero(lua_State* L)
{
    Character* pCharacter = Character::GetPtr(LuaHelper::GetInt(1));
    if (pCharacter)
    {
        NetGame::AcceptHero(pCharacter->mTeamNumber, pCharacter->mPlayerId);
        if (pCharacter->mVehicle)
        {
            pCharacter->mUnit->ExitVehicle(true, true);
        }
        if (pCharacter->mRemote)
        {
            pCharacter->mUnit->ExitRemote();
        }
        if (pCharacter->mUnit && pCharacter->mUnit->GetGameObject())
        {
            pCharacter->mUnit->GetGameObject()->InstantVanish();
        }
    }
    return 0;
}

int ShowAllUnitsOnMinimap(lua_State* L)
{
    gMapDisplayAll = lua_toboolean(LuaHelper::mState, 1) != 0;
    return 0;
}

int ShowTeamPoints(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    bool bShow = lua_toboolean(LuaHelper::mState, 2) != 0;
    HUD::GameEvents::ShowTeamPoints(iTeam, bShow);
    GameLoop::SetShowTeamPoints(iTeam, bShow);
    return 0;
}

int ActivateBonus(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    const char* pcBonus = LuaHelper::GetString(2);
    bool bActive = lua_gettop(LuaHelper::mState) >= 3 ? lua_toboolean(LuaHelper::mState, 3) != 0 : true;
    BonusManager::Instance()->SetTeamBonusActive(iTeam, PblHash(pcBonus), bActive);
    return 0;
}

int SetBleedRate(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    Team::sTeams[iTeam]->SetBleedRate(LuaHelper::GetFloat(2));
    return 0;
}

int GetBleedRate(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    Team* pTeam = Team::sTeams[iTeam];
    if (pTeam)
    {
        LuaHelper::PushFloat(pTeam->GetBleedRate());
    }
    else
    {
        LuaHelper::PushFloat(0.0f);
    }
    return 1;
}

int SetBirdFlockMinHeight(lua_State* L)
{
    BirdParticleManager::sFlockMinHeight = (float)luaL_checknumber(LuaHelper::mState, 1);
    return 0;
}

int GetWorldFilename(lua_State* L)
{
    lua_pushstring(LuaHelper::mState, GameLoop::mWorldFileName);
    return 1;
}

int SetSpawnDelay(lua_State* L)
{
    float fCycleDelay = (float)luaL_checknumber(LuaHelper::mState, 1);
    float fSlotDelay = (float)luaL_checknumber(LuaHelper::mState, 2);
    if (NetGame::IsEnabled())
    {
        fCycleDelay = 15.0f;
    }
    for (int iTeam = 1; iTeam <= 2; ++iTeam)
    {
        SpawnManager::sInstance->SetSpawnDelay(fCycleDelay, fSlotDelay, iTeam);
    }
    return 0;
}

int SetDenseEnvironment(lua_State* L)
{
    bool bDense = false;
    if (lua_isstring(LuaHelper::mState, 1))
    {
        const char* pcValue = LuaHelper::GetString(1);
        if (!_stricmp(pcValue, "true"))
        {
            bDense = true;
        }
        else if (!_stricmp(pcValue, "false"))
        {
            bDense = false;
        }
    }
    else
    {
        bDense = lua_toboolean(LuaHelper::mState, 1) != 0;
    }
    CombatUtil::SetDenseEnvironment(bDense);
    if (!NetGame::IsEnabled() &&
        Hash16(PlayerProfile::GetProfile(0)->GetName()) == 0x106408EBu   &&
        GameLoop::mMissionScriptHash == 0x56D4EA52u  )
    {
        unsigned int uiClassHash = 0xD85CB472u  ;
        const char* pcClass = "snw_inf_wampa";
        LoadUtil::ReadDataFile("SIDE\\snw.lvl", 0, 0, &uiClassHash, 1, &pcClass);
        Team::sTeams[1]->AddClass(pcClass, 0, 0x7FFFFFFF);
    }
    return 0;
}

int SetDefenderSnipeRange(lua_State* L)
{
    return 0;
}

int AddDeathRegion(lua_State* L)
{
    TriggerRegionManager::sInstance->AddDeathRegion(LuaHelper::GetString(1));
    return 0;
}

int SetMemoryPoolSize(lua_State* L)
{
    int iArgs = lua_gettop(LuaHelper::mState);
    const char* pcName = LuaHelper::GetString(1);
    int iCount = LuaHelper::GetInt(2);
    MemoryPool* pPool = MemoryPool::Find(pcName);
    if (pPool)
    {
        if (iArgs >= 3)
        {
            iCount = LuaHelper::GetInt(3);
        }
        else if (!_stricmp(pcName, "EntityLight"))
        {
            iCount += 60;
        }
        pPool->SetCount(iCount);
        if (pPool == &Weapon::sMemoryPool)
        {
            if (AmmoCounter::sMemoryPool.GetCount() < Weapon::sMemoryPool.GetCount())
            {
                AmmoCounter::sMemoryPool.SetCount(Weapon::sMemoryPool.GetCount());
            }
            if (EnergyBar::sMemoryPool.GetCount() < Weapon::sMemoryPool.GetCount())
            {
                EnergyBar::sMemoryPool.SetCount(Weapon::sMemoryPool.GetCount());
            }
        }
    }
    return 0;
}

int ClearWalkers(lua_State* L)
{
    MemoryPool* pWalkerPool = MemoryPool::Find("EntityWalker");
    MemoryPool* pLegPairPool = MemoryPool::Find("WalkerLegPair");
    MemoryPool* pBlendPool = MemoryPool::Find("WalkerBlend");
    MemoryPool* pBlendUnitPool = MemoryPool::Find("WalkerBlendUnit");
    MemoryPool* pDroidekaPool = MemoryPool::Find("EntityDroideka");
    pWalkerPool->SetCount(0);
    pLegPairPool->SetCount(0);
    pBlendPool->SetCount(0);
    pBlendUnitPool->SetCount(0);
    pDroidekaPool->SetCount(0);
    return 0;
}

int AddWalkerType(lua_State* L)
{
    MemoryPool* pWalkerPool = MemoryPool::Find("EntityWalker");
    MemoryPool* pLegPairPool = MemoryPool::Find("WalkerLegPair");
    MemoryPool* pBlendPool = MemoryPool::Find("WalkerBlend");
    MemoryPool* pBlendUnitPool = MemoryPool::Find("WalkerBlendUnit");
    MemoryPool* pDroidekaPool = MemoryPool::Find("EntityDroideka");
    int iLegPairs = LuaHelper::GetInt(1);
    int iCount = LuaHelper::GetInt(2);
    int iBlends = (iLegPairs + 1) * iCount;
    if (iLegPairs > 0)
    {
        pWalkerPool->SetCount(pWalkerPool->GetCount() + iCount);
        pLegPairPool->SetCount(pLegPairPool->GetCount() + iCount * iLegPairs);
        pBlendPool->SetCount(pBlendPool->GetCount() + iBlends);
        pBlendUnitPool->SetCount(pBlendUnitPool->GetCount() + iBlends * 3);
    }
    else
    {
        pDroidekaPool->SetCount(pDroidekaPool->GetCount() + iCount);
    }
    return 0;
}

int GetNumTeamMembersAlive(lua_State* L)
{
    Team* pTeam = Team::GetPtr(LuaHelper::GetInt(1));
    if (pTeam)
    {
        lua_pushnumber(LuaHelper::mState, (float)pTeam->GetNumMembersAlive());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetTeamClassCount(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    if (Team::sTeams[iTeam])
    {
        LuaHelper::PushInt(Team::sTeams[iTeam]->GetClassCount());
    }
    else
    {
        LuaHelper::PushInt(0);
    }
    return 1;
}

int GetCharacterTeam(lua_State* L)
{
    Character* pChr = Character::GetPtr(LuaHelper::GetInt(1));
    if (pChr)
    {
        lua_pushnumber(LuaHelper::mState, (float)pChr->GetTeamNumber());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetCommandPostBleedValue(lua_State* L)
{
    CommandPost* pPost = CommandPost::FindPostByName(LuaHelper::GetString(1));
    int iTeam = LuaHelper::GetInt(2);
    if (pPost)
    {
        lua_pushnumber(LuaHelper::mState, (float)pPost->GetBleedValue(iTeam));
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int SetGroundFlyerMap(lua_State* L)
{
    AIUtil::gGroundFlyerMap = (int)luaL_checknumber(LuaHelper::mState, 1) != 0;
    return 0;
}

int AddMissionObjective(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    const char* pcName = LuaHelper::GetString(2);
    const char* pcText = luaL_optstring(LuaHelper::mState, 3, 0);
    unsigned int uName = PblHash(pcName);
    unsigned int uText = PblHash(pcText);
    ObjectiveManager::AddObjective(uName, uText, iTeam);
    return 0;
}

int ActivateObjective(lua_State* L)
{
    ObjectiveManager::SetObjectiveState(PblHash(LuaHelper::GetString(1)), 2);
    return 0;
}

int CompleteObjective(lua_State* L)
{
    ObjectiveManager::SetObjectiveState(PblHash(LuaHelper::GetString(1)), 3);
    return 0;
}

int SetFlagGameplayType(lua_State* L)
{
    unsigned int uType = PblHash(LuaHelper::GetString(1));
    switch (uType)
    {
    case 0x216b8b26:
        FlagItem::SetGameplayType(FlagItem::FLAG_GAMEPLAY_1FLAG);
        break;
    case 0x9db77da7:
        FlagItem::SetGameplayType(FlagItem::FLAG_GAMEPLAY_2FLAG);
        break;
    default:
        FlagItem::SetGameplayType(uType == 0xbed023b3   ? FlagItem::FLAG_GAMEPLAY_CAMPAIGN
                                                      : FlagItem::FLAG_GAMEPLAY_NONE);
        break;
    }
    return 0;
}

int FindTimer(lua_State* L)
{
    if (GetTimer(L, 1))
    {
        lua_pushlightuserdata(LuaHelper::mState, GetTimer(L, 1));
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int CreateTimer(lua_State* L)
{
    const char* pcName = LuaHelper::GetString(1);
    Timer* pTimer = Timer::Find(pcName);
    if (!pTimer)
    {
        if (!Timer::sMemoryPool.IsFull())
        {
            pTimer = new Timer(pcName);
        }
        else
        {
            lua_pushnil(LuaHelper::mState);
            return 1;
        }
    }
    lua_pushlightuserdata(LuaHelper::mState, pTimer);
    return 1;
}

int DestroyTimer(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    if (pTimer)
    {
        pTimer->Stop();
    }
    return 0;
}

int StartTimer(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    if (pTimer)
    {
        pTimer->Start();
    }
    return 0;
}

int StopTimer(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    if (pTimer)
    {
        pTimer->Stop();
    }
    return 0;
}

int SetTimerValue(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    if (pTimer)
    {
        pTimer->SetTime(LuaHelper::GetFloat(2));
    }
    return 0;
}

int GetTimerValue(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    if (pTimer)
    {
        lua_pushnumber(LuaHelper::mState, pTimer->GetTime());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int SetTimerRate(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    if (pTimer)
    {
        pTimer->SetRate(LuaHelper::GetFloat(2));
    }
    return 0;
}

int ShowTimer(lua_State* L)
{
    if (NetGame::IsEnabled() && !NetGame::IsHost())
    {
        return 0;
    }
    if (GetTimer(L, 1))
    {
        HUD::GameEvents::SetObjectiveTimer(GetTimer(L, 1));
    }
    else
    {
        HUD::GameEvents::SetObjectiveTimer(0);
    }
    return 0;
}

int SetDefeatTimer(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    MissionTimer::SetDefeat(pTimer, (int)LuaHelper::GetFloat(2, 0.0f));
    return 0;
}

int SetVictoryTimer(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    MissionTimer::SetVictory(pTimer, (int)LuaHelper::GetFloat(2, 0.0f));
    return 0;
}

int MissionVictory(lua_State* L)
{
    unsigned int uWinningTeams = 0;
    if (lua_isnumber(LuaHelper::mState, 1))
    {
        float fTeam = (float)luaL_checknumber(LuaHelper::mState, 1);
        uWinningTeams = 1u << (int)fTeam;
    }
    else if (lua_type(LuaHelper::mState, 1) == LUA_TTABLE)
    {
        int iCount = LuaHelper::TableGetN(1);
        for (int i = 1; i <= iCount; ++i)
        {
            LuaHelper::TableGetByPosition(1, i);
            if (lua_isnumber(LuaHelper::mState, -1))
            {
                float fTeam = (float)luaL_checknumber(LuaHelper::mState, -1);
                uWinningTeams |= 1u << (int)fTeam;
            }
        }
    }
    Team::SetWinningTeams(uWinningTeams);
    return 0;
}

int MissionDefeat(lua_State* L)
{
    unsigned int uLosingTeams = 0;
    if (lua_isnumber(LuaHelper::mState, 1))
    {
        float fTeam = (float)luaL_checknumber(LuaHelper::mState, 1);
        uLosingTeams = 1u << (int)fTeam;
    }
    else if (lua_type(LuaHelper::mState, 1) == LUA_TTABLE)
    {
        int iCount = LuaHelper::TableGetN(1);
        for (int i = 1; i <= iCount; ++i)
        {
            LuaHelper::TableGetByPosition(1, i);
            if (lua_isnumber(LuaHelper::mState, -1))
            {
                float fTeam = (float)luaL_checknumber(LuaHelper::mState, -1);
                uLosingTeams |= 1u << (int)fTeam;
            }
        }
    }
    Team::SetWinningTeams(~uLosingTeams);
    return 0;
}

int MapHideCommandPosts(lua_State* L)
{
    bool bHide = lua_gettop(LuaHelper::mState) <= 0 ||
                 lua_toboolean(LuaHelper::mState, 1) != 0;
    HUD::Event(HUD::GameEvents::gPlayerEvents[0].mapHideCPs, bHide).Send();
    return 0;
}

int SetObjectTeam(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        pObject->SetTeam(LuaHelper::GetInt(2));
    }
    return 0;
}

int GetObjectTeam(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        lua_pushnumber(LuaHelper::mState, (float)pObject->GetTeam());
    }
    else
    {
        lua_pushnumber(LuaHelper::mState, 0.0f);
    }
    return 1;
}

int IsObjectAlive(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        lua_pushboolean(LuaHelper::mState, pObject->IsAlive());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int KillObject(lua_State* L)
{
    if (sMissionActive)
    {
        GameObject* pObject = _GetEntity<GameObject>(L, 1);
        if (pObject)
        {
            Damageable* pDamageable = pObject;
            pDamageable->SetCurHealth(0.0f, true, 0);
            pDamageable->Kill();
        }
    }
    return 0;
}

int GetEntityName(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(L, 1);
    if (pEntity)
    {
        lua_pushstring(LuaHelper::mState, StringDB::Find(pEntity->mId));
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int SetProperty(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(L, 1);
    if (pEntity)
    {
        const char* pcProperty = LuaHelper::GetString(2);
        const char* pcValue;
        if (lua_type(LuaHelper::mState, 3) == LUA_TBOOLEAN)
        {
            pcValue = lua_toboolean(LuaHelper::mState, 3) ? "1" : "0";
        }
        else
        {
            pcValue = LuaHelper::GetString(3);
        }
        pEntity->SetProperty(PblHash(pcProperty), pcValue);
        GameObject* pObject = pEntity->GetGameObject();
        GameObject* pClient = NetGame::GetClientNDObject(pObject);
        if (pClient && pClient != pObject)
        {
            pClient->GetEntity()->SetProperty(PblHash(pcProperty), pcValue);
        }
    }
    return 0;
}

int ClearAIGoals(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    if (iTeam >= 0 && iTeam < 8)
    {
        AI::AIGoalManager::Instance()->ClearAllGoals(iTeam);
    }
    return 0;
}

int DeleteAIGoal(lua_State* L)
{
    if (lua_type(LuaHelper::mState, 1) != LUA_TLIGHTUSERDATA)
    {
        return 0;
    }
    AI::AIGoal* pGoal = (AI::AIGoal*)lua_topointer(LuaHelper::mState, 1);
    if (pGoal)
    {
        pGoal->UnAssignAll();
        AI::AIGoalManager::Instance()->DeleteGoal(pGoal);
    }
    return 0;
}

int AddAIGoal(lua_State* L)
{
    int iArgs = lua_gettop(LuaHelper::mState);
    if (iArgs != 3 && iArgs != 4 && iArgs != 5)
    {
        return 0;
    }
    int iTeam = LuaHelper::GetInt(1);
    if (iTeam < 0 || iTeam > 7)
    {
        return 0;
    }

    AI::GoalTarget target(AI::GTT_NONE);
    const char* pcGoal = LuaHelper::GetString(2);
    AI::AIGoalType eType = AI::AIGOAL_NONE;

    if (lua_type(LuaHelper::mState, 4) == LUA_TLIGHTUSERDATA || lua_isstring(LuaHelper::mState, 4))
    {
        const Entity* pEntity = _GetEntity<const Entity>(L, 4);
        if (pEntity && pEntity->IsRtti(GameObject::GetRtti()))
        {
            target.mType = AI::GTT_GAMEOBJECT;
            target.mGameObj = (const GameObject*)pEntity;
        }
    }
    if (lua_isnumber(LuaHelper::mState, 4) && target.mType == AI::GTT_NONE)
    {
        int iCharacter = (int)LuaHelper::GetFloat(4, -1.0f);
        if (iCharacter >= 0 && iCharacter < Character::sCharacterLimit)
        {
            target.mType = AI::GTT_CHARACTER;
            target.mChr = Character::GetPtr(iCharacter);
        }
    }

    switch (PblHash(pcGoal))
    {
    case 0x5aabb29b:
        eType = AI::AIGOAL_CONQUEST;
        break;
    case 0xc45b6745:
        eType = AI::AIGOAL_DESTROY;
        break;
    case 0x4fed19c1:
        eType = AI::AIGOAL_DEFEND;
        break;
    case 0x73f5632e:
        eType = AI::AIGOAL_DEATHMATCH;
        break;
    case 0x9a8b1b9e:
    {
        PblRegion* pRegion = PblRegion::Find(PblHash(LuaHelper::GetString(4)));
        if (pRegion)
        {
            eType = AI::AIGOAL_CTFOFFENSE;
            target.mType = AI::GTT_FLAG;
            target.mPos = pRegion->mMatrix.GetTranslation();
            target.mGameObj = iArgs >= 5 ? (const GameObject*)lua_topointer(LuaHelper::mState, 5) : 0;
        }
        break;
    }
    case 0xe12bcbe0:
        eType = AI::AIGOAL_CTFDEFENSE;
        target.mType = AI::GTT_FLAG;
        break;
    case 0x5b6c4f70:
        eType = AI::AIGOAL_FOLLOW;
        break;
    default:
        return 0;
    }

    float fWeight = LuaHelper::GetFloat(3);
    lua_pushlightuserdata(LuaHelper::mState,
                          AI::AIGoalManager::Instance()->AddGoal((unsigned char)iTeam, eType, fWeight, &target));
    return 1;
}

static void GetPlanningGraphArcsFromArgs(unsigned int* puArcs, int& iNumArcs, unsigned int* puTeams, int& iNumTeams)
{
    int iArgs = lua_gettop(LuaHelper::mState);
    iNumArcs = 0;
    iNumTeams = 0;
    for (int i = 0; i < iArgs; ++i)
    {
        int iArg = i + 1;
        if (!lua_isstring(LuaHelper::mState, iArg) && !lua_isnumber(LuaHelper::mState, iArg))
        {
            iNumArcs = 0;
            return;
        }
        if (lua_isnumber(LuaHelper::mState, iArg))
        {
            int iTeam = LuaHelper::GetInt(iArg);
            if (iTeam < 1 || iTeam > 8)
            {
                iNumTeams = 0;
                iNumArcs = 0;
                return;
            }
            puTeams[iNumTeams++] = iTeam;
        }
        else if (lua_isstring(LuaHelper::mState, iArg))
        {
            unsigned int uName = PblHash(LuaHelper::GetString(iArg));
            if (!ConnectivityGraphManager::GetWorldGraph((ConnectivityGraph::ProhibitFlag)-1)->IsDynamicArc(uName))
            {
                iNumTeams = 0;
                iNumArcs = 0;
                return;
            }
            puArcs[iNumArcs++] = uName;
        }
    }
}

int BlockPlanningGraphArcs(lua_State* L)
{
    unsigned int auArcs[32];
    unsigned int auTeams[32];
    int iNumArcs = 0;
    int iNumTeams = 0;
    GetPlanningGraphArcsFromArgs(auArcs, iNumArcs, auTeams, iNumTeams);
    if (iNumArcs || iNumTeams)
    {
        ConnectivityGraphManager::GetWorldGraph((ConnectivityGraph::ProhibitFlag)-1)
            ->BlockDynamicArcs(auArcs, iNumArcs, auTeams, iNumTeams);
    }
    return 0;
}

int UnblockPlanningGraphArcs(lua_State* L)
{
    unsigned int auArcs[32];
    unsigned int auTeams[32];
    int iNumArcs = 0;
    int iNumTeams = 0;
    GetPlanningGraphArcsFromArgs(auArcs, iNumArcs, auTeams, iNumTeams);
    if (iNumArcs || iNumTeams)
    {
        ConnectivityGraphManager::GetWorldGraph((ConnectivityGraph::ProhibitFlag)-1)
            ->UnblockDynamicArcs(auArcs, iNumArcs, auTeams, iNumTeams);
    }
    return 0;
}

static void DynamicBarriers(int iMode)
{
    int iArgs = lua_gettop(LuaHelper::mState);
    for (int i = 0; i < iArgs; ++i)
    {
        int iArg = i + 1;
        if (!lua_isstring(LuaHelper::mState, iArg))
        {
            break;
        }
        Obstacle* pObstacle = PathFinder::FindBarrierByName(PblHash(LuaHelper::GetString(iArg)));
        if (pObstacle)
        {
            if (iMode == 2)
            {
                pObstacle->ToggleEnabled();
            }
            else
            {
                pObstacle->SetEnabled(iMode != 0);
            }
        }
    }
}

int DisableBarriers(lua_State* L)
{
    DynamicBarriers(0);
    return 0;
}

int SetAIDamageThreshold(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        pObject->SetAIDamageThreshold(LuaHelper::GetFloat(2));
    }
    return 0;
}

void InitMission()
{
    for (unsigned int i = 0; i < 220; ++i)
    {
        LuaHelper::Register(sMissionCallbacks[i].pcName, sMissionCallbacks[i].pfnCallback, 0);
    }
}

}

namespace Lua_Callbacks
{

int SetAttackerSnipeRange(lua_State*)
{
    return 0;
}

int ShowPopup(lua_State*)
{
    return 0;
}

int IsCampaign(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, GameLoop::mbHistoricalRules);
    return 1;
}

int AISnipeSuitabilityDist(lua_State* L)
{
    float fDistance = LuaHelper::GetFloat(1);
    AIUtil::gSnipeSuitabilityDist = Clamp(fDistance, 0.0f, 100.0f);
    return 0;
}

int SpaceAssaultGetScoreLimit(lua_State* L)
{
    lua_pushnumber(LuaHelper::mState, (float)gSpaceAssaultScoreLimit[gCurRules]);
    return 1;
}

int GetObjectPtr(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        lua_pushlightuserdata(LuaHelper::mState, pObject);
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int ActivateObject(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        pObject->ActivatePhysics();
    }
    return 0;
}

int DeactivateObject(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        pObject->DeactivatePhysics();
    }
    return 0;
}

int GetObjectHealth(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        lua_pushnumber(LuaHelper::mState, pObject->mCurHealth);
        lua_pushnumber(LuaHelper::mState, pObject->mMaxHealth);
        lua_pushnumber(LuaHelper::mState, pObject->mAddHealth);
    }
    else
    {
        lua_pushnumber(LuaHelper::mState, 0.0f);
        lua_pushnumber(LuaHelper::mState, 0.0f);
        lua_pushnumber(LuaHelper::mState, 0.0f);
    }
    return 3;
}

int GetObjectShield(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        lua_pushnumber(LuaHelper::mState, pObject->mCurShield);
        lua_pushnumber(LuaHelper::mState, pObject->mMaxShield);
        lua_pushnumber(LuaHelper::mState, pObject->mAddShield);
    }
    else
    {
        lua_pushnumber(LuaHelper::mState, 0.0f);
        lua_pushnumber(LuaHelper::mState, 0.0f);
        lua_pushnumber(LuaHelper::mState, 0.0f);
    }
    return 3;
}

int GetEntityPtr(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(L, 1);
    if (pEntity)
    {
        lua_pushlightuserdata(LuaHelper::mState, pEntity);
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetEntityClass(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(L, 1);
    if (pEntity)
    {
        lua_pushlightuserdata(LuaHelper::mState, pEntity->GetEntityClass());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int SetStayInTurrets(lua_State* L)
{
    float fEnabled = (float)luaL_checknumber(LuaHelper::mState, 1);
    AIUtil::gStayInTurrets = fEnabled != 0.0f;
    if (AIUtil::gStayInTurrets)
    {
        AIUtil::gStationaryWaitTime = 10000.0f;
    }
    return 0;
}

int SetAIDifficulty(lua_State* L)
{
    int iCount = lua_gettop(LuaHelper::mState);
    if (iCount != 2 && iCount != 3)
    {
        return 0;
    }
    int iPlayer = (int)(float)luaL_checknumber(LuaHelper::mState, 1);
    int iEnemy = (int)(float)luaL_checknumber(LuaHelper::mState, 2);
    if (iCount == 3)
    {
        switch (PblHash(luaL_checkstring(LuaHelper::mState, 3)))
        {
        case 0x05537a1b:   AIDifficulty::SetAILuaModifier(iPlayer, iEnemy, 1); return 0;
        case 0x35afd776:   AIDifficulty::SetAILuaModifier(iPlayer, iEnemy, 2); return 0;
        case 0xe4c35bdc:   AIDifficulty::SetAILuaModifier(iPlayer, iEnemy, 3); return 0;
        }
    }
    for (int i = 0; i < 3; ++i)
    {
        AIDifficulty::SetAILuaModifier(iPlayer, iEnemy, i + 1);
    }
    return 0;
}

int SetNumFishTypes(lua_State* L)
{
    FishParticleManager::SetNumFishTypes(LuaHelper::GetInt(1));
    return 0;
}

int SetFishType(lua_State* L)
{
    int iType = (int)(float)luaL_checknumber(LuaHelper::mState, 1);
    float fSize = (float)luaL_checknumber(LuaHelper::mState, 2);
    const char* pcTexture = luaL_checklstring(LuaHelper::mState, 3, 0);
    FishParticleManager::SetFishType(iType, fSize, pcTexture);
    return 0;
}

int AddLandingRegion(lua_State* L)
{
    TriggerRegionManager::sInstance->AddLandingRegion(luaL_checklstring(LuaHelper::mState, 1, 0));
    return 0;
}

int RemoveRegion(lua_State* L)
{
    TriggerRegionManager::sInstance->RemoveRegion(luaL_checklstring(LuaHelper::mState, 1, 0));
    return 0;
}

int SetSpawnDelayTeam(lua_State* L)
{
    float fCycleDelay = (float)luaL_checknumber(LuaHelper::mState, 1);
    float fSlotDelay = (float)luaL_checknumber(LuaHelper::mState, 2);
    int iTeam = (int)(float)luaL_checknumber(LuaHelper::mState, 3);
    if (NetGame::IsEnabled() && (iTeam == 1 || iTeam == 2))
    {
        fCycleDelay = 15.0f;
    }
    SpawnManager::sInstance->SetSpawnDelay(fCycleDelay, fSlotDelay, iTeam);
    return 0;
}

int GetTeamSize(lua_State* L)
{
    int iTeam = (int)(float)luaL_checknumber(LuaHelper::mState, 1);
    lua_pushnumber(LuaHelper::mState, (float)Team::sTeams[iTeam]->mMemberCount);
    return 1;
}

int AllowAISpawn(lua_State* L)
{
    int iTeam = (int)(float)luaL_checknumber(LuaHelper::mState, 1);
    Team::sTeams[iTeam]->mbAllowAISpawn = lua_toboolean(LuaHelper::mState, 2) != 0;
    return 0;
}

int EntityFlyerTakeOff(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(L, 1);
    if (pEntity && pEntity->IsRtti(EntityFlyer::rttiHashEntityFlyer))
    {
        ((EntityFlyer*)pEntity)->TakeOff();
    }
    return 0;
}

int EntityFlyerLand(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(L, 1);
    if (pEntity && pEntity->IsRtti(EntityFlyer::rttiHashEntityFlyer))
    {
        ((EntityFlyer*)pEntity)->Land();
    }
    return 0;
}

int EntityFlyerInitAsFlying(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(L, 1);
    if (pEntity && pEntity->IsRtti(EntityFlyer::rttiHashEntityFlyer))
    {
        ((EntityFlyer*)pEntity)->InitAsFlying();
    }
    return 0;
}

int EntityFlyerInitAsLanded(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(L, 1);
    if (pEntity && pEntity->IsRtti(EntityFlyer::rttiHashEntityFlyer))
    {
        ((EntityFlyer*)pEntity)->InitAsLanded();
    }
    return 0;
}

int IsEffectActive(lua_State* L)
{
    FLEffectObject* pEffect = (FLEffectObject*)lua_topointer(LuaHelper::mState, 1);
    if (pEffect)
    {
        lua_pushboolean(LuaHelper::mState, pEffect->IsEffectActive());
        return 1;
    }
    return 0;
}

int SetEffectActive(lua_State* L)
{
    FLEffectObject* pEffect = (FLEffectObject*)lua_topointer(LuaHelper::mState, 1);
    if (pEffect)
    {
        if (lua_toboolean(LuaHelper::mState, 2))
        {
            pEffect->ActivateEffect();
        }
        else
        {
            pEffect->DeactivateEffect();
        }
    }
    return 0;
}

int ToggleBarriers(lua_State*)
{
    DynamicBarriers(2);
    return 0;
}

int EnableBarriers(lua_State*)
{
    DynamicBarriers(1);
    return 0;
}

int ForceHumansOntoTeam1(lua_State*)
{
    NetGame::SetForceHumansToTeam1(true);
    return 0;
}

int GetTimerRate(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    if (pTimer)
    {
        lua_pushnumber(LuaHelper::mState, pTimer->GetRate());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetTimerName(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    if (pTimer)
    {
        lua_pushstring(LuaHelper::mState, pTimer->GetName());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int RespawnObject(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        Damageable* pDamage = pObject;
        pDamage->Respawn();
    }
    return 0;
}

int GetObjectLastHitWeaponClass(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        Damageable* pDamage = pObject;
        const WeaponClass* pWeapon = pDamage->mDamageOwner.mWeapon;
        if (pWeapon)
        {
            lua_pushstring(LuaHelper::mState, StringDB::Find(pWeapon->mId));
            return 1;
        }
    }
    return 0;
}

int SetMaxCollisionDistance(lua_State* L)
{
    CollisionManager::SetMaxCollisionDistance((float)luaL_checknumber(LuaHelper::mState, 1));
    return 0;
}

int SetParticleLODBias(lua_State* L)
{
    ParticleSystem::SetMaxDistanceBias((float)luaL_checknumber(LuaHelper::mState, 1));
    return 0;
}

int EnableAIAutoBalance(lua_State*)
{
    AIDifficulty::EnableAutoBalance(true);
    return 0;
}

int DisableAIAutoBalance(lua_State*)
{
    AIDifficulty::EnableAutoBalance(false);
    return 0;
}

int SetAIVehicleNotifyRadius(lua_State* L)
{
    VehicleManager::SetNotifyRadius((float)luaL_checknumber(LuaHelper::mState, 1));
    return 0;
}

int AddMissionHint(lua_State* L)
{
    PopupText::AddHint(PblHash(luaL_checklstring(LuaHelper::mState, 1, 0)));
    return 0;
}

int SpaceAssaultEnable(lua_State* L)
{
    bool bEnable = lua_toboolean(LuaHelper::mState, 1) != 0;
    SpaceAssault::mInstance->Enable(bEnable);
    return 0;
}

int SpaceAssaultAddCriticalSystem(lua_State* L)
{
    const char* pcName = luaL_checklstring(LuaHelper::mState, 1, 0);
    int iPoints = (int)(float)luaL_checknumber(LuaHelper::mState, 2);
    float fHudX = (float)luaL_checknumber(LuaHelper::mState, 3);
    float fHudY = (float)luaL_checknumber(LuaHelper::mState, 4);
    bool bShowMarker = lua_type(LuaHelper::mState, 5) <= LUA_TNIL ? true : lua_toboolean(LuaHelper::mState, 5) != 0;
    SpaceAssault::mInstance->AddCriticalSystem(pcName, iPoints, fHudX, fHudY, bShowMarker);
    return 0;
}

int SpaceAssaultLinkCriticalSystems(lua_State* L)
{
    if (lua_type(LuaHelper::mState, 1) == LUA_TTABLE)
    {
        unsigned int auHashes[32];
        int iCount = 0;
        lua_pushnil(LuaHelper::mState);
        while (lua_next(LuaHelper::mState, 1))
        {
            unsigned int uHash = PblHash(luaL_checklstring(LuaHelper::mState, -1, 0));
            auHashes[iCount] = uHash;
            ++iCount;
            lua_pop(LuaHelper::mState, 1);
        }
        if (iCount <= 32)
        {
            SpaceAssault::mInstance->LinkCriticalSystems(auHashes, iCount);
        }
    }
    return 0;
}

int SpaceAssaultSetupTeamNumbers(lua_State* L)
{
    int iATT = (int)(float)luaL_checknumber(LuaHelper::mState, 1);
    int iDEF = (int)(float)luaL_checknumber(LuaHelper::mState, 2);
    SpaceAssault::mInstance->SetTeamNumbers(iATT, iDEF);
    return 0;
}

int SpaceAssaultSetupBitmaps(lua_State* L)
{
    const char* pcShipATT = luaL_optlstring(LuaHelper::mState, 1, 0, 0);
    const char* pcShipDEF = luaL_optlstring(LuaHelper::mState, 2, 0, 0);
    const char* pcShieldATT = luaL_optlstring(LuaHelper::mState, 3, 0, 0);
    const char* pcShieldDEF = luaL_optlstring(LuaHelper::mState, 4, 0, 0);
    const char* pcCritATT = luaL_optlstring(LuaHelper::mState, 5, 0, 0);
    const char* pcCritDEF = luaL_optlstring(LuaHelper::mState, 6, 0, 0);
    SpaceAssault::mInstance->SetHUDBitmaps(PblHash(pcShipATT), PblHash(pcShipDEF), PblHash(pcShieldATT),
                                          PblHash(pcShieldDEF), PblHash(pcCritATT), PblHash(pcCritDEF));
    return 0;
}

int FindEntityClass(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) > 0)
    {
        EntityClass* pClass = EntityClass::Find(PblHash(luaL_checklstring(LuaHelper::mState, 1, 0)));
        lua_pushlightuserdata(LuaHelper::mState, pClass);
        return 1;
    }
    return 0;
}

int SetWorldExtents(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 1 && lua_isnumber(LuaHelper::mState, 1))
    {
        int iExtent = (int)(float)luaL_checknumber(LuaHelper::mState, 1);
        if (iExtent > 0)
        {
            WORLD_EXTENTS = iExtent;
        }
    }
    return 0;
}

int SetCarrierClass(lua_State* L)
{
    int iTeam = (int)(float)luaL_checknumber(LuaHelper::mState, 1);
    const char* pcClass = luaL_checklstring(LuaHelper::mState, 2, 0);
    Team::sTeams[iTeam]->SetCarrier(pcClass);
    return 0;
}

int SetNumBirdTypes(lua_State* L)
{
    BirdParticleManager::SetNumBirdTypes(LuaHelper::GetInt(1));
    return 0;
}

int SetBirdType(lua_State* L)
{
    int iType = (int)(float)luaL_checknumber(LuaHelper::mState, 1);
    float fSize = (float)luaL_checknumber(LuaHelper::mState, 2);
    const char* pcTexture = luaL_checklstring(LuaHelper::mState, 3, 0);
    BirdParticleManager::SetBirdType(iType, fSize, pcTexture);
    return 0;
}

int IsCharacterHuman(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (!pCharacter)
    {
        return 0;
    }
    lua_pushboolean(LuaHelper::mState, pCharacter->mPlayerId >= 0);
    return 1;
}

int GetCharacterClass(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (pCharacter)
    {
        lua_pushnumber(LuaHelper::mState, (float)pCharacter->mClassIndex);
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetCharacterUnit(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (pCharacter && pCharacter->mUnit)
    {
        lua_pushlightuserdata(LuaHelper::mState, pCharacter->mUnit->GetGameObject());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetCharacterVehicle(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (pCharacter && pCharacter->mVehicle)
    {
        lua_pushlightuserdata(LuaHelper::mState, pCharacter->mVehicle->GetGameObject());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetCharacterRemote(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (pCharacter && pCharacter->mRemote)
    {
        lua_pushlightuserdata(LuaHelper::mState, pCharacter->mRemote->GetGameObject());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetCharacterControllable(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    Controllable* pControllable = 0;
    if (pCharacter)
    {
        pControllable = pCharacter->mRemote ? pCharacter->mRemote :
                        pCharacter->mVehicle ? pCharacter->mVehicle : pCharacter->mUnit;
    }
    if (pControllable)
    {
        lua_pushlightuserdata(LuaHelper::mState, pControllable->GetGameObject());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetTeamMember(lua_State* L)
{
    int iTeam = LuaHelper::GetInt(1);
    Team* pTeam = Team::sTeams[iTeam];
    int iMember = LuaHelper::GetInt(2);
    Character* pMember = pTeam->GetMemberPtr(iMember);
    LuaHelper::PushInt(Character::GetIndex(pMember));
    return 1;
}

int SelectCharacterTeam(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (pCharacter)
    {
        pCharacter->SelectTeam(LuaHelper::GetInt(2));
    }
    return 0;
}

int EnableBuildingLockOn(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(LuaHelper::mState, 1);
    if (pObject)
    {
        bool bEnable = lua_gettop(LuaHelper::mState) > 1 ? lua_toboolean(LuaHelper::mState, 2) != 0 : true;
        Damageable* pDamage = pObject;
        if (pDamage->mHealthType == 4)
        {
            pObject->mHealthTypeForLockOn = bEnable ? 3 : 8;
        }
    }
    return 0;
}

int RemoveEffect(lua_State* L)
{
    FLEffectObject* pEffect = (FLEffectObject*)lua_topointer(LuaHelper::mState, 1);
    if (pEffect)
    {
        pEffect->StopAndFinish();
    }
    return 0;
}

int GetEntityClassName(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(LuaHelper::mState, 1);
    const char* pcName = 0;
    if (pEntity)
    {
        pcName = StringDB::Find(pEntity->GetEntityClass()->mId);
    }
    if (pcName)
    {
        lua_pushstring(LuaHelper::mState, pcName);
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetCommandPostCaptureRegion(lua_State* L)
{
    CommandPost* pPost = CommandPost::FindPostByName(luaL_checklstring(LuaHelper::mState, 1, 0));
    if (pPost)
    {
        lua_pushlightuserdata(LuaHelper::mState, pPost->mCaptureRegion);
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int GetCommandPostTeam(lua_State* L)
{
    CommandPost* pPost = CommandPost::FindPostByName(luaL_checklstring(LuaHelper::mState, 1, 0));
    if (pPost && pPost->GetGameObject())
    {
        lua_pushnumber(LuaHelper::mState, (float)pPost->GetGameObject()->GetTeam());
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int SetMissionTimer(lua_State* L)
{
    Timer* pTimer = GetTimer(L, 1);
    int iTeam = (int)(float)luaL_optnumber(LuaHelper::mState, 2, 0.0f);
    MissionTimer::Set(pTimer, MissionTimer::SHOW_NEUTRAL, iTeam);
    return 0;
}

int BroadcastVoiceOver(lua_State* L)
{
    unsigned int uVoiceHash = PblHash(luaL_checklstring(LuaHelper::mState, 1, 0));
    int iTeamMask;
    if (lua_type(LuaHelper::mState, 2) <= LUA_TNIL)
    {
        iTeamMask = -1;
    }
    else
    {
        iTeamMask = 1 << (int)(float)luaL_checknumber(LuaHelper::mState, 2);
    }
    NetGame::CreateEvent_PlayVoiceOver(uVoiceHash, iTeamMask);
    return 0;
}

int DeleteEntity(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(L, 1);
    if (pEntity)
    {
        delete pEntity;
    }
    return 0;
}

int TranslateAICommand(lua_State* L)
{
    switch ((int)(float)luaL_checknumber(LuaHelper::mState, 1))
    {
    case 19: lua_pushstring(LuaHelper::mState, "getintovehicle"); break;
    case 20: lua_pushstring(LuaHelper::mState, "getoutofvehicle"); break;
    case 4:  lua_pushstring(LuaHelper::mState, "waitforpickup"); break;
    case 16: lua_pushstring(LuaHelper::mState, "followchr"); break;
    case 18: lua_pushstring(LuaHelper::mState, "stopfollowchr"); break;
    default: lua_pushstring(LuaHelper::mState, "Invalid AI Command"); break;
    }
    return 1;
}

int SetEntityMatrix(lua_State* L)
{
    EntityGeometry* pEntity = _GetEntity<EntityGeometry>(L, 1);
    if (pEntity)
    {
        PblMatrix matrix;
        memcpy(&matrix, lua_touserdata(LuaHelper::mState, 2), sizeof(matrix));
        pEntity->SetMatrix(matrix);
    }
    return 0;
}

int EnableFlyerPath(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 2)
    {
        const char* pcPath = luaL_checklstring(LuaHelper::mState, 1, 0);
        int iEnable = (int)(float)luaL_checknumber(LuaHelper::mState, 2);
        EntityPath::EnablePathByName(PblHash(pcPath), iEnable != 0);
    }
    return 0;
}

int PlayAnimation(lua_State* L)
{
    PAAnimationGroup* pGroup = PAAnimationGroup::_HashTable.Find(PblHash(luaL_checklstring(LuaHelper::mState, 1, 0)));
    if (pGroup)
    {
        pGroup->Play();
    }
    return 0;
}

int PauseAnimation(lua_State* L)
{
    PAAnimationGroup* pGroup = PAAnimationGroup::_HashTable.Find(PblHash(luaL_checklstring(LuaHelper::mState, 1, 0)));
    if (pGroup)
    {
        pGroup->Pause();
    }
    return 0;
}

int RewindAnimation(lua_State* L)
{
    PAAnimationGroup* pGroup = PAAnimationGroup::_HashTable.Find(PblHash(luaL_checklstring(LuaHelper::mState, 1, 0)));
    if (pGroup)
    {
        pGroup->SetCurrentTime(0.0f);
        pGroup->SetEndTime(-1.0f);
    }
    return 0;
}

int SetAnimationStartPoint(lua_State* L)
{
    PAAnimationGroup* pGroup = PAAnimationGroup::_HashTable.Find(PblHash(luaL_checklstring(LuaHelper::mState, 1, 0)));
    if (pGroup)
    {
        pGroup->UpdateStartPositions();
    }
    return 0;
}

int PlayAnimationFromTo(lua_State* L)
{
    const char* pcGroup = luaL_checklstring(LuaHelper::mState, 1, 0);
    float fStart = (float)luaL_checknumber(LuaHelper::mState, 2);
    float fEnd = (float)luaL_checknumber(LuaHelper::mState, 3);
    PAAnimationGroup* pGroup = PAAnimationGroup::_HashTable.Find(PblHash(pcGroup));
    if (pGroup && fEnd > fStart && fStart >= 0.0f && fEnd >= 0.0f)
    {
        pGroup->Pause();
        pGroup->SetCurrentTime(fStart);
        pGroup->SetEndTime(fEnd);
        pGroup->Play();
    }
    return 0;
}

int SetAIViewMultiplier(lua_State* L)
{
    float fMultiplier = (float)luaL_checknumber(LuaHelper::mState, 1);
    if (fMultiplier < 0.1f)
    {
        fMultiplier = 0.1f;
    }
    else if (fMultiplier > 1.0f)
    {
        fMultiplier = 1.0f;
    }
    VisionManager::SetGlobalVisModifier(fMultiplier);
    return 0;
}

int GetEntityMatrix(lua_State* L)
{
    EntityGeometry* pEntity = _GetEntity<EntityGeometry>(L, 1);
    if (pEntity)
    {
        PblMatrix matrix = pEntity->GetMatrix();
        if (lua_isstring(LuaHelper::mState, 2))
        {
            unsigned int uBone = PblHash(luaL_checklstring(LuaHelper::mState, 2, 0));
            const PblMatrix* pBone = 0;
            const RedPose* pPose = pEntity->GetPose();
            if (pPose)
            {
                pBone = pPose->Find(uBone);
            }
            else
            {
                const GameModel* pGameModel = pEntity->GetModel();
                if (pGameModel && pGameModel->_mLod[0])
                {
                    PblMatrix bone;
                    if (pGameModel->_mLod[0]->GetBoneMatrix(uBone, bone))
                    {
                        PblMatrix combined;
                        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&combined), reinterpret_cast<const D3DXMATRIX*>(&bone), reinterpret_cast<const D3DXMATRIX*>(&matrix));
                        matrix = combined;
                    }
                }
            }
            if (pBone)
            {
                PblMatrix combined;
                D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&combined), reinterpret_cast<const D3DXMATRIX*>(pBone), reinterpret_cast<const D3DXMATRIX*>(&matrix));
                matrix = combined;
            }
        }
        LuaHelper::PushObject<PblMatrix>(matrix);
        return 1;
    }
    lua_pushnil(LuaHelper::mState);
    return 1;
}

int ShowMessageText(lua_State* L)
{
    unsigned int uTextHash = PblHash(luaL_checklstring(LuaHelper::mState, 1, 0));
    unsigned int uTeamMask;
    if (lua_type(LuaHelper::mState, 2) <= LUA_TNIL)
    {
        uTeamMask = -1;
    }
    else
    {
        uTeamMask = 1u << (int)(float)luaL_checknumber(LuaHelper::mState, 2);
    }
    if (NetGame::IsEnabled())
    {
        bool bServer = !NetGame::IsClient();
        bool bLocal = !bServer || (NetGame::IsOneWorld() && NetGame::IsHost() && !NetGame::IsDedicated());
        if (bServer)
        {
            NetGame::CreateEvent_ScriptMessage(uTextHash, uTeamMask);
        }
        if (!bLocal)
        {
            return 0;
        }
    }
    HUD::GameEvents::DisplayCenterMessage(uTextHash, uTeamMask, &RedColor::YELLOW);
    return 0;
}

int MapAddRegionMarker(lua_State* L)
{
    const RedRegion* pRegion = (const RedRegion*)GetRegion(L, 1);
    if (pRegion && lua_type(LuaHelper::mState, 2) > LUA_TNIL)
    {
        const char* pcTexture = luaL_checklstring(LuaHelper::mState, 2, 0);
        float fScale = (float)luaL_checknumber(LuaHelper::mState, 3);
        if (!(fScale <= 0.0f))
        {
            int iTeam = (int)(float)luaL_checknumber(LuaHelper::mState, 4);
            unsigned int uTeamMask = iTeam ? 1u << iTeam : ~0u;
            const char* pcColor = luaL_optlstring(LuaHelper::mState, 5, 0, 0);
            bool bShowHud = lua_gettop(LuaHelper::mState) > 5 ? lua_toboolean(LuaHelper::mState, 6) != 0 : true;
            bool bFlash = lua_gettop(LuaHelper::mState) > 6 ? lua_toboolean(LuaHelper::mState, 7) != 0 : true;
            bool bPulse = lua_gettop(LuaHelper::mState) > 7 ? lua_toboolean(LuaHelper::mState, 8) != 0 : true;
            TargetManager::AddMarker(0, pRegion, PblHash(pcTexture), fScale, uTeamMask,
                                     PblHash(pcColor), bShowHud, bFlash, bPulse, fScale * 0.3f);
        }
    }
    return 0;
}

int MapRemoveRegionMarker(lua_State* L)
{
    const RedRegion* pRegion = (const RedRegion*)GetRegion(L, 1);
    if (pRegion)
    {
        unsigned int uTeamMask = lua_type(LuaHelper::mState, 2) <= LUA_TNIL ?
            ~0u : 1u << (int)(float)luaL_checknumber(LuaHelper::mState, 2);
        TargetManager::RemoveMarker(0, pRegion, uTeamMask);
    }
    return 0;
}

int MapAddEntityMarker(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject && lua_type(LuaHelper::mState, 2) > LUA_TNIL)
    {
        const char* pcTexture = luaL_checklstring(LuaHelper::mState, 2, 0);
        float fScale = (float)luaL_checknumber(LuaHelper::mState, 3);
        if (fScale <= 0.0f)
        {
            return 0;
        }
        int iTeam = (int)(float)luaL_checknumber(LuaHelper::mState, 4);
        unsigned int uTeamMask = iTeam ? 1u << iTeam : ~0u;
        const char* pcColor = luaL_optlstring(LuaHelper::mState, 5, 0, 0);
        bool bShowHud = lua_gettop(LuaHelper::mState) > 5 ? lua_toboolean(LuaHelper::mState, 6) != 0 : true;
        bool bFlash = lua_gettop(LuaHelper::mState) > 6 ? lua_toboolean(LuaHelper::mState, 7) != 0 : true;
        bool bPulse = lua_gettop(LuaHelper::mState) > 7 ? lua_toboolean(LuaHelper::mState, 8) != 0 : true;
        TargetManager::AddMarker(pObject, 0, PblHash(pcTexture), fScale, uTeamMask,
                                 PblHash(pcColor), bShowHud, bFlash, bPulse, fScale * 0.3f);
    }
    return 0;
}

int MapRemoveEntityMarker(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        unsigned int uTeamMask = lua_type(LuaHelper::mState, 2) <= LUA_TNIL ?
            ~0u : 1u << (int)(float)luaL_checknumber(LuaHelper::mState, 2);
        TargetManager::RemoveMarker(pObject, 0, uTeamMask);
    }
    return 0;
}

int MapAddClassMarker(lua_State* L)
{
    if (lua_type(LuaHelper::mState, 2) <= LUA_TNIL)
    {
        return 0;
    }
    const char* pcClass = luaL_checklstring(LuaHelper::mState, 1, 0);
    const char* pcTexture = luaL_checklstring(LuaHelper::mState, 2, 0);
    float fScale = (float)luaL_checknumber(LuaHelper::mState, 3);
    if (fScale <= 0.0f)
    {
        return 0;
    }
    int iTeam = (int)(float)luaL_checknumber(LuaHelper::mState, 4);
    unsigned int uTeamMask = iTeam ? 1u << iTeam : ~0u;
    const char* pcColor = luaL_optlstring(LuaHelper::mState, 5, 0, 0);
    bool bShowHud = lua_gettop(LuaHelper::mState) > 5 ? lua_toboolean(LuaHelper::mState, 6) != 0 : true;
    bool bFlash = lua_gettop(LuaHelper::mState) > 6 ? lua_toboolean(LuaHelper::mState, 7) != 0 : true;
    bool bPulse = lua_gettop(LuaHelper::mState) > 7 ? lua_toboolean(LuaHelper::mState, 8) != 0 : true;
    TargetManager::AddClassMarker(PblHash(pcClass), PblHash(pcTexture), fScale,
                                   uTeamMask, PblHash(pcColor), bShowHud, bFlash,
                                   bPulse, fScale * 0.3f);
    return 0;
}

int MapRemoveClassMarker(lua_State* L)
{
    const char* pcClass = luaL_checklstring(LuaHelper::mState, 1, 0);
    unsigned int uTeamMask = lua_type(LuaHelper::mState, 2) <= LUA_TNIL ?
        ~0u : 1u << (int)(float)luaL_checknumber(LuaHelper::mState, 2);
    TargetManager::RemoveClassMarker(PblHash(pcClass), uTeamMask);
    return 0;
}

int CreateEffect(lua_State* L)
{
    FLEffectClass* pClass = FLEffect::Get(PblHash(luaL_checklstring(LuaHelper::mState, 1, 0)));
    if (pClass)
    {
        FLEffectObject* pEffect = pClass->BuildEffect();
        if (pEffect)
        {
            lua_pushlightuserdata(LuaHelper::mState, pEffect);
            return 1;
        }
    }
    return 0;
}

int AttachEffectToMatrix(lua_State* L)
{
    FLEffectObject* pEffect = (FLEffectObject*)lua_topointer(LuaHelper::mState, 1);
    if (!pEffect)
    {
        return 0;
    }
    PblMatrix matrix;
    memcpy(&matrix, lua_touserdata(LuaHelper::mState, 2), sizeof(matrix));
    const PblMatrix* pOffset = lua_type(LuaHelper::mState, 3) <= LUA_TNIL ?
        &gMatrixIdentity : (const PblMatrix*)lua_touserdata(LuaHelper::mState, 3);
    pEffect->AttachEffectToMatrix(&matrix, *pOffset, false);
    return 0;
}

int SetEffectMatrix(lua_State* L)
{
    FLEffectObject* pEffect = (FLEffectObject*)lua_topointer(LuaHelper::mState, 1);
    if (pEffect)
    {
        PblMatrix matrix;
        memcpy(&matrix, lua_touserdata(LuaHelper::mState, 2), sizeof(matrix));
        pEffect->SetMatrix(matrix);
    }
    return 0;
}

int AddShieldStrength(lua_State* L)
{
    GameObject* pObject = _GetEntity<GameObject>(L, 1);
    if (pObject)
    {
        float fMax = pObject->GetMaxShield() + (float)luaL_checknumber(LuaHelper::mState, 2);
        if (fMax < 0.0f)
        {
            fMax = 0.0f;
        }
        pObject->SetMaxShield(fMax);
        if (pObject->GetCurShield() > fMax)
        {
            pObject->SetCurShield(fMax, true, 0);
        }
    }
    return 0;
}

int MoveCameraToEntity(lua_State* L)
{
    EntityGeometry* pEntity = _GetEntity<EntityGeometry>(L, 1);
    if (pEntity)
    {
        PblMatrix matrix = pEntity->GetMatrix();
        *(PblVector3*)&matrix.m[0][0] = PblVector3(-matrix.m[0][0], -matrix.m[0][1], -matrix.m[0][2]);
        *(PblVector3*)&matrix.m[2][0] = PblVector3(-matrix.m[2][0], -matrix.m[2][1], -matrix.m[2][2]);
        matrix.m[0][3] = 0.0f;
        matrix.m[2][3] = 0.0f;
        CameraManager::sInstance->mCurGameCamera[0]->SetMatrix(matrix);
    }
    return 0;
}

int FillAsteroidRegion(lua_State* L)
{
    const char* pcRegion = luaL_checklstring(LuaHelper::mState, 1, 0);
    const char* pcClass = luaL_checklstring(LuaHelper::mState, 2, 0);
    int iCount = (int)(float)luaL_checknumber(LuaHelper::mState, 3);
    float fMinZ = (float)luaL_checknumber(LuaHelper::mState, 6);
    float fMinY = (float)luaL_checknumber(LuaHelper::mState, 5);
    float fMinX = (float)luaL_checknumber(LuaHelper::mState, 4);
    PblVector3 vMin(fMinX, fMinY, fMinZ);
    float fMaxZ = (float)luaL_checknumber(LuaHelper::mState, 9);
    float fMaxY = (float)luaL_checknumber(LuaHelper::mState, 8);
    float fMaxX = (float)luaL_checknumber(LuaHelper::mState, 7);
    PblVector3 vMax(fMaxX, fMaxY, fMaxZ);
    EntityClass* pClass = EntityClass::Find(PblHash(pcClass));
    if (pClass)
    {
        ((AsteroidClass*)pClass)->FillRegion(pcRegion, iCount, vMin, vMax);
    }
    return 0;
}

int ScriptCB_PlayerSuicide(lua_State* L)
{
    if (GameState::GetState() == 0x8ff60339   && lua_isnumber(LuaHelper::mState, 1))
    {
        int iCamera = (int)(float)luaL_checknumber(LuaHelper::mState, 1);
        if (iCamera >= 0 && iCamera <= (int)GameLoop::mNumCameras - 1)
        {
            Controllable* pUnit = 0;
            Character* pPlayer = Character::FindPlayer(iCamera);
            if (pPlayer)
            {
                pUnit = pPlayer->mUnit;
            }
            if (!NetGame::IsEnabled())
            {
                if (pUnit)
                {
                    pUnit->Kill();
                }
            }
            else
            {
                NetGame::RequestSuicide(iCamera);
            }
        }
    }
    return 0;
}

int EnterVehicle(lua_State* L)
{
    EntityEx* pEntity = _GetEntity<EntityEx>(L, 2);
    if (!pEntity || !(pEntity->IsRtti(EntityWalker::rttiHashEntityWalker) ||
                      pEntity->IsRtti(EntityHover::rttiHashEntityHover) ||
                      pEntity->IsRtti(EntityFlyer::rttiHashEntityFlyer)))
    {
        return 0;
    }
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (pCharacter && pCharacter->mClassPtr && pCharacter->mUnit &&
        pCharacter->mClassPtr->IsRtti(EntitySoldierClass::rttiHashEntitySoldierClass))
    {
        EntitySoldier* pSoldier = (EntitySoldier*)pCharacter->mUnit->GetEntity();
        pSoldier->EnterVehicle(pEntity->GetGameObject());
    }
    return 0;
}

int ExitVehicle(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (pCharacter && pCharacter->mClassPtr &&
        pCharacter->mClassPtr->IsRtti(EntitySoldierClass::rttiHashEntitySoldierClass) &&
        pCharacter->mUnit && pCharacter->mUnit->GetEntity())
    {
        ((EntitySoldier*)pCharacter->mUnit->GetEntity())->ExitVehicle(true, true);
    }
    return 0;
}

int ForceAIOutOfVehicles(lua_State* L)
{
    Team* pTeam = Team::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (!pTeam)
    {
        return 0;
    }
    pTeam->mbAIMembersIgnoreVehicles = lua_toboolean(LuaHelper::mState, 2) != 0;
    if (pTeam->mbAIMembersIgnoreVehicles)
    {
        for (int i = 0; i < pTeam->mMemberCount; ++i)
        {
            Character* pCharacter = pTeam->GetMemberPtr(i);
            if (pCharacter->mClassPtr->IsRtti(EntitySoldierClass::rttiHashEntitySoldierClass) &&
                pCharacter->mUnit && pCharacter->mUnit->GetEntity())
            {
                ((EntitySoldier*)pCharacter->mUnit->GetEntity())->ExitVehicle(true, true);
            }
        }
    }
    return 0;
}

int SelectCharacterClass(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (pCharacter)
    {
        int iClass = 0;
        if (lua_isnumber(LuaHelper::mState, 2))
        {
            iClass = (int)(float)luaL_checknumber(LuaHelper::mState, 2);
        }
        else if (lua_isstring(LuaHelper::mState, 2))
        {
            EntityClass* pClass = EntityClass::Find(PblHash(luaL_checklstring(LuaHelper::mState, 2, 0)));
            Team* pTeam = pCharacter->mTeamPtr;
            for (iClass = 0; iClass < pTeam->GetClassCount(); ++iClass)
            {
                if (pTeam->GetClassPtr(iClass) == pClass)
                {
                    break;
                }
            }
        }
        pCharacter->SelectClass(iClass);
    }
    return 0;
}

int SpawnCharacter(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    if (pCharacter && lua_isuserdata(LuaHelper::mState, 2))
    {
        pCharacter->SelectPost(0);
        PblMatrix matrix;
        memcpy(&matrix, lua_touserdata(LuaHelper::mState, 2), sizeof(matrix));
        pCharacter->Spawn(matrix);
    }
    return 0;
}

int TogglePlanningGraphArcs(lua_State* L)
{
    unsigned int auArcs[32], auTeams[32];
    int iNumArcs = 0, iNumTeams = 0;
    GetPlanningGraphArcsFromArgs(auArcs, iNumArcs, auTeams, iNumTeams);
    if (iNumArcs || iNumTeams)
    {
        ConnectivityGraphManager::GetWorldGraph((ConnectivityGraph::ProhibitFlag)-1)
            ->ToggleDynamicArcs(auArcs, iNumArcs, auTeams, iNumTeams);
    }
    return 0;
}

int Print3D(lua_State* L)
{
    PblMatrix matrix = *(const PblMatrix*)lua_touserdata(LuaHelper::mState, 1);
    const char* pcText = luaL_checklstring(LuaHelper::mState, 2, 0);
    RedDebug::Printf3D(matrix.GetTranslation(), "%s", pcText);
    return 0;
}

int BatchChangeTeams(lua_State* L)
{
    int iFrom = (int)(float)luaL_checknumber(LuaHelper::mState, 1);
    int iTo = (int)(float)luaL_checknumber(LuaHelper::mState, 2);
    int iRequested = (int)(float)luaL_checknumber(LuaHelper::mState, 3);
    SpawnManager* pSpawns = SpawnManager::sInstance;
    int iAvailable = pSpawns->GetUnitCount(iFrom);
    if (iAvailable)
    {
        int iMoved = iRequested < iAvailable ? iRequested : iAvailable;
        pSpawns->mMaxUnitCount[iTo] = pSpawns->GetUnitCount(iTo) + iMoved;
        for (int i = iMoved - 1; i >= 0; --i)
        {
            Team* pTeam = Team::GetPtr(iFrom);
            if (i < pTeam->mMemberCount && pTeam->mMemberArray[i])
            {
                pTeam->mMemberArray[i]->SelectTeam(iTo);
            }
        }
        SpawnManager::sInstance->mMaxUnitCount[iFrom] = iAvailable - iMoved;
    }
    return 0;
}
}

EntityClass* GetEntityClassArg1()
{
    return _GetEntityClass<EntityClass>(LuaHelper::mState, 1);
}

FlagItem* GetFlagItemArg1()
{
    return _GetEntity<FlagItem>(LuaHelper::mState, 1);
}

namespace Lua_Callbacks
{

int ShowObjectiveTextPopup(lua_State* L)
{
    unsigned int uText = PblHash(luaL_checklstring(LuaHelper::mState, 1, 0));
    if (PlayerProfile::GetProfile(0)->mGameOptions.mbObjectiveDetails)
    {
        PopupText::ShowPopup(2, uText);
    }
    return 0;
}

int ShowSelectionTextPopup(lua_State* L)
{
    PopupText::ShowPopup(3, PblHash(luaL_checklstring(LuaHelper::mState, 1, 0)));
    return 0;
}

int GetEntityClassPtr(lua_State* L)
{
    EntityClass* pClass = _GetEntityClass<EntityClass>(L, 1);
    if (pClass)
    {
        lua_pushlightuserdata(LuaHelper::mState, pClass);
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int SetClassProperty(lua_State* L)
{
    EntityClass* pClass = _GetEntityClass<EntityClass>(L, 1);
    if (pClass)
    {
        const char* pcProperty = luaL_checklstring(LuaHelper::mState, 2, 0);
        const char* pcValue;
        if (lua_type(LuaHelper::mState, 3) == LUA_TBOOLEAN)
        {
            pcValue = lua_toboolean(LuaHelper::mState, 3) ? "1" : "0";
        }
        else
        {
            pcValue = luaL_checklstring(LuaHelper::mState, 3, 0);
        }
        pClass->SetProperty(PblHash(pcProperty), pcValue);
    }
    return 0;
}

int SetMapNorthAngle(lua_State* L)
{
    bool bFlipNorth = lua_gettop(LuaHelper::mState) > 1 ? lua_toboolean(LuaHelper::mState, 2) != 0 : false;
    float fNorth = (float)luaL_checknumber(LuaHelper::mState, 1) * 0.017453292f;
    HUD::ElementMap::SetNorth(fNorth, bFlipNorth);
    return 0;
}

int AICanCaptureCP(lua_State* L)
{
    CommandPost* pPost = CommandPost::FindPostByName(luaL_checklstring(LuaHelper::mState, 1, 0));
    if (pPost)
    {
        int iTeam = (int)(float)luaL_checknumber(LuaHelper::mState, 2);
        bool bCanCapture = lua_toboolean(LuaHelper::mState, 3) != 0;
        pPost->SetAICanCapture(iTeam, bCanCapture);
        pPost->mNeutralizeTimer = 0.0f;
    }
    return 0;
}

int GetFlagCarrier(lua_State* L)
{
    FlagItem* pFlag = _GetEntity<FlagItem>(LuaHelper::mState, 1);

    Character* pCarrier = pFlag ? pFlag->mOwner : 0;
    if (pCarrier)
    {
        lua_pushnumber(LuaHelper::mState, (float)(pCarrier - Character::sCharacters));
    }
    else
    {
        lua_pushnil(LuaHelper::mState);
    }
    return 1;
}

int DisableSmallMapMiniMap(lua_State*)
{
    unsigned int uiNumCam = CameraManager::sInstance->m_iNumCam;
    for (unsigned int i = 0; i < uiNumCam; ++i)
    {
        HUD::ElementMap* pMap = HUD::ElementMap::FindByIndex(i);
        if (pMap)
        {
            pMap->mAllowMiniMap = false;
            pMap->mAllowToggleOff = true;
        }
    }
    return 0;
}

int GetEffectMatrix(lua_State* L)
{
    FLEffectObject* pEffect = (FLEffectObject*)lua_topointer(LuaHelper::mState, 1);
    if (pEffect)
    {
        LuaHelper::PushObject<PblMatrix>(pEffect->m_mWorldMatrix);
        return 1;
    }
    return 0;
}

int CreateEntity(lua_State* L)
{
    EntityClass* pClass = _GetEntityClass<EntityClass>(L, 1);
    if (pClass)
    {
        EntityDesc desc;
        if (lua_isuserdata(LuaHelper::mState, 2))
        {
            memcpy(&desc.mMatrix, lua_touserdata(LuaHelper::mState, 2), sizeof(desc.mMatrix));
        }
        if (lua_isstring(LuaHelper::mState, 3))
        {
            const char* pcName = luaL_checklstring(LuaHelper::mState, 3, 0);
            desc.mNameId = PblHash(pcName);
            StringDB::Store(desc.mNameId, pcName);
        }
        Entity* pEntity = pClass->Build(desc);
        if (pEntity)
        {
            lua_pushlightuserdata(LuaHelper::mState, pEntity);
            return 1;
        }
    }
    lua_pushnil(LuaHelper::mState);
    return 1;
}

int CreateMatrix(lua_State* L)
{
    PblVector3 axis(LuaHelper::GetFloat(2), LuaHelper::GetFloat(3), LuaHelper::GetFloat(4));
    float fAngle = LuaHelper::GetFloat(1);
    PblMatrix matrix;
    D3DXMatrixRotationAxis(reinterpret_cast<D3DXMATRIX*>(&matrix), reinterpret_cast<const D3DXVECTOR3*>(&axis), fAngle);
    matrix.SetTranslation(PblVector3(LuaHelper::GetFloat(5), LuaHelper::GetFloat(6), LuaHelper::GetFloat(7)));
    if (lua_isuserdata(LuaHelper::mState, 8))
    {
        PblMatrix other = *(const PblMatrix*)lua_touserdata(LuaHelper::mState, 8);
        matrix = matrix * other;
    }
    LuaHelper::PushObject<PblMatrix>(matrix);
    return 1;
}

int GetWorldPosition(lua_State* L)
{
    EntityGeometry* pEntity = _GetEntity<EntityGeometry>(LuaHelper::mState, 1);
    if (pEntity)
    {
        PblVector3 position;
        position = pEntity->GetCollisionCenter();
        lua_pushnumber(LuaHelper::mState, position.x);
        lua_pushnumber(LuaHelper::mState, position.y);
        lua_pushnumber(LuaHelper::mState, position.z);
        return 3;
    }
    return 0;
}

int GetScreenPosition(lua_State* L)
{
    EntityGeometry* pEntity = _GetEntity<EntityGeometry>(LuaHelper::mState, 1);
    if (pEntity)
    {
        const PblVector3& position = pEntity->GetCollisionCenter();
        const PblVector3 screen = RedRenderer::TransformProjectionPointToScreenSpace(
            RedRenderer::TransformWorldPointToProjectionSpace(position));
        lua_pushnumber(LuaHelper::mState, screen.x);
        lua_pushnumber(LuaHelper::mState, screen.y);
        lua_pushnumber(LuaHelper::mState, screen.z);
        return 3;
    }
    return 0;
}

int SetMissionEndMovie(lua_State* L)
{
    luaL_checklstring(LuaHelper::mState, 1, 0);
    const char* pcMovieFile;
    switch (RedLocalizeDB::GetLanguageID())
    {
    case eLANG_FRENCH: pcMovieFile = "ingamefr.mvs"; break;
    case eLANG_GERMAN: pcMovieFile = "ingamegr.mvs"; break;
    case eLANG_ENGLISH:
    case eLANG_SPANISH:
    case eLANG_ITALIAN:
    case eLANG_JAPANESE:
    case eLANG_UK: pcMovieFile = "ingame.mvs"; break;
    default: pcMovieFile = "ingame.mvs"; break;
    }
    const char* pcEndFile = luaL_checklstring(LuaHelper::mState, 2, 0);
    EndDisplay::Instance()->SetEndMovie(pcMovieFile, pcEndFile);
    return 0;
}

int CanCharacterInteractWithFlag(lua_State* L)
{
    Character* pCharacter = Character::GetPtr((int)(float)luaL_checknumber(LuaHelper::mState, 1));
    bool bCanInteract = pCharacter && !pCharacter->mRemote && pCharacter->TimeSinceLastVehicleOrRemoteChange() > 0.3f;
    lua_pushboolean(LuaHelper::mState, bCanInteract);
    return 1;
}

int AttachEffectToObject(lua_State* L)
{
    FLEffectObject* pEffect = (FLEffectObject*)lua_topointer(LuaHelper::mState, 1);
    if (pEffect)
    {
        EntityGeometry* pEntity = _GetEntity<EntityGeometry>(LuaHelper::mState, 2);
        const char* pcBone = luaL_optlstring(LuaHelper::mState, 3, 0, 0);
        const PblMatrix* pOffset = lua_type(LuaHelper::mState, 4) <= LUA_TNIL ?
            &gMatrixIdentity : (const PblMatrix*)lua_touserdata(LuaHelper::mState, 4);
        pEffect->AttachEffectToObject(pEntity, PblHash(pcBone), *pOffset, true);
    }
    return 0;
}

int FillAsteroidPath(lua_State* L)
{
    const char* pcPath = luaL_checklstring(LuaHelper::mState, 1, 0);
    float fDensity = (float)luaL_checknumber(LuaHelper::mState, 2);
    const char* pcClass = luaL_checklstring(LuaHelper::mState, 3, 0);
    int iCount = (int)(float)luaL_checknumber(LuaHelper::mState, 4);
    PblVector3 vMin(LuaHelper::GetFloat(5), LuaHelper::GetFloat(6), LuaHelper::GetFloat(7));
    PblVector3 vMax(LuaHelper::GetFloat(8), LuaHelper::GetFloat(9), LuaHelper::GetFloat(10));
    EntityClass* pClass = EntityClass::Find(PblHash(pcClass));
    if (pClass)
    {
        ((AsteroidClass*)pClass)->FillPath(pcPath, fDensity, iCount, vMin, vMax);
    }
    return 0;
}

int GetPathPoint(lua_State* L)
{
    const RedPath* pPath = RedPath::Find(PblHash(luaL_checklstring(LuaHelper::mState, 1, 0)));
    if (pPath)
    {
        int iPoint = lua_isnumber(LuaHelper::mState, 2) ? (int)(float)luaL_checknumber(LuaHelper::mState, 2) : 0;
        const PblQuaternion& qRot = pPath->GetPointRotation(iPoint);
        PblQuaternion qInverse(qRot._fS, -qRot._fX, -qRot._fY, -qRot._fZ);
        const PblVector3& vPoint = pPath->GetPointPosition(iPoint);
        PblMatrix matrix;
        {
            D3DXQUATERNION qUnit;
            D3DXMatrixRotationQuaternion(reinterpret_cast<D3DXMATRIX*>(&matrix), D3DXQuaternionNormalize(&qUnit, reinterpret_cast<const D3DXQUATERNION*>(&qInverse)));
        }
        matrix.m[3][0] = vPoint.x;
        matrix.m[3][1] = vPoint.y;
        matrix.m[3][2] = vPoint.z;
        *(PblVector3*)&matrix.m[0][0] = PblVector3(-matrix.m[0][0], -matrix.m[0][1], -matrix.m[0][2]);
        matrix.m[3][3] = 1.0f;
        matrix.m[0][3] = 0.0f;
        *(PblVector3*)&matrix.m[2][0] = PblVector3(-matrix.m[2][0], -matrix.m[2][1], -matrix.m[2][2]);
        matrix.m[2][3] = 0.0f;
        LuaHelper::PushObject<PblMatrix>(matrix);
        return 1;
    }
    lua_pushnil(LuaHelper::mState);
    return 1;
}
}
