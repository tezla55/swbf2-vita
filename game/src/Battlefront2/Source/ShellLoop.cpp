extern "C" {
void Stage2Log(const char* fmt, ...);
double Stage2NowMs(void);
void Stage4Boot(const char* stage, int line);
}
#include "ShellLoop.h"
#include "PerformanceTimer.h"
#include "CameraManager.h"
#include "DownloadableContent.h"
#include "Entity.h"
#include "FLInputManager.h"
#include "GameLoop.h"
#include "GameMovie.h"
#include "GameState.h"
#include "LoadUtil.h"
#include "LuaHelper.h"
#include "LuaScript.h"
#include "MissionPlayList.h"
#include "NetGame.h"
#include "ProceduralAnimation.h"
#include "FLGuiManager.h"
#include "GameSoundEngine.h"
#include "LuaCallbacks.h"
#include "LuaCallbacks_Sound.h"
#include "ScreenTransition.h"
#include "Thread.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Interface/RedShadowBlob.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"
#include "RedEngineFL/Util/RedSceneManager.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "PlayerProfile.h"
#include "GameMemory.h"

#include <windows.h>
#include "NetSetup.h"
#include "NetMatch.h"
#include "CommandLine.h"

ShellLoop::eLEGALSCREENS_SHOWTYPE ShellLoop::sLegalShowtype;

LuaScript* ShellLoop::ifScript;

int ShellLoop::mLastGameNumCameras;

float ShellLoop::sDeltaTime;

PblTimeBase::Stamp ShellLoop::sMissionTime;

float ShellLoop::clientInputAcc;

float ShellLoop::clientRenderAcc;

unsigned int ShellLoop::sSystemDeltaTime;

unsigned int ShellLoop::clientTimePrev;

namespace PblBuildType
{
    extern bool gDemoBuild;
}
namespace PblBuildType
{
    extern bool gCreateMemoryProfile;
}
namespace PblBuildType
{

    bool gDemoHasSplitscreen;
}
namespace PblBuildType
{

    bool gDemoHost;
}
namespace PblBuildType
{

    bool gDemoNoInputRebind;
}
namespace PblBuildType
{

    bool gFinalBuild = true;
}
namespace PblBuildType
{

    bool gXBox_DVDDemo = true;
}
namespace PblBuildType
{

    bool gE3Demo = true;
}
namespace PblBuildType
{

    bool gDemoAutoAssign = true;
}

extern bool gAttractMode;
extern bool gDemoMode;

namespace ObjectiveManager
{
    void Init(); void DestroyAll();
}

float ShellLoop::GetMissionTime()
{
    return sMissionTime.GetElapsed();
}

int ShellLoop::Init()
{
    mLastGameNumCameras = GameLoop::mNumCameras;
    Stage4Boot("SHELL-INIT", __LINE__);
    NetGame::ClearAllCDKeyInfo();
    Stage4Boot("SHELL-INIT", __LINE__);
    EntityEx::InitFind();
    Stage4Boot("SHELL-INIT", __LINE__);
    FLInputManager::s_instance.SetHotController(-1);
    Stage4Boot("SHELL-INIT", __LINE__);
    GameLoop::SetMetagameRulesOn(false);
    Stage4Boot("SHELL-INIT", __LINE__);
    if (FLInputManager::Instance()->GetSecondaryPort() < 0)
    {
        GameLoop::mNumCameras = 1;
    }
    GameLoop::mbHistoricalRules = false;
    Stage4Boot("SHELL-INIT", __LINE__);
    GameLoop::SetCanSwitchSides(true);
    Stage4Boot("SHELL-INIT", __LINE__);

    CameraManager::Instance()->SetNumCameras(0);
    Stage4Boot("SHELL-INIT", __LINE__);
    CameraManager::Instance()->SetNumCameras(GameLoop::mNumCameras);
    Stage4Boot("SHELL-INIT", __LINE__);
    CameraManager::Instance()->MapMode(0);
    Stage4Boot("SHELL-INIT", __LINE__);
    if (mLastGameNumCameras == 1 && FLInputManager::Instance()->GetPrimaryPort())
    {
        FLInputManager::s_instance.UnbindController(1);
    }

    ObjectiveManager::Init();
    Stage4Boot("SHELL-INIT", __LINE__);
    PAManager::Create();
    Stage4Boot("SHELL-INIT", __LINE__);
    LoadUtil::ReadDataFile("shell.lvl", 0, 0, 0, 0, 0);
    Stage4Boot("SHELL-INIT", __LINE__);

    LuaHelper::InitState();
    Stage4Boot("SHELL-INIT", __LINE__);
    lua_setgcthreshold(LuaHelper::mState, 0x400);
    Stage4Boot("SHELL-INIT", __LINE__);
    if (PblBuildType::gDemoBuild)
    {
        lua_pushboolean(LuaHelper::mState, true);
        LuaHelper::SetGlobal("gDemoBuild");
        if (PblBuildType::gDemoNoInputRebind)
        {
            lua_pushboolean(LuaHelper::mState, true);
            LuaHelper::SetGlobal("gNoControllerChanges");
        }
        if (PblBuildType::gCreateMemoryProfile)
        {
            lua_pushboolean(LuaHelper::mState, true);
            LuaHelper::SetGlobal("gNoNewProfiles");
        }
        if (PblBuildType::gXBox_DVDDemo)
        {
            lua_pushboolean(LuaHelper::mState, true);
            LuaHelper::SetGlobal("gXBox_DVDDemo");
        }
        if (PblBuildType::gE3Demo)
        {
            lua_pushboolean(LuaHelper::mState, true);
            LuaHelper::SetGlobal("gE3Demo");
        }
        lua_pushboolean(LuaHelper::mState, true);
        LuaHelper::SetGlobal("gDemoHasMP");
        if (PblBuildType::gDemoHasSplitscreen)
        {
            lua_pushboolean(LuaHelper::mState, true);
            LuaHelper::SetGlobal("gDemoHasSplitscreen");
        }
        lua_pushboolean(LuaHelper::mState, PblBuildType::gDemoHost);
        LuaHelper::SetGlobal("gDemoHost");
    }
    if (PblBuildType::gFinalBuild)
    {
        lua_pushboolean(LuaHelper::mState, true);
        LuaHelper::SetGlobal("gFinalBuild");
    }
    lua_pushboolean(LuaHelper::mState, true);
    Stage4Boot("SHELL-INIT", __LINE__);
    LuaHelper::SetGlobal("gMovieAttractMode");
    Stage4Boot("SHELL-INIT", __LINE__);

    ifScript = new LuaScript;
    Stage4Boot("SHELL-INIT", __LINE__);
    ifScript->LoadScript("shell_interface");
    Stage4Boot("SHELL-INIT", __LINE__);

    if (sLegalShowtype == eLEGALSCREENS_SHOWFAST)
    {
        LuaHelper::GetGlobal("ifs_legal");
        LuaHelper::TableWriteVal("bEverSkipped", true);
        lua_settop(LuaHelper::mState, -2);
    }
    DownloadableContent::AddMissions(ifScript);
    Stage4Boot("SHELL-INIT", __LINE__);
    MissionPlayList::PushToLua();
    Stage4Boot("SHELL-INIT", __LINE__);
    LuaScriptFactory::PurgeUnused();
    Stage4Boot("SHELL-INIT", __LINE__);
    NetGame::CreateClient();
    Stage4Boot("SHELL-INIT", __LINE__);
    NetGame::EnterClient();
    Stage4Boot("SHELL-INIT", __LINE__);

    sMissionTime.Mark(GameState::GetSystemTimeBase());
    Stage4Boot("SHELL-INIT", __LINE__);
    sDeltaTime = 0.0f;
    Stage4Boot("SHELL-INIT", __LINE__);
    ShellLoop::sSystemDeltaTime = 0;
    Stage4Boot("SHELL-INIT", __LINE__);
    ShellLoop::clientInputAcc = 0.0f;
    Stage4Boot("SHELL-INIT", __LINE__);
    ShellLoop::clientRenderAcc = 0.0f;
    Stage4Boot("SHELL-INIT", __LINE__);
    ShellLoop::clientTimePrev = 0;
    Stage4Boot("SHELL-INIT", __LINE__);
    if (gAttractMode)
    {
        gDemoMode = false;
        gAttractMode = false;
    }
    return 0;
    Stage4Boot("SHELL-INIT", __LINE__);
}

bool ShellLoop::mbNetCableErrorOnEnter;

unsigned int ShellLoop::mbNetCableScreenHash;

int ShellLoop::mbNetCableErrorTimer;

unsigned int ShellLoop::mpNoCableMessageHash;

int ShellLoop::sIngameErrorSeverity;

void InitMouseCursor();

int ShellLoop::PostLoad()
{
    RedRenderer::PostLoad();
    Stage4Boot("SHELL-POSTLOAD", __LINE__);
    InitMouseCursor();
    Stage4Boot("SHELL-POSTLOAD", __LINE__);
    GameMemory::ReleaseTempHeap();
    Stage4Boot("SHELL-POSTLOAD", __LINE__);
    GameMovie::Open();
    Stage4Boot("SHELL-POSTLOAD", __LINE__);
    RedShadowBlob::Create();
    Stage4Boot("SHELL-POSTLOAD", __LINE__);
    RedSceneManager::SetupStaticWorld();
    Stage4Boot("SHELL-POSTLOAD", __LINE__);
    CameraManager::Instance()->QuickSetupCameras();
    Stage4Boot("SHELL-POSTLOAD", __LINE__);

    FLInputManager::s_instance.SetHotController(-1);
    Stage4Boot("SHELL-POSTLOAD", __LINE__);
    FLInputManager::s_instance.Update(0.0f);
    Stage4Boot("SHELL-POSTLOAD", __LINE__);
    if (FLInputManager::s_instance.IsControllerBound(0))
    {
        PlayerProfile::GetProfile(0)->ApplySettings();
    }
    FLInputManager::s_instance.RescanForMissing();
    Stage4Boot("SHELL-POSTLOAD", __LINE__);

    RedRenderer::SetSoftnessEnable(false);
    Stage4Boot("SHELL-POSTLOAD", __LINE__);
    return 0;
    Stage4Boot("SHELL-POSTLOAD", __LINE__);
}

extern PblPerformanceTimer frameTimer;

namespace SaveGameManager
{
    void Update(float fDeltaTime);
}

namespace FLRenderer
{
    void Render();
}

static void fnErrorBoxOk(bool)
{
}

int ShellLoop::Update(float fDeltaTime)
{
    {
        static bool s_logohangFirst = true;
        if (s_logohangFirst) { s_logohangFirst = false; Stage4Boot("SHELL-FIRST-UPDATE", __LINE__); }
    }
    frameTimer.Start();

    Lua_Callbacks::UpdateShellMusic(fDeltaTime);
    GameSoundEngine::Update(fDeltaTime);
    sDeltaTime = fDeltaTime;
    ShellLoop::clientInputAcc += fDeltaTime;
    ShellLoop::clientRenderAcc += fDeltaTime;
    Lua_Callbacks::DoPeriodicLuaGC(false);
    FLInputManager::Instance()->Update(sDeltaTime);
    GuiManager::UpdateAll(sDeltaTime);
    SaveGameManager::Update(sDeltaTime);
    if (ScreenTransition::sInstance)
    {
        ScreenTransition::sInstance->ScreenTransition::Update(sDeltaTime);
    }
    Thread::UpdateAll(sDeltaTime, false, false);
    Thread::UpdateAll(sDeltaTime, true, false);
    GameMovie::Update(fDeltaTime);
    if (RedShadowBlob::Instance())
    {
        RedShadowBlob::Instance()->Update();
    }
    FLRenderer::Render();

    frameTimer.Stop();

    if (mbNetCableErrorOnEnter)
    {
        const unsigned int uiScreen =
            PblHash(GuiManager::Instance()->mCurrentScope);
        int iTimer;
        if (mbNetCableScreenHash != uiScreen)
        {
            mbNetCableScreenHash = uiScreen;
            iTimer = 0;
        }
        else
        {
            iTimer = ++mbNetCableErrorTimer;
            if (iTimer > 5)
            {
                mbNetCableErrorOnEnter = false;
                GuiManager* pGuiManager = GuiManager::Instance();
                const unsigned short* pMessage = RedLocalizeDB::Find(mpNoCableMessageHash, false);
                pGuiManager->OpenError((GuiManager::eErrorSeverity)sIngameErrorSeverity, pMessage, 0, fnErrorBoxOk);
                iTimer = mbNetCableErrorTimer;
            }
        }
        if (uiScreen == 0xDE500916  )
        {
            iTimer = 0;
        }
        mbNetCableErrorTimer = iTimer;
    }
    return 1;
}

void ShellLoop::SetNetCableErrorOnEnter(int severity, const char* message)
{
    mbNetCableErrorOnEnter = true;
    mbNetCableErrorTimer = 0;
    sIngameErrorSeverity = severity;
    mpNoCableMessageHash = message ? (unsigned int)PblHash(message) : 0x7d77adfe  ;
    NetSetup::mNoticeNoCable = false;
    if (severity >= 8)
    {
        NetMatch::CancelLogin(0, false);
    }
    NetMatch::EndRegisterGame();
}

bool ShellLoop::GetNetCableErrorOnEnter()
{
    return mbNetCableErrorOnEnter;
}

int ShellLoop::Cleanup()
{
    GameMovie::Close();
    if (ShellLoop::ifScript)
    {
        delete ShellLoop::ifScript;
    }
    ShellLoop::ifScript = 0;
    gGamespyAutoConnectAddr[0] = 0;
    ShellLoop::mbNetCableErrorOnEnter = false;
    ShellLoop::mbNetCableErrorTimer = 0;
    ObjectiveManager::DestroyAll();
    RedShadowBlob::Destroy();
    PAManager::Destroy();
    NetGame::DestroyClient();
    return 0;
}

bool ShellLoop::mDemoIsOver = false;
