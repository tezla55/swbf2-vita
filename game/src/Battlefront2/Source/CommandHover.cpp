#include "CommandHover.h"
#include "CollisionManager.h"
#include "NetGame.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "GameModel.h"

MemoryPool CommandHover::sMemoryPool("CommandHover", sizeof(CommandHover));

PblHash CommandHover::rttiHashCommandHover("CommandHover");

const char CommandHover::rttiNameCommandHover[] = "CommandHover";

EntityType CommandHover::GetEntityType() const
{
    return ENT_POST_HOVER;
}

CommandHover::CommandHover(CommandHoverClass* pClass, const EntityDesc& desc)
    : EntityHover(pClass, desc)
{
    mClass = pClass;
    mPost = CommandPost::BuildPost(this, pClass);
}

CommandHover::~CommandHover()
{
    if (mPost)
    {
        mPost->Kill();
    }
}

void CommandHover::Init()
{
    EntityHover::Init();
    mPost->Respawn();
}

void CommandHover::Kill()
{
    EntityHover::Kill();
    mPost->Kill();
}

void CommandHover::Respawn()
{
    mPost->Respawn();
    GameObject::Respawn();
}

void CommandHover::SetProperty(unsigned int uProperty, const char* pszValue)
{
    GameObject::SetProperty(uProperty, pszValue);
    mPost->SetProperty(uProperty, pszValue);
}

void CommandHover::SetTeam(int iTeam)
{
    int iOldTeam = mTeam;
    GameObject::SetTeam(iTeam);
    mPost->SetTeam(iOldTeam, iTeam);
}

CommandHoverClass::CommandHoverClass(unsigned int uHash)
    : EntityHoverClass(uHash), CommandPostClass(uHash)
{
    mIsNeutralWhenEmpty = false;
}

PblHash CommandHoverClass::rttiHashCommandHoverClass("CommandHoverClass");

const char CommandHoverClass::rttiNameCommandHoverClass[] = "CommandHoverClass";

CommandHoverClass::CommandHoverClass(CommandHoverClass* pBase, unsigned int uHash)
    : EntityHoverClass(pBase, uHash), CommandPostClass(pBase, uHash)
{
}

CommandHoverClass::~CommandHoverClass()
{
}

void CommandHoverClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    EntityHoverClass::SetProperty(uProperty, pszValue);
    CommandPostClass::SetProperty(uProperty, pszValue, mModel ? mModel->_mLod[0] : 0, 0);
}

EntityClass* CommandHoverClass::Derive(unsigned int uHash)
{
    return new CommandHoverClass(this, uHash);
}

unsigned int CommandHoverClass::GetRtti()
{
    return CommandHoverClass::rttiHashCommandHoverClass;
}

Entity* CommandHoverClass::Build(const EntityDesc& desc)
{
    if (CommandHover::sMemoryPool.IsFull())
    {
        return 0;
    }

    CommandHover* pHover = new CommandHover(this, desc);
    if (pHover)
    {
        NetGame::Created(pHover);
        pHover->AddRigidToCollisionManager();
        pHover->ActivatePhysics();
        if (!NetGame::IsEnabled() || !NetGame::IsClient())
        {
            pHover->BuildEffects();
        }
    }
    return pHover;
}
