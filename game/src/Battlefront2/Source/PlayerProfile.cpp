extern "C" int R0Opt(int i);
extern "C" int R0PcLow(void);
extern "C" void Stage2Log(const char* fmt, ...);
#include <string.h>
#include "RedEngineFL/Application/pc/pcRedParticle.h"

#include "PlayerProfile.h"

#include "CommandLine.h"
#include "FLInputManager.h"
#include "GameSoundEngine.h"
#include "GameState.h"
#include "PauseMenu.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Graphics/PC/pcRedAutoSettings.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"
#include "ColorControl.h"
#include "Damageable.h"
#include "HDREffect.h"
#include "LockOnManager.h"
#include "NetComm.h"
#include "NetGame.h"
#include "PropCluster.h"
#include "PropModelMesh.h"
#include "VoiceChatNode.h"
#include "RedEngineFL/movie/RedMovie.h"
#include "SoundFL/source/win/sndengine.h"

#include <math.h>
#include "GameVoiceChat.h"
#include "GameVoiceChatNode.h"
#include "NetMatch.h"
#include "RedEngineFL/input/RedJoystick.h"

BOOL CALLBACK EnumObjectsCallback(DIDEVICEOBJECTINSTANCEA const* pObject, void* pvRef);

unsigned int mLastDirtyCRC[1];

namespace PblBuildType
{
extern bool gCreateMemoryProfile;
}

extern bool pcWindowed;
extern int pcWidth;
extern int pcHeight;

namespace ParticleSystem
{
void SetFadeBias(float fBias);
}
using ParticleSystem::SetFadeBias;

PlayerProfile::tProfile mProfiles[1];

PlayerProfile::tProfile mDefaultProfile;

bool PlayerProfile::tProfile::GetUnlockableState(int iIndex)
{
    return (mGameOptions.mUnlockableState & (1u << iIndex)) != 0;
}

void PlayerProfile::tProfile::SetUnlockableState(int iIndex, bool)
{
    unsigned int bit = 1u << iIndex;
    if ((mGameOptions.mUnlockableState & bit) <= 0)
    {
        mGameOptions.mUnlockableState |= bit;
        UpdateProfCRC();
    }
}

int PlayerProfile::FindByName(const unsigned short* pusName)
{
    for (unsigned int i = 0; i < sizeof(mProfiles) / sizeof(mProfiles[0]); ++i)
    {
        if (!PblUnicode::ustrcmp(pusName, mProfiles[i].mName))
        {
            return (int)i;
        }
    }
    return -1;
}

void PlayerProfile::tProfile::SetTrueProfileName(const unsigned short* pusName)
{
    PblUnicode::ustrncpy(mName, pusName, 16);
}

void PlayerProfile::BackupDefaultProfile()
{
    if (!mProfiles[PlayerProfile::mCurProfile].mbFakeProfile)
    {
        memcpy(&mDefaultProfile, &mProfiles[PlayerProfile::mCurProfile], sizeof(mDefaultProfile));
    }
}

void PlayerProfile::DuplicateDefaultProfile(unsigned int uiIndex, const unsigned short* pusName)
{
    if (uiIndex < sizeof(mProfiles) / sizeof(mProfiles[0]) && mDefaultProfile.mName[0])
    {
        memcpy(&mProfiles[uiIndex], &mDefaultProfile, sizeof(mDefaultProfile));
        if (pusName)
        {
            mProfiles[uiIndex].SetTrueProfileName(pusName);
        }
    }
}

const unsigned short* PlayerProfile::GetDefaultProfileName()
{
    return mDefaultProfile.mName;
}
namespace PlayerPrefs
{

OnePrefs mAllUserPrefs[1];
}
namespace PlayerProfile
{

int mCurProfile;
}

bool mSafeMode;

int mNumMemoryProfiles;

bool RedParticleRenderer::s_blurEnable;

void PlayerPrefs::OnePrefs::Clear()
{
    mPlayerId = -1;
    mViewport = 0;
    mJoystick = 0;
    mTeamNum = PlayerPrefs::gDefaultTeamNum;
    mDifficulty = (eGAME_DIFFICULTY)PlayerPrefs::gDefaultDifficulty;
    pProfile = 0;
    hasChallenge = false;
}

void PlayerPrefs::InitAll()
{
    PlayerProfile::ResetAllProfiles();
    PlayerPrefs::mAllUserPrefs[0].Clear();

    PlayerPrefs::mAllUserPrefs[0].mViewport = 0;
    PlayerPrefs::mAllUserPrefs[0].mPlayerId = 0;
    PlayerPrefs::mAllUserPrefs[0].mJoystick = 0;

    PlayerPrefs::mAllUserPrefs[0].pProfile = PlayerProfile::GetProfile(0);
    *(PlayerProfile::tProfile**)((char*)&mDefaultProfile + 0x10) = PlayerProfile::GetProfile(1);
}

double ConvertMouseScaleToRawScale(float fScale, int iMode)
{
    if (iMode != 0)
    {
        return pow(5.0, (fScale - 5.0) / 5.0);
    }
    return pow(5.0, (fScale - 5.0) / 5.0) * 1.3;
}

void PlayerProfile::tGameOpt::ResetToDefault()
{
    mbCrossHair = true;
    mbRumble = true;
    mbTargetAutoTracking = false;
    mbSubtitle = false;

    mbWidescreen = false;
    mbHerosEnabled = true;
    mCockpitCam = false;
    mCockpitCamFlyer = false;

    mCurDiffLevel = (eGAME_DIFFICULTY)PlayerPrefs::gDefaultDifficulty;

    mbMetaAllMaps = false;
    mbObjectiveDetails = true;

    mu8MovieSubtitles = 0;
    mbSoldierHints = false;

    eGAMELANGUAGE eLang = RedLocalizeDB::GetLanguageID();
    if (eLang == eLANG_SPANISH || eLang == eLANG_ITALIAN)
    {
        mbSubtitle = true;
        mu8MovieSubtitles = 1;
    }

    mCockpitCam = true;
    mReticuleAlpha = 0.5f;
    mFriendlyFire = 100;
    mUnlockableState = 0;
    memset(mPadding, 0, sizeof(mPadding));

    mbAimAssist = false;
    mbStickyReticule = false;
    mbFlyerRolling = true;
    mbWidescreen = false;
}

bool PlayerProfile::tGameOpt::ResetBindings(int iPort)
{
    mFlip[iPort] = (iPort == 2);
    mControllerScale[0][iPort] = 4;
    mControllerScale[1][iPort] = 4;
    mMouseSensitivity[iPort] = 50.0f;
    mJoystickSensitivityX[iPort] = 4;
    mJoystickSensitivityY[iPort] = 4;
    mDeadZone = 5;
    mMouseAssist[iPort] = true;

    ActionKey aDefaults[43];
    memcpy(aDefaults, RawControllerInputs::sDefaultKeyboardBindings[iPort], sizeof(aDefaults));
    memcpy(mKeyboardBindings[iPort], aDefaults, sizeof(aDefaults));

    RawControllerInputs* pJoystick =
        FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport());
    memcpy(pJoystick->mCurKeyboardBindings[iPort], aDefaults,
           sizeof(aDefaults));

    return true;
}

bool PlayerProfile::tGameOpt::NoteBindingChange()
{
    bool flag = false;
    for (int i = 0; i < 5; ++i)
    {
        RawControllerInputs* pRawInput =
            FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport());
        if (mFlip[i] != pRawInput->mFlip[i])
        {
            mFlip[i] = pRawInput->mFlip[i];
            flag |= true;
        }
        if (mMouseAssist[i] != pRawInput->mMouseAssist[i])
        {
            mMouseAssist[i] = pRawInput->mMouseAssist[i];
            flag |= true;
        }
    }
    return flag;
}

extern "C" int R0PadMigrateBindings(void* table, unsigned modes, unsigned actions);
static bool s_r0PcBindings = false;
void PlayerProfile::tGameOpt::ApplySettings(int iPort, int  )
{
    if (!NetGame::IsEnabled())
    {
        Damageable::SetTeamDamageScale(mFriendlyFire / 100.0f);
    }

    RawControllerInputs* pJoystick = FLInputManager::s_instance.GetPlayerJoystick(iPort);
    unsigned char* pRaw = (unsigned char*)pJoystick;

    for (int iMode = 0; iMode < 5; ++iMode)
    {
        const int iPcModes = iMode ? 0 : R0PadMigrateBindings(mKeyboardBindings, 5, 43);
        if (iPcModes)
        {
            // The look settings next to them were made for a mouse: the values of ResetBindings.
            s_r0PcBindings = iPcModes == 0x1f;
            for (int i = 0; i < 5; ++i)
            {
                if (!(iPcModes & (1 << i))) continue;
                mFlip[i] = (i == 2);
                mControllerScale[0][i] = 4;
                mControllerScale[1][i] = 4;
                mMouseSensitivity[i] = 50.0f;
                mJoystickSensitivityX[i] = 4;
                mJoystickSensitivityY[i] = 4;
                mMouseAssist[i] = true;
            }
            mDeadZone = 5;
        }
        memcpy(pJoystick->mCurKeyboardBindings[iMode], mKeyboardBindings[iMode],
               sizeof(mKeyboardBindings[0]));
    }

    for (int iMode = 0; iMode < 5; ++iMode)
    {
        if (!mControllerScale[0][iMode])
        {
            mControllerScale[0][iMode] = 4;
        }
        if (!mControllerScale[1][iMode])
        {
            mControllerScale[1][iMode] = 4;
        }

        pJoystick->mJoystickSensitivityX[iMode] = mControllerScale[0][iMode];
        pJoystick->mJoystickSensitivityY[iMode] = mControllerScale[1][iMode];
        pJoystick->mFlip[iMode] = mFlip[iMode];
        pJoystick->mMouseSensitivity[iMode] = ConvertMouseScaleToRawScale(mMouseSensitivity[iMode] / 10.0f, iMode);
        pJoystick->mJoystickSensitivityX[iMode] = mJoystickSensitivityX[iMode];
        pJoystick->mJoystickSensitivityY[iMode] = mJoystickSensitivityY[iMode];
        pJoystick->mMouseAssist[iMode] = mMouseAssist[iMode];

        pJoystick->ApplyDeadZone(mDeadZone);
    }

    FLInputManager::s_instance.EnableRumble(iPort, mbRumble);

    LockOnManager* pLockOn = iPort < 0 ? 0 : LockOnManager::GetByPlayerIndex(iPort);
    if (pLockOn)
    {
        pLockOn->SetDisplayIconsOnEverything(mbSoldierHints);
    }

    RedMovie::SubtitlesEnable(mu8MovieSubtitles != 0);
}

void PlayerProfile::tSoundOpt::ResetToDefault()
{
    memset(mPadding, 0, sizeof(mPadding));

    mEffectsEnabled = 1;
    mu8MasterVol = 8;
    mBassManagement = 0;
    mu8BattleSpeechVol = 10;
    mu8MusicVol = 7;
    mu8SFXVol = 7;
    mu8SpeechVol = 9;
    mPlaybackMode = (unsigned char)(GameSoundEngine::gDefaultSpeakerConfig == Snd::EngineBase::speakerConfig_Invalid
                        ? Snd::EngineBase::speakerConfig_Stereo
                        : GameSoundEngine::gDefaultSpeakerConfig);
    mMixerMode = 1;
}

void PlayerProfile::tSoundOpt::ApplySettings()
{
    if (mMixerMode != 0)
    {
        if (mMixerMode != (unsigned int)Snd::Engine::GetMixConfig() ||
            (mEffectsEnabled == 1) !=
                (bool)((Snd::Engine::smSoftwareEffectsEnabled || Snd::Engine::smHardwareEffectsAvailable) ? 1 : 0))
        {
            GameSoundEngine::ChangeMixConfig(mMixerMode, mEffectsEnabled != 0);
        }
    }
    mMixerMode = (unsigned char)Snd::Engine::GetMixConfig();

    if (mPlaybackMode && mPlaybackMode != Snd::EngineBase::smSpeakerConfig)
    {
        Snd::Engine::SetSpeakerConfig((Snd::EngineBase::SpeakerConfig)mPlaybackMode);
    }
    mPlaybackMode = (unsigned char)Snd::EngineBase::smSpeakerConfig;

    GameSoundEngine::UpdateBusGains(mu8SFXVol * 0.1f, mu8MusicVol * 0.1f, mu8SpeechVol * 0.1f,
                                    mu8BattleSpeechVol * 0.1f, mu8MasterVol * 0.1f);
    Snd::Engine::SetBassManagement(mBassManagement == 1);
}

void PlayerProfile::tSoundOpt::SanityCheck()
{
    if (mu8MusicVol > 10)
    {
        mu8MusicVol = 7;
    }
    if (mu8SFXVol > 10)
    {
        mu8SFXVol = 7;
    }
    if (mu8SpeechVol > 10)
    {
        mu8SpeechVol = 9;
    }
    if (mu8BattleSpeechVol > 10)
    {
        mu8BattleSpeechVol = 10;
    }
    if (mu8MasterVol > 10)
    {
        mu8MasterVol = 8;
    }
    for (unsigned int i = 0; i < sizeof(mPadding); ++i)
    {
        if (mPadding[i])
        {
            ResetToDefault();
        }
    }
}

void PlayerProfile::tSoundOpt::EnsureIsSafe()
{
    mPlaybackMode = (unsigned char)(
        GameSoundEngine::gDefaultSpeakerConfig == Snd::EngineBase::speakerConfig_Invalid
            ? Snd::EngineBase::speakerConfig_Stereo
            : GameSoundEngine::gDefaultSpeakerConfig);
    mMixerMode = 1;
    mEffectsEnabled = 0;
}

void PlayerProfile::tPCOpt::ResetToDefault()
{
    memset(mPadding, 0, sizeof(mPadding));

    mJoyEnabled = true;
    mWindowed = false;
    mVSync = false;
    mMultiSample = D3DMULTISAMPLE_NONE;
    mMultiSampleQuality = 0;

    renderOptions = RedAutoSettings::GetRenderOptions();

    mResolutionX = (unsigned short)renderOptions.defaultWidth;
    mResolutionY = (unsigned short)renderOptions.defaultHeight;

    mMustBeZero = 0;
    strlcpy(mJoinIp, "127.0.0.1", sizeof(mJoinIp));
}

void PlayerProfile::tPCOpt::ApplySettings()
{
    ApplyPostLoadSettings();
}

void PlayerProfile::tPCOpt::SanityCheck()
{
    if (mMustBeZero)
    {
        ResetToDefault();
    }

    renderOptions.mGammaBrightness = Clamp(renderOptions.mGammaBrightness, 0.2f, 0.8f);
    renderOptions.mGammaContrast = Clamp(renderOptions.mGammaContrast, 0.2f, 0.8f);
    renderOptions.mFarSceneRangeFactor = Clamp(renderOptions.mFarSceneRangeFactor, 0.0f, 1.0f);
    renderOptions.mNearSceneFadeFactor = Clamp(renderOptions.mNearSceneFadeFactor, 0.0f, 1.0f);

    for (unsigned int i = 0; i < sizeof(mPadding); ++i)
    {
        if (mPadding[i])
        {
            ResetToDefault();
        }
    }
}

void PlayerProfile::tPCOpt::EnsureIsSafe()
{
    ResetToDefault();
    mResolutionX = 800;
    mResolutionY = 600;
    renderOptions.textureDetail = QUALITY_LOW;
    renderOptions.terrainQuality = QUALITY_LOW;
    renderOptions.waterQuality = QUALITY_LOW;
    renderOptions.particleQuality = QUALITY_LOW;
    renderOptions.shadowQuality = QUALITY2_OFF;
    renderOptions.specularQuality = QUALITY2_LOW;
    renderOptions.bumpMapping = false;
    renderOptions.motionBlur = false;
    renderOptions.distortion = false;
    renderOptions.mGraphicsTier = 0;
    renderOptions.mEnableHDR = false;
}

void PlayerProfile::tPCOpt::ApplyPreLoadSettings()
{
    RedRenderer::pcSetRenderOptions(renderOptions);

    const bool bIsShell = (GameState::GetState() == 0x11E1FC01  );

    unsigned int uiWidth = 0;
    unsigned int uiHeight = 0;

    D3DMULTISAMPLE_TYPE msType = mMultiSample;
    unsigned long ulMSQuality = mMultiSampleQuality;

    const bool bWindowed = pcWindowed ? true : mWindowed;

    if (pcWidth > 0 && pcHeight > 0)
    {
        uiWidth = (unsigned int)pcWidth;
        uiHeight = (unsigned int)pcHeight;
    }
    else if (!bIsShell && mResolutionX && mResolutionY)
    {
        uiWidth = mResolutionX;
        uiHeight = mResolutionY;
    }
    else
    {
        msType = (D3DMULTISAMPLE_TYPE)0;
        ulMSQuality = 0;
    }

    if (!bWindowed)
    {
        if (!RedVideoConfig::VidMode_Usable((int)uiWidth, (int)uiHeight, msType,
                                            ulMSQuality))
        {
            msType = (D3DMULTISAMPLE_TYPE)0;
            ulMSQuality = 0;

            if (!RedVideoConfig::VidMode_Usable((int)uiWidth, (int)uiHeight,
                                                (D3DMULTISAMPLE_TYPE)0, 0))
            {
                uiWidth = 0;
                uiHeight = 0;
            }
        }
    }

    if (!uiWidth || !uiHeight)
    {
        D3DDISPLAYMODE modes[50];
        const D3DDISPLAYMODE fallback[2] = {
            { 800, 600 },
            { 640, 480 },
        };

        const unsigned int uiModes =
            RedRenderer::pcGetValidDisplayModes(modes, 50, 640, 480);

        int iFound = -1;
        for (unsigned int j = 0; j < 2; ++j)
        {
            for (unsigned int i = 0; i < uiModes; ++i)
            {
                if (modes[i].Width == fallback[j].Width
                    && modes[i].Height == fallback[j].Height)
                {
                    iFound = (int)i;
                    break;
                }
            }
            if (iFound >= 0)
            {
                break;
            }
        }

        if (iFound < 0)
        {
            iFound = 0;
        }

        uiWidth = modes[iFound].Width;
        uiHeight = modes[iFound].Height;
    }

    RedRenderer::pcSetDisplayMode(uiWidth, uiHeight, bWindowed, mVSync, msType,
                                  ulMSQuality);
}

void PlayerProfile::tPCOpt::ApplyPostLoadSettings()
{
    if (R0Opt(0) >= 0) renderOptions.mEnableHDR = R0Opt(0) != 0;
    if (R0Opt(1) >= 0) renderOptions.shadowQuality = (Quality2T)R0Opt(1);
    if (R0Opt(2) >= 0) renderOptions.waterQuality = (QualityT)R0Opt(2);
    if (R0Opt(3) >= 0) renderOptions.terrainQuality = (QualityT)R0Opt(3);
    if (R0Opt(4) >= 0) renderOptions.particleQuality = (QualityT)R0Opt(4);
    if (R0Opt(5) >= 0) renderOptions.specularQuality = (Quality2T)R0Opt(5);
    if (R0Opt(6) >= 0) renderOptions.bumpMapping = R0Opt(6) != 0;
    if (R0Opt(7) >= 0) renderOptions.distortion = R0Opt(7) != 0;
    if (R0Opt(8) >= 0) renderOptions.motionBlur = R0Opt(8) != 0;
    if (R0Opt(9) >= 0) renderOptions.textureDetail = (QualityT)R0Opt(9);
    if (R0Opt(10) >= 0) renderOptions.mFarSceneRangeFactor = R0Opt(10) / 100.0f;
    if (R0Opt(11) >= 0) renderOptions.mNearSceneFadeFactor = R0Opt(11) / 100.0f;

    if (R0PcLow()) { renderOptions.mNearSceneFadeFactor = 0.2f; renderOptions.mFarSceneRangeFactor = 0.2f; }
    { static int s_r0optLog = 0; if (s_r0optLog < 4) { ++s_r0optLog; Stage2Log("R0OPT applied farScene=%.2f nearFade=%.2f (R0Opt far=%d near=%d) hdr=%d shadow=%d water=%d terrain=%d particle=%d specular=%d bump=%d distortion=%d motionblur=%d texdetail=%d | propFadeAdj=%.2f propDensity=%.2f grassScale=%.3f pcLow=%d", renderOptions.mFarSceneRangeFactor, renderOptions.mNearSceneFadeFactor, R0Opt(10), R0Opt(11), (int)renderOptions.mEnableHDR, (int)renderOptions.shadowQuality, (int)renderOptions.waterQuality, (int)renderOptions.terrainQuality, (int)renderOptions.particleQuality, (int)renderOptions.specularQuality, (int)renderOptions.bumpMapping, (int)renderOptions.distortion, (int)renderOptions.motionBlur, (int)renderOptions.textureDetail, PropModelMesh::GetFadeAdj(), PropModelMesh::GetDensity(), renderOptions.mNearSceneFadeFactor * 1.7f, R0PcLow()); } }
    RedRenderer::pcSetRenderOptions(renderOptions);

    if (true)
    {
        const auto& options = RedRenderer::pcGetRenderOptions();
        RedParticleRenderer::s_blurEnable = true;
        if (!options.distortion)
        {
            RedParticleRenderer::s_blurEnable = false;
        }
    }
    else
    {
        RedParticleRenderer::s_blurEnable = false;
    }

    SetPropDistanceScale(RedRenderer::pcGetRenderOptions().mNearSceneFadeFactor * 1.7f);

    QualityT particleQuality = RedRenderer::pcGetRenderOptions().particleQuality;
    if (particleQuality == QUALITY_MEDIUM)
    {
        ParticleSystem::SetFadeBias(40.0f);
    }
    else if (particleQuality == QUALITY_HIGH)
    {
        ParticleSystem::SetFadeBias(80.0f);
    }
    else
    {
        ParticleSystem::SetFadeBias(0.0f);
    }

    ColorControl* pColorControl = ColorControl::s_pInstance;
    if (pColorControl)
    {
        pColorControl->SetLevel(COLORCONTROL_GAMMA_CONTRAST,
                                RedRenderer::pcGetRenderOptions().mGammaContrast);
        pColorControl = ColorControl::s_pInstance;
        pColorControl->SetLevel(COLORCONTROL_GAMMA_BRIGHTNESS,
                                RedRenderer::pcGetRenderOptions().mGammaBrightness);
        ColorControl::s_pInstance->Update(0.0f);
    }

    if (HDREffect::s_pInstance)
    {
        HDREffect::s_pInstance->UpdateHDREnabled();
    }
}

void PlayerProfile::tOnlineOpt::ResetToDefault()
{
    memset(mPadding, 0, sizeof(mPadding));

    mu8AppearOffline = 0;
    mu8DisplayGamertags = 0xff;

    mu8TurnsPerSecond = 20;
    mOnlineIcon = 1;
    mShowAllRegions = 0;
    mu8GSID_Autologin = 0;
    mu8PlayersSupported = 0;
    mMinPlayers = 0;
    mMaxPing = 0;
    mMapIdx = 0;
    mEraIdx = 0;
    mServerIdx = 0;
    memset(mGameNameFilter, 0, sizeof(mGameNameFilter));

    memset(mGamespyNickname, 0, sizeof(mGamespyNickname));
    memset(mGamespyEmail, 0, sizeof(mGamespyEmail));
    memset(mGamespyPassword, 0, sizeof(mGamespyPassword));
    mu8_SaveInfo = 0x11;
    mHasSeenEULA = false;

    mu8VoiceRecordVol = 10;
    mu8VoicePlayVol = 10;
    mVoiceEnable = 0;
    mVoiceRecordDevice = 0xff;
    mVoiceRecordInput = 0xff;
    mVoicePlaybackDevice = 0xff;
    mu8VoiceMask = 0;
    mu8VoiceToTVVol = 0;

    mMustBeZero1 = 0;
    mMustBeZero2 = 0;
    mMustBeZero3 = 0;
    mMustBeZero4 = 0;
}

void PlayerProfile::tOnlineOpt::SanityCheck()
{
    if (mMustBeZero1 || mMustBeZero2 || mMustBeZero3 || mMustBeZero4)
    {
        ResetToDefault();
    }
    if (mu8VoiceToTVVol > 10)
    {
        mu8VoiceToTVVol = 0;
    }
    if (mu8VoiceRecordVol > 10)
    {
        mu8VoiceRecordVol = 0;
    }
    if (mu8VoicePlayVol > 10)
    {
        mu8VoicePlayVol = 0;
    }
    for (unsigned int i = 0; i < sizeof(mPadding); ++i)
    {
        if (mPadding[i])
        {
            ResetToDefault();
        }
    }
}

void PlayerProfile::tOnlineOpt::ApplySettings()
{
    int iIndex = 0;
    int iSlot = 0;
    for (PlayerProfile::tProfile* pProfile = mProfiles;
         &pProfile->mOnlineOptions < &mProfiles[sizeof(mProfiles) / sizeof(mProfiles[0])].mOnlineOptions;
         ++pProfile, ++iSlot)
    {
        if (this == &pProfile->mOnlineOptions)
        {
            iIndex = iSlot;
            break;
        }
    }

    unsigned int uiState = GameState::GetState();
    bool bShellOrNet = uiState == 0x11E1FC01   || NetGame::IsEnabled();

    VoiceChat::Node* pNode = (VoiceChat::Node*)GameVoiceChat::FindNodeByDeviceID(iIndex);
    int iPlayer = FLInputManager::s_instance.GetPlayerFromHWPort(iIndex);
    if (uiState != 0x11E1FC01  )
    {
        iIndex = iPlayer >= 0 ? NetGame::GetLocalIndex(iPlayer) : -1;
    }

    bool bHasID = false;
    if (pNode && iIndex >= 0)
    {
        void* pDecoder = &pNode->GetDecoder();
        pNode->GetEncoder().SetGain(mu8VoiceRecordVol / 10.0f);
        ((VoiceChat::Decoder*)pDecoder)->SetGain(mu8VoicePlayVol / 10.0f, 0);

        if (((VoiceChat::Node*)pNode)->IsOpen())
        {
            unsigned char ucID = (unsigned char)iIndex;
            if (!bShellOrNet || !mVoiceEnable)
            {
                ucID = 0xFF;
            }
            ((GameVoiceChat::Node*)pNode)->SetID(ucID);
        }

        if (mVoiceEnable && !((VoiceChat::Encoder*)(&pNode->GetEncoder()))->IsEnabled())
        {
            mu8VoiceToTVVol = 10;
        }

        if (((VoiceChat::Decoder*)pDecoder)->GetNumOutputs() > 1)
        {
            ((VoiceChat::Decoder*)pDecoder)->SetGain(mu8VoiceToTVVol / 10.0f, 1);
        }

        if (!mu8VoiceToTVVol && !((VoiceChat::Encoder*)(&pNode->GetEncoder()))->IsEnabled())
        {
            ((GameVoiceChat::Node*)pNode)->SetID(0xFF);
        }

        bHasID = pNode->GetID() != 0xFF;
    }

    if (!bHasID && bShellOrNet)
    {
        mu8VoiceToTVVol = 0;
        mVoiceEnable = 0;
    }
}

void PlayerProfile::tToolTipOpt::ResetToDefault()
{
    memset(mPadding, 0, sizeof(mPadding));
    mOn = false;
    mOff = false;
    memset(mToolTipCount, 0, sizeof(mToolTipCount));
}

void PlayerProfile::tToolTipOpt::SanityCheck()
{
    for (unsigned int i = 0; i < sizeof(mPadding); ++i)
    {
        if (mPadding[i])
        {
            ResetToDefault();
        }
    }
}

void PlayerProfile::tAccumPoints::ResetToDefault()
{
    mTotalPoints = 0;
    mTotalKills = 0;
    mTotalDeaths = 0;
}

PlayerProfile::tProfile::tProfile()
{
    mInitialized = false;
    mVersion = 1;
    mbFakeProfile = true;
    memset(mPadding, 0, sizeof(mPadding));
}

void PlayerProfile::tProfile::ResetProfile()
{
    memset(this, 0, sizeof(*this));

    mInitialized = false;

    mGameOptions.ResetToDefault();
    memset(mGameOptions.mCampaignProgress, 0, sizeof(mGameOptions.mCampaignProgress));
    memset(mGameOptions.mMedalsGathered, 0, sizeof(mGameOptions.mMedalsGathered));

    ResetBindings();

    mSoundOptions.ResetToDefault();
    mOnlineOptions.ResetToDefault();
    mToolTipOptions.ResetToDefault();
    mAccumPoints.ResetToDefault();
    mPCOptions.ResetToDefault();

    memset(mName, 0, sizeof(mName));
}

void PlayerProfile::tProfile::ResetToDefault()
{
    ResetProfile();
    const unsigned short* pStr = RedLocalizeDB::Find(0x62a0afc0, false);
    PblUnicode::ustrncpy(mName, pStr, 16);
    mName[15] = 0;
}

void PlayerProfile::tProfile::NoteBindingChange()
{
    mIsDirty |= mGameOptions.NoteBindingChange();
}

void PlayerProfile::tProfile::ResetBindings()
{
    for (int i = 0; i < 5; ++i)
    {
        mIsDirty |= mGameOptions.ResetBindings(i);
    }
}

void PlayerProfile::tProfile::SanityCheck()
{
    if (mMustBeZero1)
    {
        ResetToDefault();
    }

    if (PblUnicode::ustrlen(mName) < 1)
    {
        const unsigned short* pDefaultName = RedLocalizeDB::Find(0x62a0afc0, false);
        PblUnicode::ustrncpy(mName, pDefaultName, 16);
        mName[15] = 0;
    }
    if (PblUnicode::ustrlen(mName) < 1)
    {
        mName[0] = 'A';
        mName[1] = 0;
    }
    mName[15] = 0;

    mSoundOptions.SanityCheck();
    mOnlineOptions.SanityCheck();
    mToolTipOptions.SanityCheck();
    mPCOptions.SanityCheck();
    if (mSafeMode)
    {
        mSoundOptions.EnsureIsSafe();
        mPCOptions.EnsureIsSafe();
    }

    for (unsigned int i = 0; i < sizeof(mPadding); ++i)
    {
        if (mPadding[i])
        {
            ResetToDefault();
        }
    }

    UpdateProfCRC();
}

unsigned int PlayerProfile::tProfile::CalcProfCRC()
{
    return CalcCRC(this, offsetof(tProfile, mCRC), 0);
}

void PlayerProfile::tProfile::UpdateProfCRC()
{
    bool bDirty = mIsDirty;
    unsigned int uiOldCRC = mCRC;
    mIsDirty = false;
    mCRC = CalcProfCRC();
    if (mCRC != uiOldCRC)
    {
        bDirty = true;
    }
    mIsDirty = bDirty;
    if (mbFakeProfile)
    {
        mIsDirty = false;
    }

    if (IsDefaultProfile() && !mbFakeProfile)
    {
        memcpy(&mDefaultProfile, this, sizeof(tProfile));
    }
}

bool PlayerProfile::tProfile::IsDefaultProfile()
{
    return mName[0] && !PblUnicode::ustrcmp(mName, mDefaultProfile.mName);
}

unsigned short sProfileViewportName[40];

const unsigned short* PlayerProfile::tProfile::GetName()
{
    if (!NetComm::IsLAN())
    {
        int iViewport;
        for (iViewport = 0; iViewport < 1; ++iViewport)
        {
            if (this == &mProfiles[iViewport])
            {
                break;
            }
        }

        const char* pcName = NetMatch::GetLoginOverrideName(iViewport);
        if (pcName)
        {
            memset(sProfileViewportName, 0, sizeof(sProfileViewportName));
            PblUnicode::ustrncnv(sProfileViewportName, pcName, 32);
            return sProfileViewportName;
        }
    }
    return mName;
}

// The Vita has no picture menu, so a profile must not keep picture settings other than the Vita's.
static bool R0SamePicture(const RenderOptionsT& a, const RenderOptionsT& b)
{
    // Terrain, distortion, motion blur and the two scene distances are left out: ApplyPostLoadSettings
    // always sets them (R0Opt), so a saved profile never has the default ones.
    return a.textureQuality == b.textureQuality && a.textureDetail == b.textureDetail &&
           a.waterQuality == b.waterQuality && a.particleQuality == b.particleQuality &&
           a.shadowQuality == b.shadowQuality && a.mGammaBrightness == b.mGammaBrightness &&
           a.mGammaContrast == b.mGammaContrast && a.mEnableHDR == b.mEnableHDR &&
           a.masterQuality == b.masterQuality && a.mGraphicsTier == b.mGraphicsTier &&
           a.bumpMapping == b.bumpMapping && a.specularQuality == b.specularQuality;
}

void PlayerProfile::tProfile::ApplySettings()
{
    bool bAdapted = false;
    if (this == &mProfiles[0])
    {
        int iPort = -1;
        const char* pRecord = (const char*)&PlayerPrefs::mAllUserPrefs[0].mJoystick;
        for (int i = 0; i < 1; ++i, pRecord += 0x2c)
        {
            if (*(const int*)pRecord == 0)
            {
                iPort = i;
            }
        }
        s_r0PcBindings = false;
        mGameOptions.ApplySettings(iPort, 0);

        // A profile copied from the PC also has the PC's picture and speaker settings. Its resolution
        // tells it apart when only the controls were reset. Any other picture settings than the Vita's are
        // reset too, whatever the resolution. Done once: afterwards they are the same.
        const RenderOptionsT vita = RedAutoSettings::GetRenderOptions();
        const int iResX = mPCOptions.mResolutionX, iResY = mPCOptions.mResolutionY;
        const bool bPcScreen = iResX > 0 && iResY > 0 && !(iResX == 800 && iResY == 600) &&
                               !(iResX == (int)vita.defaultWidth && iResY == (int)vita.defaultHeight);
        const bool bPcProfile = s_r0PcBindings || bPcScreen;
        if (bPcProfile || !R0SamePicture(mPCOptions.renderOptions, vita))
        {
            const RenderOptionsT was = mPCOptions.renderOptions;
            char acJoinIp[sizeof(mPCOptions.mJoinIp)];
            memcpy(acJoinIp, mPCOptions.mJoinIp, sizeof(acJoinIp));
            mPCOptions.ResetToDefault();
            memcpy(mPCOptions.mJoinIp, acJoinIp, sizeof(acJoinIp));

            if (bPcProfile)
            {
                tSoundOpt sound;
                sound.ResetToDefault();
                mSoundOptions.mPlaybackMode = sound.mPlaybackMode;
                mSoundOptions.mMixerMode = sound.mMixerMode;
                mSoundOptions.mEffectsEnabled = sound.mEffectsEnabled;
                mSoundOptions.mBassManagement = sound.mBassManagement;
            }
            bAdapted = true;

            const RenderOptionsT& r = mPCOptions.renderOptions;
            Stage2Log("R0PCPROF %s adapted: controls=%d screen=%dx%d -> %dx%d | hdr=%d>%d shadow=%d>%d water=%d>%d "
                      "particle=%d>%d specular=%d>%d bump=%d>%d texdetail=%d>%d terrain=%d>%d same=%d speakers=%d",
                      bPcProfile ? "PC profile" : "picture", (int)s_r0PcBindings, iResX, iResY,
                      (int)mPCOptions.mResolutionX, (int)mPCOptions.mResolutionY, (int)was.mEnableHDR,
                      (int)r.mEnableHDR, (int)was.shadowQuality, (int)r.shadowQuality, (int)was.waterQuality,
                      (int)r.waterQuality, (int)was.particleQuality, (int)r.particleQuality,
                      (int)was.specularQuality, (int)r.specularQuality, (int)was.bumpMapping, (int)r.bumpMapping,
                      (int)was.textureDetail, (int)r.textureDetail, (int)was.terrainQuality, (int)r.terrainQuality,
                      (int)R0SamePicture(r, vita), (int)mSoundOptions.mPlaybackMode);
        }
    }

    mSoundOptions.ApplySettings();
    mOnlineOptions.ApplySettings();
    mPCOptions.ApplySettings();
    if (bAdapted) UpdateProfCRC();
}

PlayerProfile::tProfile* PlayerProfile::GetProfile(unsigned int uiIndex)
{
    if (uiIndex >= sizeof(mProfiles) / sizeof(mProfiles[0]))
    {
        return 0;
    }

    return &mProfiles[uiIndex];
}

PlayerProfile::tProfile* PlayerProfile::GetCurProfile()
{
    if ((unsigned int)PlayerProfile::mCurProfile < sizeof(mProfiles) / sizeof(mProfiles[0]))
    {
        return &mProfiles[PlayerProfile::mCurProfile];
    }
    return 0;
}

unsigned int PlayerProfile::GetCurProfileIndex()
{
    return PlayerProfile::mCurProfile;
}

bool PlayerProfile::SetCurProfile(unsigned int uiIndex)
{
    PlayerProfile::mCurProfile = uiIndex;

    if (uiIndex >= sizeof(mProfiles) / sizeof(mProfiles[0]))
    {
        return true;
    }

    tProfile* pProfile = &mProfiles[uiIndex];
    pProfile->ApplySettings();

    bool bDirty = pProfile->mIsDirty;
    pProfile->mIsDirty = false;
    unsigned int uiCRC = pProfile->CalcProfCRC();
    pProfile->mIsDirty = bDirty;

    return uiCRC == pProfile->mCRC;
}

int PlayerProfile::GetNumMemoryProfiles()
{
    return mNumMemoryProfiles;
}

void PlayerProfile::SetNumMemoryProfiles(int iNum)
{
    mNumMemoryProfiles = iNum;
}

void PlayerProfile::ResetAllProfiles()
{
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(0);

    pProfile->ResetProfile();
    pProfile->mIsDirty = false;

    PlayerProfile::mCurProfile = 0;
    mNumMemoryProfiles = 0;
}

void PlayerProfile::tProfile::InitProfile(unsigned short const* pusName)
{
    mInitialized = true;
    if (pusName)
    {
        PblUnicode::ustrncpy(mName, pusName, 16);
        mName[15] = 0;
        mbFakeProfile = false;
    }
    else
    {
        memset(mName, 0, 16);
        mbFakeProfile = true;
    }

    memset(mGameOptions.mCampaignProgress, 0, sizeof(mGameOptions.mCampaignProgress));
    memset(mGameOptions.mMedalsGathered, 0, sizeof(mGameOptions.mMedalsGathered));
    mGameOptions.ResetToDefault();
    ResetBindings();
    mSoundOptions.ResetToDefault();
    mOnlineOptions.ResetToDefault();
    mToolTipOptions.ResetToDefault();
    mAccumPoints.ResetToDefault();
    mPCOptions.ResetToDefault();

    mMustBeZero1 = 0;
    mIsDirty = false;
    mCRC = CalcProfCRC();
    mIsDirty = mName[0] != 0;
}

namespace PlayerProfile
{

int GetDefaultProfileIdx()
{
    if (!mDefaultProfile.mName[0])
    {
        return -1;
    }
    for (unsigned int i = 0; i < 1; ++i)
    {
        if (mProfiles[i].IsDefaultProfile())
        {
            return i;
        }
    }
    return -1;
}
}

namespace PlayerProfile
{

bool tProfile::IsDirty(bool bNoCache)
{
    if (this != &mProfiles[0])
    {
        return false;
    }
    if (PblBuildType::gCreateMemoryProfile)
    {
        return false;
    }
    if (bNoCache)
    {
        return mIsDirty;
    }
    if (!mIsDirty || mLastDirtyCRC[0] == mCRC)
    {
        return false;
    }
    mLastDirtyCRC[0] = mCRC;
    return true;
}
}

static const float sDeadZoneScaleByLevel[11] =
{
    0.0f, 0.002f, 0.004f, 0.006f, 0.008f, 0.01f, 0.05f, 0.1f, 0.15f, 0.2f, 0.3f
};

void RawControllerInputs::ApplyDeadZone(int iLevel)
{
    if (iLevel < 0)
    {
        iLevel = 0;
    }
    else if (iLevel > 10)
    {
        iLevel = 10;
    }

    float fValue = sDeadZoneScaleByLevel[iLevel];
    int iRemaining = 10;
    RedJoystick** ppObject = _redJoystick;
    do
    {
        if (*ppObject)
        {
            (*ppObject)->SetDeadZoneScale(fValue);
        }
        ++ppObject;
        --iRemaining;
    } while (iRemaining != 0);
}
