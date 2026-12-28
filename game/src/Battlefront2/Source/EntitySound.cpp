#include <stdio.h>
#include <string.h>

#include "EntitySound.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "SoundFL/source/sndspace.h"

class SoundSpaceRegion : public Snd::Space::Region
{
public:

    SoundSpaceRegion(const RedRegion& rRegion) : Region(rRegion) {}

    static void* operator new(unsigned int uSize) { return sMemoryPool.Allocate(uSize); }

    ~SoundSpaceRegion() {}

    static void operator delete(void* p) { sMemoryPool.Free(p); }

    static void DestroyAll();

    static MemoryPool sMemoryPool;
};

PblHash EntitySound::rttiHashEntitySound("EntitySound");

const char EntitySound::rttiNameEntitySound[] = "EntitySound";

PblHash EntitySoundClass::rttiHashEntitySoundClass("EntitySoundClass");

const char EntitySoundClass::rttiNameEntitySoundClass[] = "EntitySoundClass";

MemoryPool SoundSpaceRegion::sMemoryPool("SoundSpaceRegion", sizeof(SoundSpaceRegion));

PblListSingle EntitySound::sEntitySoundList;

EntitySound::EntitySound(EntitySoundClass* pClass, const EntityDesc& desc)
{
    mSoundId = pClass->mSoundId;
    if (pClass->mFlags & 1)
    {
        mMinDistance = pClass->mMinDistance;
        mFlags |= 1;
    }
    if (pClass->mFlags & 4)
    {
        mMuteDistance = pClass->mMuteDistance;
        mFlags |= 4;
    }
    if (pClass->mFlags & 2)
    {
        mMaxDistance = pClass->mMaxDistance;
        mFlags |= 2;
    }
    mPosition = desc.mMatrix.GetTranslation();
    sEntitySoundList.AddLast(&mNode);
}

EntitySound::~EntitySound()
{
}

void EntitySound::SetProperty(unsigned int uProperty, const char* pcValue)
{
    float fValue;
    switch (uProperty)
    {
    case 0x0E0D9594:
    case 0x2E93EF4C:
        mSoundId = PblHash(pcValue);
        break;
    case 0xB835CF50:
        sscanf(pcValue, "%f", &fValue);
        SetMinDistance(fValue);
        break;
    case 0xE6915CF6:
        sscanf(pcValue, "%f", &fValue);
        SetMuteDistance(fValue);
        SetMaxDistance(fValue);
        break;
    }
}

void EntitySound::PlayAll()
{
    for (PblListSingle::Node* pNode = sEntitySoundList.mHead.mNext;
         pNode != &sEntitySoundList.mHead; pNode = pNode->mNext)
    {
        ((EntitySound*)((char*)pNode - offsetof(EntitySound, mNode)))->Play();
    }
}

void EntitySound::DestroyAll()
{
    while (sEntitySoundList.mHead.mNext != &sEntitySoundList.mHead)
    {
        delete (EntitySound*)((char*)sEntitySoundList.mHead.mNext - offsetof(EntitySound, mNode));
    }
}

EntitySoundClass::EntitySoundClass(unsigned int uHash)
    : EntityClass(uHash)
{
    mSoundId = 0;
}

EntitySoundClass::EntitySoundClass(EntitySoundClass* pBase, unsigned int uHash)
    : EntityClass(uHash)
{
    mSoundId = pBase->mSoundId;
}

EntitySoundClass::~EntitySoundClass()
{
}

void EntitySoundClass::SetProperty(unsigned int uProperty, const char* pcValue)
{
    float fValue;
    switch (uProperty)
    {
    case 0x0E0D9594:
    case 0x2E93EF4C:
        mSoundId = PblHash(pcValue);
        break;
    case 0xB835CF50:
        sscanf(pcValue, "%f", &fValue);
        SetMinDistance(fValue);
        break;
    case 0xE6915CF6:
        sscanf(pcValue, "%f", &fValue);
        SetMuteDistance(fValue);
        SetMaxDistance(fValue);
        break;
    default:
        EntityClass::SetProperty(uProperty, pcValue);
        break;
    }
}

EntitySound* EntitySoundClass::CreateSoundFromRegion(RedRegionDesc& desc, const char* pcName,
                                                     const char* pcPrefix, EntitySoundClass& soundClass)
{
    EntityDesc entityDesc;
    float fScale = 0.0f;
    char acSoundName[512];
    char acFormat[512];

    acSoundName[0] = 0;
    entityDesc.mMatrix = desc.mMatrix;
    entityDesc.mNameId = PblHash(pcName);
    entityDesc.mPlayerId = 0;

    strncpy(acFormat, pcPrefix, sizeof(acFormat) - 1);
    acFormat[sizeof(acFormat) - 1] = 0;
    strcat(acFormat, " %s %f");
    sscanf(pcName, acFormat, acSoundName, &fScale);

    EntitySound* pSound = (EntitySound*)soundClass.Build(entityDesc);
    if (pSound)
    {
        pSound->SetSoundId(PblHash(acSoundName));
        if (fScale > 0.0f)
        {
            pSound->SetMinDistance(desc.mSize.w / fScale);
        }
        pSound->mMuteDistance = desc.mSize.w;
        pSound->mFlags |= 4;
        pSound->mMaxDistance = desc.mSize.w;
        pSound->mFlags |= 2;
    }
    return pSound;
}

unsigned int Snd::Space::GetCount()
{
    unsigned int uCount = 0;
    for (PblListSingle::Itor it(smSpaceList); it.GetNode() != smSpaceList.GetTerminator(); ++it)
    {
        ++uCount;
    }
    return uCount;
}

unsigned int Snd::Space::GetRegionCount() const
{
    unsigned int uCount = 0;
    for (PblListSingle::Itor it(mList); it.GetNode() != mList.GetTerminator(); ++it)
    {
        ++uCount;
    }
    return uCount;
}

Snd::Space* Snd::Space::FindByIndex(unsigned int uIndex)
{
    PblListSingle::Node* pNode = 0;
    if (!smSpaceList.IsEmpty())
    {
        pNode = smSpaceList.mHead.mNext;
        for (; uIndex; --uIndex)
        {
            pNode = pNode->mNext;
        }
    }
    if (pNode == &smSpaceList.mHead)
    {
        return 0;
    }
    return reinterpret_cast<Space*>(reinterpret_cast<char*>(pNode) - offsetof(Space, mNode));
}

void SoundSpaceRegion::DestroyAll()
{
    unsigned int uCount = 0;
    for (PblListSingle::Itor it(Snd::Space::smSpaceList); it.GetNode() != Snd::Space::smSpaceList.GetTerminator(); ++it)
    {
        ++uCount;
    }
    for (unsigned int i = 0; i < uCount; ++i)
    {
        PblListSingle::Node* pNode = Snd::Space::smSpaceList.mHead.mNext;
        if (Snd::Space::smSpaceList.IsEmpty())
        {
            pNode = 0;
        }
        else
        {
            for (unsigned int uStep = 0; uStep < i; ++uStep)
            {
                pNode = pNode->mNext;
            }
        }
        Snd::Space* pSpace = pNode == &Snd::Space::smSpaceList.mHead
            ? 0
            : reinterpret_cast<Snd::Space*>(reinterpret_cast<char*>(pNode) - offsetof(Snd::Space, mNode));
        while (pSpace->GetRegionCount())
        {
            SoundSpaceRegion* pRegion =
                (SoundSpaceRegion*)pSpace->FindRegionByIndex(0);
            delete pRegion;
        }
    }
}

void* SoundSpaceRegionFactory::CreateRegion(RedRegionDesc& desc, const char* pcName) const
{
    char acFormat[512];
    char acSpaceName[512];

    strncpy(acFormat, GetPrefix(), sizeof(acFormat) - 1);
    acFormat[sizeof(acFormat) - 1] = 0;
    strcat(acFormat, " %s");
    sscanf(pcName, acFormat, acSpaceName);

    Snd::Space* const pSpace = Snd::Space::Find(PblHash(acSpaceName));
    if (pSpace)
    {
        RedRegion region(desc);
        SoundSpaceRegion* const pRegion = new SoundSpaceRegion(region);
        if (pRegion)
        {
            pSpace->mList.AddLast(&pRegion->mSpaceNode);
            return pRegion;
        }
    }
    return 0;
}
