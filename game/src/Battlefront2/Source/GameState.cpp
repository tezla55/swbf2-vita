void R0LoadWait();
extern "C" void R0MemLogTag(const char* tag);
extern "C" {
void Stage2Log(const char* fmt, ...);
double Stage2NowMs(void);
void Stage4Boot(const char* stage, int line);
}
extern "C" void Stage2SndVM(const char* tag);

extern "C" {
void Stage2Log(const char* fmt, ...);
double Stage2NowMs();
void Stage2AddSimMs(double ms);
void Stage2AddHarnMs(double ms);
void Stage2Frame(float deltaTime, float missionTime);
void Stage2CountSoldierSpawn();
void Stage2CountSoldierDeath();
void Stage2CountDamage();
void Stage2FreeFallback(void* block, void* ra0, void* ra1);
void Stage4StatusSetMission(const char* mission);
void Stage4StatusEvent(const char* what);
}
extern bool g_bNoRender;
#include <vector>

#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>
#include "PerformanceTimer.h"
#include "CommandPost.h"

#include <process.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "GameState.h"
#include "FL_TTY.h"
#include "GameLoop.h"
#include "BonusManager.h"
#include "CollisionManager.h"
#include "NetGame.h"
#include "NetSetup.h"
#include "ShellLoop.h"
#include "CollisionBody.h"
#include "GameMemory.h"
#include "GameMovie.h"
#include "GameSound.h"
#include "GameSoundEngine.h"
#include "GameModel.h"
#include "LoadDisplay.h"
#include "MissionLog.h"
#include "StringDB.h"
#include "DownloadableContent.h"
#include "LuaHelper.h"
#include "HUDManager.h"
#include "Battlefront2/Platform/Pc/pcSpawnDisplay.h"
#include "ConnectivityGraph.h"
#include "DustEffect.h"
#include "EntityFormation.h"
#include "EntityPath.h"
#include "EntityPathFollower.h"
#include "FishEffect.h"
#include "FlagItem.h"
#include "FlashyTextElement.h"
#include "FLEffect.h"
#include "FLGuiManager.h"
#include "FLInputManager.h"
#include "GamePath.h"
#include "HeroMessageDisplay.h"
#include "ItemTimerDisplay.h"
#include "LeafEffect.h"
#include "LuaMemory.h"
#include "NameDisplay.h"
#include "PropGenerator.h"
#include "ReticuleDisplay.h"
#include "RumbleRegion.h"
#include "SkyObject.h"
#include "SoldierAnimatorLowRes.h"
#include "PauseMenu.h"
#include "SoldierAnimatorClass.h"
#include "StatusDisplay.h"
#include "Thread.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Application/RedPath.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"

#include <yvals.h>
#include "RedEngineFL/Memory/RedMemory.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "SoundFL/source/sndbus.h"

#include "PebbleFL/Common/PblFile.h"

#include "PebbleFL/Common/PblRandom.h"
#include "RedEngineFL/Application/Renderable.h"
#include "RedEngineFL/Application/pc/pcRedDropShadow.h"
#include "RedEngineFL/Application/pc/pcRedParticle.h"
#include "RedEngineFL/Graphics/PC/pcRedAutoSettings.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Interface/RedFont.h"
#include "RedEngineFL/Interface/RedGlyphCacheElement.h"
#include "RedEngineFL/Util/RedWarning.h"
#include "AIVisRegion.h"
#include "Cloth.h"
#include "RedEngineFL/Util/ext/IAllocator.h"
#include "DamageRegion.h"
#include "EntitySoldier.h"

#include "Explosion.h"
#include "OrdnanceBeacon.h"
#include "OrdnanceBeam.h"
#include "OrdnanceBullet.h"
#include "OrdnanceEmitter.h"
#include "OrdnanceFatRay.h"
#include "OrdnanceGrapplingHook.h"
#include "OrdnanceGrenade.h"
#include "OrdnanceHaywire.h"
#include "OrdnanceLaser.h"
#include "OrdnanceMeleeThrow.h"
#include "OrdnanceMissile.h"
#include "OrdnanceShell.h"
#include "OrdnanceSticky.h"
#include "OrdnanceTowCable.h"
#include "WeaponAreaEffect.h"
#include "WeaponBinoculars.h"
#include "WeaponCannon.h"
#include "WeaponCatapult.h"
#include "WeaponDestruct.h"
#include "WeaponDetonator.h"
#include "WeaponDisguise.h"
#include "WeaponDispenser.h"
#include "WeaponGrapplingHook.h"
#include "WeaponGrenade.h"
#include "WeaponInvisibility.h"
#include "WeaponLaser.h"
#include "WeaponLauncher.h"
#include "WeaponMelee.h"
#include "WeaponMeleeThrow.h"
#include "WeaponRemote.h"
#include "WeaponRepair.h"
#include "WeaponShield.h"
#include "WeaponTowCable.h"

#include "EntityProp.h"
#include "EntityPropAnimated.h"
#include "EntityBuilding.h"
#include "EntityBuildingAnimated.h"
#include "EntityBuildingAnimatedArmed.h"
#include "EntityBuildingArmed.h"
#include "EntityBuildingArmedDynamic.h"
#include "EntityDoor.h"
#include "EntityTrap.h"
#include "EntityDroid.h"
#include "EntityWalker.h"
#include "EntityDroideka.h"
#include "EntityFlyer.h"
#include "EntityCarrier.h"
#include "EntityHover.h"
#include "EntityPortableTurret.h"
#include "EntityDefenseGridTurret.h"
#include "EntitySoundStatic.h"
#include "EntitySoundStream.h"
#include "CommandBuilding.h"
#include "CommandBuildingArmed.h"
#include "CommandBuildingAnimatedArmed.h"
#include "CommandHover.h"
#include "CommandWalker.h"
#include "CommandFlyer.h"
#include "VehicleSpawn.h"
#include "PowerupStation.h"
#include "PowerupItem.h"
#include "EntityMine.h"
#include "GrassPatch.h"
#include "LeafPatch.h"
#include "Godray.h"
#include "EntityLight.h"
#include "EntityHologram.h"
#include "EntityEffect.h"
#include "Asteroid.h"
#include "EntityRemoteTerminal.h"
#include "ControllerManager.h"
#include "Damageable.h"
#include "FlyRegion.h"
#include "FoleyFXRegion.h"
#include "EntitySound.h"
#include "ParticleSystem.h"
#include "PatrolPath.h"
#include "PlayerProfile.h"
#include "ScreenTransition.h"
#include "TentacleSimulator.h"
#include "TriggerSoundRegion.h"

#include "RedEngineFL/Util/ext/types.h"

#include "LoadUtil.h"

#include "LuaCallbacks.h"

#include "AIUtil.h"

#include "FirstPerson.h"

#include "BirdEffect.h"
#include "Chunk.h"
#include "TriggerRegionManager.h"

#include "CameraManager.h"

#include "RedEngineFL/Application/pc/pcRedDebug.h"
#include "Steam/gfGalaxy.h"

#include "CommandPostManager.h"
#include "BootDisplay.h"
#include "BoundaryManager.h"
#include "CaptureDisplay.h"
#include "ChangeClassDisplay.h"
#include "CollisionMesh.h"
#include "LockOnManager.h"
#include "LuaScript.h"
#include "MessageDisplay.h"
#include "MuzzleFlash.h"
#include "ParticleEmitter.h"
#include "SpectatorDisplay.h"
#include "StatIconDisplay.h"
#include "Tracker.h"
#include "RedEngineFL/Interface/RedInterfaceElement.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"
#include "RedEngineFL/Application/pc/pcRedShadowProxy.h"
#include "PebbleFL/Common/PblRegion.h"

#include "RedEngineFL/Application/RedTerrain.h"
#include "LuaEvent.h"
#include "RedEngineFL/Interface/RedIFScreen.h"

#include "RedEngineFL/Util/RedAnimation.h"
#include "RedEngineFL/Graphics/RedModel.h"

#include "SoundDebugDisplay.h"
#include "GameVoiceChat.h"
#include "GameVoiceChatNode.h"
#include "PebbleFL/Common/PblJournal.h"

namespace std
{
__declspec(noreturn) void __cdecl _Xbad_alloc();
__declspec(noreturn) void __cdecl _Xlength_error(const char*);
}

namespace DownloadableContent
{
bool IsDownloadableContent();
}

namespace LuaHelper
{
bool OpenScript(char const* pName);

bool CallGlobalProc(char const* pName);
}

namespace Lua_Callbacks
{
void InitMission();
}

namespace PropGenerator
{
    void Init();
}

namespace SkyManager
{
    void Init();
}

namespace FLRenderer
{
    void Init(bool bUberMode);
}

namespace RedInputManager
{
    void Init();
}

namespace RedInputManager
{
    void Cleanup();
}

namespace SaveGameManager
{
    void Init(bool bForceNoSaveDevice);
}

namespace StatsManager
{
    void Init();
}

class CustomContent
{
public:
    static void Create(bool bMission);
};

namespace MuzzleFlash
{
    bool Init();
}

namespace RedMissionLog
{
    void Init();
}
namespace RedProfile
{
    void Init();
}

class RedVertexCache
{
public:
    static void Init();
};
class RedFootprintManager : public RedVertexCache
{
public:
    static void Init();
};

bool gDrawFlyerShadows = true;

int WORLD_EXTENTS = 0x400;

bool CommandPost::sEnableVO = true;

bool EntitySoldier::sEnableAnnouncementVO = true;

bool EntitySoldier::sEnableMusic = true;

namespace FrameUpdate
{
    void Update();
}

namespace PblProfile
{
    void EndFrame();
}
namespace PblProfile
{
    void StartFrame();
}
namespace RedProfile
{
    void DisplayCountersByGroup();
}

namespace QOSDisplay
{
    void Reset();
}

namespace RedMissionLog
{
    void Reset();
}
namespace RedProfile
{
    void Cleanup();
}
namespace StatsManager
{
    void Cleanup();
}
namespace ReserveManager
{
    void Reset();
}
namespace SkyManager
{
    void Reset();
}

namespace SaveGameManager
{
    void Cleanup();
}
namespace GameVoiceChat
{
    unsigned int GetNumNodes();
}

extern int gNetSetup_errState;

GameState::State* _pNextState;

bool _bDoChangeState;

unsigned int mNextStateHash;

unsigned int mCurrentStateHash;

GameState::MissionState _MissionState;

GameState::ShellState _ShellState;

GameState::State* _pCurrentState;

GameState::MissionState::State* GameState::MissionState::_pCurrentState;

bool gDisableNetworkOnCleanup;

bool sKioskMode;

bool sbDidOneTimeInit;

namespace GameState
{

PblTimeBase _TimeBase;

PblTimeBase _TotalTimeBase;

PblTimeBase _SystemTimeBase;
}

PblTimeBase::Stamp SystemTimeStamp;

PblTimeBase::Stamp AppTimeStamp;

PblTimeBase::Stamp TotalTimeStamp;

float sDeltaTime;

float sSystemDeltaTime;

LARGE_INTEGER perfCount;

LARGE_INTEGER oldPerfCount;

__int64 maxAdvanceTicks;

__int64 normalAdvanceTicks;

float g_fFrameRateScale;

bool sIgnoreNextTime;

bool gMemoryPoolErrors;

namespace GameState
{

    int sNumFontsLoaded;
}

LARGE_INTEGER Frequency;

void GameState::OneTimeInit()
{
    if (sbDidOneTimeInit)
    {
        return;
    }

    sbDidOneTimeInit = true;
    TotalTimeStamp.Mark(&_TotalTimeBase);

    PlayerPrefs::InitAll();
    NetGame::Init();
    RedInputManager::Init();
    RedRenderer::InitStatic();

    PblPerformanceTimer::Init();

    RedRenderer::OpenDynamic();
    RedRenderer::SetTimeBase(&_TimeBase);

    if (!GameSoundEngine::Init(0, true))
    {
        RedWarning::SetLogData(RedWarning::RED_SEVERITY_FATAL, "Source\\GameState.cpp", 804,
                               "Oct 19 2017", "14:22:39");
        RedWarning::LogMessage("Could not initialize sound engine!");
        RedWarning::DialogBoxMessage("Could not initialize sound engine!");
        _exit(0);
    }

    TTYInit(80, 80);

    QueryPerformanceFrequency(&Frequency);
    maxAdvanceTicks = Frequency.QuadPart;
    normalAdvanceTicks = Frequency.QuadPart >> 4;

    CloseJournal();
}

void GameState::OneTimeCleanup()
{
    if (!sbDidOneTimeInit)
    {
        return;
    }

    sbDidOneTimeInit = false;
    GameSoundEngine::Term(true);
    RedRenderer::CleanupStatic();
    RedInputManager::Cleanup();
}

void GameState::UpdateTime()
{
    if (g_bNoRender)
    {
        Sleep(1);
    }

    if (netInShell ? netEnabled : netEnabledNext)
    {
        NetGame::FrameLock();
    }

    __int64 iDeltaTicks = 0;

    if (!(g_fFixedRate > 0.0f))
    {
        const __int64 iMinTicks = Frequency.QuadPart / 80;
        do
        {
            QueryPerformanceCounter(&perfCount);
            iDeltaTicks = perfCount.QuadPart - oldPerfCount.QuadPart;
            if (iDeltaTicks < iMinTicks)
            {
                int iSleep = -15 - (int)((double)(unsigned __int64)(iMinTicks - iDeltaTicks)
                                         * -1000.0 / (double)Frequency.QuadPart);
                if (iSleep > 0)
                {
                    Sleep(iSleep);
                }
            }
        } while (iDeltaTicks < iMinTicks);

        if (iDeltaTicks > maxAdvanceTicks)
        {
            iDeltaTicks = normalAdvanceTicks;
        }

        if (g_fFrameRateScale > 0.0f)
        {
            iDeltaTicks = (__int64)((float)iDeltaTicks * g_fFrameRateScale + 0.5f);
        }

        if (!GameLoop::sPauseMode)
        {
            _TimeBase.AdvanceTicks(iDeltaTicks);
        }
        _SystemTimeBase.AdvanceTicks(iDeltaTicks);

        oldPerfCount = perfCount;
    }
    else
    {
        float fDeltaTime = 1.0f / g_fFixedRate;
        if (g_fFrameRateScale > 0.0f)
        {
            fDeltaTime = g_fFrameRateScale * fDeltaTime;
        }

        if (!GameLoop::sPauseMode)
        {
            _TimeBase.AdvanceTime(fDeltaTime);
        }
        _SystemTimeBase.AdvanceTime(fDeltaTime);
    }

    if (!sIgnoreNextTime)
    {
        _TotalTimeBase.AdvanceTicks(iDeltaTicks);
    }
    sIgnoreNextTime = false;

    sDeltaTime = AppTimeStamp.GetElapsed();
    sSystemDeltaTime = SystemTimeStamp.GetElapsed();

    float fMaxDeltaTime = (netInShell ? netEnabled : netEnabledNext) ? 1.0f : 0.1f;
    if (sDeltaTime > fMaxDeltaTime)
    {
        sDeltaTime = fMaxDeltaTime;
    }
    if (sSystemDeltaTime > fMaxDeltaTime)
    {
        sSystemDeltaTime = fMaxDeltaTime;
    }

    AppTimeStamp.Mark();
    SystemTimeStamp.Mark();
}

void GameState::SetState(unsigned int uiState)
{
    Stage2Log("STATE -> %08x", uiState);
    _bDoChangeState = true;
    switch (uiState)
    {
    case 0x8FF60339:
        _pNextState = &_MissionState;
        mNextStateHash = 0x8FF60339  ;
        break;
    case 0x11E1FC01:
        _pNextState = &_ShellState;
        mNextStateHash = 0x11E1FC01  ;
        break;
    case 0:
        _pNextState = 0;
        mNextStateHash = 0;
        break;
    default:
        _bDoChangeState = false;
        break;
    }
}

unsigned int GameState::GetState()
{
    return mCurrentStateHash;
}

bool GameState::Update()
{
    if (_bDoChangeState)
    {

        _SetState(_pNextState);
        _bDoChangeState = false;
        _pNextState = 0;
    }

    if (_pCurrentState)
    {
        PblProfile::StartFrame();
        FrameUpdate::Update();
        UpdateTime();
        _pCurrentState->Update(sDeltaTime, sSystemDeltaTime);
        PblProfile::EndFrame();
        return true;
    }
    return false;
}

void GameState::_SetState(State* pState)
{
    State* pOld = _pCurrentState;
    if (pOld)
    {
        pOld->Exit();
    }

    _pCurrentState = pState;
    mCurrentStateHash = mNextStateHash;
    mNextStateHash = 0;

    if (pState)
    {
        pState->Enter();
    }
}

namespace SaveGameManager
{

    unsigned int mReqSaveFile2Data;
}

namespace SaveGameManager
{
    extern void (*mOnDone)();
}
namespace SaveGameManager
{

    unsigned int mReqSaveFile2Size;
}
namespace SaveGameManager
{

    unsigned int mReqSaveFile1Data;
}
namespace SaveGameManager
{

    unsigned int mReqSaveFile1Size;
}
namespace SaveGameManager
{

    bool mForceNoSaveDevice;
}
namespace PblBuildType
{

    bool gCreateMemoryProfile;
}

namespace SaveGameManager
{

void Init(bool bForceNoSaveDevice)
{
    SaveGameManager::mOnDone = 0;
    SaveGameManager::mReqSaveFile2Data = 0;
    SaveGameManager::mReqSaveFile1Data = 0;
    SaveGameManager::mReqSaveFile2Size = 0;
    SaveGameManager::mReqSaveFile1Size = 0;
    SaveGameManager::mForceNoSaveDevice = bForceNoSaveDevice;
}
}

void GameState::CreateBaseExplosionClasses()
{
    new ExplosionClass(PblHash("explosion"));
}

void GameState::CreateBaseOrdnanceClasses()
{
    new OrdnanceLaserClass(PblHash("bolt"));
    new OrdnanceBeaconClass(PblHash("beacon"));
    new OrdnanceBeamClass(PblHash("beam"));
    new OrdnanceBulletClass(PblHash("bullet"));
    new OrdnanceEmitterClass(PblHash("emitterordnance"));
    new OrdnanceFatRayClass(PblHash("fatray"));
    new OrdnanceGrapplingHookClass(PblHash("grapplinghook"));
    new OrdnanceGrenadeClass(PblHash("grenade"));
    new OrdnanceHaywireClass(PblHash("haywire"));
    new OrdnanceLaserClass(PblHash("laser"));
    new OrdnanceMeleeThrowClass(PblHash("meleethrowordnance"));
    new OrdnanceMissileClass(PblHash("missile"));
    new OrdnanceShellClass(PblHash("shell"));
    new OrdnanceStickyClass(PblHash("sticky"));
    new OrdnanceTowCableClass(PblHash("towcable"));
}

void GameState::CreateBaseWeaponClasses()
{
    new WeaponCannonClass(PblHash("weapon"));
    new WeaponAreaEffectClass(PblHash("areaeffectweapon"));
    new WeaponBinocularsClass(PblHash("binoculars"));
    new WeaponCannonClass(PblHash("cannon"));
    new WeaponCatapultClass(PblHash("catapult"));
    new WeaponDestructClass(PblHash("destruct"));
    new WeaponDetonatorClass(PblHash("detonator"));
    new WeaponDisguiseClass(PblHash("disguise"));
    new WeaponDispenserClass(PblHash("dispenser"));
    new WeaponGrapplingHookClass(PblHash("grapplinghookweapon"));
    new WeaponGrenadeClass(PblHash("grenade"));
    new WeaponInvisibilityClass(PblHash("invisibility"));
    new WeaponLaserClass(PblHash("laser"));
    new WeaponLauncherClass(PblHash("launcher"));
    new WeaponRepairClass(PblHash("repair"));
    new WeaponMeleeClass(PblHash("melee"));
    new WeaponMeleeThrowClass(PblHash("meleethrow"));
    new WeaponRemoteClass(PblHash("remote"));
    new WeaponShieldClass(PblHash("shield"));
    new WeaponTowCableClass(PblHash("towcableweapon"));
}

void GameState::CreateBaseEntityClasses()
{
    new EntityPropClass(PblHash("prop"));
    new EntityPropClass(PblHash("building"));
    new EntityPropAnimatedClass(PblHash("animatedprop"));
    new EntityBuildingClass(PblHash("destructablebuilding"));
    new EntityBuildingAnimatedClass(PblHash("animatedbuilding"));
    new EntityBuildingAnimatedArmedClass(PblHash("armedanimatedbuilding"));
    new EntityBuildingArmedClass(PblHash("armedbuilding"));
    new EntityBuildingArmedDynamicClass(PblHash("armedbuildingdynamic"));
    new EntityDoorClass(PblHash("door"));
    new EntityTrapClass(PblHash("trap"));
    new EntitySoldierClass(PblHash("soldier"));
    new EntityDroidClass(PblHash("droid"));
    new EntityWalkerClass(PblHash("walker"));
    new EntityDroidekaClass(PblHash("walkerdroid"));
    new EntityFlyerClass(PblHash("flyer"));
    new EntityCarrierClass(PblHash("carrier"));
    new EntityHoverClass(PblHash("hover"));
    new EntityHoverClass(PblHash("treaded"));
    new EntityPortableTurretClass(PblHash("portableturret"));
    new EntityDefenseGridTurretClass(PblHash("defensegridturret"));
    new EntitySoundStaticClass(PblHash("SoundAmbienceStatic"));
    new EntitySoundStreamClass(PblHash("SoundAmbienceStreaming"));
    new CommandBuildingClass(PblHash("commandpost"));
    new CommandBuildingArmedClass(PblHash("commandarmedbuilding"));
    new CommandBuildingAnimatedArmedClass(PblHash("commandarmedanimatedbuilding"));
    new CommandHoverClass(PblHash("commandhover"));
    new CommandWalkerClass(PblHash("commandwalker"));
    new CommandFlyerClass(PblHash("commandflyer"));
    new VehicleSpawnClass(PblHash("vehiclespawn"), false);
    new VehicleSpawnClass(PblHash("vehiclepad"), true);
    new PowerupStationClass(PblHash("powerupstation"));
    new PowerupItemClass(PblHash("powerupitem"));
    new EntityMineClass(PblHash("mine"));
    new DustEffectClass(PblHash("dusteffect"));
    new CloudClusterClass(PblHash("cloudcluster"));
    new GrassPatchClass(PblHash("grasspatch"));
    new LeafPatchClass(PblHash("leafpatch"));
    new GodrayClass(0xBA5B0537u  );
    new EntityLightClass(PblHash("light"));
    new EntityHologramClass(PblHash("hologram"));
    new RumbleEffectClass(PblHash("rumbleeffect"));
    new EntityEffectClass(PblHash("effectprop"));
    new AsteroidClass(PblHash("asteroid"));
    new EntityClothClass(PblHash("cloth"));
    new EntityRemoteTerminalClass(PblHash("remoteterminal"));
    new FlagItemClass(PblHash("flag"));
}

namespace RedLocalizeDB { bool R0SkipStockText(const char* pcModCore); void R0LocalizeFinish(); }
void GameState::PreStateInit(bool bMission)
{
    Stage2Log("PRESTATE enter mission=%d", (int)bMission);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    Stage2SndVM("PRESTATE-enter");
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    GameMemory::BuildHeaps(!bMission);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    Stage2Log("PRESTATE BuildHeaps ok");
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    Stage2SndVM("PRESTATE-after-heaps");
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedSetCurrentHeap(GameMemory::ApplicationHeap);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    OneTimeInit();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    Stage2Log("PRESTATE OneTimeInit ok");
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    Stage2SndVM("PRESTATE-after-onetimeinit");
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    if (!sKioskMode)
    {
        sIgnoreNextTime = true;
    }

    gDrawFlyerShadows = true;
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    PblRandom::SetGlobalSeed(0);
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    RedMissionLog::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    MissionLog::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    GameState::sNumFontsLoaded = 0;
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedSetCurrentHeap(GameMemory::RunTimeHeap);
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    if (pProfile)
    {
        pProfile->mPCOptions.ApplyPreLoadSettings();
    }

    DownloadableContent::SetCurrentMission(GameLoop::mMissionScriptHash);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    LuaHelper::InitState();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedProfile::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    HUD::Manager::Open();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    Lua_Callbacks::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    StringDB::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    if (bMission)
    {
        unsigned int uiMissionHash = GameLoop::mMissionScriptHash;
        Stage2Log("MISSION opening MISSION.lvl (script %s)", GameLoop::mMissionScript);
        R0LoadWait();
        R0MemLogTag("mission");
        if (!LoadUtil::ReadDataFile("MISSION.lvl", 0, 0, &uiMissionHash, 1, 0))
        {
            RedTexture::Init();
            RedRenderer::Init();
            RedWarning::SetLogData(RedWarning::RED_SEVERITY_FATAL, "Source\\GameState.cpp", 1278,
                                   "Oct 19 2017", "14:22:39");
            RedWarning::LogMessage("Could not open mission.lvl");
            RedWarning::DialogBoxMessage("Could not open mission.lvl");
            _exit(0);
        }

        bool bOpened = LuaHelper::OpenScript(GameLoop::mMissionScript);
        Stage2Log("MISSION OpenScript(%s) = %d", GameLoop::mMissionScript, (int)bOpened);
        if (!bOpened)
        {
            char acName[256] = { 0 };
            _snprintf(acName, sizeof(acName), "MISSION\\%s.lvl", GameLoop::mMissionScript);
            if (LoadUtil::ReadDataFile(acName, 0, 0, 0, 0, 0))
            {
                bOpened = LuaHelper::OpenScript(GameLoop::mMissionScript);
            }
            else
            {
                RedWarning::SetLogData(RedWarning::RED_SEVERITY_FATAL, "Source\\GameState.cpp",
                                       1291, "Oct 19 2017", "14:22:39");
                RedWarning::LogMessage("Could not open %s", acName);
                RedWarning::DialogBoxMessage("Could not open %s", acName);
                _exit(0);
            }
        }

        WORLD_EXTENTS = 0x400;

        if (bOpened)
        {
            Lua_Callbacks::InitMission();
            LuaHelper::CallProc("ScriptPreInit");
        }
    }

    RedTexture::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedRenderer::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    if (!pProfile->mInitialized)
    {
        pProfile->mPCOptions.renderOptions = RedAutoSettings::GetRenderOptions();
    }

    GameSoundEngine::Create();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    CommandPost::sEnableVO = true;
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    EntitySoldier::sEnableMusic = true;
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    EntitySoldier::sEnableAnnouncementVO = true;
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    FLInputManager::InitCustomFontData();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedFont::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedGlyphCacheElement::InitPool(0x1770);
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    if (!bMission)
    {
        GameMovie::Create(GameMemory::RunTimeHeap);
    }

    SaveGameManager::Init(PblBuildType::gCreateMemoryProfile);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedRenderer::SetFogEnable(true);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedRenderer::SetSky(1);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedVertexCache::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedParticleRenderer::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedFootprintManager::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedDropShadowManager::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    FLInputManager::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    GuiManager::InitAll();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    ScreenTransition::Create();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    StatsManager::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    ParticleSystem::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    ClothData::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    TentacleSimulator::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    AcklayData::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    CreateBaseExplosionClasses();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    CreateBaseOrdnanceClasses();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    CreateBaseWeaponClasses();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    CreateBaseEntityClasses();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    WeaponMeleeClass::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    new SoundStaticRegionFactory();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new SoundStreamRegionFactory();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new SoundSpaceRegionFactory();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new TriggerSoundRegionFactory();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new FoleyFXRegionFactory();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new FlyRegionManager();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new RumbleRegionManager();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new DamageRegionFactory();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new AIVisRegionManager();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new EntityFormationFactory();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new EntityPathFactory();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new EntityPath::BranchRegionFactory();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    new AI::PatrolPathFactory();
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    Stage2Log("PRESTATE factories done");
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    ControllerManager::Reset();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    NetGame::Create(bMission);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    Stage2Log("PRESTATE NetGame ok");
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    CustomContent::Create(bMission);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    Stage2Log("PRESTATE content ok");
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    JournalStartTimes();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    PblRandom::SetGlobalSeed((unsigned int)_time64(0));
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    if (bMission)
    {
        PblVector3 vMax((float)WORLD_EXTENTS, 0.0f, (float)WORLD_EXTENTS);
        PblVector3 vMin((float)-WORLD_EXTENTS, 0.0f, (float)-WORLD_EXTENTS);
        CollisionManager::Create(vMin, vMax);

        ChunkClusterManager::Create();
        TriggerRegionManager::Create();
        DamageRegion::Create();
        CommandPost::Create();
        MuzzleFlash::Init();
        LeafParticleManager::Create();
        BirdParticleManager::Create();
        FishParticleManager::Create();
        ControllerManager::Init();
        AIUtil::Init();
        ConnectivityGraphManager::Init();
    }

    Damageable::StaticInit();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    NetGame::EnterClient();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    FlashyTextManager::Init(bMission);
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    if (bMission)
    {
        PauseMenu::Init();
        PropGenerator::Init();
    }

    SkyManager::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    NetGame::LeaveClient();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    NetGame::EnterClient();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    FLRenderer::Init(AIUtil::IsUberMode());
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    CameraManager::Create(GameLoop::GetNumCameras());
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    FLEffect::InitAll(bMission);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    NetGame::LeaveClient();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    CommandPostManager::Create();
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    RedDebug::Init();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    FirstPerson::PreInit();
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    if (bMission && DownloadableContent::IsDownloadableContent())
    {
        char acModCore[300];
        LoadUtil::MakeFullName("core.lvl", LoadUtil::FILE_TYPE_NONE, acModCore, sizeof(acModCore), true);
        if (RedLocalizeDB::R0SkipStockText(acModCore)) RedLocalizeDB::SetSkipCount(1);
    }

    LoadUtil::ReadDataFile("core.lvl", 0, 0, 0, 0, 0);
    Stage4Boot("PRESTATE-TAIL", __LINE__);

    if (bMission && DownloadableContent::IsDownloadableContent())
    {
        PblFile file;
        char acFullName[300];
        LoadUtil::MakeFullName("core.lvl", LoadUtil::FILE_TYPE_NONE, acFullName,
                               sizeof(acFullName), true);
        if (file.Open(acFullName, false, false, true))
        {
            LoadUtil::ReadDataFile(file, 0, 0, 0, 0, 0);
            file.Close();
        }
    }
    RedLocalizeDB::R0LocalizeFinish();

    LoadUtil::ReadDataFile("common.lvl", 0, 0, 0, 0, 0);
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    RedFont::PostCommonInit();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    GameSoundEngine::InitializeBusGains();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    gSoundEnabled = true;
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    LoadDisplay::Create();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    LoadDisplay::sInstance->Begin();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    GameSound::InitDeferred();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    NetGame::EnterClient();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    NetGame::LeaveClient();
    Stage4Boot("PRESTATE-TAIL", __LINE__);
    if (bMission)
    {
        RedRenderer::SetFogEnable(true);
    }
    else
    {
        RedRenderer::SetFogEnable(false);
    }
}

GamePath* AI::PatrolPathFactory::CreatePath() const
{
    return new PatrolPath();
}

GamePath* EntityPathFactory::CreatePath() const
{
    return new EntityPath();
}

void* SoundStaticRegionFactory::CreateRegion(RedRegionDesc& desc, const char* pcName) const
{
    EntitySoundStaticClass soundClass(0xEDE52A96);
    return EntitySoundClass::CreateSoundFromRegion(desc, pcName, GetPrefix(), soundClass);
}

void* SoundStreamRegionFactory::CreateRegion(RedRegionDesc& desc, const char* pcName) const
{
    EntitySoundStreamClass soundClass(0x93D6C380);
    return EntitySoundClass::CreateSoundFromRegion(desc, pcName, GetPrefix(), soundClass);
}

bool IsNetObjectFeatureEnabled()
{
    return false;
}

GamePath* EntityFormationFactory::CreatePath() const
{
    return new EntityFormation();
}

void GameState::State::Enter()
{
}

void GameState::State::Update(float, float)
{
}

void GameState::State::Exit()
{
}

void GameState::MissionState::State::Enter()
{
}

void GameState::MissionState::State::Update(float, float)
{
}

void GameState::MissionState::State::Exit()
{
}

void GameState::MissionState::PlayState::State::Enter()
{
}

void GameState::MissionState::PlayState::State::Update(float, float)
{
}

void GameState::MissionState::PlayState::State::Exit()
{
}

void GameState::MissionState::SetState(unsigned int uiState)
{
    switch (uiState)
    {
    case 0:
        _SetState(0);
        break;
    case 0xc2cbd863:
        _SetState(&_PlayState);
        break;
    }
}

void GameState::MissionState::_SetState(State* pState)
{
    if (pState == _pCurrentState)
    {
        return;
    }
    if (_pCurrentState)
    {
        _pCurrentState->Exit();
    }
    _pCurrentState = pState;
    if (pState)
    {
        pState->Enter();
    }
}

void GameState::MissionState::PlayState::Enter()
{
}

void GameState::MissionState::PlayState::Update(float fDeltaTime, float fSystemDeltaTime)
{
    GameLoop::Update(fDeltaTime, fSystemDeltaTime);
}

void GameState::MissionState::PlayState::Exit()
{
}

void GameState::MissionState::PlayState::NormalState::Enter()
{
}

void GameState::MissionState::PlayState::NormalState::Update(float, float)
{
}

void GameState::MissionState::PlayState::NormalState::Exit()
{
}

void GameState::MissionState::PlayState::PausedState::Enter()
{
}

void GameState::MissionState::PlayState::PausedState::Update(float, float)
{
}

void GameState::MissionState::PlayState::PausedState::Exit()
{
}

void GameState::SetIgnoreNextUpdate(bool bIgnore)
{
    sIgnoreNextTime = bIgnore;
}

bool GameState::GetKioskMode()
{
    return sKioskMode;
}

void GameState::ShellState::Enter()
{
    PreStateInit(false);
    ShellLoop::Init();
    GameSound::SetupDeferred();

    Snd::Bus* pBus = Snd::Bus::FindByHashID(0x985C8F54  );
    if (pBus)
    {
        pBus->Fade(0.0f, 1.0f, -1.0f);
        Snd::Bus::UpdateAll(0.1f);
    }

    LoadDisplay::Instance()->End();
    ShellLoop::PostLoad();

    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    if (pProfile)
    {
        pProfile->mPCOptions.ApplyPostLoadSettings();
    }

    RedProfile::DisplayCountersByGroup();

    if (gMemoryPoolErrors == true)
    {
        MemoryPool::PoolErrorPostLoad();
    }

    AppTimeStamp.Mark(&_TimeBase);
    SystemTimeStamp.Mark(&_SystemTimeBase);
}

void GameState::ShellState::Update(float fDeltaTime, float)
{
    ShellLoop::Update(fDeltaTime);
}

void GameState::ShellState::Exit()
{
    RedProfile::DisplayCountersByGroup();
    ShellLoop::Cleanup();
    PostStateCleanup(false);
}

void GameState::MissionState::Enter()
{
    gDisableNetworkOnCleanup = false;
    PreStateInit(true);
    GameLoop::Init();
    GameLoop::PostLoad();

    unsigned int uiCount = CameraManager::sInstance->GetNumCameras();
    for (unsigned int i = 0; i < uiCount; ++i)
    {
        int iIndex = FLInputManager::s_instance.GetHWPort(i);
        if (iIndex >= 0)
        {
            PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(iIndex);
            if (pProfile)
            {
                pProfile->mOnlineOptions.ApplySettings();
            }
        }
    }

    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    if (pProfile)
    {
        pProfile->mPCOptions.ApplyPostLoadSettings();
    }

    AppTimeStamp.Mark(&_TimeBase);
    SystemTimeStamp.Mark(&_SystemTimeBase);

    RedProfile::DisplayCountersByGroup();
    CameraManager::sInstance->EnableScene(true);
    MissionState::SetState(0xC2CBD863  );

    int iFree = RedGetHeapFree(GameMemory::RunTimeHeap) - 0x20800;
    if (iFree > 0x8000)
    {
        int iLow = util::Min_(0x20000, iFree);
        int iHigh = util::Min_((iFree - iLow) / 2 + iLow, 0x40000);
        EntityCloth::SetMemUseage(iLow, iHigh);
        EntityCloth::SetEnable(true);
    }
    else
    {
        EntityCloth::SetEnable(false);
    }

    Snd::Bus* pBus = Snd::Bus::FindByHashID(0x985C8F54  );
    if (pBus)
    {
        pBus->Fade(2.0f, 1.0f, -1.0f);
        Snd::Bus::UpdateAll(0.1f);
    }
}

void GameState::MissionState::Update(float fDeltaTime, float fSystemDeltaTime)
{
    if (_pCurrentState)
    {
        _pCurrentState->Update(fDeltaTime, fSystemDeltaTime);
    }
}

void GameState::MissionState::Exit()
{
    SetState(0);
    CameraManager::sInstance->EnableScene(false);
    RedProfile::DisplayCountersByGroup();
    GameLoop::Cleanup();
    PostStateCleanup(true);

    if (gDisableNetworkOnCleanup)
    {
        netEnabledNext = false;
        gDisableNetworkOnCleanup = false;
    }
}

void GameState::JournalStartTimes()
{
    _TimeBase.PblJournal_Record();
    _SystemTimeBase.PblJournal_Record();
}

void GameState::PostStateCleanup(bool bMission)
{
    gSoundEnabled = false;
    if (!sKioskMode)
    {
        sIgnoreNextTime = true;
    }

    RedMissionLog::Reset();
    DamageRegion::ClearList();
    AI::PatrolPath::DestroyAll();
    EntityPathFollower::ClearList();
    EntityFormation::DestroyAll();
    EntityPath::BranchRegion::DestroyAll();
    EntityPath::DestroyAll();
    GamePathFactory::ClearFactoryList();
    gNetSetup_errState = 0;
    RedParticleRenderer::Cleanup();

    NetGame::EnterClient();
    GameSoundEngine::Destroy();
    NetGame::LeaveClient();

    StringDB::Cleanup();
    RedLocalizeDB::Reset();
    LuaHelper::CleanupState();
    LuaMemory::Reset();
    gf::friends::reset();

    delete SoundDebugDisplay::sInstance;

    SoldierAnimatorLowResClass::Destroy();
    FLInputManager::Reset();
    RedAnimation::ClearAll();
    GuiManager::ResetAll();
    RedDebug::Cleanup();

    if (bMission)
    {
        ChunkClusterManager::Destroy();
        TriggerRegionManager::Destroy();
        DamageRegion::Destroy();

        BonusManager::Destroy();
        CommandPost::Destroy();
        CollisionManager::Destroy();
    }

    MuzzleFlash::Destroy();
    LeafParticleManager::Destroy();
    BirdParticleManager::Destroy();
    FishParticleManager::Destroy();
    OrdnanceTowCable::PlatformCleanup();
    OrdnanceGrapplingHook::PlatformCleanup();
    ReserveManager::Reset();
    SkyObjectManager::Clear();
    BoundaryManager::Destroy();
    LoadDisplay::Destroy();
    FirstPerson::Deinit();
    LockOnManager::DestroyAll();
    ReticuleDisplay::Destroy();
    HeroMessageDisplay::Destroy();
    ChangeClassDisplay::Destroy();
    StatIconDisplay::Destroy();
    StatusDisplay::Destroy();
    MessageDisplay::Destroy();
    BootDisplay::Destroy();
    SpectatorDisplay::Destroy();
    RedPath::ClearPaths();

    Factory<Entity, EntityClass, EntityDesc>::Reset();
    Factory<Weapon, WeaponClass, WeaponDesc>::Reset();
    Factory<Ordnance, OrdnanceClass, OrdnanceDesc>::Reset();
    Factory<Ordnance, ExplosionClass, OrdnanceDesc>::Reset();

    EntityLightClass::Reset();
    EntityHologramClass::Reset();
    AIUtil::Reset();
    ConnectivityGraphManager::Clean();
    PauseMenu::Reset();
    FlashyTextManager::Clean();
    RumbleRegionManager::Reset();
    NetGame::EnterClient();
    SkyManager::Reset();

    if (bMission)
    {
        NameDisplay::Reset();
        ItemTimerDisplay::Reset();
    }

    QOSDisplay::Reset();
    SpawnDisplay::Destroy();
    NetGame::LeaveClient();

    RedModel::ClearAll();
    RedTerrain::Reset();
    CollisionMesh::ClearAll();
    CollisionBodyPrimitive::ClearAll();
    LuaScriptFactory::Cleanup();
    Tracker::Cleanup();
    PropGenerator::Cleanup();
    HUD::Manager::Close();
    FLRenderer::Cleanup();
    EntityCloth::ClearSpecialAllocator();
    ParticleEmitter::Cleanup();
    GameModel::Reset();

    ScreenTransition::Destroy();
    NetGame::EnterClient();
    FLEffect::CleanupAll();
    NetGame::LeaveClient();
    VehicleSpawn::Reset();
    DustEffectClass::Reset();
    LeafPatchClass::Reset();
    GrassPatchClass::Reset();
    LuaEventManager::Reset();
    PblRegion::Reset();

    RedRegionFactory::RemoveAll();
    SoldierAnimatorClass::Destroy();
    RedShadowProxy::Reset();
    FlagItem::Reset();
    StatsManager::Cleanup();
    SaveGameManager::Cleanup();
    RedDropShadowManager::Cleanup();
    GameMovie::Destroy(true);
    IFScreen::Reset();
    RedInterfaceElement::Reset();
    RedInterfaceScreen::s_screenFull.RemoveAllElements();
    RedGlyphCacheElement::CleanupPool();
    RedFont::Cleanup();
    RedTexture::Cleanup();
    ClothData::Cleanup();
    Thread::Reset();
    RedRenderer::Cleanup();
    RedProfile::Cleanup();

    if (!bMission)
    {
        for (int i = GameVoiceChat::GetNumNodes(); i != 0; --i)
        {
            GameVoiceChat::Node* pObject = GameVoiceChat::GetNode(i - 1);
            if (pObject)
            {
                pObject->SetID(0xff);
            }
        }
    }

    NetGame::Reset();
    MemoryPool::DestroyAll();
}

template void PblJournal::Record<unsigned int>(unsigned int& value, PblJournalType type);

unsigned int __fastcall GetFactorySecondWord(const unsigned int* pThis)
{
    return pThis[1];
}

GameState::MissionState::PlayState GameState::MissionState::_PlayState;

GameState::MissionState::PlayState::NormalState GameState::MissionState::PlayState::_NormalState;

GameState::MissionState::PlayState::PausedState GameState::MissionState::PlayState::_PausedState;
