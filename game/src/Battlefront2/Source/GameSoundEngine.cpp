#include <new>
#include <stdlib.h>

#include <windows.h>

#include "GameSoundEngine.h"
#include "GameSound.h"
#include "SoundFL/source/sndsound.h"
#include "GameMemory.h"
#include "GameState.h"
#include "GameVoiceChat.h"
#include "LoadUtil.h"
#include "Music.h"
#include "NetSetup.h"
#include "PlayerProfile.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include "SoundFL/source/sndbus.h"
#include "SoundFL/source/sndfreelist.h"
#include "SoundFL/source/sndi3dl2reverb.h"
#include "SoundFL/source/sndsoundlayered.h"
#include "SoundFL/source/sndglobals.h"
#include "SoundFL/source/sndsoundstream.h"
#include "SoundFL/source/win/sndengine.h"
#include "SoundFL/source/win/sndstream.h"
#include "SoundFL/source/sndsoundparameterized.h"
#include "EntitySound.h"
#include "FoleyFX.h"
#include "LuaCallbacks_Sound.h"
#include "VehicleEngine.h"
#include "TriggerSoundRegion.h"
#include "GameVoiceChatNode.h"
#include "GameVoiceChatDecoder.h"
#include "GameVoiceChatEncoder.h"
#include "VoiceChatTransport.h"
#include "GameVoiceChatTransport.h"
#include "NetGame.h"
#include "PebbleFL/Common/PblTime.h"
#include "GameLoop.h"
#include "GameMusic.h"

static unsigned __int64 sLastSoundTick;

static float sAccumulatedSoundTime;

namespace FrameUpdate
{
extern float fOneOverTicksPerSecond;
}
extern int g_InGameMoviePlayerState;
namespace Lua_Callbacks
{
extern bool sGameMusicRetrigger;
}
namespace Lua_Callbacks
{
extern unsigned int sGameMusicCurDelayTime;
}
namespace Lua_Callbacks
{
extern void* sGameMusic;
}
namespace Lua_Callbacks
{
extern unsigned int sGameMusicDelayTime;
}

extern HWND hGlobalWnd;
namespace GameSoundEngine
{

int gSamplerate = 48000;
}
namespace GameSoundEngine
{

int gMaxVoices = 32;
}
namespace GameSoundEngine
{

float gSoftMixerBufferSizeMs = 100.0f;
}

bool gCentreSpeakerEnhancement = true;

namespace GameSoundEngine
{
extern bool sHwMixingSupported;
}
namespace GameSoundEngine
{
extern bool sHwEffectsSupported;
}

namespace GameVoiceChat
{
bool Open(float fSeconds, bool bSoundWorking);
}

bool gSoundEnabled;

namespace GameSoundEngine
{

int gSoundHeap = GameMemory::RunTimeHeap;

bool gSoundIsOpen;

unsigned long gWindowsSpeakerConfig;

Snd::EngineBase::SpeakerConfig gDefaultSpeakerConfig;

void SetHeap(int iHeap)
{
    gSoundHeap = iHeap;
}

}

void* __cdecl SndAlloc(unsigned int uiSize)
{
    return RedAllocFromHeap(GameSoundEngine::gSoundHeap, uiSize, 0);
}

void __cdecl SndFree(void* pBlock)
{
    RedFreeToHeap(GameSoundEngine::gSoundHeap, pBlock, 0);
}

void* __cdecl SndTempAlloc(unsigned int uiSize)
{
    return RedAllocFromHeap(GameMemory::RunTimeHeap, uiSize, 0);
}

void __cdecl SndTempFree(void* pBlock)
{
    RedFreeToHeap(GameMemory::RunTimeHeap, pBlock, 0);
}

void __cdecl PrintDebugString(char const*)
{
}

namespace GameSoundEngine
{

bool __cdecl UseKmixer()
{
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    if (pProfile)
    {
        switch (pProfile->mSoundOptions.mPlaybackMode)
        {
        case 1:
        case 2:
        case 3:
        case 4:
            return false;
        default:
            return true;
        }
    }
    return false;
}
}

namespace GameSoundEngine
{

bool Init(unsigned int uiFlags, bool bEnable)
{
    if (gSoundIsOpen)
    {
        return true;
    }

    Snd::Globals::smAlloc = SndAlloc;
    Snd::Globals::smFree = SndFree;
    Snd::Globals::smAllocPerm = malloc;
    Snd::Globals::smFreePerm = free;
    Snd::Globals::smTempAlloc = malloc;
    Snd::Globals::smTempFree = free;
    Snd::Globals::smWarningFunction = PrintDebugString;

    if (!g_bNoSound)
    {
        bool bSoftwareMixing = !GameSoundEngine::UseKmixer();

        unsigned long* pulWindowsSpeakerConfig =
            (gWindowsSpeakerConfig != 0) ? 0 : &gWindowsSpeakerConfig;

        Snd::Engine::MixConfig eMixConfig =
            (uiFlags != 0) ? (Snd::Engine::MixConfig)uiFlags : Snd::Engine::mixConfig_Software;

        gSoundIsOpen = Snd::Engine::Open(hGlobalWnd, eMixConfig, bEnable, GameSoundEngine::gSoftMixerBufferSizeMs,
                                         bSoftwareMixing, (unsigned int)GameSoundEngine::gSamplerate,
                                         (unsigned int)GameSoundEngine::gMaxVoices,
                                         pulWindowsSpeakerConfig, 0);

        if (uiFlags == Snd::Engine::mixConfig_DirectSoundHardware &&
            Snd::Engine::GetMixConfig() != Snd::Engine::mixConfig_DirectSoundHardware)
        {
            GameSoundEngine::sHwMixingSupported = false;
            if (bEnable)
            {
                GameSoundEngine::sHwEffectsSupported = false;
            }
        }

        PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();

        if (gDefaultSpeakerConfig == Snd::EngineBase::speakerConfig_Invalid)
        {

            gDefaultSpeakerConfig = Snd::EngineBase::smSpeakerConfig;
            if (pProfile)
            {
                pProfile->mSoundOptions.mPlaybackMode =
                    (unsigned char)Snd::EngineBase::smSpeakerConfig;
            }
        }

        if (pProfile)
        {
            Snd::Engine::SetSpeakerConfig(
                (Snd::EngineBase::SpeakerConfig)pProfile->mSoundOptions.mPlaybackMode);

            pProfile->mSoundOptions.mPlaybackMode =
                (unsigned char)Snd::EngineBase::smSpeakerConfig;
        }
    }
    else
    {
        gSoundIsOpen = Snd::Engine::Open(0, Snd::Engine::mixConfig_Disabled, true, 100.0f,
                                         true, 48000, 32, 0, 0);
    }

    bool bSoundWorking = (Snd::Engine::GetMixConfig() != Snd::Engine::mixConfig_Disabled);

    if (gSoundIsOpen)
    {
        GameVoiceChat::Open(20.0f, bSoundWorking);
    }

    gSoundHeap = GameMemory::RunTimeHeap;
    return gSoundIsOpen;
}

}

namespace GameSoundEngine
{

void Create()
{

    gSoundHeap = GameMemory::RunTimeHeap;

    for (unsigned int i = 0; i < Snd::EngineBase::kMaxListeners; ++i)
    {
        Snd::EngineBase::smListeners[i].mDopplerFactor = 1.0f;
    }

    Snd::SoundStream::Init();

    Snd::SoundParameterized::Alloc();
}

}

extern int sVoiceChatHeap;
namespace GameVoiceChat
{
extern bool gPlayerChange;
}

namespace GameVoiceChat
{
unsigned int GetNumNodes();
}

extern int netVoiceMode;

namespace GameVoiceChat
{

bool Open(float fSeconds, bool bSoundWorking)
{
    sVoiceChatHeap = GameMemory::ApplicationHeap;
    int iOldHeap = RedSetCurrentHeap(GameMemory::ApplicationHeap);

    if (GameVoiceChat::gTransport.Open(0x32, 1))
    {
        if (VoiceChat::Node::OpenStatic(&GameVoiceChat::gTransport, fSeconds, 1000.0f, 1000.0f))
        {
            unsigned int uiNodes = (unsigned int)GameVoiceChat::GetNumNodes();
            bool bAllOpen = true;

            for (unsigned int i = 0; i < uiNodes; ++i)
            {
                GameVoiceChat::gEncoders[i] = new ((GameVoiceChat::Encoder*)GameVoiceChat::gEncoderStorage + i) GameVoiceChat::Encoder;
                GameVoiceChat::gDecoders[i] = new ((GameVoiceChat::Decoder*)GameVoiceChat::gDecoderStorage + i) GameVoiceChat::Decoder;
                GameVoiceChat::gNodes[i] = new ((GameVoiceChat::Node*)GameVoiceChat::gNodeStorage + i)
                    GameVoiceChat::Node(GameVoiceChat::gEncoders[i],
                                        GameVoiceChat::gDecoders[i]);
            }

            GameVoiceChat::gPlayerChange = true;

            VoiceChat::Transport::Method cMethod(
                (VoiceChat::Transport::Method::Type)(netVoiceMode ? netVoiceMode : 2), 0x32);
            cMethod.SetNumRelayNodes(cMethod.CalculateOptimalRelayNodes(0x32));
            GameVoiceChat::gTransport.SetMethod(cMethod, true);

            if (!bSoundWorking)
            {
                RedSetCurrentHeap(iOldHeap);
                return true;
            }

            unsigned int i;

            for (i = 0; i < uiNodes; ++i)
            {
                if (!bAllOpen)
                {
                    break;
                }
                bAllOpen &= GameVoiceChat::gNodes[i]->Open(0xFF, 0xFF, 0x0C);
            }

            if (bAllOpen)
            {
                for (i = 0; i < uiNodes; ++i)
                {
                    GameVoiceChat::gNodes[i]->SetSendMask(GameVoiceChat::Transport::mask_TeamFriend, true, false);
                    GameVoiceChat::gNodes[i]->SetReceiveMask(GameVoiceChat::Transport::mask_Everyone, true, false);
                }
                RedSetCurrentHeap(iOldHeap);
                return true;
            }

            for (i = 0; i < uiNodes; ++i)
            {
                if (GameVoiceChat::gNodes[i]->IsOpen())
                {
                    GameVoiceChat::gNodes[i]->Close();
                }
            }

            for (i = 0; i < uiNodes; ++i)
            {
                (GameVoiceChat::gEncoders[i])->~Encoder();

                (GameVoiceChat::gDecoders[i])->~Decoder();

                GameVoiceChat::gEncoders[i] = 0;
                GameVoiceChat::gDecoders[i] = 0;
                GameVoiceChat::gNodes[i] = 0;
            }

            VoiceChat::Node::CloseStatic();
        }
        GameVoiceChat::gTransport.Close();
    }
    RedSetCurrentHeap(iOldHeap);
    return false;
}
}

class SoundSpaceRegion
{
public:
    static void DestroyAll();
};

namespace GameSoundEngine
{

BusGains gBusGainsDefault;

BusGains gBusGainsUser;

bool gMixConfigChanged;

bool gDisableStartupMusic;

int GetHeap()
{
    return gSoundHeap;
}

void DisableStartupMusic()
{
    gDisableStartupMusic = true;
}

bool MixConfigChanged()
{
    bool bChanged = gMixConfigChanged;
    gMixConfigChanged = false;
    return bChanged;
}

void Term(bool bFlag)
{
    if (gSoundIsOpen)
    {
        if (GameVoiceChat::IsOpen())
        {
            GameVoiceChat::Close();
        }
        Destroy();
        Snd::Engine::Close(gWindowsSpeakerConfig, bFlag);
        gSoundIsOpen = false;
        gMixConfigChanged = false;
    }
}

void Destroy()
{
    VehicleEngineClass::Boost::DestroyAll();
    EntitySound::DestroyAll();
    Music::DestroyAll();
    VehicleEngine::DeactivateAll();
    StopAll();
    FoleyFXGroup::DestroyAll();
    FoleyFX::DestroyAll();

    for (unsigned int i = 0; i < 6; i++)
    {
        Snd::Stream* pStream = &Snd::EngineBase::smStreams[i];
        pStream->SetBus(0);
        if (!pStream->mInfoList.IsEmpty())
        {
            pStream->Close();
        }
        if (pStream->GetLocked())
        {
            pStream->Lock(false);
        }
    }

    Snd::Sound::RemoveAll();
    Snd::SoundLayered::RemoveAll();
    Snd::SoundParameterized::RemoveAll();
    Snd::SoundParameterized::Free();
    SoundSpaceRegion::DestroyAll();
    TriggerSoundRegion::DestroyAll();

    for (unsigned int i = 0; i < Snd::EngineBase::kMaxListeners; i++)
    {
        Snd::EngineBase::smListeners[i].SetSpace(0);
    }
    Snd::Engine::Update(0.1f);
    for (unsigned int i = 0; i < Snd::EngineBase::kMaxListeners; i++)
    {
        Snd::EngineBase::smListeners[i].Enable(false);
    }

    Snd::EngineBase::DestroyAll();
    Lua_Callbacks::InitDelayedSounds();
    Snd::Stream::EnableStreaming(true);
}

bool ChangeMixConfig(unsigned int uiFlags, bool bEnable)
{
    if (GameState::GetState() == 0x11E1FC01  )
    {
        if (uiFlags != 2 ||
            ((GameSoundEngine::sHwMixingSupported || GameSoundEngine::UseKmixer()) &&
             (!bEnable || GameSoundEngine::sHwEffectsSupported)))
        {
            Term(false);
            if (Init(uiFlags, bEnable))
            {
                unsigned int auiChunks[2] = { 0x5E262256, 0x5F646E73 };
                Snd::EngineBase::smListeners[0].Enable(true);
                LoadUtil::ReadDataFileOnHeap("core.lvl", -1, auiChunks, 2, 0, 0, 0);
                gMixConfigChanged = true;
                return true;
            }
        }
    }
    return false;
}

void StopAll()
{
    for (unsigned int i = 0; i < 6; i++)
    {
        Snd::Stream* pStream = Snd::EngineBase::GetStream(i);
        if (pStream->GetPlayState() == Snd::SourceTransport::playState_playing)
        {
            pStream->SourceBus::Stop(pStream);
            pStream->SourceTransport::Stop();
        }
    }

    Snd::Sound::StopAll();
    Snd::SoundLayered::FireForgetLayer::StopAll();
    Music::StopAll();
    Snd::Engine::Update(0.00001f);

    Snd::I3DL2Reverb reverb;
    reverb.mFlags |= Snd::I3DL2Reverb::flags_roomGainChanged;
    reverb.mRoomGain = 0.0f;
    Snd::Engine::SetGlobalReverb(&reverb);
}

void UpdateBusGains(float fSFX, float fMusic, float fVoiceOver, float fBattleVO, float fMaster)
{
    gBusGainsUser.mSFX = fSFX;
    gBusGainsUser.mMusic = fMusic;
    gBusGainsUser.mVoiceOver = fVoiceOver;
    gBusGainsUser.mBattleVO = fBattleVO;
    gBusGainsUser.mMaster = fMaster;

    Snd::Bus* pBus;
    if ((pBus = Snd::Bus::FindByHashID(0x3b13aa4b  )) != 0)
    {
        pBus->SetGain(gBusGainsDefault.mVoiceOver * gBusGainsUser.mVoiceOver, false);
    }
    if ((pBus = Snd::Bus::FindByHashID(0x74d771fc  )) != 0)
    {
        pBus->SetGain(gBusGainsDefault.mBattleVO * gBusGainsUser.mBattleVO, false);
    }
    if ((pBus = Snd::Bus::FindByHashID(0xeceb308a  )) != 0)
    {
        pBus->SetGain(gBusGainsDefault.mSFX * gBusGainsUser.mSFX, false);
    }
    if ((pBus = Snd::Bus::FindByHashID(0x9f9c4fd4  )) != 0)
    {
        pBus->SetGain(gBusGainsDefault.mMusic * gBusGainsUser.mMusic, false);
    }
    if ((pBus = Snd::Bus::FindByHashID(0xaebbad4d  )) != 0)
    {
        pBus->SetGain(gBusGainsDefault.mAmbience * gBusGainsUser.mSFX, false);
    }
    if ((pBus = Snd::Bus::FindByHashID(0x82c7f467  )) != 0)
    {
        pBus->SetGain(gBusGainsDefault.mShellFX * gBusGainsUser.mSFX, false);
    }
    Snd::Bus::smRootBus.SetGain(gBusGainsUser.mMaster, false);
}

void InitializeBusGains()
{
    Snd::Bus* pBus;
    if ((pBus = Snd::Bus::FindByHashID(0x3b13aa4b  )) != 0)
    {
        gBusGainsDefault.mVoiceOver = pBus->mGain;
    }
    if ((pBus = Snd::Bus::FindByHashID(0x74d771fc  )) != 0)
    {
        gBusGainsDefault.mBattleVO = pBus->mGain;
    }
    if ((pBus = Snd::Bus::FindByHashID(0xeceb308a  )) != 0)
    {
        gBusGainsDefault.mSFX = pBus->mGain;
    }
    if ((pBus = Snd::Bus::FindByHashID(0x9f9c4fd4  )) != 0)
    {
        gBusGainsDefault.mMusic = pBus->mGain;
    }
    if ((pBus = Snd::Bus::FindByHashID(0xaebbad4d  )) != 0)
    {
        gBusGainsDefault.mAmbience = pBus->mGain;
    }
    if ((pBus = Snd::Bus::FindByHashID(0x82c7f467  )) != 0)
    {
        gBusGainsDefault.mShellFX = pBus->mGain;
    }
    gBusGainsDefault.mMaster = Snd::Bus::smRootBus.mGain;

    if (gDisableStartupMusic)
    {
        gBusGainsDefault.mMusic = 0.0f;
        gBusGainsUser.mMusic = 0.0f;
        gDisableStartupMusic = false;
    }

    UpdateBusGains(gBusGainsUser.mSFX, gBusGainsUser.mMusic, gBusGainsUser.mVoiceOver,
                   gBusGainsUser.mBattleVO, gBusGainsUser.mMaster);
}

}

extern "C" int R0SndJobStart(void (*pfnJob)(float), float fArg);
extern "C" void R0SndJobWait(void);
extern "C" int R0SndJobReady(void);
extern "C" int R0SndJobIsMain(void);

static bool sJobRunning = false;
static bool sJobDone = false;
static bool sJobNext = false;
static float sJobDelta = 0.0f;
static struct { void (*pfnCall)(void*); void* pObject; } sDeferredCalls[256];
static int sNumDeferredCalls = 0;
static int sNumDeferredPlays = 0;

void GameSoundEngine::StartUpdate()
{
    if (sJobRunning || sJobDone || (NetGame::IsEnabled() && NetGame::IsDedicated()) || !Snd::EngineBase::smOpened ||
        g_InGameMoviePlayerState)
    {
        return;
    }

    const unsigned __int64 uiNow = PblTime::GetTickCount();
    const int iTicks = (int)((unsigned int)(uiNow - sLastSoundTick) & 0x7fffffff);
    sJobNext = R0SndJobReady() != 0;
    const float fDeltaTime = sAccumulatedSoundTime + (float)iTicks * FrameUpdate::fOneOverTicksPerSecond;
    if (!(fDeltaTime > 0.02f))
    {
        return;
    }
    if (!R0SndJobStart(Snd::Engine::Update, (float)iTicks * FrameUpdate::fOneOverTicksPerSecond))
    {
        return;
    }
    sJobRunning = true;
    sJobDelta = (float)iTicks * FrameUpdate::fOneOverTicksPerSecond;
    sLastSoundTick = uiNow;
    sAccumulatedSoundTime = 0.0f;
}

void GameSoundEngine::FinishUpdate()
{
    if (!sJobRunning)
    {
        return;
    }
    R0SndJobWait();
    sJobRunning = false;
    sJobDone = true;
    for (int i = 0; i < sNumDeferredCalls; ++i)
    {
        sDeferredCalls[i].pfnCall(sDeferredCalls[i].pObject);
    }
    sNumDeferredCalls = 0;
    sNumDeferredPlays = 0;
}

struct DeferredPlay
{
    const Snd::Sound::Properties* mProps;
    float mPos[3];
    float mVel[3];
    bool mHasPos;
    bool mHasVel;

    static void Call(void* pData)
    {
        const DeferredPlay* const pThis = (const DeferredPlay*)pData;
        if (!pThis->mProps->Get3DMode())
        {
            Snd::Sound::Play(0, pThis->mProps, 0, 0, true);
            return;
        }
        Snd::Source3D source3D;
        source3D.SetPosition(pThis->mHasPos ? (const PblVector3*)pThis->mPos : 0);
        source3D.SetVelocity(pThis->mHasVel ? (const PblVector3*)pThis->mVel : 0);
        Snd::Sound::Play(&source3D, pThis->mProps, 0, 0, true);
    }
};
static DeferredPlay sDeferredPlays[64];

bool GameSoundEngine::DeferPlay(const GameSound* pSound, const PblVector3* pPos, const PblVector3* pVel)
{
    if (!sJobRunning || sNumDeferredPlays == 64)
    {
        return false;
    }
    DeferredPlay& play = sDeferredPlays[sNumDeferredPlays];
    if (!DeferCall(DeferredPlay::Call, &play))
    {
        return false;
    }
    ++sNumDeferredPlays;
    play.mProps = (const Snd::Sound::Properties*)pSound->GetProperties();
    play.mHasPos = pPos != 0;
    play.mHasVel = pVel != 0;
    if (pPos) { play.mPos[0] = pPos->x; play.mPos[1] = pPos->y; play.mPos[2] = pPos->z; }
    if (pVel) { play.mVel[0] = pVel->x; play.mVel[1] = pVel->y; play.mVel[2] = pVel->z; }
    return true;
}

bool GameSoundEngine::DeferCall(void (*pfnCall)(void*), void* pObject)
{
    if (!sJobRunning || !R0SndJobIsMain())
    {
        return false;
    }
    if (sNumDeferredCalls == 256)
    {
        R0SndJobWait();
        return false;
    }
    sDeferredCalls[sNumDeferredCalls].pfnCall = pfnCall;
    sDeferredCalls[sNumDeferredCalls].pObject = pObject;
    ++sNumDeferredCalls;
    return true;
}

void GameSoundEngine::Update(float fDeltaTime)
{
    if (NetGame::IsEnabled() && NetGame::IsDedicated())
    {
        return;
    }
    if (!Snd::EngineBase::smOpened)
    {
        return;
    }

    if (sJobDone)
    {
        sJobDone = false;
        fDeltaTime = sJobDelta;
    }
    else if (sJobNext)
    {
        sJobNext = false;
        return;
    }
    else
    {
        const unsigned __int64 uiNow = PblTime::GetTickCount();
        const int iTicks = (int)((unsigned int)(uiNow - sLastSoundTick) & 0x7fffffff);
        fDeltaTime = (float)iTicks * FrameUpdate::fOneOverTicksPerSecond;
        sLastSoundTick = uiNow;

        sAccumulatedSoundTime += fDeltaTime;
        if (!(sAccumulatedSoundTime > 0.02f))
        {
            return;
        }
        sAccumulatedSoundTime = 0.0f;

        Snd::Engine::Update(fDeltaTime);
    }

    if (g_InGameMoviePlayerState)
    {
        return;
    }
    if (GameState::GetState() == 0x8ff60339   && GameLoop::IsGameOver())
    {
        return;
    }

    Music::UpdateAll(fDeltaTime);
    Lua_Callbacks::UpdateDelayedSounds(fDeltaTime);

    if (Lua_Callbacks::sGameMusicRetrigger)
    {
        float& fCountdown = *(float*)&Lua_Callbacks::sGameMusicCurDelayTime;
        if (fCountdown > 0.0f)
        {
            fCountdown -= fDeltaTime;
        }
        else if (Lua_Callbacks::sGameMusic)
        {
            GameMusic* pMusic = (GameMusic*)Lua_Callbacks::sGameMusic;
            if (pMusic->GetCurrentPlayState() == GameMusic::playState_stopped)
            {
                fCountdown = *(float*)&Lua_Callbacks::sGameMusicDelayTime;
                pMusic->Play();
            }
        }
    }
}

float sDefaultSoundDamping = 0.95f;

float sSoundDamping = sDefaultSoundDamping;
namespace GameSoundEngine
{

bool sHwMixingSupported = true;
}
namespace GameSoundEngine
{

bool sHwEffectsSupported = true;
}
