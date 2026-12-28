#include <stdio.h>

#include "TriggerSoundRegion.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "SoundFL/source/sndenginebase.h"
#include "SoundFL/source/sndsoundstream.h"
#include "SoundFL/source/win/sndstream.h"

void TriggerSoundRegion::Group::DestroyAll()
{
    while (!sList.IsEmpty())
    {
        Group* const pGroup = (Group*)((char*)sList.mHead.mNext - offsetof(Group, mNode));
        delete pGroup;
    }
}

PblListSingle TriggerSoundRegion::sList;

unsigned int TriggerSoundRegion::Properties::GetID() const
{
    return mID;
}

const TriggerSoundRegion::Properties* TriggerSoundRegion::Properties::FindByID(unsigned int uID)
{
    PblListSingle::Node* pNode = sList.mHead.mNext;
    while (pNode != &sList.mHead)
    {
        const Properties* pProperties = reinterpret_cast<const Properties*>(reinterpret_cast<const char*>(pNode) - offsetof(Properties, mNode));
        if (uID == pProperties->GetID())
        {
            return pProperties;
        }
        pNode = pNode->mNext;
    }
    return 0;
}

MemoryPool TriggerSoundRegion::Group::sMemoryPool("TriggerSoundRegion::Group", sizeof(TriggerSoundRegion::Group));

MemoryPool TriggerSoundRegion::Properties::sMemoryPool("TriggerSoundRegion::Properties", sizeof(TriggerSoundRegion::Properties));

MemoryPool TriggerSoundRegion::sMemoryPool("TriggerSoundRegion", sizeof(TriggerSoundRegion));

TriggerSoundRegion::Group::Group()
    : mID(0), mReinforcementCount(0.0f), mEnabled(true)
{
    sList.AddLast(&mNode);
}

TriggerSoundRegion::Group::~Group()
{
}

void TriggerSoundRegion::Group::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk data = chunk.ReadNextChild();
        const unsigned int uHash = data._pFile->Read32();
        data._pFile->Read8();

        switch (uHash)
        {
        case 0x8d39bde6:
            mID = data._pFile->Read32();
            break;
        case 0x581a579b:
            mReinforcementCount = data._pFile->ReadFloat();
            break;
        case 0x1d083cc0:
            mSound[Team::side_Alliance].SetID(data._pFile->Read32(), false, false);
            break;
        case 0x2c5f5065:
            mSound[Team::side_Empire].SetID(data._pFile->Read32(), false, false);
            break;
        case 0xc7836fe1:
            mSound[Team::side_Republic].SetID(data._pFile->Read32(), false, false);
            break;
        case 0xf387c5d6:
            mSound[Team::side_CIS].SetID(data._pFile->Read32(), false, false);
            break;
        }
    }
}

unsigned int TriggerSoundRegion::Group::GetID() const
{
    return mID;
}

const GameSound* TriggerSoundRegion::Group::GetSound(Team::Side eSide) const
{
    return &mSound[eSide];
}

float TriggerSoundRegion::Group::GetReinforcementCount() const
{
    return mReinforcementCount;
}

TriggerSoundRegion::Group* TriggerSoundRegion::Group::FindByID(unsigned int uID)
{
    for (PblListSingle::Node* pNode = sList.mHead.mNext; pNode != &sList.mHead;
         pNode = pNode->mNext)
    {
        Group* pGroup = (Group*)((char*)pNode - offsetof(Group, mNode));
        if (uID == pGroup->GetID())
        {
            return pGroup;
        }
    }
    return 0;
}

TriggerSoundRegion::Properties::Properties()
    : mID(0)
{
    sList.AddLast(&mNode);
}

TriggerSoundRegion::Properties::~Properties()
{
}

const GameSound* TriggerSoundRegion::Properties::GetSound(Team::Side eSide, float fRatio) const
{
    for (PblListSingle::Itor it(mList); it.GetNode() != mList.GetTerminator(); ++it)
    {
        const Group* pGroup = (const Group*)((Snd::ObjectList::Node*)it.GetNode())->mObject;
        if (fRatio >= pGroup->GetReinforcementCount() && pGroup->IsEnabled())
        {
            return pGroup->GetSound(eSide);
        }
    }
    return 0;
}

void TriggerSoundRegion::Properties::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk data = chunk.ReadNextChild();
        const unsigned int uHash = data._pFile->Read32();
        data._pFile->Read8();

        switch (uHash)
        {
        case 0x8d39bde6:
            mID = data._pFile->Read32();
            break;
        case 0x5fb91e8c:
        {
            Group* const pGroup = Group::FindByID(data._pFile->Read32());
            if (!pGroup)
            {
                break;
            }
            bool bInserted = false;
            for (PblListSingle::Itor it(mList); it.GetNode() != mList.GetTerminator(); ++it)
            {
                const Group* pOther = (const Group*)((Snd::ObjectList::Node*)it.GetNode())->mObject;
                if (pOther->GetReinforcementCount() < pGroup->GetReinforcementCount())
                {
                    mList.AddBefore((Snd::ObjectList::Node*)it.GetNode(), pGroup);
                    bInserted = true;
                    break;
                }
            }
            if (!bInserted)
            {
                mList.Add(pGroup);
            }
            break;
        }
        }
    }
}

void TriggerSoundRegion::Properties::Load(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != CHUNK_ID('D', 'A', 'T', 'A'))
        {
            continue;
        }

        const unsigned int uHash = child._pFile->Read32();
        child._pFile->Read8();
        switch (uHash)
        {
        case 0x5fb91e8c:
        {
            Group* pGroup = new Group;
            child = chunk.ReadNextChild();
            pGroup->Read(child);
            break;
        }
        case 0x031afe7d:
        {
            Properties* pProperties = new Properties;
            child = chunk.ReadNextChild();
            pProperties->Read(child);
            break;
        }
        }
    }
}

void TriggerSoundRegion::Update(Team::Side eSide, float fRatio, const PblVector3* const pPos)
{
    for (PblListSingle::Node* pLink = sList.mHead.mNext; pLink != &sList.mHead;
         pLink = pLink->mNext)
    {
        const PblVector3 vPos = *pPos;
        TriggerSoundRegion* pRegion =
            (TriggerSoundRegion*)((char*)pLink - offsetof(TriggerSoundRegion, mNode));
        if (pRegion->IsPointInside(vPos))
        {
            const GameSound* pSound = pRegion->mProperties->GetSound(eSide, fRatio);
            if (pSound)
            {
                const PblVector3* pRegionPos = &pRegion->mMatrix.GetTranslation();
                bool bPlay = true;
                if (pSound->GetPropertiesType() == GameSound::type_soundStream)
                {
                    const Snd::SoundStream::Properties* pProps =
                        (const Snd::SoundStream::Properties*)pSound->GetProperties();
                    Snd::Stream* pStream = Snd::EngineBase::GetOpenStream(pProps->mStreamID);
                    if (!pStream || pStream->GetPlayState() == Snd::SourceTransport::playState_playing)
                    {
                        bPlay = false;
                    }
                }
                if (bPlay)
                {
                    pSound->Play(pRegionPos, 0, false, true);
                }
            }
        }
    }
}

TriggerSoundRegion::TriggerSoundRegion(RedRegionDesc& desc, const Properties* const pProperties)
    : RedRegion(desc), mProperties(const_cast<Properties*>(pProperties))
{
    sList.AddLast(&mNode);
}

TriggerSoundRegionFactory::TriggerSoundRegionFactory()
    : RedRegionFactory("soundtrigger")
{
}

void* TriggerSoundRegionFactory::CreateRegion(RedRegionDesc& desc, const char* pcName) const
{
    char acPropertiesName[512];
    char acFormat[512];

    acPropertiesName[0] = 0;
    strlcpy(acFormat, GetPrefix(), sizeof(acFormat));
    strlcat(acFormat, " %s", sizeof(acFormat));
    sscanf(pcName, acFormat, acPropertiesName);

    const TriggerSoundRegion::Properties* const pProperties =
        TriggerSoundRegion::Properties::FindByID(PblHash(acPropertiesName));
    if (!pProperties)
    {
        return 0;
    }
    return new TriggerSoundRegion(desc, pProperties);
}

void TriggerSoundRegion::Properties::DestroyAll()
{
    while (!sList.IsEmpty())
    {
        Properties* const pProperties =
            (Properties*)((char*)sList.mHead.mNext - offsetof(Properties, mNode));
        delete pProperties;
    }
}

void TriggerSoundRegion::DestroyAll()
{
    while (!sList.IsEmpty())
    {
        TriggerSoundRegion* const pRegion =
            (TriggerSoundRegion*)((char*)sList.mHead.mNext - offsetof(TriggerSoundRegion, mNode));
        delete pRegion;
    }
    Properties::DestroyAll();
    Group::DestroyAll();
}

PblListSingle TriggerSoundRegion::Group::sList;

PblListSingle TriggerSoundRegion::Properties::sList;
