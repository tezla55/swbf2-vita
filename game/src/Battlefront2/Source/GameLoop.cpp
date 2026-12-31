#include "r0_jobs.h"
#include "stage4_prof.h"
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
extern "C" { extern int g_r0World; }
#include "AmmoCounter.h"
#include "PerformanceTimer.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "GameLoop.h"
#include "BootDisplay.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "RedEngineFL/Application/pc/pcRedShadowProxy.h"
#include "BoundaryManager.h"
#include "CameraManager.h"
#include "CaptureDisplay.h"
#include "ChangeClassDisplay.h"
#include "ChatMessageDisplay.h"
#include "EndDisplay.h"
#include "Entity.h"
#include "EntityDoor.h"
#include "EnergyBar.h"
#include "EntitySound.h"
#include "EntityTerrain.h"
#include "FirstPerson.h"
#include "FishEffect.h"
#include "EntityWater.h"
#include "BirdEffect.h"
#include "FlagItem.h"
#include "FLGuiManager.h"
#include "FLInputManager.h"
#include "GameMemory.h"
#include "GameSound.h"
#include "GameState.h"
#include "HeroMessageDisplay.h"
#include "HUDEventQueue.h"
#include "HUDEditor.h"
#include "HUDElement.h"
#include "HUDManager.h"
#include "LockOnManager.h"
#include "MissionPlayList.h"
#include "BonusManager.h"
#include "SoldierAnimatorLowRes.h"
#include "VehicleSpawn.h"
#include "ItemTimerDisplay.h"
#include "LoadDisplay.h"
#include "LuaHelper.h"
#include "MessageDisplay.h"
#include "NameDisplay.h"
#include "NetGame.h"
#include "OrdnanceGrapplingHook.h"
#include "OrdnanceTowCable.h"
#include "PauseMenu.h"
#include "NetSetup.h"
#include "PlayerProfile.h"
#include "QOSDisplay.h"
#include "ReticuleDisplay.h"
#include "ScopeDisplay.h"
#include "ShellLoop.h"
#include "SoldierAnimationBank.h"
#include "SoldierAnimatorClass.h"
#include "SoundDebugDisplay.h"
#include "SpaceAssault.h"
#include "SpawnManager.h"
#include "SpectatorDisplay.h"
#include "StatIconDisplay.h"
#include "StatusDisplay.h"
#include "TargetManager.h"
#include "Team.h"
#include "NetComm.h"
#include "ToolTips.h"
#include "ProceduralAnimation.h"
#include "VoiceOverManager.h"
#include "Battlefront2/Platform/Pc/pcSpawnDisplay.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/input/RedKeyboard.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "PebbleFL/Common/PblTimeBase.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Interface/RedFont.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "RedEngineFL/Interface/RedTextElement.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"
#include "RedEngineFL/Util/RedSceneManager.h"
#include "SoundFL/source/sndbus.h"
#include "SoundFL/source/sndsoundstream.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "AIDifficulty.h"
#include "AIUtil.h"
#include "Character.h"
#include "CommandFlyer.h"
#include "CommandLine.h"
#include "ControllerManager.h"
#include "FlashyTextElement.h"
#include "GameMusic.h"
#include "GameSoundEngine.h"
#include "LuaCallbacks.h"
#include "MedalsMgr.h"
#include "MotionBlurEffect.h"
#include "Music.h"
#include "ScreenTransition.h"
#include "Thread.h"

#include <stdio.h>
#include <time.h>
#include <windows.h>
#include "PauseMenu.h"
#include "PlayerStats.h"

class VideoEffect { public: static void Init(); };
class LetterboxEffect { public: static void Init(); };

class WeaponMeleeClass { public: static void PostLoad(); };
class WeaponMelee { public: static void PostLoad() { WeaponMeleeClass::PostLoad(); } };

class TeamAssistManager { public: static void Create(); static void Destroy(); };
namespace MissionTimer
{
    void Init();
}
namespace ObjectiveManager
{
    void Init(); void DestroyAll();
}
namespace EventManager
{
    void Init(); void Cleanup();
}

namespace Lua_Callbacks
{
    void Cleanup();
}
namespace RedMissionLog
{
    bool Enabled();
}

class EntitySoldier
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class EntityDroid
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class MountedTurret
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class PassengerSlot
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class PowerupItem
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class EntityMine
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class EntityPortableTurret
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};

class Weapon
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static void UpdateMemoryPoolSize(unsigned int uSize)
    {
        if (sMemoryPool.GetSize() < uSize)
        {
            sMemoryPool.SetSize(uSize);
        }
    }
    static MemoryPool sMemoryPool;
};

class StickInfo
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};

class LightFlash
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class EntityLight
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class LightningBoltEffectObject
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class ParticleEmitterObject
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class ParticleEmitterInfoData
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class ParticleEmitter
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
namespace ParticleTransformer
{
class PositionTransformer
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class SizeTransformer
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class RotationTransformer
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class ColorTransformer
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
}
class EntitySoundStatic
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class EntitySoundStream
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class SoundSpaceRegion
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};
class PlayerController
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
    static int sEnabled;
};
class TeamAssist
{
public:
    static void SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow) { sMemoryPool.Setup(uCount, uSize, uGrow); }
    static MemoryPool sMemoryPool;
};

namespace AIDebug
{
    void Create();
}
namespace TeamManager
{
    void Init();
}
namespace SkyManager
{
    void Activate();
}

void InitMouseCursor();
namespace PopupText
{
    void Init();
}
extern float netSecondsPerTurn;
void R0GyroTick(float fDt);
extern int netCurMaxPlayers;
extern HWND hGlobalWnd;

void UpdateDedicatedNoRender()
{
    HDC hDC = GetDC(hGlobalWnd);
    RECT rect;
    rect.bottom = RedInterfaceScreen::s_screenFull.m_uiHeightInPixels;
    rect.left = 0;
    rect.right = RedInterfaceScreen::s_screenFull.m_uiWidthInPixels;
    rect.top = 0;
    char acText[1024] = "";
    FillRect(hDC, &rect, (HBRUSH)GetStockObject(WHITE_BRUSH));
    HGDIOBJ hOldFont = SelectObject(hDC, GetStockObject(ANSI_FIXED_FONT));

    char acLine[512];
    _snprintf(acLine, sizeof(acLine) - 1, "Game: %s\n", NetSetup::GetHostName());
    acLine[sizeof(acLine) - 1] = 0;
    strlcat(acText, acLine, sizeof(acText));
    _snprintf(acLine, sizeof(acLine) - 1, "Mission: %s\n", GameLoop::mMissionScript);
    acLine[sizeof(acLine) - 1] = 0;
    strlcat(acText, acLine, sizeof(acText));

    Team* pFirstTeam = Team::sTeams[1];
    Team* pSecondTeam = Team::sTeams[2];
    const unsigned short* pTeam1 = pFirstTeam ? pFirstTeam->GetName() : 0;
    const unsigned short* pTeam2 = pSecondTeam ? pSecondTeam->GetName() : 0;
    if (pTeam1 && pTeam2)
    {
        char acTeam1[128];
        char acTeam2[128];
        PblUnicode::ustrncnv(acTeam1, pTeam1, sizeof(acTeam1));
        PblUnicode::ustrncnv(acTeam2, pTeam2, sizeof(acTeam2));
        _snprintf(acLine, sizeof(acLine) - 1, "Teams: %s vs %s\n", acTeam1, acTeam2);
        acLine[sizeof(acLine) - 1] = 0;
        strlcat(acText, acLine, sizeof(acText));
    }
    if (Team::sTeams[1] && Team::sTeams[2])
    {
        int iCount1, iCount2, iLimit1, iLimit2;
        bool bLimits, bPoints;
        NetGame::GetScore(&iCount1, &iCount2, &iLimit1, &iLimit2, &bLimits, &bPoints);
        _snprintf(acLine, sizeof(acLine) - 1, "Score: %d to %d\n", iCount1, iCount2);
        acLine[sizeof(acLine) - 1] = 0;
        strlcat(acText, acLine, sizeof(acText));
    }

    const int iSeconds = (int)((float)NetGame::GetTurnNumber() * netSecondsPerTurn);
    _snprintf(acLine, sizeof(acLine) - 1, "Time: %dm%ds\n", iSeconds / 60, iSeconds % 60);
    acLine[sizeof(acLine) - 1] = 0;
    strlcat(acText, acLine, sizeof(acText));

    _snprintf(acLine, sizeof(acLine) - 1, "Players: { ");
    acLine[sizeof(acLine) - 1] = 0;
    strlcat(acText, acLine, sizeof(acText));
    int iPlayers = 0;
    for (int i = 0; i < netCurMaxPlayers; ++i)
    {
        if (!NetComm::IsConnected(i))
        {
            continue;
        }
        ++iPlayers;
        _snprintf(acLine, sizeof(acLine) - 1, "'%s' ", NetGame::GetPlayerName(i));
        acLine[sizeof(acLine) - 1] = 0;
        strlcat(acText, acLine, sizeof(acText));
    }
    _snprintf(acLine, sizeof(acLine) - 1, "} (%d)\n", iPlayers);
    acLine[sizeof(acLine) - 1] = 0;
    strlcat(acText, acLine, sizeof(acText));

    DrawTextA(hDC, acText, (int)strlen(acText), &rect, DT_WORDBREAK);
    SelectObject(hDC, hOldFont);
    ReleaseDC(hGlobalWnd, hDC);
}

extern bool gAttractMode;

namespace FLRenderer
{
void AddInterfaceElement(unsigned int hView, RedScreenGroupElement* pElement, float fX, float fY,
                         bool bFlag);
void AddInterfaceElement(RedScreenGroupElement* pElement, float fX, float fY, bool bFlag);

void RemoveInterfaceElement(unsigned int uiView, RedScreenGroupElement* pGroup);
void RemoveInterfaceElement(RedScreenGroupElement* pGroup);
}

extern bool netHeroUnlocked[3];
extern bool netHeroFirstUnlocked[3];

int PlayerController::sEnabled = -1;

char GameLoop::mMissionScript[64];

unsigned int GameLoop::mMissionScriptHash;

bool GameLoop::sPauseMode;

bool GameLoop::gInvincible;

char GameLoop::mWorldFileName[64];

char GameLoop::mTerrainFileName[64];

bool GameLoop::sGameOver;

bool GameLoop::_bFirstPersonEnabled = true;

unsigned int GameLoop::mNumCameras = 1;

PblTimeBase::Stamp GameLoop::sMissionTime;

float GameLoop::DedicatedMsgX;

float GameLoop::DedicatedMsgY;

float GameLoop::DedicatedMsgDX = 8.0f;
float GameLoop::DedicatedMsgDY = 8.0f;

bool GameLoop::mShowTeamPoints[2];

bool GameLoop::mbMetagameRules;

RedScreenGroupElement GameLoop::mAttractGroup;

RedTextElement GameLoop::mAttractInfoText;

RedScreenGroupElement GameLoop::mDedicatedGroup;

RedTextElement GameLoop::mDedicatedTitleText;

RedTextElement GameLoop::mDedicatedTeam1Text;

RedTextElement GameLoop::mDedicatedTeam2Text;

RedScreenGroupElement GameLoop::mWaitMessageGroup;

RedTextElement GameLoop::mWaitTextElement;

float GameLoop::sSystemDeltaTime;

float GameLoop::clientInputAcc;

float GameLoop::clientTimePrev;

float GameLoop::mWaitTimer;

bool sMissionTimeInitialized;

bool sInitCompleteFlag;

bool sLoadLowDetailModels;

    bool GameLoop::gUnlimitedAmmo;

bool sMissionActive;

    bool GameLoop::sShowStats;

    bool GameLoop::mbHistoricalRules;

    bool GameLoop::sQuitRequested;

    unsigned int GameLoop::sQuitTurn;

unsigned int sMissionTurnCounter;

    float GameLoop::sGameOverDelayTimer;

unsigned int sPendingClientTurns;

unsigned int sPendingHostTurns;

    float GameLoop::mAttractModeTime;

class EndTimer
{
public:
    void Start(float fTime) { timer = fTime; }
    void Update(float fDeltaTime) { timer -= fDeltaTime; }
    bool IsFinished() { return timer <= 0.0f; }

    float timer;
};

EndTimer endTimer;

float gPrevFrameTime;

    float GameLoop::sDeltaTime;

inline void TreeGridStack::SetupMemoryPool(unsigned int uCount, unsigned int uSize, unsigned int uGrow)
{
    sMemoryPool.Setup(uCount, uSize, uGrow);
}

inline void SoldierAnimatorClass::PostLoad()
{
    if (sInstance)
    {
        sInstance->_PostLoad();
    }
}

void CaptureDisplay::InitAll()
{
    sInstance[0]->Init();
    for (unsigned int i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        sInstance[i]->Bind(i);
    }
}

void BootDisplay::InitAll()
{
    sInstance[0]->Init();
    for (unsigned int i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        sInstance[i]->Bind(i);
    }
}

void SpectatorDisplay::InitAll()
{
    sInstance[0]->Init();
    for (unsigned int i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        sInstance[i]->Bind(i);
    }
}

void ReticuleDisplay::BindAll()
{
    for (unsigned int i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        sInstance[i]->Bind(i);
    }
}

void HeroMessageDisplay::InitAll()
{
    sInstance[0]->Init();
    for (unsigned int i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        sInstance[i]->Bind(i);
    }
}

void ScopeDisplay::InitAll()
{
    sInstance[0]->Init();
    for (unsigned int i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        sInstance[i]->Bind(i);
    }
}

void StatusDisplay::InitAll()
{
    sInstance[0]->Init();
    for (unsigned int i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        sInstance[i]->Bind(i);
    }
}

namespace TeamManager
{
    void UpdatePositions();
}
namespace HUD
{
namespace Manager
{
void Update(float fDeltaTime);
}
}
namespace PlayerPrefs
{
    int __fastcall FindByViewport(int iValue);
}
namespace PopupText
{
    bool IsEnabled(); void Update(float fDeltaTime);
}
namespace HUD
{
namespace GameEvents
{
void Update(float fDeltaTime);
}
}
namespace SaveGameManager
{
    void Update(float fDeltaTime);
}

extern int g_InGameMoviePlayerState;
extern PblPerformanceTimer frameTimer;
extern FlashyTextManager sFlashyTextManagerInstance;

extern float netSecondsPerTurn;
void R0GyroTick(float fDt);
extern bool netFrameLock;
extern bool netIsClient;
extern int netMinPlayersToAutoLaunchDedicated;

static const char sSideNamePrefixes[][4] = { "Neu", "All", "Imp", "Rep", "CIS", "Loc" };

static const float END_DISPLAY_TIME = 5.0f;

float GameLoop::GetMissionTime()
{
    if (sMissionTimeInitialized)
    {
        return sMissionTime.GetElapsed();
    }
    return 0.0f;
}

bool GameLoop::IsGameOver()
{
    return sGameOver;
}

void GameLoop::Pause()
{
    sPauseMode = true;
}

void GameLoop::Resume()
{
    sPauseMode = false;
}

int GameLoop::Init()
{
    Stage2Log("GAMELOOP Init enter");
    Stage2Log("GLINIT step %d", __LINE__);
    Stage2SndVM("GAMELOOP-Init");
    Stage2Log("GLINIT step %d", __LINE__);
    sMissionTimeInitialized = false;
    Stage2Log("GLINIT step %d", __LINE__);
    for (int i = 0; i < 3; ++i)
    {
        netHeroUnlocked[i] = false;
        netHeroFirstUnlocked[i] = false;
    }
    SetLastGameWinner(-1);
    Stage2Log("GLINIT step %d", __LINE__);
    sInitCompleteFlag = true;
    Stage2Log("GLINIT step %d", __LINE__);
    sMissionActive = false;
    Stage2Log("GLINIT step %d", __LINE__);

    SetWorldFilename(0);
    Stage2Log("GLINIT step %d", __LINE__);
    SetTerrainFilename(0);
    Stage2Log("GLINIT step %d", __LINE__);

    EventManager::Init();
    Stage2Log("GLINIT step %d", __LINE__);
    Team::CreateAll();
    Stage2Log("GLINIT step %d", __LINE__);
    CameraManager::Instance()->SetNumCameras(0);
    Stage2Log("GLINIT step %d", __LINE__);
    CameraManager::Instance()->SetNumCameras(mNumCameras);
    Stage2Log("GLINIT step %d", __LINE__);

    SpawnManager::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    SpawnDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    PAManager::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    MissionTimer::Init();
    Stage2Log("GLINIT step %d", __LINE__);
    SpaceAssault::Create();
    Stage2Log("GLINIT step %d", __LINE__);

    NetGame::EnterClient();
    Stage2Log("GLINIT step %d", __LINE__);
    MissionTimer::Init();
    Stage2Log("GLINIT step %d", __LINE__);
    VideoEffect::Init();
    Stage2Log("GLINIT step %d", __LINE__);
    LetterboxEffect::Init();
    Stage2Log("GLINIT step %d", __LINE__);
    HUD::EventQueue::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    TargetManager::Init();
    Stage2Log("GLINIT step %d", __LINE__);
    ObjectiveManager::Init();
    Stage2Log("GLINIT step %d", __LINE__);
    ReticuleDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    HeroMessageDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    ChangeClassDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    StatIconDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    StatusDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    MessageDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    BootDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    ChatMessageDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    SpectatorDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    ToolTipsDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    CaptureDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    FlagItem::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    ScopeDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    EndDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    NameDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    ItemTimerDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    QOSDisplay::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    VoiceOverManager::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    BoundaryManager::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    new SoundDebugDisplay;
    Stage2Log("GLINIT step %d", __LINE__);
    AIDebug::Create();
    Stage2Log("GLINIT step %d", __LINE__);
    NetGame::LeaveClient();
    Stage2Log("GLINIT step %d", __LINE__);

    EntitySoldier::SetupMemoryPool(600, EntitySoldier::sMemoryPool.GetSize(), EntitySoldier::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    EntityDroid::SetupMemoryPool(16, EntityDroid::sMemoryPool.GetSize(), EntityDroid::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    MountedTurret::SetupMemoryPool(50, MountedTurret::sMemoryPool.GetSize(), MountedTurret::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    PassengerSlot::SetupMemoryPool(0, PassengerSlot::sMemoryPool.GetSize(), PassengerSlot::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    PowerupItem::SetupMemoryPool(25, PowerupItem::sMemoryPool.GetSize(), PowerupItem::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    EntityMine::SetupMemoryPool(40, EntityMine::sMemoryPool.GetSize(), EntityMine::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    EntityPortableTurret::SetupMemoryPool(6, EntityPortableTurret::sMemoryPool.GetSize(), EntityPortableTurret::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    CommandFlyer::SetupMemoryPool(0, CommandFlyer::sMemoryPool.GetSize(), CommandFlyer::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    Aimer::SetupMemoryPool(100, Aimer::sMemoryPool.GetSize(), Aimer::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    TreeGridStack::SetupMemoryPool(550, TreeGridStack::sMemoryPool.GetSize(), TreeGridStack::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::SetupMemoryPool(2400, Weapon::sMemoryPool.GetSize(), Weapon::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    AmmoCounter::SetupMemoryPool(2400, AmmoCounter::sMemoryPool.GetSize(), AmmoCounter::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    EnergyBar::SetupMemoryPool(2400, EnergyBar::sMemoryPool.GetSize(), EnergyBar::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);

    Weapon::UpdateMemoryPoolSize(0x150);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x110);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x160);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x120);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x120);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x120);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x120);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x170);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x120);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x130);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x120);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x180);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x1c0);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x160);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x130);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x120);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x1a0);
    Stage2Log("GLINIT step %d", __LINE__);
    Weapon::UpdateMemoryPoolSize(0x170);
    Stage2Log("GLINIT step %d", __LINE__);

    StickInfo::SetupMemoryPool(60, StickInfo::sMemoryPool.GetSize(), StickInfo::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::SetupMemoryPool(120, Ordnance::sMemoryPool.GetSize(), Ordnance::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);

    Ordnance::UpdateMemoryPoolSize(324);
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::UpdateMemoryPoolSize(300);
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::UpdateMemoryPoolSize(308);
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::UpdateMemoryPoolSize(356);
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::UpdateMemoryPoolSize(316);
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::UpdateMemoryPoolSize(320);
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::UpdateMemoryPoolSize(328);
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::UpdateMemoryPoolSize(384);
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::UpdateMemoryPoolSize(360);
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::UpdateMemoryPoolSize(304);
    Stage2Log("GLINIT step %d", __LINE__);
    Ordnance::UpdateMemoryPoolSize(320);
    Stage2Log("GLINIT step %d", __LINE__);

    LightFlash::SetupMemoryPool(16, LightFlash::sMemoryPool.GetSize(), LightFlash::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    EntityLight::SetupMemoryPool(100, EntityLight::sMemoryPool.GetSize(), EntityLight::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    LightningBoltEffectObject::SetupMemoryPool(16, LightningBoltEffectObject::sMemoryPool.GetSize(), LightningBoltEffectObject::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    ParticleEmitterObject::SetupMemoryPool(192, ParticleEmitterObject::sMemoryPool.GetSize(), ParticleEmitterObject::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    ParticleEmitterInfoData::SetupMemoryPool(1024, ParticleEmitterInfoData::sMemoryPool.GetSize(), ParticleEmitterInfoData::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    ParticleEmitter::SetupMemoryPool(1024, ParticleEmitter::sMemoryPool.GetSize(), ParticleEmitter::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    ParticleTransformer::PositionTransformer::SetupMemoryPool(1024, ParticleTransformer::PositionTransformer::sMemoryPool.GetSize(), ParticleTransformer::PositionTransformer::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    ParticleTransformer::SizeTransformer::SetupMemoryPool(1024, ParticleTransformer::SizeTransformer::sMemoryPool.GetSize(), ParticleTransformer::SizeTransformer::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    ParticleTransformer::RotationTransformer::SetupMemoryPool(0, ParticleTransformer::RotationTransformer::sMemoryPool.GetSize(), ParticleTransformer::RotationTransformer::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    ParticleTransformer::ColorTransformer::SetupMemoryPool(1536, ParticleTransformer::ColorTransformer::sMemoryPool.GetSize(), ParticleTransformer::ColorTransformer::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    EntitySoundStatic::SetupMemoryPool(112, EntitySoundStatic::sMemoryPool.GetSize(), EntitySoundStatic::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    EntitySoundStream::SetupMemoryPool(30, EntitySoundStream::sMemoryPool.GetSize(), EntitySoundStream::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    SoundSpaceRegion::SetupMemoryPool(30, SoundSpaceRegion::sMemoryPool.GetSize(), SoundSpaceRegion::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    PlayerController::SetupMemoryPool(64, PlayerController::sMemoryPool.GetSize(), PlayerController::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);
    TeamAssist::SetupMemoryPool(64, TeamAssist::sMemoryPool.GetSize(), TeamAssist::sMemoryPool.GetGrow());
    Stage2Log("GLINIT step %d", __LINE__);

    EntityEx::InitFind();
    Stage2Log("GLINIT step %d", __LINE__);
    TeamManager::Init();
    Stage2Log("GLINIT step %d", __LINE__);
    SoldierAnimationBank::Reset();
    Stage2Log("GLINIT step %d", __LINE__);
    EntityDoor::ResetDoorList();
    Stage2Log("GLINIT step %d", __LINE__);

    if (Snd::Bus* pBus = Snd::Bus::FindByHashID(0x985c8f54  ))
    {
        Stage2Log("GLINIT bus ingame=%p, fading", (void*)pBus);
        pBus->Fade(0.0f, 0.0f, -1.0f);
        Stage2Log("GLINIT fade done");
    }
    else
    {
        Stage2Log("GLINIT bus ingame NOT FOUND");
    }

    LuaHelper::InitState();
    Stage2Log("GLINIT step %d", __LINE__);
    LuaHelper::CallProc("ScriptInit");
    Stage2Log("GLINIT step %d", __LINE__);
    SpawnManager::Instance()->SetupSoldierMemoryPool();
    Stage2Log("GLINIT step %d", __LINE__);
    RedShadowProxy::CleanUp();
    Stage2Log("GLINIT step %d", __LINE__);
    RedTerrain::Activate();
    Stage2Log("GLINIT step %d", __LINE__);
    GuiManager::InitAll();
    Stage2Log("GLINIT step %d", __LINE__);
    new EntityTerrain;
    Stage2Log("GLINIT step %d", __LINE__);
    new EntityWater;
    Stage2Log("GLINIT step %d", __LINE__);
    GameSound::SetupDeferred();
    Stage2Log("GLINIT step %d", __LINE__);
    LoadDisplay::Instance()->End();
    Stage2Log("GLINIT step %d", __LINE__);
    WeaponMelee::PostLoad();
    Stage2Log("GLINIT step %d", __LINE__);
    SoldierAnimatorClass::PostLoad();
    Stage2Log("GLINIT step %d", __LINE__);
    FirstPerson::InitPlatform();
    Stage2Log("GLINIT step %d", __LINE__);
    GameMemory::ReleaseTempHeap();
    Stage2Log("GLINIT step %d", __LINE__);
    NetGame::CreateClient();
    Stage2Log("GLINIT step %d", __LINE__);

    bool bOneWorldHost = NetGame::IsEnabled() && NetGame::IsHost() && NetGame::IsOneWorld();
    Stage2Log("GLINIT step %d", __LINE__);
    if (!bOneWorldHost)
    {
        NetGame::EnterClient();
    }

    unsigned int i;
    Stage2Log("GLINIT step %d", __LINE__);

    CaptureDisplay::sInstance[0]->Init();
    Stage2Log("GLINIT step %d", __LINE__);
    for (i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        CaptureDisplay::sInstance[i]->Bind(i);
    }
    BootDisplay::sInstance[0]->Init();
    Stage2Log("GLINIT step %d", __LINE__);
    for (i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        BootDisplay::sInstance[i]->Bind(i);
    }
    ChatMessageDisplay::Instance()->Init();
    Stage2Log("GLINIT step %d", __LINE__);
    SpectatorDisplay::sInstance[0]->Init();
    Stage2Log("GLINIT step %d", __LINE__);
    for (i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        SpectatorDisplay::sInstance[i]->Bind(i);
    }
    ToolTipsDisplay::sInstance->Init();
    Stage2Log("GLINIT step %d", __LINE__);
    for (i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        ReticuleDisplay::sInstance[i]->Bind(i);
    }
    HeroMessageDisplay::sInstance[0]->Init();
    Stage2Log("GLINIT step %d", __LINE__);
    for (i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        HeroMessageDisplay::sInstance[i]->Bind(i);
    }
    ScopeDisplay::sInstance[0]->Init();
    Stage2Log("GLINIT step %d", __LINE__);
    for (i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        ScopeDisplay::sInstance[i]->Bind(i);
    }
    StatusDisplay::sInstance[0]->Init();
    Stage2Log("GLINIT step %d", __LINE__);
    for (i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
    {
        StatusDisplay::sInstance[i]->Bind(i);
    }
    EndDisplay::Instance()->Init();
    Stage2Log("GLINIT step %d", __LINE__);
    NameDisplay::Init();
    Stage2Log("GLINIT step %d", __LINE__);
    ItemTimerDisplay::Init();
    Stage2Log("GLINIT step %d", __LINE__);
    QOSDisplay::InitClient();
    Stage2Log("GLINIT step %d", __LINE__);
    BirdParticleManager::PlatformInit();
    Stage2Log("GLINIT step %d", __LINE__);
    FishParticleManager::PlatformInit();
    Stage2Log("GLINIT step %d", __LINE__);
    OrdnanceTowCable::PlatformInit();
    Stage2Log("GLINIT step %d", __LINE__);
    OrdnanceGrapplingHook::PlatformInit();
    Stage2Log("GLINIT step %d", __LINE__);
    SoundDebugDisplay::sInstance->Init();
    Stage2Log("GLINIT step %d", __LINE__);
    ChatMessageDisplay::Instance()->Show();
    Stage2Log("GLINIT step %d", __LINE__);
    SkyManager::Activate();
    Stage2Log("GLINIT step %d", __LINE__);

    if (!bOneWorldHost)
    {
        NetGame::LeaveClient();
    }

    QOSDisplay::InitHost();
    Stage2Log("GLINIT step %d", __LINE__);

    sMissionTimeInitialized = true;
    Stage2Log("GLINIT step %d", __LINE__);
    sMissionTime.Mark(&GameState::_TimeBase);
    Stage2Log("GLINIT step %d", __LINE__);
    GameLoop::sDeltaTime = 0.0f;
    Stage2Log("GLINIT step %d", __LINE__);
    sSystemDeltaTime = 0.0f;
    Stage2Log("GLINIT step %d", __LINE__);
    GameLoop::sClientDeltaTime = 0.0f;
    Stage2Log("GLINIT step %d", __LINE__);
    clientInputAcc = 0.0f;
    Stage2Log("GLINIT step %d", __LINE__);
    clientTimePrev = 0.0f;
    Stage2Log("GLINIT step %d", __LINE__);
    GameLoop::sGameOverDelayTimer = 5.0f;
    Stage2Log("GLINIT step %d", __LINE__);
    sGameOver = false;
    Stage2Log("GLINIT step %d", __LINE__);
    GameLoop::sShowStats = false;
    Stage2Log("GLINIT step %d", __LINE__);
    GameLoop::sQuitRequested = false;
    Stage2Log("GLINIT step %d", __LINE__);
    GameLoop::sQuitTurn = 0;
    Stage2Log("GLINIT step %d", __LINE__);
    sMissionTurnCounter = 0;
    Stage2Log("GLINIT step %d", __LINE__);

    EntitySound::PlayAll();
    Stage2Log("GLINIT step %d", __LINE__);

    FLInputManager::s_instance.SetHotController(-1);
    Stage2Log("GLINIT step %d", __LINE__);
    FLInputManager::s_instance.Update(0.0f);
    Stage2Log("GLINIT step %d", __LINE__);
    if (FLInputManager::s_instance.IsControllerBound(0))
    {
        FLInputManager::s_instance.GetPlayerJoystick(0)->SetInputMode(0);
        PlayerProfile::GetProfile(0)->ApplySettings();
    }
    FLInputManager::s_instance.RescanForMissing();
    Stage2Log("GLINIT step %d", __LINE__);

    endTimer.Start(0.0f);
    Stage2Log("GLINIT step %d", __LINE__);
    return 0;
    Stage2Log("GLINIT step %d", __LINE__);
}

int GameLoop::PostLoad()
{
    Stage2Log("GAMELOOP PostLoad enter");
    Stage2Log("GLPOST step %d", __LINE__);
    Stage2SndVM("GAMELOOP-PostLoad");
    Stage2Log("GLPOST step %d", __LINE__);
    RedRenderer::PostLoad();
    Stage2Log("GLPOST step %d", __LINE__);
    InitMouseCursor();
    Stage2Log("GLPOST step %d", __LINE__);
    NetGame::CreateLast();
    Stage2Log("GLPOST step %d", __LINE__);
    FirstPerson::PostLoad();
    Stage2Log("GLPOST step %d", __LINE__);

    if (!NetGame::IsEnabled() || NetGame::IsHost() || !NetGame::IsOneWorld())
    {
        BonusManager::sInstance.InitialUpdate();
    }

    MemoryPool::CreateAll();
    Stage2Log("GLPOST step %d", __LINE__);

    if (!NetGame::IsEnabled() || NetGame::IsHost() || !NetGame::IsOneWorld())
    {
        Team::InitAll();
        SpawnManager::Instance()->InitialUpdate();
        Team::InitialUpdateAll();
    }
    if (NetGame::IsEnabled() && (!NetGame::IsHost() || !NetGame::IsOneWorld()))
    {
        NetGame::EnterClient();
        Team::InitAll();
        Team::CopyFromHost();
        SpawnManager::Instance()->InitialUpdate();
        Team::InitialUpdateAll();
        NetGame::LeaveClient();
    }

    for (PblList<VehicleSpawn>::Itor it(VehicleSpawn::GetVehicleSpawnList()); (VehicleSpawn*)it; ++it)
    {
        it->Update(0.0f);
    }

    NetGame::EnterClient();
    Stage2Log("GLPOST step %d", __LINE__);
    LockOnManager::CreateAll();
    Stage2Log("GLPOST step %d", __LINE__);
    if (!NetGame::IsEnabled() || !NetGame::IsDedicated())
    {
        const unsigned int uNumCameras = CameraManager::Instance()->GetNumCameras();
        for (unsigned int i = 0; i < uNumCameras; ++i)
        {
            if (i < 1 && PlayerPrefs::mAllUserPrefs[i].mJoystick >= 0)
            {
                PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PlayerPrefs::mAllUserPrefs[i].mJoystick);
                LockOnManager* pLockOn = LockOnManager::sLockOnManagers[i];
                if (pProfile && pLockOn)
                {
                    pLockOn->SetDisplayIconsOnEverything(
                        NetGame::IsEnabled() ? false : pProfile->mGameOptions.mbSoldierHints);
                }
            }
        }
    }
    SpawnDisplay::Init();
    Stage2Log("GLPOST step %d", __LINE__);
    PopupText::Init();
    Stage2Log("GLPOST step %d", __LINE__);
    TeamAssistManager::Create();
    Stage2Log("GLPOST step %d", __LINE__);
    NetGame::LeaveClient();
    Stage2Log("GLPOST step %d", __LINE__);

    sPendingHostTurns = 0;
    Stage2Log("GLPOST step %d", __LINE__);
    sPendingClientTurns = 0;
    Stage2Log("GLPOST step %d", __LINE__);
    if (gAttractMode)
    {
        GameLoop::mAttractModeTime = 115.0f;
        mAttractInfoText.SetFont(RedFont::GAMEFONT_LARGE);
        mAttractInfoText.SetTextAlign(RedTextElement::TEXT_HALIGN_CENTER, RedTextElement::TEXT_VALIGN_CENTER);
        mAttractInfoText.SetTextStyle(RedGlyphCacheElement::TEXT_STYLE_SHADOW);
        if (const unsigned short* pText = RedLocalizeDB::Find(0x74eca16f  , false))
        {
            mAttractInfoText.SetText(pText, true);
        }
        mAttractGroup.AddElement(&mAttractInfoText);
        mAttractGroup.Enable(true);
        for (unsigned int i = 0; i < CameraManager::Instance()->GetNumCameras(); ++i)
        {
            FLRenderer::AddInterfaceElement(CameraManager::Instance()->m_hView[i], &mAttractGroup, 0.5f, 0.5f,
                                            true);
        }
    }
    else
    {
        CameraManager::Instance()->SetChaseCameraShot(0, 0);
        CameraManager::Instance()->QuickSetupCameras();
    }

    if (NetGame::IsDedicated())
    {
        mDedicatedTitleText.SetName("DedicatedTitleText");
        mDedicatedTitleText.SetFont(RedFont::GAMEFONT_MEDIUM);
        mDedicatedTitleText.SetTextAlign(RedTextElement::TEXT_HALIGN_CENTER, RedTextElement::TEXT_VALIGN_TOP);
        mDedicatedTitleText.SetTextStyle(RedGlyphCacheElement::TEXT_STYLE_SHADOW);
        mDedicatedTeam1Text.SetFont(RedFont::GAMEFONT_SMALL);
        mDedicatedTeam1Text.SetTextAlign(RedTextElement::TEXT_HALIGN_LEFT, RedTextElement::TEXT_VALIGN_BOTTOM);
        mDedicatedTeam1Text.SetColor(RedColor::GREEN);
        mDedicatedTeam2Text.SetFont(RedFont::GAMEFONT_SMALL);
        mDedicatedTeam2Text.SetTextAlign(RedTextElement::TEXT_HALIGN_RIGHT, RedTextElement::TEXT_VALIGN_BOTTOM);
        mDedicatedTeam2Text.SetColor(RedColor::RED);
        mDedicatedGroup.Enable(false);
        mDedicatedTitleText.SetText("", true);
        mDedicatedTeam1Text.SetText("", true);
        mDedicatedTeam2Text.SetText("", true);
        if (const unsigned short* pTitle = RedLocalizeDB::Find(0xd67ed788  , false))
        {
            mDedicatedTitleText.SetText(pTitle, true);
            unsigned int uiTeam1Hash;
            unsigned int uiTeam2Hash;
            MissionPlayList::GetCurrentTeamNames(uiTeam1Hash, uiTeam2Hash);
            const unsigned short* pTeam1 = RedLocalizeDB::Find(uiTeam1Hash, true);
            const unsigned short* pTeam2 = RedLocalizeDB::Find(uiTeam2Hash, true);
            if (pTeam1 && pTeam2)
            {
                mDedicatedTeam1Text.SetText(pTeam1, true);
                mDedicatedTeam2Text.SetText(pTeam2, true);
            }
        }
        const float fScale = (float)RedInterfaceScreen::GetScreenWidth() / 800.0f;
        mDedicatedTitleText.SetPosition(0.0f, fScale * -180.0f);
        const float fTeamY = fScale * 178.0f;
        mDedicatedTeam1Text.SetPosition(-100.0f, fTeamY);
        mDedicatedTeam2Text.SetPosition(100.0f, fTeamY);
        mDedicatedGroup.AddElement(&mDedicatedTitleText);
        mDedicatedGroup.AddElement(&mDedicatedTeam1Text);
        mDedicatedGroup.AddElement(&mDedicatedTeam2Text);
        mDedicatedGroup.SetZOrder(100);
        FLRenderer::AddInterfaceElement(CameraManager::Instance()->m_hView[0], &mDedicatedGroup, RedInterfaceScreen::CENTER, RedInterfaceScreen::CENTER, false);
        DedicatedMsgY = 0.0f;
        DedicatedMsgX = 0.0f;
        mDedicatedGroup.SetPosition(PblVector3(0.0f, 0.0f, 0.0f));
    }

    SoldierAnimatorLowResClass::PostLoad();
    Stage2Log("GLPOST step %d", __LINE__);
    RedSceneManager::SetupStaticWorld();
    Stage2Log("GLPOST step %d", __LINE__);

    mWaitMessageGroup.SetPosition(0.0f, -30.0f);
    Stage2Log("GLPOST step %d", __LINE__);
    mWaitMessageGroup.Enable(false);
    Stage2Log("GLPOST step %d", __LINE__);
    mWaitTextElement.SetIntercharacterSpacing(0);
    Stage2Log("GLPOST step %d", __LINE__);
    mWaitTextElement.SetTextStyle(RedGlyphCacheElement::TEXT_STYLE_SHADOW);
    Stage2Log("GLPOST step %d", __LINE__);
    mWaitTextElement.SetTextAlign(RedTextElement::TEXT_HALIGN_CENTER, RedTextElement::TEXT_VALIGN_BASELINE);
    Stage2Log("GLPOST step %d", __LINE__);
    mWaitTextElement.Enable(true);
    Stage2Log("GLPOST step %d", __LINE__);
    mWaitMessageGroup.AddElement(&mWaitTextElement);
    Stage2Log("GLPOST step %d", __LINE__);
    mWaitTimer = 0.0f;
    Stage2Log("GLPOST step %d", __LINE__);
    FLRenderer::AddInterfaceElement(&mWaitMessageGroup, RedInterfaceScreen::CENTER, RedInterfaceScreen::CENTER, true);
    Stage2Log("GLPOST step %d", __LINE__);

    sMissionActive = true;
    Stage2Log("GLPOST step %d", __LINE__);
    LuaHelper::CallProc("ScriptPostLoad");
    Stage2Log("GLPOST step %d", __LINE__);
    LuaHelper::CloseScript();
    Stage2Log("GLPOST step %d", __LINE__);
    FLInputManager::s_instance.Update(0.0f);
    Stage2Log("GLPOST step %d", __LINE__);
    NetGame::CreateVeryLast();
    Stage2Log("GLPOST step %d", __LINE__);
    return 0;
    Stage2Log("GLPOST step %d", __LINE__);
}

void GameLoop::UpdateDedicatedMsg(float fDeltaTime)
{
    if (!g_bNoRender)
    {
        const float fSafeZone = RedInterfaceScreen::GetScreenSafeZone();
        const float fRangeX = (float)RedInterfaceScreen::GetScreenWidth() * fSafeZone - 360.0f;
        const float fRangeY = (float)RedInterfaceScreen::GetScreenHeight() * fSafeZone - 380.0f;
        DedicatedMsgX += fDeltaTime * DedicatedMsgDX;
        DedicatedMsgY += fDeltaTime * DedicatedMsgDY;

        float fX = fmodf(DedicatedMsgX, fRangeX * 2.0f);
        float fY = fmodf(DedicatedMsgY, fRangeY * 2.0f);
        if (fX > fRangeX)
        {
            fX = fRangeX * 2.0f - fX;
        }
        if (fY > fRangeY)
        {
            fY = fRangeY * 2.0f - fY;
        }
        PblVector3 vPosition;
        vPosition.x = fX - fRangeX * 0.5f;
        vPosition.y = fY - fRangeY * 0.5f - 10.0f;
        vPosition.z = 0.0f;
        mDedicatedGroup.SetPosition(vPosition);

        unsigned short acName[128];
        unsigned short acCount[128];

        Team* pTeam1 = Team::sTeams[1];
        const int iCount1 = mShowTeamPoints[0] ? pTeam1->mPoints : pTeam1->mCurReinforcements;
        if (pTeam1->mName)
        {
            PblUnicode::ustrlcpy(acName, pTeam1->mName, 128);
        }
        else
        {
            PblUnicode::ustrncnv(acName, "", 128);
        }
        PblUnicode::usnprintf(acCount, 128, " : %d", iCount1);
        PblUnicode::ustrlcat(acName, acCount, 128);
        mDedicatedTeam1Text.SetText(acName, true);

        Team* pTeam2 = Team::sTeams[2];
        const int iCount2 = mShowTeamPoints[1] ? pTeam2->mPoints : pTeam2->mCurReinforcements;
        if (pTeam2->mName)
        {
            PblUnicode::ustrlcpy(acName, pTeam2->mName, 128);
        }
        else
        {
            PblUnicode::ustrncnv(acName, "", 128);
        }
        PblUnicode::usnprintf(acCount, 128, " : %d", iCount2);
        PblUnicode::ustrlcat(acName, acCount, 128);
        mDedicatedTeam2Text.SetText(acName, true);

        mDedicatedGroup.Enable(!PauseMenu::GetPaused(0));
    }
    else
    {
        UpdateDedicatedNoRender();
    }
}

void GameLoop::Update(float fDeltaTime, float fSystemDeltaTime)
{
    const double s2_t0 = Stage2NowMs();
    if (g_InGameMoviePlayerState)
    {
        FLInputManager::Instance()->Update(fSystemDeltaTime);
        FLRenderer::Render();
        return;
    }

    R0WarmBegin(0);
    { S4P_SCOPE(s4p_lua, PH_LUA); Lua_Callbacks::DoPeriodicLuaGC(false); }

    if (NetGame::IsEnabled())
    {
        if (NetGame::DoesHostKnowILoaded())
        {
            if (!NetGame::IsReadyToPlay())
            {
                if (!mWaitMessageGroup.IsEnabled())
                {
                    mWaitTextElement.SetFont(RedFont::GAMEFONT_SMALL);
                }
                mWaitTextElement.SetText(RedLocalizeDB::Find(0xcf273b03  , false), true);
                mWaitTextElement.Enable(!PauseMenu::GetPaused(PauseMenu::GetPausingViewport()));
                PauseMenu::UpdateAllInstances(fSystemDeltaTime);
            }
            mWaitMessageGroup.Enable(!NetGame::IsReadyToPlay() && netMinPlayersToAutoLaunchDedicated != 0);
        }
        else
        {
            if (!mWaitMessageGroup.IsEnabled())
            {
                const unsigned int uiWaitHash = PblHash("common.waitforhost");
                mWaitTextElement.SetFont(RedFont::GAMEFONT_SMALL);
                mWaitTextElement.SetText(RedLocalizeDB::Find(uiWaitHash, false), true);
            }
            mWaitMessageGroup.Enable(true);
        }

        const float fAlpha = Clamp((1.0f - (float)fabs((double)((mWaitTimer - (float)(int)mWaitTimer) * 2.0f - 1.0f))) * 255.0f, 0.0f, 255.0f);
        mWaitTimer += fDeltaTime;
        mWaitTextElement.m_color.a = (unsigned char)(int)fAlpha;
    }

    if (GameLoop::sShowStats && !GameLoop::sQuitRequested && (NetGame::IsEnabled() || !PauseMenu::GetPaused(0)))
    {
        UpdateStats(fDeltaTime, fSystemDeltaTime);
        return;
    }

    ScreenTransition::sInstance->ScreenTransition::Update(fSystemDeltaTime);
    sSystemDeltaTime = fSystemDeltaTime;

    if (gAttractMode)
    {
        GameLoop::mAttractModeTime -= fDeltaTime;
        if (GameLoop::mAttractModeTime < 0.0f)
        {
            GameSoundEngine::StopAll();
            ShellLoop::SetDemoOver(true);
            sGameOver = true;
            GameState::SetState(0x11e1fc01  );
        }
    }

    if (NetGame::IsDedicated())
    {
        UpdateDedicatedMsg(fSystemDeltaTime);
    }

    frameTimer.Start();

    MotionBlurEffect::Stop(0, 0);
    GameLoop::sDeltaTime = fDeltaTime;
    GameLoop::sClientDeltaTime = fDeltaTime;
    { S4P_SCOPE(s4p_snd, PH_SOUND); GameSoundEngine::Update(fDeltaTime); }
    if (PopupText::IsEnabled())
    {
        PopupText::Update(fSystemDeltaTime);
    }

    bool bGameOverNow = false;
    if ((sPauseMode || IsGameOver()) && !NetGame::IsEnabled())
    {
        if (IsGameOver())
        {
            ItemTimerDisplay::HideAll();
        }
        CameraManager::Instance()->ClearShake();
        FLInputManager::Instance()->Update(fSystemDeltaTime);
        GameLoop::CheckToggleDisplay();
        GameLoop::CheckScreenShots();
        if (CameraManager::Instance()->IsFreeLook(0))
        {
            CameraManager::Instance()->Update(fSystemDeltaTime);
        }
        FLRenderer::Render();
        PauseMenu::DoUpdate(fSystemDeltaTime);
        ((Thread&)sFlashyTextManagerInstance).Update(fSystemDeltaTime);
    }
    else
    {
        if (NetGame::FinishedTimeScale())
        {
            clientInputAcc = 0.0f;
        }
        clientInputAcc += NetGame::GetTimeScale() * GameLoop::sDeltaTime + NetGame::GetTimeAdjust();
        R0GyroTick(GameLoop::sDeltaTime);

        if (netIsClient)
        {
            if (!NetGame::IsEnabled())
            {
                { S4P_SCOPE(s4p_in, PH_INPUT); FLInputManager::Instance()->Update(clientInputAcc); }
                clientInputAcc = 0.0f;
                NetGame::SubmitMove(1);
                NetGame::SetTurnRatio(0.0f);
            }
            else
            {
                int iTurns = 0;
                const float fThreshold = netFrameLock ? netSecondsPerTurn * 0.85f : netSecondsPerTurn * 0.95f;
                while (clientInputAcc >= fThreshold && iTurns < 64)
                {
                    clientInputAcc -= netSecondsPerTurn;
                    ++iTurns;
                }
                if (iTurns > 0)
                {
                    FLInputManager::Instance()->Update((float)iTurns * netSecondsPerTurn);
                    NetGame::SubmitMove(iTurns);
                    NetGame::EnterClient();
                    NetGame::ReceiveClient();
                    NetGame::LeaveClient();
                }
                NetGame::SetTurnRatio((netSecondsPerTurn - fThreshold + clientInputAcc) / netSecondsPerTurn);
            }
            NetGame::SendClient();
            GameLoop::CheckToggleDisplay();
            GameLoop::CheckScreenShots();
        }
        else if (NetGame::IsDedicated())
        {
            const float fStep = netSecondsPerTurn;
            int iTurns = 0;
            while (clientInputAcc >= fStep)
            {
                clientInputAcc -= netSecondsPerTurn;
                ++iTurns;
            }
            if (iTurns > 0)
            {
                FLInputManager::Instance()->Update((float)iTurns * netSecondsPerTurn);
                NetGame::SubmitMove(iTurns);
            }
        }

        if (NetGame::IsHost())
        {
            const float fSavedDelta = GameLoop::sDeltaTime;
            NetGame::ReceiveHost();
            NetGame::ApplyLateMoves();
            int iTurnsRun = 0;
            for (int i = NetGame::GetMaxSimTurns(); i != 0; ++iTurnsRun)
            {
                --i;
                if (!NetGame::IsTurnReady())
                {
                    break;
                }
                GameLoop::sDeltaTime = NetGame::GetTurnStep();
                NetGame::SaveLateState();
                TeamManager::UpdatePositions();
                { S4P_SCOPE(s4p_ai, PH_AI); ControllerManager::Update(GameLoop::sDeltaTime); }
                if (!g_InGameMoviePlayerState)
                {
                    S4P_SCOPE(s4p_entturn, PH_ENT);
                    Thread::UpdateAll(GameLoop::sDeltaTime, false, false);
                }
                NetGame::FinishTurn();
                NetGame::ReceiveHost();
                NetGame::HostChangeSpectator();
                NetGame::HostChangePregame();
            }
            NetGame::UpdatePreGame();
            if (iTurnsRun && !sGameOver && Team::sWinningTeams)
            {
                bGameOverNow = true;
                sGameOver = true;
            }
            NetGame::SendHost();
            GameLoop::sDeltaTime = fSavedDelta;
            if (NetGame::IsEnabled())
            {
                Thread::UpdateAll(GameLoop::sDeltaTime, true, false);
            }
        }
        else
        {
            NetGame::EnterClient();
            if (!sGameOver && Team::sWinningTeams)
            {
                sGameOver = true;
                bGameOverNow = true;
            }
            NetGame::LeaveClient();
        }

        if (netIsClient)
        {
            const float fFrameDelta = GameLoop::sDeltaTime;
            const bool bOneWorldHost = NetGame::IsEnabled() && NetGame::IsHost() && NetGame::IsOneWorld();
            bool bRender = true;
            if (!bOneWorldHost)
            {
                if (NetGame::IsEnabled())
                {
                    const float fTime = NetGame::GetLocalTime();
                    GameLoop::sClientDeltaTime = fTime - clientTimePrev;
                    if (GameLoop::sClientDeltaTime < 0.0f)
                    {
                        GameLoop::sClientDeltaTime = 0.0f;
                    }
                    clientTimePrev = fTime;
                }
                NetGame::EnterClient();
                bRender = NetGame::Predict();
                GameLoop::sDeltaTime = fFrameDelta;
                NetGame::LeaveTurn();
                { S4P_SCOPE(s4p_entframe, PH_ENT); Thread::UpdateAll(GameLoop::sDeltaTime, true, false); }
                NetGame::EnterTurn();
            }
            if (bRender)
            {
                NetGame::LeaveTurn();
                { S4P_SCOPE(s4p_lock, PH_LOCK); LockOnManager::UpdateAll(GameLoop::sDeltaTime); }
                { S4P_SCOPE(s4p_hud, PH_HUD);
                HUD::Manager::Update(fSystemDeltaTime);
                if (!sPauseMode)
                {
                    HUD::GameEvents::Update(fDeltaTime);
                }
                }
                R0WarmBegin(1);
                GameSoundEngine::StartUpdate();
                { S4P_SCOPE(s4p_ren, PH_RENDER); FLRenderer::Render(); }
                { S4P_SCOPE(s4p_sndjob, PH_SOUND); GameSoundEngine::FinishUpdate(); }
                NetGame::EnterTurn();
            }
            if (!bOneWorldHost)
            {
                NetGame::LeaveClient();
            }
        }
        else if (NetGame::IsDedicated())
        {
            NetGame::LeaveTurn();
            HUD::Manager::Update(fSystemDeltaTime);
            if (!sPauseMode)
            {
                HUD::GameEvents::Update(fDeltaTime);
            }
            const unsigned int hView = CameraManager::Instance()->m_hView[0];
            FLRenderer::SetSceneEnable(hView, false);
            FLRenderer::Render();
            FLRenderer::SetSceneEnable(hView, true);
            NetGame::EnterTurn();
        }

        if (NetGame::IsDedicated())
        {
            PauseMenu::DoUpdate(fSystemDeltaTime);
            ((Thread&)sFlashyTextManagerInstance).Update(fSystemDeltaTime);
        }
    }

    { S4P_SCOPE(s4p_gui, PH_GUI);
    SaveGameManager::Update(GameLoop::sDeltaTime);
    NetGame::EnterClient();
    GuiManager::UpdateAll(fSystemDeltaTime);
    NetGame::LeaveClient();
    SaveGameManager::Update(GameLoop::sDeltaTime);
    }

    gPrevFrameTime = frameTimer.GetTime();
    frameTimer.Reset();

    if (NetGame::DetectError() && NetGame::ErrorDismissed())
    {
        if (postLoadHostGame)
        {
            postLoadHostGame->Cancel();
        }
        else if (postLoadJoinGame)
        {
            postLoadJoinGame->Cancel();
        }
        GameState::SetState(0x11e1fc01  );
    }

    if (GameLoop::sQuitRequested && NetGame::CanQuit())
    {
        if (postLoadHostGame)
        {
            postLoadHostGame->Cancel();
        }
        else if (postLoadJoinGame)
        {
            postLoadJoinGame->Cancel();
        }
        GameState::SetState(0x11e1fc01  );

        const Character* pPlayer = Character::FindPlayer(PlayerPrefs::FindByViewport(PauseMenu::GetPausingViewport()));
        if (pPlayer && AreMetagameRulesOn() && GetLastGameWinner() < 0)
        {
            SetLastGameWinner(3 - pPlayer->mTeamNumber);
        }

        if (GameLoop::sShowStats && !NetGame::IsEnabled())
        {
            for (int i = 0; i < Character::sCharacterLimit; ++i)
            {
                Character* pCharacter = Character::GetPtr(i);
                if (pCharacter && pCharacter->mMedalsMgr)
                {
                    pCharacter->mMedalsMgr->SaveMedals();
                }
            }
        }
    }

    bool bLeaveClient = true;
    if (NetGame::IsEnabled() && NetGame::IsHost() && NetGame::IsDedicated())
    {
        bLeaveClient = false;
    }
    else
    {
        NetGame::EnterClient();
    }

    if (bGameOverNow && !EndDisplay::Instance()->HasBeenDisplayed())
    {
        EndDisplay::Instance()->Show(Team::sWinningTeams, END_DISPLAY_TIME);
        SpawnDisplay::Instance(0)->Hide(0);
    }

    if (sGameOver)
    {
        if (!EndDisplay::Instance()->IsFinished())
        {
            EndDisplay::Instance()->Update(fSystemDeltaTime);
        }

        if (sGameOver && EndDisplay::Instance()->IsFinished())
        {
            if (!NetGame::IsEnabled() || netIsClient)
            {
                ScopeDisplay::HideAll();
            }

            if (gLogFinalScore)
            {
                FILE* pFile = fopen("finalscore.log", "a+");
                if (pFile)
                {
                    char acDate[16];
                    char acTime[16];
                    _strdate(acDate);
                    _strtime(acTime);
                    fprintf(pFile, "%s %s\t%s\t%4ds", acDate, acTime, mMissionScript, (int)GetMissionTime());
                    for (int iTeam = 1; iTeam <= 2; ++iTeam)
                    {
                        const Team* pTeam = Team::sTeams[iTeam];
                        const bool bPlayerTeam = AIUtil::IsPlayerTeam(iTeam);
                        const int iReinforcements = pTeam->mMaxReinforcements < 0x7fffffff ? pTeam->mCurReinforcements : -1;
                        const int iWinningTeams = Team::sWinningTeams;
                        const int iMembers = pTeam->mMemberCount;
                        const int iSide = pTeam->mSide;
                        fprintf(pFile, "\t%c=%s\t%du@%d%c\t%3dr\t%2dp",
                                (iWinningTeams & (1 << iTeam)) ? 'W' : 'L',
                                sSideNamePrefixes[iSide],
                                iMembers,
                                AIDifficulty::GetIntSkill((const UnitController*)bPlayerTeam, false),
                                bPlayerTeam ? 'P' : ' ',
                                iReinforcements,
                                pTeam->mPoints);
                    }
                    fprintf(pFile, "\n");
                    fflush(pFile);
                    fclose(pFile);
                }
            }

            sGameOver = true;
            if (gAttractMode)
            {
                GameState::SetState(0x11e1fc01  );
            }
            endTimer.Update(fSystemDeltaTime);
            if (!NetGame::IsEnabled() || NetGame::IsGameOver())
            {
                const bool bEndDisplayFinished = EndDisplay::Instance()->IsFinished();
                if ((endTimer.IsFinished() || bEndDisplayFinished) && !GameLoop::sShowStats &&
                    (NetGame::IsEnabled() || !PauseMenu::GetPaused(0)))
                {
                    EndDisplay::Instance()->Hide();
                    PauseMenu::SetPaused(0, false);
                    GameLoop::sShowStats = true;
                    if (!NetGame::IsEnabled())
                    {
                        PlayerStats::AddGameStatsToProfile();
                    }
                    PauseMenu::SetStatVisible();
                    Stage2Log("R0RESULTS match over: results screen opened (norender=%d r0World=%d)", (int)g_bNoRender, (int)g_r0World);
                    GameSoundEngine::StopAll();
                    if (Music* pMusic = VoiceOverManager::sInstance->GetAmbientMusic().GetMusic())
                    {
                        Snd::SoundStream::Properties* pProps =
                            const_cast<Snd::SoundStream::Properties*>(pMusic->GetProperties(false));
                        if (pProps)
                        {
                            pProps->SetLooping(true);
                            Snd::SoundStream::Play(pProps, true);
                        }
                    }
                }
            }
        }
    }

    if (bLeaveClient)
    {
        NetGame::LeaveClient();
    }

    Stage2AddSimMs(Stage2NowMs() - s2_t0);
    const double s2_harn0 = Stage2NowMs();
    Stage2Frame(fDeltaTime, GetMissionTime());
    Stage2AddHarnMs(Stage2NowMs() - s2_harn0);
}

int GameLoop::Cleanup()
{
    Stage4StatusEvent("mission-cleanup");
    if (RedMissionLog::Enabled())
    {
        _exit(0);
    }

    TeamAssistManager::Destroy();

    if (mbMetagameRules && mLastGameWinner > 0 && Team::sTeams[1]->GetSide() > Team::sTeams[2]->GetSide())
    {
        mLastGameWinner = 3 - mLastGameWinner;
    }

    Lua_Callbacks::Cleanup();
    sPauseMode = false;
    sGameOver = false;
    PlayerController::sEnabled = -1;

    if (NetGame::IsDedicated())
    {
        FLRenderer::RemoveInterfaceElement(CameraManager::Instance()->m_hView[0], &mDedicatedGroup);
    }

    mWaitMessageGroup.Enable(false);
    mWaitMessageGroup.RemoveAllElements();
    mWaitTextElement.Cleanup();
    FLRenderer::RemoveInterfaceElement(&mWaitMessageGroup);
    RedTerrain::Deactivate();

    sPauseMode = false;
    mAttractGroup.Enable(false);
    mAttractGroup.RemoveAllElements();
    mAttractInfoText.Cleanup();

    mDedicatedGroup.Enable(false);
    mDedicatedGroup.RemoveAllElements();
    mDedicatedTitleText.Cleanup();
    mDedicatedTeam1Text.Cleanup();
    mDedicatedTeam2Text.Cleanup();

    SpawnManager::Destroy();
    Team::DestroyAll();
    ObjectiveManager::DestroyAll();
    PAManager::Destroy();
    EventManager::Cleanup();
    HUD::EventQueue::Destroy();
    SpaceAssault::Destroy();
    NetGame::DestroyClient();

    if (ShellLoop::GetNetCableErrorOnEnter())
    {
        netEnabled = false;
        netEnabledNext = false;
        NetSetup::SetInNetGame(false);
    }
    return 0;
}

void GameLoop::SetWorldFilename(char const* pcName)
{
    if (!pcName)
    {
        memset(mWorldFileName, 0, sizeof(mWorldFileName));
        return;
    }
    if (!mWorldFileName[0])
    {
        strlcpy(mWorldFileName, pcName, sizeof(mWorldFileName));
    }
}

void GameLoop::SetTerrainFilename(char const* pcName)
{
    if (!pcName)
    {
        memset(mTerrainFileName, 0, sizeof(mTerrainFileName));
        return;
    }
    if (!mTerrainFileName[0])
    {
        strlcpy(mTerrainFileName, pcName, sizeof(mTerrainFileName));
    }
}

void GameLoop::SetJoystickYFlip(int iFlip)
{
    RawControllerInputs* pJoystick = FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport());
    if (pJoystick)
    {
        pJoystick->SetFlip(iFlip != 0);
    }
}

int GameLoop::GetJoystickYFlip()
{
    RawControllerInputs* pJoystick = FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport());
    if (pJoystick)
    {
        return pJoystick->GetFlipForMode(pJoystick->GetInputMode());
    }
    return 0;
}

void GameLoop::SetNextMission(char const* pcName)
{

    if (pcName)
    {
        strlcpy(mMissionScript, pcName, sizeof(mMissionScript));
    }
    else
    {
        memset(mMissionScript, 0, sizeof(mMissionScript));
    }

    mMissionScriptHash = PblHash(mMissionScript);
}

    bool GameLoop::mbCanSwitchSides = true;

extern bool netAutoAssignTeams;

bool netAutoAssignTeamsOriginalSetting = netAutoAssignTeams;

void GameLoop::SetCanSwitchSides(bool bFlag)
{
    GameLoop::mbCanSwitchSides = bFlag;
    if (NetGame::IsEnabled())
    {
        netAutoAssignTeams = !bFlag;
        if (netInShell)
        {
            netAutoAssignTeamsOriginalSetting = !bFlag;
        }
    }
}

namespace RedScreenShot
{
    bool TakeScreenShot();
}

void GameLoop::CheckScreenShots()
{
    RawControllerInputs* pInputs = FLInputManager::Instance()->GetPlayerJoystick(0);
    if (pInputs->mScreenshotButtonState[1])
    {
        const float fSaved = GameLoop::sClientDeltaTime;
        GameLoop::sClientDeltaTime = 0.0f;
        RedScreenShot::TakeScreenShot();
        GameLoop::sClientDeltaTime = fSaved;
    }
}

void GameLoop::CheckToggleDisplay()
{
    FLInputManager::Instance()->GetPlayerJoystick(0)->GetKeyboard()->IsKeyDown(0x46);
}

bool GameLoop::GetCanSwitchSides()
{
    if (!NetGame::IsEnabled())
    {
        return GameLoop::mbCanSwitchSides && !GameLoop::mbMetagameRules;
    }
    return !netAutoAssignTeams;
}

namespace HUD
{
namespace Manager
{

void Update(float fDeltaTime)
{
    float fScale = 1.0f;
    if (gEditor)
    {
        gEditor->Update(FLInputManager::Instance()->GetPlayerJoystick(0), fDeltaTime);
        if (gEditor->mEnabled)
        {
            fScale = 0.0001f;
        }
    }
    HUD::Element::UpdateAll(fScale * fDeltaTime);
}
}
}

extern bool netIsDedicated;

void GameLoop::UpdateStats(float fDeltaTime, float fSystemDeltaTime)
{
    if (gAttractMode)
    {
        return;
    }

    if ((g_bNoRender && !g_r0World) || PauseMenu::AllStatsDone())
    {
        GameLoop::sShowStats = false;
        if (!NetGame::IsEnabled())
        {
            for (int i = 0; i < Character::sCharacterLimit; ++i)
            {
                Character* character = Character::GetPtr(i);
                if (character && character->mMedalsMgr)
                {
                    character->mMedalsMgr->SaveMedals();
                }
            }
        }
        if (NetGame::IsEnabled() && !netIsDedicated)
        {
            NetGame::EnterClient();
            NetGame::LeaveClient();
        }
        if (MissionPlayList::SelectNextEntry())
        {
            GameState::SetState(0x8ff60339  );
        }
        else
        {
            if (postLoadHostGame)
            {
                postLoadHostGame->Cancel();
            }
            else if (postLoadJoinGame)
            {
                postLoadJoinGame->Cancel();
            }
            GameState::SetState(0x11e1fc01  );
        }
        return;
    }

    FLInputManager::Instance()->Update(GameLoop::sDeltaTime);
    if (FLInputManager::s_instance.AnyMissing() && NetGame::IsEnabled())
    {
        LuaHelper::CallTableProcWThis(GuiManager::Instance()->mCurrentScope, "Update", fSystemDeltaTime);
    }
    NetGame::SubmitMove(1);
    NetGame::SendClient();
    if (NetGame::IsHost())
    {
        while (NetGame::IsTurnReady())
        {
            NetGame::FinishTurn();
        }
        NetGame::SendHost();
    }
    NetGame::EnterClient();
    CameraManager::Instance()->Update(GameLoop::sDeltaTime);
    FLRenderer::SetSceneEnable(0, false);
    FLRenderer::Render();
    PauseMenu::DoUpdate(fSystemDeltaTime);
    ((Thread&)sFlashyTextManagerInstance).Update(fSystemDeltaTime);
    GameSoundEngine::Update(fSystemDeltaTime);
    GuiManager::UpdateAll(fSystemDeltaTime);
    ScreenTransition::sInstance->ScreenTransition::Update(fSystemDeltaTime);
    NetGame::ReceiveClient();
    NetGame::LeaveClient();
    if (NetGame::IsHost())
    {
        NetGame::ReceiveHost();
    }
}

bool gNoAIRespawn;

PblPerformanceTimer frameTimer;
