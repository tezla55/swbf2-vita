extern "C" void Stage2Log(const char* fmt, ...);
struct Stage2SndVmCtorProbe
{
    Stage2SndVmCtorProbe() { Stage2Log("SNDVM ctorprobe (this TU's static init runs)"); }
};
static Stage2SndVmCtorProbe s_stage2SndVmCtorProbe;

extern "C" void Stage2SndVMCtor(const void* self)
{
    const unsigned int* m = (const unsigned int*)self;
    Stage2Log("SNDVM ctor this=%p words=%08x %08x %08x %08x %08x %08x %08x %08x",
              self, m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7]);
}

extern "C" void Stage2SndVM(const char* tag);
#include "sndenginebase.h"

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "sndbus.h"
#include "sndglobals.h"
#include "sndi3dl2reverbpreset.h"
#include "sndparametergraph.h"
#include "sndsamplebankbase.h"
#include "sndsoundparameterized.h"
#include "sndsound.h"
#include "sndsoundlayered.h"
#include "sndsoundstream.h"
#include "sndspace.h"
#include "sndvoicebase.h"
#include "sndvoicevirtual.h"
#include "win/sndstream.h"
#include "win/sndvoice.h"

namespace Snd
{

Stream* EngineBase::smStreams;

Voice* EngineBase::smVoices;

bool EngineBase::smOpened;

unsigned char EngineBase::smVoiceStorage[0xA800];

unsigned char EngineBase::smStreamStorage[0x1446A68];

float EngineBase::smTimeElapsed;

EngineBase::SpeakerConfig EngineBase::smSpeakerConfig = speakerConfig_Stereo;

VoiceVirtualManager EngineBase::smVoiceVirtualManager;

MemoryBitmap EngineBase::smSoundRAMAllocator;

Listener EngineBase::smListeners[kMaxListeners];

template <>
void Allocator<VoiceBase>::operator delete(void* p, void* pMemory, bool bTemp)
{
    (void)pMemory;
    (void)bTemp;

    if (!p)
    {
        return;
    }

    switch (((VoiceBase*)p)->GetAllocType())
    {
    case allocType_heap:
        Free(p);
        break;
    case allocType_tempHeap:
        FreeTemp(p);
        break;
    default:

        break;
    }
}

template <>
void Allocator<VoiceBase>::operator delete(void* p, unsigned int uiSize)
{
    (void)uiSize;
    switch (((VoiceBase*)p)->GetAllocType())
    {
    case allocType_heap:
        Free(p);
        break;
    case allocType_tempHeap:
        FreeTemp(p);
        break;
    default:
        break;
    }
}

Listener* EngineBase::GetFreeListener()
{
    for (unsigned int i = 0; i < kMaxListeners; i++)
    {
        if (!smListeners[i].Enabled())
        {
            return &smListeners[i];
        }
    }
    return 0;
}

Stream* EngineBase::GetOpenStream(unsigned int uiHashID)
{
    Stream* pResult = 0;
    for (unsigned int i = 0; i < sizeof(smStreamStorage) / sizeof(Stream); ++i)
    {
        Stream* const pStream = &smStreams[i];
        if (pStream->mInfoList.IsEmpty())
        {
            continue;
        }
        for (StreamBase::InfoItor it = pStream->GetInfoItor(); const StreamBase::Info* pInfo = it.GetInfo(); ++it)
        {
            if (pInfo->mHashID == uiHashID)
            {
                pResult = &smStreams[i];
                if (pResult->GetPlayState() == SourceTransport::playState_stopped)
                {
                    return pResult;
                }
            }
        }
    }
    return pResult;
}

VoiceVirtualManager* EngineBase::GetVoiceVirtualManager(bool)
{
    return &smVoiceVirtualManager;
}

void EngineBase::SetSpeakerConfig(SpeakerConfig eConfig)
{
    if (eConfig > speakerConfig_AnalogSurround)
    {
        smSpeakerConfig = speakerConfig_AnalogSurround;
        return;
    }

    smSpeakerConfig = eConfig < speakerConfig_Mono ? speakerConfig_Mono : eConfig;
}

bool EngineBase::Open()
{
    Stage2Log("SND Open enter: sizeof(Voice)=%u sizeof(VoiceVirtual)=%u sizeof(VoiceVirtualManager)=%u voicesPerStorage=%u streamsPerStorage=%u",
              (unsigned)sizeof(Voice), (unsigned)sizeof(VoiceVirtual),
              (unsigned)sizeof(VoiceVirtualManager),
              (unsigned)(sizeof(smVoiceStorage) / sizeof(Voice)),
              (unsigned)(sizeof(smStreamStorage) / sizeof(Stream)));
    Stage2SndVM("Open-enter");

    smOpened = true;
    smVoices = (Voice*)smVoiceStorage;

    for (unsigned int uiOffset = 0;
         uiOffset + sizeof(Voice) <= sizeof(smVoiceStorage);
         uiOffset += sizeof(Voice))
    {
        void* const pMemory = (unsigned char*)smVoices + uiOffset;
        Voice* const pVoice = new (pMemory, false) Voice;

        if (uiOffset + sizeof(Voice) > sizeof(smVoiceStorage))
        {
            Stage2Log("SND voice OVERFLOW offset=%u size=%u storage=%u",
                      uiOffset, (unsigned)sizeof(Voice), (unsigned)sizeof(smVoiceStorage));
        }
        smVoiceVirtualManager.mVoiceList.AddLast(&pVoice->mNode);
        pVoice->mManager = &smVoiceVirtualManager;
        ++smVoiceVirtualManager.mNumManagedVoices;
    }

    Stage2SndVM("Open-after-voices");
    smStreams = (Stream*)smStreamStorage;
    Stage2Log("SND stream loop: sizeof(Stream)=%u start=%p end=%p mgr=%p timeElapsed=%p",
              (unsigned)sizeof(Stream), (void*)smStreamStorage,
              (void*)(smStreamStorage + sizeof(smStreamStorage)),
              (void*)&smVoiceVirtualManager, (void*)&smTimeElapsed);

    for (unsigned int uiOffset = 0;
         uiOffset + sizeof(Stream) <= sizeof(smStreamStorage);
         uiOffset += sizeof(Stream))
    {
        void* const pMemory = (unsigned char*)smStreams + uiOffset;
        Stage2Log("SND stream %u at %p ends %p", uiOffset / (unsigned)sizeof(Stream),
                  pMemory, (void*)((unsigned char*)pMemory + sizeof(Stream)));
        new (pMemory, false) Stream;
        Stage2SndVM("stream-after");
    }

    Stage2SndVM("Open-after-streams");
    Sound::Open();
    SoundStream::Init();
    Space::Open();
    SoundLayered::Open();

    smTimeElapsed = 0.0f;
    Stage2SndVM("Open-done");

    return true;
}

void EngineBase::Update(float fDeltaTime, bool b)
{
    if (fDeltaTime > 0.0f)
    {
        smTimeElapsed += fDeltaTime;
        if (b)
        {
            for (unsigned int i = 0; i < kMaxListeners; i++)
            {
                if (smListeners[i].Enabled())
                {
                    smListeners[i].Update();
                }
            }

            for (unsigned int i = 0; i < sizeof(smVoiceStorage) / sizeof(Voice); ++i)
            {
                smVoices[i].Update();
            }

            for (unsigned int i = 0; i < sizeof(smStreamStorage) / sizeof(Stream); ++i)
            {
                smStreams[i].Update(fDeltaTime);
            }

            StreamBase::Info::UpdateAll(fDeltaTime);
        }
        Bus::UpdateAll(fDeltaTime);
        SoundParameterized::UpdateAll(fDeltaTime);
        SoundLayered::UpdateAll(fDeltaTime);
        Sound::UpdateAll(fDeltaTime);
        SoundStream::UpdateAll();
        smVoiceVirtualManager.Update(fDeltaTime);
    }
}

}

namespace Snd
{

}

void __cdecl PblTraceP(const char* Format, ...);

namespace Snd
{

bool EngineBase::LoadConfiguration(PblFileChunk& chunk, char const* pcName, bool bLoadBanks,
                                   CallbackOverride const* pOverrides,
                                   unsigned int uiNumOverrides)
{
    PblFileChunk parent = chunk;

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();

        CallbackOverride const* pOverride = 0;
        if (pOverrides)
        {
            for (unsigned int i = 0; i < uiNumOverrides; ++i)
            {
                if (pOverrides[i].chunkID == child._iId)
                {
                    pOverride = &pOverrides[i];
                    break;
                }
            }
        }
        if (pOverride)
        {
            pOverride->callback(child, pcName, pOverride->callbackData);
            continue;
        }

        switch (child._iId)
        {
        case 0x5F646E73u:
            LoadConfiguration(child, 0, true, 0, 0);
            break;

        case 0x5E262256u:
        case 0x9A644D15u:
            if (bLoadBanks)
            {
                SampleBankBase::LoadBank(child, pcName, true, 0);
            }
            break;

        case 0x454D414Eu:
        case 0x5BB97F21u:
            break;

        case 0x41544144u:
        {
            const unsigned int uiType = child._pFile->Read32();

            pOverride = 0;
            if (pOverrides)
            {
                for (unsigned int i = 0; i < uiNumOverrides; ++i)
                {
                    if (pOverrides[i].chunkID == uiType)
                    {
                        pOverride = &pOverrides[i];
                        break;
                    }
                }
            }
            if (pOverride)
            {
                pOverride->callback(parent, pcName, pOverride->callbackData);
                chunk = parent;
                continue;
            }

            switch (uiType)
            {
            case 0x5FD56DF9u:
                Bus::Load(parent, true);
                break;
            case 0x3553E285u:
                Space::Load(parent, true);
                break;
            case 0x2E93EF4Cu:
            case 0x4CA38B31u:
                SoundStream::Properties::Load(parent, true);
                break;
            case 0x0E0D9594u:
            case 0xEE65C519u:
                Sound::Properties::Load(parent, true);
                break;
            case 0x12EBD555u:
                SoundParameterized::Properties::Load(parent, true);
                break;
            case 0xA54A2138u:
                SoundLayered::Properties::Load(parent, true);
                break;
            case 0xE657A914u:
                ParameterGraph::Load(parent, true);
                break;
            case 0xABD36816u:
                I3DL2ReverbPreset::Load(parent, true);
                break;
            default:
                return false;
            }
            chunk = parent;
            break;
        }

        default:
            PblTraceP("Snd::EngineBase::LoadConfiguration : Skipping chunk %c%c%c%c (0x%08x)\n",
                      child._iId & 0xFF, (child._iId >> 8) & 0xFF, (child._iId >> 16) & 0xFF,
                      child._iId >> 24, child._iId);
            break;
        }
    }

    return true;
}

void EngineBase::DestroyAll()
{
    SoundParameterized::Properties::DestroyAll();
    ParameterGraph::DestroyAll();
    SoundLayered::Properties::DestroyAll();
    Sound::Properties::DestroyAll();
    SoundStream::Properties::DestroyAll();
    Space::DestroyAll();
    I3DL2ReverbPreset::DestroyAll();
    SampleBankBase::DestroyAllBanks();

    for (unsigned int i = 0; i < sizeof(smStreamStorage) / sizeof(Stream); ++i)
    {
        smStreams[i].SourceBus::SetBus(&Bus::smRootBus);
    }

    Bus::smRootBus.DestroySubBuses();
}

void EngineBase::Close()
{
    DestroyAll();
    SoundLayered::Close();
    Space::Close();
    SoundStream::Init();
    Sound::Close();

    for (unsigned int i = 0; i < sizeof(smVoiceStorage) / sizeof(Voice); ++i)
    {
        if (smVoices[i].mNode.mNext)
        {
            smVoices[i].RemoveFromManager();
        }
        delete &smVoices[i];
    }
    smVoices = 0;

    for (unsigned int i = 0; i < sizeof(smStreamStorage) / sizeof(Stream); ++i)
    {
        delete &smStreams[i];
    }
    smStreams = 0;
    smOpened = false;
}

void __cdecl SoundLayered::Properties::DestroyAll()
{
    while (!smPropertyList.IsEmpty())
    {
        delete (Properties*)((char*)smPropertyList.mHead.mNext - offsetof(Properties, mNode));
    }
}

Stream* EngineBase::GetStream(unsigned int uiIndex)
{
    return &smStreams[uiIndex];
}

Stream::~Stream()
{
}

}

namespace Snd
{

Stream* EngineBase::GetFreeStream()
{
    for (unsigned int i = 0; i < 6; ++i)
    {
        if (!smStreams[i].IsOpen())
        {
            return &smStreams[i];
        }
    }
    return 0;
}
}

namespace Snd
{

float EngineBase::GetTimeElapsed()
{
    return smTimeElapsed;
}
}

extern "C" void Stage2Log(const char* fmt, ...);
extern "C" void Stage2SndVM(const char* tag)
{
    const unsigned int* m = (const unsigned int*)&Snd::EngineBase::smVoiceVirtualManager;
    Stage2Log("SNDVM %s base=%p act=%08x/%08x/%08x inact=%08x/%08x/%08x voice=%08x num=%u",
              tag, (const void*)m, m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7]);
}
