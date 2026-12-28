
extern "C" unsigned R0FrameNo(void);
extern "C" void Stage4Log(const char* fmt, ...);
#include "RedEngineFL/Util/RedCommandConsole.h"

#include <stdio.h>
#include <string.h>

#include "PauseMenu.h"

#include "BootDisplay.h"
#include "CameraManager.h"
#include "CaptureDisplay.h"
#include "FLGuiManager.h"
#include "FLInputManager.h"
#include "FLJoystick.h"
#include "GameLoop.h"
#include "PlayerProfile.h"
#include "PlayerStats.h"
#include "GameSoundEngine.h"
#include "HeroMessageDisplay.h"
#include "HUDGameEvents.h"
#include "HUDElementMap.h"
#include "HUDEvent.h"
#include "HUDManager.h"
#include "MessageDisplay.h"
#include "NetGame.h"
#include "ReticuleDisplay.h"
#include "SpectatorDisplay.h"
#include "Battlefront2/Platform/Pc/pcSpawnDisplay.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "RedEngineFL/input/pc/pcRedInputManager.h"
#include "SoundFL/source/sndbus.h"
#include "SoundFL/source/sndenginebase.h"
#include "SoundFL/source/win/sndengine.h"
#include "Trigger.h"
#include "PlayerController.h"

bool GameLoop::sFreeMode;

void GameLoop::SetFreeMode(bool bFreeCamera)
{
    if (sFreeMode == bFreeCamera)
    {
        return;
    }
    sFreeMode = bFreeCamera;
    if (bFreeCamera)
    {
        CameraManager::Instance()->FreeLook(0);
    }
    else
    {
        CameraManager::Instance()->ChaseMode(0);
    }
}

class StatusDisplay
{
public:
    static void EnableViewport(unsigned int uiViewport, bool bEnable);
};

namespace PopupText
{
void DisablePopup();
}

extern bool gAttractMode;
extern bool sPauseMenuSoundEnabled;
extern bool gPauseReverbEnabled;
extern int gSkipToPlayerListState;
extern float gSkipToPlayerListTime;

int PauseMenu::sPausingViewport = -1;

bool PauseMenu::sSkipToPlayerList;

bool PauseMenu::sPauseDedicated;

PauseMenu _sPauseMenuInstance[1];

PauseMenu* PauseMenu::sPauseMenuInstance = _sPauseMenuInstance;

bool PauseMenu::sEnablePause = true;

namespace
{

inline void EnableDisplays(int iViewport, bool bEnable)
{
    StatusDisplay::EnableViewport(iViewport, bEnable);
    ReticuleDisplay::EnableViewport(iViewport, bEnable);
    CaptureDisplay::EnableViewport(iViewport, bEnable);
    MessageDisplay::EnableViewport(iViewport, bEnable);
    BootDisplay::EnableViewport(iViewport, bEnable);
    HeroMessageDisplay::EnableViewport(iViewport, bEnable);
    SpectatorDisplay::EnableViewport(iViewport, bEnable);
}

void EnableScreenGroups(bool bEnable)
{
    for (int i = 0; i < 5; ++i)
    {
        HUD::gScreenGroup[i].Enable(bEnable);
    }
}

}

PauseMenu::PauseMenu()
{
    mVisible = false;
    mFreecamView = false;
    mEntryStatusVisible = true;
    mShowStats = false;
    mStatsDone = false;
    mDebounceTime = 0.0f;
    mInGameReverb = 0;
    mPauseReverb.SetRoomGain(0.0f);
    mPauseReverb.SetRoomHFGain(0.0f);
    mPauseReverb.SetERGain(0.0f);
    mPauseReverb.SetReverbGain(0.0f);
    PauseMenu::sSkipToPlayerList = false;
}

PauseMenu::~PauseMenu()
{
}

bool PauseMenu::GetPaused(int iViewport)
{
    return sPauseMenuInstance[iViewport].mVisible;
}

void PauseMenu::SetPaused(int iViewport, bool bPaused)
{
    sPauseMenuInstance[iViewport]._SetPaused(bPaused);
}

void PauseMenu::SetFreeCamera(int iViewport, bool bFreeCamera)
{
    sPauseMenuInstance[0]._SetFreeCamera(bFreeCamera);
}

int PauseMenu::GetPausingViewport()
{
    if (PauseMenu::sPausingViewport >= 0)
    {
        return PauseMenu::sPausingViewport;
    }

    return (FLInputManager::Instance()->GetPrimaryPort() >= 0) ? FLInputManager::Instance()->GetPrimaryPort() : 0;
}

int PauseMenu::GetPausingJoystick()
{
    int iViewport = PauseMenu::sPausingViewport;
    if (iViewport >= 0)
    {
        int iJoystick = FLInputManager::s_instance.GetHWPort(iViewport);
        return (iJoystick >= 0) ? iJoystick : iViewport;
    }
    return (FLInputManager::Instance()->GetPrimaryPort() >= 0) ? FLInputManager::Instance()->GetPrimaryPort() : 0;
}

void PauseMenu::SetStatVisible()
{
    for (unsigned int i = 0; i < CameraManager::sInstance->m_iNumCam; ++i)
    {
        sPauseMenuInstance[i]._SetStatsVisible();
    }
}

bool PauseMenu::DoUpdate(float fDeltaTime)
{
    for (unsigned int i = 0; i < CameraManager::sInstance->m_iNumCam; ++i)
    {
        sPauseMenuInstance[i].Update(fDeltaTime);
    }
    return true;
}

void PauseMenu::SetStatsDone()
{
    for (unsigned int i = 0; i < CameraManager::sInstance->m_iNumCam; ++i)
    {
        if (sPauseMenuInstance[i].mShowStats)
        {
            sPauseMenuInstance[i].mStatsDone = true;
        }
    }
}

void PauseMenu::_Init(int iViewport)
{
    mViewport = iViewport;
    ActivateThread(0, PER_LOCAL_TURN);
    mFreecamSetting = false;
    mShowStats = false;
    mStatsDone = false;
    PauseMenu::sSkipToPlayerList = false;
    PauseMenu::sPauseDedicated = false;
}

void PauseMenu::Init()
{
    for (unsigned int i = 0; i < GameLoop::mNumCameras; ++i)
    {
        sPauseMenuInstance[i]._Init(i);
    }
}

bool PauseMenu::IsPauseAllowed()
{
    return !NetGame::IsEnabled();
}

void PauseMenu::_SetPauseAudio(bool bPause)
{
    if (bPause && GameLoop::IsGameOver())
    {
        GameSoundEngine::StopAll();
    }

    if (NetGame::IsEnabled() && NetGame::GetNumLocalPlayers() > 1)
    {
        return;
    }
    if (GameLoop::IsGameOver())
    {
        return;
    }

    Snd::Bus* pBus = Snd::Bus::FindByHashID(0xFA930D1C  );
    if (bPause)
    {
        if (pBus)
        {
            pBus->Fade(1.0f, 0.0f, -1.0f);
        }

        const unsigned int uiNumCameras = CameraManager::sInstance->m_iNumCam;
        for (unsigned int i = 0; i < uiNumCameras; ++i)
        {
            Snd::EngineBase::smListeners[i].mFlags &= ~Snd::ListenerBase::flags_reverbUpdate;
        }

        if (gPauseReverbEnabled)
        {
            mInGameReverb = const_cast<Snd::I3DL2Reverb*>(Snd::Engine::GetGlobalReverb());
            Snd::Engine::SetGlobalReverb(&mPauseReverb);
        }
    }
    else
    {
        if (pBus)
        {
            pBus->Fade(1.0f, 1.0f, -1.0f);
        }

        const unsigned int uiNumCameras = CameraManager::sInstance->m_iNumCam;
        for (unsigned int i = 0; i < uiNumCameras; ++i)
        {
            Snd::Listener& listener = Snd::EngineBase::smListeners[i];
            Snd::Space* pSpace = listener.mSpace;
            listener.mFlags |= Snd::ListenerBase::flags_reverbUpdate;
            listener.mSpace = 0;
            listener.SetSpace(pSpace);
        }

        if (gPauseReverbEnabled)
        {
            if (mInGameReverb)
            {
                Snd::Engine::SetGlobalReverb(mInGameReverb);
            }
            mInGameReverb = 0;
        }
    }
}

void PauseMenu::_SetPaused(bool bPaused)
{
    if (bPaused == mVisible || mDebounceTime > 0.0f)
    {
        return;
    }

    int iViewport = mViewport;
    mVisible = bPaused;
    mDebounceTime = 0.25f;
    if (GameLoop::IsGameOver())
    {
        iViewport = 0;
    }

    RedInputManager::GetMouse(0)->SetCursorPos(RedInterfaceScreen::GetScreenWidth() >> 1,
                                               RedInterfaceScreen::GetScreenHeight() >> 1);

    GuiManager* pGui = GuiManager::Instance(iViewport);
    if (mVisible)
    {
        if (iViewport < 1)
        {
            pGui->PushScreen("ifs_pausemenu", iViewport, 0);
        }
        else
        {
            char screen[256];
            _snprintf(screen, 256, "ifs_pausemenu%d", iViewport + 1);
            pGui->PushScreen(screen, iViewport, 0);
        }
        GuiManager::sStartupDelay = 3;
        _SetPauseAudio(true);

        if (PauseMenu::IsPauseAllowed())
        {
            GameLoop::Pause();
        }
        else if (!NetGame::IsEnabled())
        {
            PlayerController::sEnabled = 0;
        }
    }
    else
    {
        pGui->PopScreen(0);

        if (PauseMenu::IsPauseAllowed())
        {
            GameLoop::Resume();
        }
        else
        {
            PlayerController::sEnabled = !NetGame::IsEnabled() ? -1 : PlayerController::sEnabled;
        }

        PopupText::DisablePopup();
        FLInputManager::s_instance
            .GetPlayerJoystick(GuiManager::GetJoystickFromViewport(GuiManager::mCurViewport))
            ->ClearInputsToOff();
        _SetPauseAudio(false);
    }

    if (sPauseMenuSoundEnabled)
    {
        StatusDisplay::EnableViewport(iViewport, !mVisible);
        ReticuleDisplay::EnableViewport(iViewport, !mVisible);
        CaptureDisplay::EnableViewport(iViewport, !mVisible);
        MessageDisplay::EnableViewport(iViewport, !mVisible);
        BootDisplay::EnableViewport(iViewport, !mVisible);
        HeroMessageDisplay::EnableViewport(iViewport, !mVisible);
        SpectatorDisplay::EnableViewport(iViewport, !mVisible);
        for (unsigned int i = 0; i < 5; ++i)
        {
            HUD::gScreenGroup[i].Enable(!mVisible);
            HUD::gScreenGroupEdit[i].Enable(HUD::gScreenGroupEditEnabled && !mVisible);
        }

        MessageDisplay* pMessages = MessageDisplay::Instance(iViewport, MessageDisplay::DISPLAY_SYSTEM_MSG);
        if (pMessages)
        {
            pMessages->Update(0.01f);
        }
        pMessages = MessageDisplay::Instance(iViewport, MessageDisplay::DISPLAY_SYSTEM_MSG);
        if (pMessages)
        {
            pMessages->Update(0.01f);
        }

        PauseMenu::sPausingViewport = !mVisible ? -1 : PauseMenu::sPausingViewport;
    }
}

void PauseMenu::_SetFreeCamera(bool bFreeCamera)
{
    bool bFree = !mFreecamSetting;
    mFreecamSetting = bFree;
    if (mFreecamView == bFree)
    {
        return;
    }

    GuiManager* pGui = GuiManager::Instance(mViewport);
    if (mVisible)
    {
        StatusDisplay::EnableViewport(mViewport, true);
        pGui->PopScreen(0);
        mVisible = false;
        GameLoop::SetFreeMode(bFree);
    }

    if (!bFree)
    {
        if (PauseMenu::IsPauseAllowed())
        {
            GameLoop::Resume();
        }
        StatusDisplay::EnableViewport(mViewport, !mVisible);
        ReticuleDisplay::EnableViewport(mViewport, !mVisible);
        CaptureDisplay::EnableViewport(mViewport, !mVisible);
        MessageDisplay::EnableViewport(mViewport, !mVisible);
        BootDisplay::EnableViewport(mViewport, !mVisible);
        HeroMessageDisplay::EnableViewport(mViewport, !mVisible);
        SpectatorDisplay::EnableViewport(mViewport, !mVisible);
        _SetPauseAudio(false);
    }

    mFreecamView = bFree;
}

void PauseMenu::_SetStatsVisible()
{
    mShowStats = true;
    GuiManager* pGui = GuiManager::Instance(mViewport);
    if (mViewport == 0)
    {
        pGui->PushScreen("ifs_teamstats", GetPausingJoystick(), 0);
    }
    FLInputManager::s_instance.SetHotController(FLInputManager::Instance()->GetPrimaryPort());
}

void PauseMenu::UpdateAllInstances(float fDeltaTime)
{
    for (unsigned int i = 0; i < GameLoop::mNumCameras; ++i)
    {
        sPauseMenuInstance[i].Update(fDeltaTime);
    }
}

bool PauseMenu::Update(float fDeltaTime)
{
    if (mVisible)
    {
        GameSoundEngine::Update(fDeltaTime);
    }

    int iViewport = mViewport;
    GUIInputs* pGuiInputs = FLInputManager::s_instance.GetPlayerGuiInputs(iViewport);
    mDebounceTime -= fDeltaTime;

    ProcessedInputs* pInputs = FLInputManager::s_instance.GetPlayerInputs(iViewport);
    bool bPlayerList = ((pInputs->bits.mBoolInputs >> 17) & 1) != 0;
    bool bStart = pGuiInputs->IsStartPressed();

    SpawnDisplay* pSpawn = SpawnDisplay::Instance(iViewport);
    if (*((bool*)pSpawn + 0x1fea) || !NetGame::IsEnabled())
    {
        bPlayerList = false;
    }

    bool bGameOver = GameLoop::IsGameOver();
    if (bStart && bGameOver && PlayerPrefs::mAllUserPrefs[iViewport].mJoystick != FLInputManager::Instance()->GetPrimaryPort())
    {
        bStart = false;
        bPlayerList = false;
    }
    iViewport = bGameOver ? 0 : iViewport;

    if ((PauseMenu::sPausingViewport == -1 || PauseMenu::sPausingViewport == iViewport) && !gAttractMode && !mVisible &&
        mDebounceTime <= 0.0f && !FLInputManager::s_instance.AnyMissing() && pSpawn->mMode != SpawnDisplay::eFINISHED &&
        (bStart || bPlayerList))
    {
        if (!PauseMenu::sEnablePause)
        {
            PauseMenu::sEnablePause = true;
        }
        else
        {
            pGuiInputs->ClearStart();
            PauseMenu::sPausingViewport = iViewport;
            FLInputManager::s_instance.StopAllRumble();
            PauseMenu::sSkipToPlayerList = bPlayerList;
            gSkipToPlayerListState = 0;
            gSkipToPlayerListTime = GameLoop::GetMissionTime();
            _SetPaused(!mVisible);
            Stage4Log("R0CTRL f=%u mode=%u action=99 key=\"ifs.controls.start\" pause OPEN (PauseMenu::Update)", R0FrameNo(), mViewport);
        }
    }
    else if (mVisible && bStart)
    {
        if (!_stricmp(GuiManager::Instance(iViewport)->GetCurrentFocus(), "ifs_pausemenu"))
        {
            _SetPaused(false);
            Stage4Log("R0CTRL f=%u mode=%u action=99 key=\"ifs.controls.start\" pause CLOSE (PauseMenu::Update)", R0FrameNo(), mViewport);
        }
    }

    if (GameLoop::IsGameOver())
    {
        SpawnDisplay::EnableViewport(iViewport, false);
        EnableDisplays(iViewport, false);
        for (unsigned int i = 0; i < 5; ++i)
        {
            HUD::gScreenGroup[i].Enable(false);
        }
    }

    if (mFreecamView && PauseMenu::IsPauseAllowed() && pGuiInputs->IsSelectPressed())
    {
        if (GameLoop::sPauseMode)
        {
            GameLoop::Resume();
            StatusDisplay::EnableViewport(mViewport, false);
            ReticuleDisplay::EnableViewport(mViewport, false);
            CaptureDisplay::EnableViewport(mViewport, false);
            MessageDisplay::EnableViewport(mViewport, false);
            BootDisplay::EnableViewport(mViewport, false);
            HeroMessageDisplay::EnableViewport(mViewport, false);
            SpectatorDisplay::EnableViewport(mViewport, false);
            for (unsigned int i = 0; i < 5; ++i)
            {
                HUD::gScreenGroup[i].Enable(false);
            }
            _SetPauseAudio(false);
        }
        else
        {
            _SetPauseAudio(true);
            GameLoop::Pause();
        }
    }
    return true;
}

bool PauseMenu::AllStatsDone()
{
    if (NetGame::IsEnabled() && NetGame::IsClient() && !PlayerStats::mGotMPStats)
    {
        return true;
    }
    if (NetGame::IsEnabled() && NetGame::IsHost() && NetGame::IsDedicated())
    {
        return true;
    }
    for (unsigned int i = 0; i < CameraManager::sInstance->m_iNumCam; ++i)
    {
        if (!PauseMenu::sPauseMenuInstance[i].mStatsDone)
        {
            return false;
        }
    }
    return true;
}

namespace PopupText
{
enum PopupType { DISABLED = 0, HINT = 1, OBJECTIVE = 2, SELECTION = 3, MAX_POPUP_TYPES = 4 };
extern PopupType gType;
extern bool gMapEnabled[1];
extern bool gSpawnDisplayEnabled[1];
extern int gNumHints;
extern Trigger gButtonTrigger;
bool IsEnabled();
}

namespace ObjectiveManager
{
unsigned int GetCurrentPopupText();
}

void PopupText::DisablePopup()
{
    if (!PopupText::IsEnabled())
    {
        return;
    }

    const unsigned int uNumCameras = GameLoop::mNumCameras;
    Snd::Bus* pBus = Snd::Bus::FindByHashID(0xB38617C5  );
    if (pBus)
    {
        pBus->Fade(0.5f, 1.0f, -1.0f);
    }
    if (GameLoop::sPauseMode)
    {
        GameLoop::Resume();
    }

    for (unsigned int i = 0; i < uNumCameras; ++i)
    {
        if (PopupText::gMapEnabled[i])
        {
            HUD::Event mapEvent(HUD::GameEvents::gPlayerEvents[i].mapEnable, true);
            mapEvent.Send();
        }
        if (PopupText::gSpawnDisplayEnabled[i])
        {
            Character* pPlayer = NetGame::GetLocalPlayer(NetGame::GetLocalIndex(i));
            SpawnDisplay::Instance(i)->ChangeClass(pPlayer);
        }
    }

    switch (PopupText::gType)
    {
    case PopupText::HINT:
        {
            HUD::Event popupEvent(HUD::GameEvents::gObjectiveEvents.hintPopupDisable, true);
            popupEvent.Send();
        }
        break;
    case PopupText::OBJECTIVE:
        {
            HUD::Event popupEvent(HUD::GameEvents::gObjectiveEvents.objectivePopupDisable, true);
            popupEvent.Send();
        }
        break;
    case PopupText::SELECTION:
        {
            HUD::Event popupEvent(HUD::GameEvents::gObjectiveEvents.selectionPopupDisable, true);
            popupEvent.Send();
        }
        break;
    default: break;
    }

    if (uNumCameras == 1)
    {
        HUD::ElementMap* pMap = HUD::ElementMap::FindByPlayerIndex(0);
        if (pMap && pMap->mMode == HUD::ElementMap::mode_Large)
        {
            HUD::Event listEvent(HUD::GameEvents::gPlayerEvents[0].objectiveListEnable, true);
            listEvent.Send();
            HUD::Event returnEvent(HUD::GameEvents::gPlayerEvents[0].pressSelectToReturn, true);
            returnEvent.Send();
            if (ObjectiveManager::GetCurrentPopupText())
            {
                HUD::Event detailsEvent(HUD::GameEvents::gPlayerEvents[0].objectiveDetails, true);
                detailsEvent.Send();
            }
            if (PopupText::gNumHints > 0)
            {
                HUD::Event hintsEvent(HUD::GameEvents::gPlayerEvents[0].hintsAvailable, true);
                hintsEvent.Send();
            }
        }
    }

    PopupText::gType = PopupText::DISABLED;
    PopupText::gButtonTrigger.Clear();
}

void PauseMenu::_Reset()
{
    mVisible = false;
    DeactivateThread();
}

void PauseMenu::Reset()
{
    for (unsigned int i = 0; i < GameLoop::mNumCameras; ++i)
    {
        sPauseMenuInstance[i]._Reset();
    }

    PauseMenu::sPausingViewport = -1;
}

bool gPauseReverbEnabled;

static RedCommandConsole gTogglePauseReverbCommand("debug.TogglePauseReverb", MultiVar(&gPauseReverbEnabled));

bool sPauseMenuSoundEnabled = true;
