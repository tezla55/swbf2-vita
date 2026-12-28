#include <float.h>

#include "CommandWalker.h"
#include "CollisionManager.h"
#include "GameModel.h"
#include "NetGame.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"

MemoryPool CommandWalker::sMemoryPool("CommandWalker", sizeof(CommandWalker));

PblHash CommandWalker::rttiHashCommandWalker("CommandWalker");

PblHash CommandWalkerClass::rttiHashCommandWalkerClass("CommandWalkerClass");

const char CommandWalkerClass::rttiNameCommandWalkerClass[] = "CommandWalkerClass";

CommandWalkerClass::CommandWalkerClass(unsigned int uHash)
    : EntityWalkerClass(uHash), CommandPostClass(uHash)
{
    mIsNeutralWhenEmpty = false;
    mTimeRequiredToEject = FLT_MAX;
    mEjectResist = 10.0f;
}

CommandWalkerClass::CommandWalkerClass(CommandWalkerClass* pBase, unsigned int uHash)
    : EntityWalkerClass(pBase, uHash), CommandPostClass(pBase, uHash)
{
}

CommandWalkerClass::~CommandWalkerClass()
{
}

void CommandWalkerClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    EntityWalkerClass::SetProperty(uProperty, pszValue);
    CommandPostClass::SetProperty(uProperty, pszValue, mModel ? mModel->_mLod[0] : 0, 0);
}

EntityClass* CommandWalkerClass::Derive(unsigned int uHash)
{
    return new CommandWalkerClass(this, uHash);
}

Entity* CommandWalkerClass::Build(const EntityDesc& desc)
{
    if (CommandWalker::sMemoryPool.IsFull())
    {
        return 0;
    }

    CommandWalker* pWalker = new CommandWalker(this, desc);
    if (pWalker)
    {
        NetGame::Created(pWalker);
        pWalker->AddRigidToCollisionManager();
        pWalker->ActivatePhysics();
        if (!NetGame::IsEnabled() || !NetGame::IsClient())
        {
            pWalker->BuildEffects();
        }
    }
    return pWalker;
}

EntityType CommandWalker::GetEntityType() const
{
    return ENT_POST_WALKER;
}

CommandWalker::CommandWalker(CommandWalkerClass* pClass, const EntityDesc& desc)
    : EntityWalker(pClass, desc)
{
    mPost = CommandPost::BuildPost(this, pClass);
}

CommandWalker::~CommandWalker()
{
    if (mPost)
    {
        mPost->Kill();
    }
}

void CommandWalker::Init()
{
    EntityWalker::Init();
    mPost->Respawn();
}

void CommandWalker::Kill()
{
    EntityWalker::Kill();
    mPost->Kill();
    mPost = 0;
}

void CommandWalker::SetTeam(int iTeam)
{
    int iOldTeam = GetTeam();
    EntityWalker::SetTeam(iTeam);
    mPost->SetTeam(iOldTeam, iTeam);
}

void CommandWalker::Respawn()
{
    mPost->Respawn();
    GameObject::Respawn();
}

void CommandWalker::SetProperty(unsigned int uProperty, const char* pszValue)
{
    GameObject::SetProperty(uProperty, pszValue);
    mPost->SetProperty(uProperty, pszValue);
}

unsigned int CommandWalkerClass::GetRtti()
{
    return CommandWalkerClass::rttiHashCommandWalkerClass;
}
