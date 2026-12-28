#include "Music.h"

#include <float.h>

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblFile.h"
#include "SoundFL/source/win/sndstream.h"
#include "SoundFL/source/sndbus.h"
#include "SoundFL/source/sndenginebase.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"

MemoryPool Music::sMemoryPool("Music", sizeof(Music));

PblListDoubleSorted Music::sMusicInactive(true);

PblListDoubleSorted Music::sMusicActive(true);

unsigned int Music::sMusicPlaying;

float Music::sMinInactiveTime;

float Music::sInactiveTime;

bool Music::sIgnoreInactiveTime;

Music::Music()
    : mHashID(0),
      mFadeInTime(1.0f),
      mFadeOutTime(1.0f),
      mStream(0),
      mMinPlaybackTime(0.0f),
      mMaxPlaybackTime(FLT_MAX),
      mPlaybackTime(0.0f),
      mMinInactiveTime(0.0f),
      mInactiveTime(0.0f),
      mPlaybackPosition(0),
      mPriority(0.0f),
      mNode(),
      mPlayStateCurrent(playState_stopped),
      mPlayStateDesired(playState_stopped)
{
    sMusicInactive.Add(&mNode);
}

Music::~Music()
{
}

void Music::Play()
{
    if (!GetProperties(false))
    {
        return;
    }

    switch (mPlayStateCurrent)
    {
    case playState_starting:
    case playState_playing:
        mPlaybackPosition = 0;
        break;

    case playState_stopped:
        mNode.mNode.Remove();
        UpdatePriority(false);
        sMusicActive.Add(&mNode);
        break;
    }
}

void Music::Stop()
{
    if (mPlayStateCurrent == playState_stopped)
    {
        mNode.mNode.Remove();
        sMusicInactive.Add(&mNode);
    }
    mPlayStateDesired = playState_stopped;
}

void Music::Update(float fDeltaTime)
{
    switch (mPlayStateCurrent)
    {
    case playState_starting:
    case playState_playing:
        if (mStream)
        {
            mPlaybackPosition = mStream->GetPlaybackPosition();
            if (mPlaybackTime >= mMaxPlaybackTime)
            {
                Stop();
            }
            if (mStream->GetPlayState() == Snd::SourceTransport::playState_stopped)
            {
                mPlayStateDesired = playState_stopped;
                mPlayStateCurrent = playState_stopping;
            }
        }
        else
        {
            mPlayStateCurrent = playState_stopping;
            mPlayStateDesired = playState_stopped;
        }
    case playState_stopping:
        mPlaybackTime += fDeltaTime;
        break;

    case playState_stopped:
        mInactiveTime += fDeltaTime;
        UpdatePriority(true);
        break;
    }

    switch (mPlayStateDesired)
    {
    case playState_playing:
        switch (mPlayStateCurrent)
        {
        case playState_starting:
            if (!mStream || !mStream->GetBus()->IsActive())
            {
                mPlayStateCurrent = playState_playing;
            }
            break;

        case playState_stopped:
        case playState_paused:
            if (mInactiveTime >= mMinInactiveTime || sIgnoreInactiveTime)
            {
                const Snd::SoundStream::Properties* pProps = GetProperties(false);
                if (!mStream)
                {
                    mStream = Snd::EngineBase::GetOpenStream(pProps->mStreamID);
                }

                if (mStream)
                {
                    if (!mStream->GetLocked())
                    {
                        mStream->Lock(true);
                        pProps->SetupStream(mStream, 0);
                        mStream->SetPitch(pProps->SourceVariation::CalculatePitch(pProps->mPitch));
                        float fGain = pProps->SourceVariation::CalculateGain(pProps->mGain);
                        mStream->SetGain(fGain);
                        mStream->GetBus()->Fade(mFadeInTime, 1.0f, 0.0f);
                        mStream->Play(false);
                        mStream->SetPlaybackPosition(mPlaybackPosition);
                        ++sMusicPlaying;
                        mPlayStateCurrent = playState_starting;
                        mPlaybackTime = 0.0f;
                    }
                }
                else
                {
                    mPlayStateCurrent = playState_starting;
                }
            }
            break;
        }
        break;

    case playState_stopped:
        switch (mPlayStateCurrent)
        {
        case playState_starting:
        case playState_playing:
            if (mStream)
            {
                if (mPlaybackTime >= mMinPlaybackTime)
                {
                    mStream->GetBus()->Fade(mFadeOutTime, 0.0f, -1.0f);
                    mPlayStateCurrent = playState_stopping;
                }
            }
            else
            {
                mPlayStateCurrent = playState_stopping;
            }
            break;

        case playState_stopping:
            if (mStream)
            {
                if (mStream->GetBus()->IsActive())
                {
                    break;
                }
                mPlayStateCurrent = playState_stopped;
                mStream->Stop();
                if (mStream->GetLocked())
                {
                    mStream->Lock(false);
                }
                --sMusicPlaying;
                mStream = 0;
                mInactiveTime = 0.0f;
                mPlaybackPosition = 0;
                mNode.mNode.Remove();
                sMusicInactive.Add(&mNode);
                return;
            }
            --sMusicPlaying;
            mPlayStateCurrent = playState_stopped;
            mInactiveTime = 0.0f;
            mPlaybackPosition = 0;
            mNode.mNode.Remove();
            sMusicInactive.Add(&mNode);
            break;

        case playState_stopped:
            if (mStream)
            {
                if (mStream->GetLocked())
                {
                    mStream->Lock(false);
                }
                mStream = 0;
            }
            break;

        case playState_pausing:
        case playState_paused:
            mPlayStateCurrent = playState_stopping;
            break;
        }
        break;

    case playState_paused:
        switch (mPlayStateCurrent)
        {
        case playState_starting:
        case playState_playing:
            if (mPlaybackTime >= mMinPlaybackTime)
            {
                if (mStream)
                {
                    mStream->GetBus()->Fade(mFadeOutTime, 0.0f, -1.0f);
                }
                mPlayStateCurrent = playState_pausing;
            }
            break;

        case playState_pausing:
            if (mStream)
            {
                if (mStream->GetBus()->IsActive())
                {
                    break;
                }
                mPlayStateCurrent = playState_paused;
                mPlaybackPosition = mStream->GetPlaybackPosition();
                mStream->Stop();
                mStream->Lock(false);
                --sMusicPlaying;
            }
            else
            {
                mPlayStateCurrent = playState_paused;
            }
            break;

        case playState_stopping:
        case playState_stopped:
            mPlayStateDesired = playState_stopped;
            break;
        }
        break;
    }
}

void Music::UpdatePriority(bool bResort)
{
    float fSortValue;
    if (mInactiveTime >= mMinInactiveTime || sIgnoreInactiveTime)
    {
        fSortValue = mPriority + 0.0001f;
    }
    else
    {
        fSortValue = 0.0f;
    }

    if (mNode.mSortValue != fSortValue)
    {
        mNode.mSortValue = fSortValue;
        if (bResort)
        {
            sMusicActive.Sort();
        }
    }
}

void Music::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk data = chunk.ReadNextChild();
        const unsigned int uTag = data._pFile->Read32();
        data._pFile->Read8();

        switch (uTag)
        {
        case 0x8d39bde6:
            SetHashID(data._pFile->Read32());
            break;
        case 0x2e93ef4c:
            SetID(data._pFile->Read32(), false, false);
            break;
        case 0x5083ecd9:
            SetFadeInTime(data._pFile->ReadFloat());
            break;
        case 0x798dc484:
            SetFadeOutTime(data._pFile->ReadFloat());
            break;
        case 0x6813be83:
            SetMinPlaybackTime(data._pFile->ReadFloat());
            break;
        case 0x319a9661:
            SetMaxPlaybackTime(data._pFile->ReadFloat());
            break;
        case 0x35724887:
            SetMinInactiveTime(data._pFile->ReadFloat());
            break;
        case 0x94e4e309:
            SetPriority(data._pFile->ReadFloat());
            break;
        }
    }
}

void Music::IgnoreInactiveTime(bool bIgnore)
{
    sIgnoreInactiveTime = bIgnore;
}

void Music::UpdateAll(float fDeltaTime)
{
    int i = 0;
    PblListDoubleSorted::Itor itor(sMusicActive);
    for (;;)
    {
        PblListDoubleSorted::Node* pNode = itor.GetNode(&sMusicActive);
        if (pNode == sMusicActive.GetTerminator())
        {
            break;
        }
        ++itor;

        Music* pMusic = (Music*)((char*)pNode - offsetof(Music, mNode));
        if (i == 0)
        {
            if (!sMusicPlaying && (sInactiveTime >= sMinInactiveTime || sIgnoreInactiveTime)
                && pMusic->mPlayStateCurrent != playState_starting
                && pMusic->mPlayStateCurrent != playState_playing)
            {
                sInactiveTime = 0.0f;
                pMusic->mPlayStateDesired = playState_playing;
            }
        }
        else if (pMusic->mPlayStateCurrent != playState_stopping
                 && pMusic->mPlayStateCurrent != playState_stopped
                 && pMusic->mPlayStateCurrent != playState_pausing
                 && pMusic->mPlayStateCurrent != playState_paused)
        {
            pMusic->Stop();
        }
        pMusic->Update(fDeltaTime);
        ++i;
    }

    PblListDoubleSorted::Itor inactiveItor(sMusicInactive);
    for (;;)
    {
        PblListDoubleSorted::Node* pNode = inactiveItor.GetNode(&sMusicInactive);
        if (pNode == sMusicInactive.GetTerminator())
        {
            break;
        }
        ++inactiveItor;
        ((Music*)((char*)pNode - offsetof(Music, mNode)))->Update(fDeltaTime);
    }

    if (!sMusicPlaying)
    {
        sInactiveTime += fDeltaTime;
    }
}

void Music::StopAll()
{
    PblListDoubleSorted::Itor itor(sMusicActive);
    for (;;)
    {
        PblListDoubleSorted::Node* pNode = itor.GetNode(&sMusicActive);
        Music* pMusic = (Music*)pNode->GetObjectA(&sMusicActive, offsetof(Music, mNode));
        if (!pMusic)
        {
            break;
        }

        if (pMusic->mStream)
        {
            Snd::SourceTransport* pTransport = pMusic->mStream;
            pMusic->mStream->Snd::SourceBus::Stop(pTransport);
            pTransport->Stop();
        }

        ++itor;
        pMusic->mPlayStateCurrent = playState_stopped;
        pMusic->Stop();
    }

    sInactiveTime = 0.0f;
    sMinInactiveTime = 0.0f;
    sMusicPlaying = 0;
}

Music* Music::FindByID(const char* pcID)
{
    unsigned int uHashID = PblHash(pcID);
    Music* pMusic = FindByHashID(&sMusicActive, uHashID);
    if (!pMusic)
    {
        pMusic = FindByHashID(&sMusicInactive, uHashID);
    }
    return pMusic;
}

Music* Music::FindByHashID(PblListDoubleSorted* pList, unsigned int uHashID)
{
    PblListDoubleSorted::Itor itor(pList);
    for (;;)
    {
        PblListDoubleSorted::Node* pNode = itor.GetNode(pList);
        if (pNode == pList->GetTerminator())
        {
            break;
        }

        Music* pMusic = (Music*)((char*)pNode - offsetof(Music, mNode));
        if (pMusic->mHashID == uHashID)
        {
            return pMusic;
        }
        ++itor;
    }
    return 0;
}

void Music::DestroyAll(PblListDoubleSorted* pList)
{
    StopAll();
    while (pList->GetFirst() != pList->GetTerminator())
    {

        Music* const pMusic = (Music*)pList->GetFirst()->GetObjectA(pList, offsetof(Music, mNode));
        if (pMusic)
        {

            pMusic->~Music();
            sMemoryPool.Free(pMusic);
        }
    }
}

void Music::Load(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != CHUNK_ID('D', 'A', 'T', 'A'))
        {
            continue;
        }
        unsigned int uTag = child._pFile->Read32();
        child._pFile->Read8();
        if (uTag != 0x9F9C4FD4  )
        {
            continue;
        }
        if (!Music::sMemoryPool.GetCount())
        {
            Music::sMemoryPool.Setup(0x20, Music::sMemoryPool.GetSize(), Music::sMemoryPool.GetGrow());
        }
        Music* pMusic = new Music;
        child = chunk.ReadNextChild();
        pMusic->Read(child);
    }
    Music::sMusicInactive.Sort();
}

inline void* Music::operator new(unsigned int uSize)
{
    return sMemoryPool.Allocate(uSize);
}
