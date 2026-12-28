#include <windows.h>
#include <objbase.h>

#include <d3dx9math.h>

#include <stdlib.h>
#include <string.h>

#include "sndengine.h"

#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblVector.h"
#include "SoundFL/source/sndallocbitmap.h"
#include "SoundFL/source/sndenginebase.h"
#include "SoundFL/source/sndfile.h"
#include "SoundFL/source/sndglobals.h"
#include "SoundFL/source/sndi3dl2reverb.h"
#include "SoundFL/source/sndsourcetransport.h"
#include "SoundFL/source/sndstreamhighlowpass.h"
#include "SoundFL/source/sndthreadupdate.h"
#include "SoundFL/source/sndvoicebase.h"
#include "snddsbuffer.h"
#include "sndsoftoutput.h"
#include "sndstream.h"
#include "sndvoice.h"

template <> void Snd::Allocator<Snd::SoftOutput>::operator delete(void* p, void*, bool)
{
    if (!p)
    {
        return;
    }
    switch (((Snd::SoftOutput*)p)->GetAllocType())
    {
    case Snd::Allocator<Snd::SoftOutput>::allocType_heap:
        Snd::Free(p);
        break;
    case Snd::Allocator<Snd::SoftOutput>::allocType_tempHeap:
        Snd::FreeTemp(p);
        break;
    default:
        break;
    }
}

void __cdecl PblTraceP(const char* Format, ...);

#ifdef STAGE4_PROF
extern "C" unsigned R0ThreadProfNow(void);
extern "C" { extern unsigned g_r0SndT[4]; }
#endif

namespace Snd
{

extern const GUID kEAX40ContextPropertySet =
    { 0x1D4870AD, 0x0DEF, 0x43C0, { 0xA4, 0x0C, 0x52, 0x36, 0x32, 0x29, 0x63, 0x42 } };

extern const GUID kEAX40FXSlot0PropertySet =
    { 0xC4D79F1E, 0xF1AC, 0x436B, { 0xA8, 0x1D, 0xA7, 0x38, 0xE7, 0x04, 0x54, 0x69 } };

extern const GUID kEAX30BufferPropertySet =
    { 0x1B86B823, 0x22DF, 0x4EAE, { 0x8B, 0x3C, 0x12, 0x78, 0xCE, 0x54, 0x42, 0x27 } };

extern const GUID kEAX20ListenerPropertySet =
    { 0x0CF95C8F, 0xA3CC, 0x4849, { 0xB0, 0xB6, 0x83, 0x2E, 0xCC, 0x18, 0x22, 0xDF } };

extern const GUID kAlternateDirectSoundClassId =
    { 0xCA503B60, 0xB176, 0x11D4, { 0xA0, 0x94, 0xD0, 0xC0, 0xBF, 0x3A, 0x56, 0x0C } };

IDirectSound8* Engine::smDirectSound;

IDirectSound3DListener* Engine::smDirectSoundListener;

bool Engine::smUpdateListener;

bool Engine::smUpdateFocusWindow;

bool Engine::smHardwareEffectsAvailable;

bool Engine::smPrimaryWriteAccess;

Engine::MixConfig Engine::smMixConfig;

unsigned char* Engine::smSampleRAM;

float Engine::smSecBufSampleRateMin;

unsigned char Engine::smSampleRAMBitmap[0x8000];

DSCAPS Engine::smDirectSoundCaps;

float Engine::smSecBufSampleRateMax;

float Engine::smUpdateFocusWindowTimer;

SampleInfo::Format Engine::smSecBufFormat;

float Engine::smDeltaTime;

I3DL2Reverb* Engine::smReverb;

GUID* Engine::smEAXFXSlot;

bool Engine::smSoftwareEffectsEnabled;

bool Engine::smCentrePeakMode;

bool Engine::smBassManagement;

unsigned int Engine::smOutputFrequency;

unsigned long Engine::smCooperativeLevel;

GUID Engine::smOutputDevice;

SoftOutput* Engine::smSoftOutput;

HWND Engine::smApplicationWindow;

DSBuffer Engine::smDummySecBuffer;

bool Engine::smErrorsEnabled = true;

float Engine::smMinStreamBufferSize = 100.0f;

ThreadUpdate sndEngineThreadUpdate(0, 0x2000);

unsigned char gSoftOutputStorage[2288];

bool Engine::Failed(long hr, const char* pcFile, unsigned int uiLine)
{
    if (FAILED(hr))
    {
        PrintDSError(hr, pcFile, uiLine);
        return true;
    }
    return false;
}

bool Engine::Succeeded(long hr, const char* pcFile, unsigned int uiLine)
{
    if (SUCCEEDED(hr))
    {
        return true;
    }

    PrintDSError(hr, pcFile, uiLine);
    return false;
}

void Engine::UpdateCooperativeLevel(IDirectSound* pDirectSound, bool bForce)
{
    if (pDirectSound == 0)
    {
        return;
    }

    if (!bForce)
    {
        if (smApplicationWindow != 0)
        {
            return;
        }
        if (1.0f > smUpdateFocusWindowTimer)
        {
            return;
        }
    }

    DWORD dwLevel = DSSCL_EXCLUSIVE;
    if (pDirectSound == (IDirectSound*)smDirectSound)
    {
        dwLevel = smCooperativeLevel;
    }

    if (smUpdateFocusWindow)
    {

        pDirectSound->SetCooperativeLevel(GetForegroundWindow(), dwLevel);
    }
    else if (smApplicationWindow != 0)
    {

        pDirectSound->SetCooperativeLevel(smApplicationWindow, dwLevel);
    }
}

void Engine::Update(float fDeltaTime)
{
    smDeltaTime = fDeltaTime;

#ifdef STAGE4_PROF

    const unsigned uT0 = R0ThreadProfNow();
    sndEngineThreadUpdate.Pause(false);
    const unsigned uT1 = R0ThreadProfNow();
    EngineBase::Update(fDeltaTime, true);
    const unsigned uT2 = R0ThreadProfNow();
#else
    sndEngineThreadUpdate.Pause(false);
    EngineBase::Update(fDeltaTime, true);
#endif
    if (smSoftOutput)
    {
        smSoftOutput->Update();
    }
    DSBufferRenderer::UpdateParameters();
#ifdef STAGE4_PROF
    g_r0SndT[0] += uT1 - uT0;
    g_r0SndT[1] += uT2 - uT1;
    g_r0SndT[2] += R0ThreadProfNow() - uT2;
    if (uT1 - uT0 > g_r0SndT[3])
    {
        g_r0SndT[3] = uT1 - uT0;
    }
#endif
    smUpdateListener = true;
    sndEngineThreadUpdate.Resume();

    if (smUpdateFocusWindowTimer > 1.0f)
    {
        smUpdateFocusWindowTimer = 0.0f;
    }
    smUpdateFocusWindowTimer += fDeltaTime;

    UpdateCooperativeLevel((IDirectSound*)smDirectSound, false);
}

void Engine::PrintDSError(long hr, const char* pcFile, unsigned int uiLine)
{
    if (!smErrorsEnabled)
    {
        return;
    }

    switch (hr)
    {
    case DSERR_ACCESSDENIED:
        PrintDebugMessage("DirectSound Error: The request failed because "
                          "access was denied.\n", pcFile, uiLine);
        break;

    case DSERR_ALLOCATED:
        PrintDebugMessage("DirectSound Error: The request failed because "
                          "resources, such as a priority level, were already "
                          "in use by another caller. \n", pcFile, uiLine);
        break;

    case DSERR_ALREADYINITIALIZED:
        PrintDebugMessage("DirectSound Error: The object is already "
                          "initialized. \n", pcFile, uiLine);
        break;

    case DSERR_BADFORMAT:
        PrintDebugMessage("DirectSound Error: The specified wave format is "
                          "not supported.\n", pcFile, uiLine);
        break;

    case DSERR_BADSENDBUFFERGUID:
        PrintDebugMessage("DirectSound Error: The GUID specified in an "
                          "audiopath file does not match a valid mix-in "
                          "buffer.\n", pcFile, uiLine);
        break;

    case DSERR_BUFFERLOST:
        PrintDebugMessage("DirectSound Error: The buffer memory has been lost "
                          "and must be restored.\n", pcFile, uiLine);
        break;

    case DSERR_BUFFERTOOSMALL:
        PrintDebugMessage("DirectSound Error: The buffer size is not great "
                          "enough to enable effects processing. \n",
                          pcFile, uiLine);
        break;

    case DSERR_CONTROLUNAVAIL:
        PrintDebugMessage("DirectSound Error: The buffer control (volume, "
                          "pan, and so on) requested by the caller is not "
                          "available. \n", pcFile, uiLine);
        break;

    case DSERR_DS8_REQUIRED:
        PrintDebugMessage("DirectSound Error: A DirectSound object of class "
                          "CLSID_DirectSound8 or later is required for the "
                          "requested functionality. For more information, see "
                          "IDirectSound8. \n", pcFile, uiLine);

    case DSERR_FXUNAVAILABLE:
        PrintDebugMessage("DirectSound Error: The effects requested could not "
                          "be found on the system, or they are in the wrong "
                          "order or in the wrong location; for example, an "
                          "effect expected in hardware was found in "
                          "software. \n", pcFile, uiLine);
        break;

    case DSERR_GENERIC:
        PrintDebugMessage("DirectSound Error: An undetermined error occurred "
                          "inside the DirectSound subsystem. \n",
                          pcFile, uiLine);
        break;

    case DSERR_INVALIDCALL:
        PrintDebugMessage("DirectSound Error: This function is not valid for "
                          "the current state of this object. \n",
                          pcFile, uiLine);
        break;

    case DSERR_INVALIDPARAM:
        PrintDebugMessage("DirectSound Error: An invalid parameter was passed "
                          "to the returning function. \n", pcFile, uiLine);
        break;

    case DSERR_NOAGGREGATION:
        PrintDebugMessage("DirectSound Error: The object does not support "
                          "aggregation. \n", pcFile, uiLine);
        break;

    case DSERR_NODRIVER:
        PrintDebugMessage("DirectSound Error: No sound driver is available "
                          "for use, or the given GUID is not a valid "
                          "DirectSound device ID. \n", pcFile, uiLine);
        break;

    case DSERR_NOINTERFACE:
        PrintDebugMessage("DirectSound Error: The requested COM interface is "
                          "not available. \n", pcFile, uiLine);
        break;

    case DSERR_OBJECTNOTFOUND:
        PrintDebugMessage("DirectSound Error: The requested object was not "
                          "found. \n", pcFile, uiLine);
        break;

    case DSERR_OTHERAPPHASPRIO:
        PrintDebugMessage("DirectSound Error: Another application has a "
                          "higher priority level, preventing this call from "
                          "succeeding. \n", pcFile, uiLine);
        break;

    case DSERR_OUTOFMEMORY:
        PrintDebugMessage("DirectSound Error: The DirectSound subsystem could "
                          "not allocate sufficient memory to complete the "
                          "caller's request. \n", pcFile, uiLine);
        break;

    case DSERR_PRIOLEVELNEEDED:
        PrintDebugMessage("DirectSound Error: The caller does not have the "
                          "priority level required for the function to "
                          "succeed. \n", pcFile, uiLine);
        break;

    case DSERR_SENDLOOP:
        PrintDebugMessage("DirectSound Error: A circular loop of send effects "
                          "was detected. \n", pcFile, uiLine);
        break;

    case DSERR_UNINITIALIZED:
        PrintDebugMessage("DirectSound Error: The IDirectSound8::Initialize "
                          "method has not been called or has not been called "
                          "successfully before other methods were called. \n",
                          pcFile, uiLine);
        break;

    case DSERR_UNSUPPORTED:

        return;

    default:
        PrintDebugMessage("DirectSound Error: Undocumented DirectSound error "
                          "has occurred. \n", pcFile, uiLine);
        break;
    }
}

bool Engine::GetBassManagement()
{
    return smBassManagement;
}

const DSCAPS& Engine::GetDSCaps()
{
    return smDirectSoundCaps;
}

unsigned int Engine::GetEAXVersion()
{
    unsigned int uiVersion = 0;

    if (smDummySecBuffer.GetBuffer() != 0 && smDummySecBuffer.GetPropertySet() != 0)
    {
        if (smDummySecBuffer.TestProperty(kEAX40ContextPropertySet, 1))
        {
            return 4;
        }
        if (smDummySecBuffer.TestProperty(kEAX30BufferPropertySet, 3))
        {
            return 3;
        }
        if (smDummySecBuffer.TestProperty(kEAX20ListenerPropertySet, 1))
        {
            uiVersion = 2;
        }
    }

    return uiVersion;
}

float Engine::GetMinStreamBufferSizeMs()
{
    return smMinStreamBufferSize;
}

Engine::MixConfig Engine::GetMixConfig()
{
    return smMixConfig;
}

unsigned int Engine::GetOutputFrequency()
{
    return smOutputFrequency;
}

SoftOutput* Engine::GetSoftOutput()
{
    return smSoftOutput;
}

ThreadUpdate* Engine::GetThreadUpdate()
{
    return &sndEngineThreadUpdate;
}

void Engine::SetBassManagement(bool bEnable)
{
    if (smMixConfig == mixConfig_DirectSoundHardware &&
        (EngineBase::smSpeakerConfig == EngineBase::speakerConfig_5point1 ||
         EngineBase::smSpeakerConfig == EngineBase::speakerConfig_7point1))
    {
        if (bEnable && smSoftOutput != 0)
        {
            sndEngineThreadUpdate.Pause(false);

            DSBufferRenderer& rRenderer = smSoftOutput->GetRenderer();

            const bool b3D = rRenderer.Get3DMode();
            const unsigned int uiFrequency = rRenderer.mFrequency;
            const unsigned int uiNumChannels = rRenderer.mNumChannels;
            const SampleInfo::Format eFormat = rRenderer.mFormat;

            rRenderer.SetFormat(eFormat, uiNumChannels,
                                uiFrequency, b3D,
                                rRenderer.GetBufferSizeMs(), false, 0, 0x0C, true);

            sndEngineThreadUpdate.Resume();
        }

        smBassManagement = bEnable;
        return;
    }

    smBassManagement = false;
}

void Engine::SetCentrePeakMode(bool bEnable)
{

    if (smCentrePeakMode == bEnable)
    {
        return;
    }

    bool bWanted;

    if (bEnable && smMixConfig == mixConfig_DirectSoundHardware &&
        (EngineBase::smSpeakerConfig == EngineBase::speakerConfig_5point1 ||
         EngineBase::smSpeakerConfig == EngineBase::speakerConfig_7point1))
    {
        bWanted = true;
    }
    else
    {
        bWanted = false;
    }

    if (smCentrePeakMode == bWanted)
    {
        return;
    }

    for (unsigned int uiVoice = 0; uiVoice < sizeof(EngineBase::smVoiceStorage) / sizeof(Voice); uiVoice++)
    {

        Voice& rVoice = EngineBase::smVoices[uiVoice];

        if (bWanted)
        {
            rVoice.Source3D::Properties::mFlags |=
                Source3D::Properties::flags_centrePeakMode;
        }
        else
        {
            rVoice.Source3D::Properties::mFlags &=
                (unsigned char)~Source3D::Properties::flags_centrePeakMode;
        }
    }

    smCentrePeakMode = bWanted;
}

struct EAXREVERBPROPERTIES
{
    unsigned long ulEnvironment;
    float flEnvironmentSize;
    float flEnvironmentDiffusion;
    long lRoom;
    long lRoomHF;
    long lRoomLF;
    float flDecayTime;
    float flDecayHFRatio;
    float flDecayLFRatio;
    long lReflections;
    float flReflectionsDelay;
    float vReflectionsPan[3];
    long lReverb;
    float flReverbDelay;
    float vReverbPan[3];
    float flEchoTime;
    float flEchoDepth;
    float flModulationTime;
    float flModulationDepth;
    float flAirAbsorptionHF;
    float flHFReference;
    float flLFReference;
    float flRoomRolloffFactor;
    unsigned long ulFlags;
};

static float ClampRange(float f, float fMin, float fMax)
{
    if (fMin > f)
    {
        return fMin;
    }
    if (f > fMax)
    {
        return fMax;
    }
    return f;
}

void Engine::SetGlobalReverb(const I3DL2Reverb* pReverb)
{
    if (smMixConfig == mixConfig_DirectSoundHardware)
    {
        if (smDummySecBuffer.GetPropertySet() != 0 && smEAXFXSlot != 0)
        {
            EAXREVERBPROPERTIES props;

            props.flAirAbsorptionHF = 0.0f;
            props.flDecayHFRatio =
                ClampRange(pReverb->mDecayHFRatio, 0.1f, 2.0f);
            props.flDecayLFRatio = 1.0f;
            props.flDecayTime =
                ClampRange(pReverb->mDecayTime, 0.1f, 20.0f);
            props.flEchoDepth = 0.0f;
            props.flEchoTime = 0.25f;
            props.flEnvironmentDiffusion =
                ClampRange(pReverb->mDiffusion, 0.0f, 1.0f);
            props.flEnvironmentSize = 7.5f;
            props.flHFReference =
                ClampRange(pReverb->mHFReference, 1000.0f, 20000.0f);
            props.flLFReference = 250.0f;
            props.flModulationDepth = 0.0f;
            props.flModulationTime = 0.25f;
            props.flReflectionsDelay =
                ClampRange(pReverb->mERDelay, 0.0f, 0.3f);
            props.flReverbDelay =
                ClampRange(pReverb->mReverbDelay, 0.0f, 0.1f);
            props.flRoomRolloffFactor =
                ClampRange(pReverb->mRoomRollOff, 0.0f, 10.0f);
            props.lReflections = ConvertLinearToLog(pReverb->mERGain);
            props.lReverb = ConvertLinearToLog(pReverb->mReverbGain);
            props.lRoom = ConvertLinearToLog(pReverb->mRoomGain);
            props.lRoomHF = ConvertLinearToLog(pReverb->mRoomHFGain);
            props.lRoomLF = 0;
            props.ulEnvironment = 0;
            props.ulFlags = 0;
            props.vReflectionsPan[0] = 0.0f;
            props.vReflectionsPan[1] = 0.0f;
            props.vReflectionsPan[2] = 0.0f;
            props.vReverbPan[0] = 0.0f;
            props.vReverbPan[1] = 0.0f;
            props.vReverbPan[2] = 0.0f;

            smDummySecBuffer.SetProperty(*smEAXFXSlot, 1, &props,
                                         sizeof(props));
        }
    }
    else if (smMixConfig == mixConfig_Software)
    {
        smSoftOutput->SetReverb(pReverb);
    }

    smReverb = const_cast<I3DL2Reverb*>(pReverb);
}

void Engine::SetSpeakerConfig(EngineBase::SpeakerConfig eConfig)
{
    if (eConfig != EngineBase::smSpeakerConfig)
    {
        if (smMixConfig != mixConfig_Software &&
            smMixConfig >= mixConfig_DirectSoundHardware &&
            smMixConfig <= mixConfig_DirectSoundSoftware)
        {
            unsigned long ulSpeakerConfig = 0;

            switch (eConfig)
            {
            case EngineBase::speakerConfig_Mono:
                ulSpeakerConfig = DSSPEAKER_MONO;
                break;
            case EngineBase::speakerConfig_Headphones:
                ulSpeakerConfig = DSSPEAKER_HEADPHONE;
                break;
            case EngineBase::speakerConfig_Stereo:
                ulSpeakerConfig = DSSPEAKER_STEREO;
                break;
            case EngineBase::speakerConfig_AnalogSurround:
                ulSpeakerConfig = DSSPEAKER_SURROUND;
                break;
            case EngineBase::speakerConfig_Quadraphonic:
                ulSpeakerConfig = DSSPEAKER_QUAD;
                break;
            case EngineBase::speakerConfig_5point1:
                ulSpeakerConfig = DSSPEAKER_5POINT1;
                break;
            case EngineBase::speakerConfig_7point1:
                ulSpeakerConfig = DSSPEAKER_7POINT1;
                break;
            }

            if (SUCCEEDED(smDirectSound->SetSpeakerConfig(ulSpeakerConfig)))
            {
                const MixConfig eMixConfig = smMixConfig;

                EngineBase::smSpeakerConfig = eConfig;
                smBassManagement = false;

                SetCentrePeakMode(
                    (ulSpeakerConfig == DSSPEAKER_5POINT1 ||
                     ulSpeakerConfig == DSSPEAKER_7POINT1) &&
                    eMixConfig == mixConfig_DirectSoundHardware);
            }
        }
        else if (smMixConfig == mixConfig_Software)
        {
            if (eConfig > EngineBase::speakerConfig_AnalogSurround)
            {
                eConfig = EngineBase::speakerConfig_AnalogSurround;
            }

            unsigned long ulSpeakerConfig;
            if (eConfig == EngineBase::speakerConfig_Mono)
            {
                ulSpeakerConfig = DSSPEAKER_MONO;
            }
            else
            {
                ulSpeakerConfig = DSSPEAKER_STEREO;
            }
            smDirectSound->SetSpeakerConfig(ulSpeakerConfig);
            EngineBase::SetSpeakerConfig(eConfig);
        }
    }

    SetBassManagement(smBassManagement);
}

}

class EngineUpdate : public Snd::ThreadUpdate::Object
{
public:
    EngineUpdate() {}
    virtual ~EngineUpdate() {}
    virtual void UpdateObject();
};

void EngineUpdate::UpdateObject()
{
    if (Snd::Engine::smUpdateListener && Snd::Engine::smDirectSoundListener &&
        Snd::Engine::smMixConfig != Snd::Engine::mixConfig_Software)
    {
        Snd::Engine::smDirectSoundListener->CommitDeferredSettings();
        Snd::Engine::smUpdateListener = false;
    }
}

static EngineUpdate smEngineUpdater;

namespace Snd
{

}

Snd::StreamLowHighPass _smHighLowPass;

unsigned char _smHighLowPassBuffer[1024];

namespace Snd
{

bool Engine::DSClose()
{

    if (smMixConfig != mixConfig_Software && smMixConfig != mixConfig_Disabled)
    {
        sndEngineThreadUpdate.RemoveObject(&smEngineUpdater);
    }

    if (smSoftOutput)
    {
        sndEngineThreadUpdate.Pause(false);

        if (smMixConfig == mixConfig_DirectSoundHardware)
        {
            StreamLowHighPass* const pFilter = &_smHighLowPass;
            DSBufferRenderer& rRenderer = smSoftOutput->GetRenderer();

            rRenderer.Connect(pFilter->StreamNodeSink::ConnectionGetNode(), 0);

            pFilter->StreamNodeSink::Connect(0, 0);
            pFilter->Flush();
        }

        smSoftOutput->mFlags =
            (unsigned short)((smSoftOutput->mFlags &
                              ~(SourceTransport::flags_updatePlay |
                                SourceTransport::flags_updatePause)) |
                             SourceTransport::flags_updateStop);

        smSoftOutput->Update();
        sndEngineThreadUpdate.Resume();

        SoftOutput* const pSoftOutput = smSoftOutput;
        if (pSoftOutput)
        {

            pSoftOutput->~SoftOutput();

            switch (pSoftOutput->GetAllocType())
            {
            case Allocator<SoftOutput>::allocType_heap:
                Free(pSoftOutput);
                break;
            case Allocator<SoftOutput>::allocType_tempHeap:
                FreeTemp(pSoftOutput);
                break;
            default:
                break;
            }
        }

        smSoftOutput = 0;
    }

    sndEngineThreadUpdate.Pause(false);

    for (unsigned int i = 0;
         i < sizeof(EngineBase::smStreamStorage) / sizeof(Stream); ++i)
    {
        Stream* const pStream = &EngineBase::smStreams[i];

        pStream->SourceBus::Stop(pStream);

        pStream->SourceTransport::mFlags =
            (unsigned short)((pStream->SourceTransport::mFlags &
                              ~(SourceTransport::flags_updatePlay |
                                SourceTransport::flags_updatePause)) |
                             SourceTransport::flags_updateStop);

        EngineBase::smStreams[i].Update(0.0f);
    }

    DSBufferRenderer::UpdateParameters();
    sndEngineThreadUpdate.Resume();

    EngineBase::Close();
    smDummySecBuffer.Destroy();

    if (smDirectSoundListener)
    {
        smDirectSoundListener->Release();
        smDirectSoundListener = 0;
    }

    if (smDirectSound)
    {
        smDirectSound->Release();
    }
    smDirectSound = 0;

    if (smSampleRAM)
    {
        free(smSampleRAM);
        smSampleRAM = 0;
    }

    CoUninitialize();
    return false;
}

void Engine::Close(unsigned long ulFlags, bool b)
{
    if (smDirectSound && ulFlags)
    {
        smDirectSound->SetSpeakerConfig(ulFlags);
    }

    DSClose();
    sndEngineThreadUpdate.Exit();

    if (b)
    {
        File::SystemClose();
    }

    smApplicationWindow = 0;
    smReverb = 0;
    smSoftwareEffectsEnabled = false;
    smCentrePeakMode = false;
}

bool Engine::InitializeEAX()
{

    struct EAXCONTEXTPROPERTIES
    {
        GUID guidPrimaryFXSlotID;
        float flDistanceFactor;
        float flAirAbsorptionHF;
        float flHFReference;
    };

    if (!smDummySecBuffer.Create(SampleInfo::format_PCM16, 1, smOutputFrequency,
                                 4, true, true, 4, false, false, 0, 0, false))
    {
        smDummySecBuffer.Destroy();
        return false;
    }

    if (!smDummySecBuffer.GetPropertySet())
    {
        smDummySecBuffer.Destroy();
        return false;
    }

    smEAXFXSlot = const_cast<GUID*>(&kEAX40FXSlot0PropertySet);

    unsigned long ulActive = 1;
    if (!smDummySecBuffer.SetProperty(kEAX40FXSlot0PropertySet, 0x10005,
                                      &ulActive, 4))
    {
        smDummySecBuffer.Destroy();
        return false;
    }

    EAXCONTEXTPROPERTIES context;
    context.guidPrimaryFXSlotID = *smEAXFXSlot;
    context.flDistanceFactor = EngineBase::smListeners[0].mDistanceFactor;
    context.flAirAbsorptionHF = -5.0f;
    context.flHFReference = 5000.0f;

    if (!smDummySecBuffer.SetProperty(kEAX40ContextPropertySet, 1, &context,
                                      sizeof(context)))
    {
        smDummySecBuffer.Destroy();
        return false;
    }

    return true;
}

bool Engine::Open(HWND hwnd, MixConfig eMixConfig, bool bEnable,
                  float fMinStreamBufferSizeMs, bool bKmixer,
                  unsigned int uiOutputFrequency, unsigned int uiNumVoices,
                  unsigned long* pulWindowsSpeakerConfig,
                  const GUID* pcGuidDevice)
{

    MixConfig eConfig = eMixConfig;

    smDeltaTime = 0.0f;
    smMinStreamBufferSize = fMinStreamBufferSizeMs;
    smOutputFrequency = uiOutputFrequency;
    smUpdateListener = false;

    if (eConfig != mixConfig_Disabled)
    {
        CoInitialize(0);

        bool bCreated = false;

        if (eConfig != mixConfig_Software)
        {
            if (SUCCEEDED(CoCreateInstance(kAlternateDirectSoundClassId, 0,
                                           CLSCTX_INPROC_SERVER,
                                           IID_IDirectSound8,
                                           (void**)&smDirectSound)))
            {

                smDirectSound->Initialize(pcGuidDevice);
                bCreated = true;
            }
        }

        if (!bCreated)
        {
            const HRESULT hr =
                DirectSoundCreate8(pcGuidDevice, &smDirectSound, 0);

            if (FAILED(hr))
            {
                PrintDSError(hr, "source\\win\\sndengine.cpp", 0xA0);

                eConfig = mixConfig_Disabled;
            }
            else
            {
                bCreated = true;
            }
        }

        if (bCreated)
        {
            if (pcGuidDevice != 0)
            {

                smOutputDevice = *pcGuidDevice;
            }
            else
            {

                GetDeviceID(&DSDEVID_DefaultPlayback, &smOutputDevice);
            }
        }
    }

    smApplicationWindow = hwnd;

    HWND hCooperativeWindow = hwnd;
    if (hwnd == 0)
    {
        smUpdateFocusWindow = true;

        smUpdateFocusWindowTimer = 0.0f;
        hCooperativeWindow = GetForegroundWindow();
    }
    else
    {
        smUpdateFocusWindow = false;
    }

    if (hCooperativeWindow != 0 && eConfig != mixConfig_Disabled)
    {
        smPrimaryWriteAccess = false;

        HRESULT hr = smDirectSound->SetCooperativeLevel(hCooperativeWindow,
                                                        DSSCL_EXCLUSIVE);
        if (FAILED(hr))
        {
            PrintDSError(hr, "source\\win\\sndengine.cpp", 0xC5);

            hr = smDirectSound->SetCooperativeLevel(hCooperativeWindow,
                                                    DSSCL_NORMAL);
            if (FAILED(hr))
            {
                PrintDSError(hr, "source\\win\\sndengine.cpp", 0xC8);
                PblTraceP("Unable to set DirectSound cooperative level, "
                           "hardware effects may not function correctly\n");
            }

            smCooperativeLevel = DSSCL_NORMAL;
        }
        else
        {
            smCooperativeLevel = DSSCL_EXCLUSIVE;
        }
    }

    smMixConfig = eConfig;
    smEAXFXSlot = 0;

    if (eConfig != mixConfig_Disabled)
    {

        memset(&smDirectSoundCaps, 0, sizeof(smDirectSoundCaps));
        smDirectSoundCaps.dwSize = sizeof(DSCAPS);

        HRESULT hr = smDirectSound->GetCaps(&smDirectSoundCaps);
        if (FAILED(hr))
        {
            PrintDSError(hr, "source\\win\\sndengine.cpp", 0xE7);

            return DSClose();
        }

        if (smDirectSoundCaps.dwFlags & DSCAPS_SECONDARY16BIT)
        {
            smSecBufFormat = SampleInfo::format_PCM16;
        }
        else if (smDirectSoundCaps.dwFlags & DSCAPS_SECONDARY8BIT)
        {

            smSecBufFormat = SampleInfo::format_PCM8;
        }

        if (!((smDirectSoundCaps.dwFlags & DSCAPS_SECONDARYSTEREO) &&
              (smDirectSoundCaps.dwFlags & DSCAPS_SECONDARYMONO)))
        {
            if (smMixConfig == mixConfig_DirectSoundHardware)
            {
                smMixConfig = mixConfig_DirectSoundSoftware;
            }
        }

        smSecBufSampleRateMin =
            (float)smDirectSoundCaps.dwMinSecondarySampleRate;
        smSecBufSampleRateMax =
            (float)smDirectSoundCaps.dwMaxSecondarySampleRate;

        if (smMixConfig == mixConfig_DirectSoundHardware)
        {
            DSBuffer a2DBuffers[33];
            DSBuffer a3DBuffers[40];

            unsigned int uiCount3D = 0;
            unsigned int uiCount2D = 0;

            uiCount3D = DSBuffer::CreateBuffers(true, false, 4, a3DBuffers,
                                                uiNumVoices + 8, 0);

            smDirectSoundCaps.dwFreeHw3DStaticBuffers = uiCount2D;
            smDirectSoundCaps.dwFreeHw3DStreamingBuffers = uiCount3D;
            if (uiCount2D != 0)
            {
                smDirectSoundCaps.dwFreeHw3DStaticBuffers = uiCount2D - 1;
            }

            DSBuffer::DestroyBuffers(a3DBuffers, uiCount3D);

            DSBuffer::DestroyBuffers(a2DBuffers, uiCount2D);

            if (smDirectSoundCaps.dwFreeHw3DStreamingBuffers < 0x0E)
            {
                smMixConfig = mixConfig_DirectSoundSoftware;
            }
        }

        unsigned int uiNumChannels = 0;
        if (smDirectSoundCaps.dwFlags & DSCAPS_PRIMARYSTEREO)
        {
            uiNumChannels = 2;
        }
        else if (smDirectSoundCaps.dwFlags & DSCAPS_PRIMARYMONO)
        {
            uiNumChannels = 1;
        }

        if (smDirectSoundCaps.dwPrimaryBuffers > 1)
        {

            if (smMixConfig == mixConfig_DirectSoundHardware)
            {
                smMixConfig = mixConfig_DirectSoundSoftware;
            }

            smHardwareEffectsAvailable = false;
        }
        else
        {

            if (smMixConfig == mixConfig_DirectSoundHardware && bEnable)
            {
                smHardwareEffectsAvailable = InitializeEAX();
            }
            else
            {
                smHardwareEffectsAvailable = false;
            }
        }

        if (smMixConfig == mixConfig_DirectSoundSoftware && bKmixer)
        {
            smMixConfig = mixConfig_Software;
        }

        {
            DSBuffer primary;

            bool bOk = primary.Create(SampleInfo::format_PCM16, uiNumChannels,
                                      smOutputFrequency, 4, true, true, 0,
                                      true, true, 0, 0, false);
            if (!bOk)
            {
                primary.Destroy();

                bOk = primary.Create(SampleInfo::format_PCM16, uiNumChannels,
                                     smOutputFrequency, 4, true, true, 0,
                                     true, false, 0, 0, false);
            }

            if (!bOk)
            {

                return DSClose();
            }

            primary.Play(true, 0, true, false);

            HRESULT hrListener = primary.GetBuffer()->QueryInterface(
                IID_IDirectSound3DListener, (void**)&smDirectSoundListener);

            if (FAILED(hrListener))
            {
                PrintDSError(hrListener, "source\\win\\sndengine.cpp", 0x165);
                primary.Destroy();
                return DSClose();
            }

            primary.Destroy();

            smDirectSoundListener->SetDistanceFactor(1.0f, DS3D_IMMEDIATE);
            smDirectSoundListener->SetRolloffFactor(1.0f, DS3D_IMMEDIATE);
            smDirectSoundListener->SetDopplerFactor(0.0f, DS3D_IMMEDIATE);
        }

        smSampleRAM = (unsigned char*)malloc(0x2000000);
        if (smSampleRAM == 0)
        {
            return DSClose();
        }

        if (smMixConfig == mixConfig_Software ||
            smMixConfig == mixConfig_DirectSoundHardware)
        {

            smSoftOutput = new (gSoftOutputStorage, false) SoftOutput();

            smSoftOutput->SetOutputBufferSize(
                fMinStreamBufferSizeMs, false,
                bEnable && smMixConfig == mixConfig_Software,
                smOutputFrequency);

            smSoftOutput->SetBusGain(1, 0.5f, 0.5f, false);

            smSoftOutput->mFlags = (unsigned short)(
                (smSoftOutput->mFlags & ~SourceTransport::flags_updateTransport) |
                SourceTransport::flags_updatePlay);
            if ((smSoftOutput->mFlags &
                 SourceTransport::flags_updatePlaybackPosition) == 0)
            {
                smSoftOutput->mPlaybackPosition = 0;
                smSoftOutput->mFlags = (unsigned short)(
                    smSoftOutput->mFlags |
                    SourceTransport::flags_updatePlaybackPosition);
            }

            if (bEnable && smMixConfig == mixConfig_Software)
            {
                smSoftwareEffectsEnabled = true;
            }
            else
            {
                smSoftwareEffectsEnabled = false;

                if (smMixConfig == mixConfig_DirectSoundHardware)
                {
                    DSBufferRenderer& rRenderer =
                        smSoftOutput->GetRenderer();

                    StreamLowHighPass& rFilter = _smHighLowPass;

                    rFilter.StreamNodeSink::Connect(
                        rRenderer.StreamNodeSink::ConnectionGetNode(), 0);
                    rRenderer.StreamNodeSink::Connect(
                        (StreamNodeSource*)&_smHighLowPass, 0);

                    rFilter.SetBuffer(_smHighLowPassBuffer, 0x400);
                    rFilter.DSP::HighLowPassFilter::SetNumChannels(2);
                    rFilter.DSP::HighLowPassFilter::SetMode(
                        DSP::HighLowPassFilter::mode_LowPass);
                    rFilter.DSP::HighLowPassFilter::SetSampleRate(
                        (float)smSoftOutput->GetOutputFrequency());
                    rFilter.DSP::HighLowPassFilter::SetCutOffFrequency(60.0f);
                }
            }
        }

        sndEngineThreadUpdate.SetSleepTimeMs(
            (unsigned int)(fMinStreamBufferSizeMs * 0.25f));
    }

    EngineBase::smSoundRAMAllocator.Initialize((unsigned int)smSampleRAM,
                                               0x2000000, 0x80,
                                               smSampleRAMBitmap);

    sndEngineThreadUpdate.Pause(false);
    EngineBase::Open();
    sndEngineThreadUpdate.Resume();

    if (smMixConfig == mixConfig_DirectSoundHardware)
    {

        const unsigned int uiInitialised =
            smDirectSoundCaps.dwFreeHw3DStreamingBuffers - 8;

        for (unsigned int i = 0; i < uiInitialised; ++i)
        {

            EngineBase::smVoices[i].Initialize();
        }

        for (unsigned int i = uiInitialised; i < 32; ++i)
        {
            if ((EngineBase::smVoices[i].VoiceBase::mFlags & 1) == 0)
            {
                EngineBase::smVoices[i].Lock(true);
            }
            EngineBase::smVoices[i].RemoveFromManager();
            EngineBase::smVoices[i].Initialize();
        }
    }
    else
    {
        for (unsigned int i = 0; i < uiNumVoices; ++i)
        {

            EngineBase::smVoices[i].Initialize();
        }

        for (unsigned int i = uiNumVoices; i < 32; ++i)
        {
            if ((EngineBase::smVoices[i].VoiceBase::mFlags & 1) == 0)
            {
                EngineBase::smVoices[i].Lock(true);
            }
            EngineBase::smVoices[i].RemoveFromManager();
            EngineBase::smVoices[i].Initialize();
        }
    }

    if (!File::SystemOpen(0x7FFFFFFF))
    {
        DSClose();
        sndEngineThreadUpdate.Exit();
        File::SystemClose();

        smApplicationWindow = 0;
        smReverb = 0;
        smSoftwareEffectsEnabled = false;
        smCentrePeakMode = false;

        return false;
    }

    {
        I3DL2Reverb reverb;
        reverb.SetRoomGain(0.0f);
        reverb.SetRoomHFGain(0.0f);
        SetGlobalReverb(&reverb);
    }

    if (smDirectSound != 0)
    {
        EngineBase::SpeakerConfig eSpeakers = EngineBase::speakerConfig_Stereo;
        unsigned long ulSpeakerConfig;

        smDirectSound->GetSpeakerConfig(&ulSpeakerConfig);

        if (pulWindowsSpeakerConfig != 0)
        {
            *pulWindowsSpeakerConfig = ulSpeakerConfig;
        }

        switch (ulSpeakerConfig)
        {
        case DSSPEAKER_MONO:
            eSpeakers = EngineBase::speakerConfig_Mono;
            break;
        case DSSPEAKER_HEADPHONE:
            eSpeakers = EngineBase::speakerConfig_Headphones;
            break;
        case DSSPEAKER_SURROUND:
            eSpeakers = EngineBase::speakerConfig_AnalogSurround;
            break;
        case DSSPEAKER_QUAD:
            eSpeakers = EngineBase::speakerConfig_Quadraphonic;
            break;
        case DSSPEAKER_5POINT1:
            eSpeakers = EngineBase::speakerConfig_5point1;
            break;
        case DSSPEAKER_7POINT1:
            eSpeakers = EngineBase::speakerConfig_7point1;
            break;
        default:
            break;
        }

        EngineBase::smSpeakerConfig = EngineBase::speakerConfig_Invalid;
        SetSpeakerConfig(eSpeakers);
    }

    if (smMixConfig != mixConfig_Software && smMixConfig != mixConfig_Disabled)
    {
        sndEngineThreadUpdate.AddObject(
            &smEngineUpdater);
    }

    return true;
}

void Engine::Calculate3DParams(Source3D* const pSource,
                               DS3DBUFFER* const pParams)
{
    const Listener* const pListener = pSource->mClosestListener;

    PblMatrix matListener;
    matListener[0] = pListener->mRight;
    matListener.m[0][3] = 0.0f;
    matListener[1] = *pListener->mUp;
    matListener.m[1][3] = 0.0f;
    matListener[2] = *pListener->mFront;
    matListener[2] = -matListener[2];
    matListener.m[2][3] = 0.0f;
    matListener.SetTranslation(Globals::smNullVector);

    matListener = matListener.GetInverseFast();

    const PblVector3 vDelta = *pSource->mPos3D - *pListener->mPos;

    D3DXVECTOR3 vLocal;
    D3DXVec3TransformNormal(&vLocal,
                            (const D3DXVECTOR3*)&vDelta,
                            (const D3DXMATRIX*)&matListener);

    pParams->dwSize = sizeof(DS3DBUFFER);
    pParams->dwInsideConeAngle = 360;
    pParams->dwOutsideConeAngle = 360;
    pParams->dwMode = DS3DMODE_HEADRELATIVE;
    pParams->vVelocity.x = 0.0f;
    pParams->vVelocity.y = 0.0f;
    pParams->vVelocity.z = 0.0f;
    pParams->vPosition.x = vLocal.x;
    pParams->vPosition.y = vLocal.y;
    pParams->vPosition.z = vLocal.z;
    pParams->lConeOutsideVolume = 0;
    pParams->vConeOrientation.x = 0.0f;
    pParams->vConeOrientation.y = 0.0f;
    pParams->vConeOrientation.z = 1.0f;
    pParams->flMinDistance = pSource->mProps->mMaxDistance;
    pParams->flMaxDistance = pSource->mProps->mMaxDistance;
}

void Engine::SetupDirectSoundEffects(SourceI3DL2* const pSource,
                                     DSBuffer* const pBuffer)
{
    if (smEAXFXSlot == 0)
    {
        return;
    }
    if (pBuffer->GetPropertySet() == 0)
    {
        return;
    }

    unsigned char abSend[24];
    unsigned char abBuffer[72];

    SetupEAXSource(abSend, abBuffer, pSource);

    pBuffer->SetProperty(kEAX30BufferPropertySet, 0x17, abSend, sizeof(abSend));

    pBuffer->SetProperty(kEAX30BufferPropertySet, 1, abBuffer, sizeof(abBuffer));

}

void Engine::SetupEAXSource(void* const pA, void* const pB,
                            SourceI3DL2* const pSource)
{
    long* const plSend = (long*)pA;
    long* const plBuffer = (long*)pB;
    float* const pfBuffer = (float*)pB;

    *(GUID*)pA = *smEAXFXSlot;
    plSend[4] = 0;
    plSend[5] = 0;

    plBuffer[0] = ConvertLinearToLog(pSource->mDirectGain);
    plBuffer[1] = ConvertLinearToLog(pSource->mDirectHFGain);
    plBuffer[2] = ConvertLinearToLog(pSource->mRoomGain);
    plBuffer[3] = ConvertLinearToLog(pSource->mRoomHFGain);
    plBuffer[4] = ConvertLinearToLog(pSource->mObstructionHFGain);

    pfBuffer[5] = Clamp(pSource->mObstructionLFRatio, 0.0f, 1.0f);

    plBuffer[6] = ConvertLinearToLog(pSource->mOcclusionHFGain);

    pfBuffer[7] = Clamp(pSource->mOcclusionLFRatio, 0.0f, 1.0f);

    pfBuffer[8] = 1.5f;
    pfBuffer[9] = 1.0f;
    plBuffer[10] = 0;
    pfBuffer[11] = 1.0f;
    plBuffer[12] = 0;
    plBuffer[13] = 0;
    plBuffer[14] = 0;

    pfBuffer[15] = Clamp(pSource->mRoomRollOffFactor, 0.0f, 10.0f);

    plBuffer[16] = 0;
    plBuffer[17] = 0;
}

}
