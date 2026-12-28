#include "EntitySoundStream.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "GameLoop.h"
#include "GameState.h"

PblHash EntitySoundStreamClass::rttiHashEntitySoundStreamClass("EntitySoundStreamClass");

const char EntitySoundStreamClass::rttiNameEntitySoundStreamClass[] = "EntitySoundStreamClass";

EntitySoundStreamClass::EntitySoundStreamClass(unsigned int uHash)
    : EntitySoundClass(uHash)
{
    if (mNetIndex != -1)
    {
        --sCounter;
        mNetIndex = -1;
    }
}

EntitySoundStreamClass::EntitySoundStreamClass(EntitySoundStreamClass* pBase,
                                               unsigned int uHash)
    : EntitySoundClass(pBase, uHash)
{
    if (mNetIndex != -1)
    {
        --sCounter;
        mNetIndex = -1;
    }
}

EntitySoundStreamClass::~EntitySoundStreamClass()
{
}

EntityClass* EntitySoundStreamClass::Derive(unsigned int uHash)
{
    return new EntitySoundStreamClass(this, uHash);
}

Entity* EntitySoundStreamClass::Build(const EntityDesc& desc)
{
    return new EntitySoundStream(this, desc);
}

PblHash EntitySoundStream::rttiHashEntitySoundStream("EntitySoundStream");

const char EntitySoundStream::rttiNameEntitySoundStream[] = "EntitySoundStream";

MemoryPool EntitySoundStream::sMemoryPool("EntitySoundStream", sizeof(EntitySoundStream));

EntitySoundStream::EntitySoundStream(EntitySoundStreamClass* pClass, const EntityDesc& desc)
    : EntitySound(pClass, desc)
{
    ActivateThread(0, PER_FRAME);
}

EntitySoundStream::~EntitySoundStream()
{
    DeactivateThread();
}

void EntitySoundStream::Play()
{
    if (GameState::GetState() != 0x11E1FC01   && GameLoop::IsGameOver())
    {
        return;
    }
    if (!mSoundId)
    {
        return;
    }
    const Snd::SoundStream::Properties* pProps =
        Snd::SoundStream::Properties::FindByHashID(mSoundId);
    if (!pProps)
    {
        return;
    }

    mSoundStream.SetProperties(pProps);
    mSoundStream.Set3DMode(true);
    mSoundStream.SetPosition(&mPosition);
    if (mFlags & 1)
    {
        mSoundStream.SetMinDistance(mMinDistance);
    }
    if (mFlags & 4)
    {
        mSoundStream.SetMuteDistance(mMuteDistance);
    }
    if (mFlags & 2)
    {
        mSoundStream.SetMaxDistance(mMaxDistance);
    }
    mSoundStream.Play(true);
}

bool EntitySoundStream::Update(float fDeltaTime)
{
    if (mSoundStream.GetPlayState() == Snd::SourceTransport::playState_stopped &&
        mSoundStream.GetProperties())
    {
        mSoundStream.Play(true);
    }
    return true;
}
