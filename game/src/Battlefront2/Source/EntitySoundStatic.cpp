#include "EntitySoundStatic.h"
#include "SoundFL/source/sndvoicevirtual.h"

PblHash EntitySoundStaticClass::rttiHashEntitySoundStaticClass("EntitySoundStaticClass");

const char EntitySoundStaticClass::rttiNameEntitySoundStaticClass[] = "EntitySoundStaticClass";

EntitySoundStaticClass::EntitySoundStaticClass(unsigned int uHash)
    : EntitySoundClass(uHash)
{
    if (mNetIndex != -1)
    {
        --sCounter;
        mNetIndex = -1;
    }
}

EntitySoundStaticClass::EntitySoundStaticClass(EntitySoundStaticClass* pBase,
                                               unsigned int uHash)
    : EntitySoundClass(pBase, uHash)
{
    if (mNetIndex != -1)
    {
        --sCounter;
        mNetIndex = -1;
    }
}

EntitySoundStaticClass::~EntitySoundStaticClass()
{
}

EntityClass* EntitySoundStaticClass::Derive(unsigned int uHash)
{
    return new EntitySoundStaticClass(this, uHash);
}

Entity* EntitySoundStaticClass::Build(const EntityDesc& desc)
{
    return new EntitySoundStatic(this, desc);
}

MemoryPool EntitySoundStatic::sMemoryPool("EntitySoundStatic", sizeof(EntitySoundStatic));

PblHash EntitySoundStatic::rttiHashEntitySoundStatic("EntitySoundStatic");

const char EntitySoundStatic::rttiNameEntitySoundStatic[] = "EntitySoundStatic";

inline void* EntitySoundStatic::operator new(unsigned int uSize)
{
    return sMemoryPool.Allocate(uSize);
}

EntitySoundStatic::EntitySoundStatic(EntitySoundStaticClass* pClass, const EntityDesc& desc)
    : EntitySound(pClass, desc)
{
    ActivateThread(0, PER_FRAME);
}

EntitySoundStatic::~EntitySoundStatic()
{
    DeactivateThread();
}

void EntitySoundStatic::Play()
{
    if (mSoundId)
    {
        mSoundProperties.SetID(mSoundId, false, false);
        mSound.Play(&mSoundProperties, &mPosition, 0, true);
    }
}

bool EntitySoundStatic::Update(float fDeltaTime)
{
    mSound.Update(&mSoundProperties, &mPosition, 0);
    Snd::VoiceVirtual* pVoice = mSound.GetVoiceVirtual();
    if (pVoice)
    {
        if (mFlags & 1)
        {
            pVoice->SetMinDistance(mMinDistance);
        }
        if (mFlags & 4)
        {
            pVoice->SetMuteDistance(mMuteDistance);
        }
        if (mFlags & 2)
        {
            pVoice->SetMaxDistance(mMaxDistance);
        }
    }
    if (!(mSound.mFlags & GameSoundControllable::flags_playing))
    {
        mSound.Play(&mSoundProperties, &mPosition, 0, true);
    }
    return mSoundProperties.GetProperties() != 0;
}
