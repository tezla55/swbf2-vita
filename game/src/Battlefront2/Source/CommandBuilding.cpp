#include "CommandBuilding.h"

#include "GameModel.h"
#include "NetGame.h"

CommandBuildingClass::CommandBuildingClass(unsigned int uHash)
    : EntityBuildingAnimatedClass(uHash), CommandPostClass(uHash)
{
}

CommandBuildingClass::CommandBuildingClass(CommandBuildingClass* pBase, unsigned int uHash)
    : EntityBuildingAnimatedClass(pBase, uHash), CommandPostClass(pBase, uHash)
{
}

CommandBuildingClass::~CommandBuildingClass()
{
}

PblHash CommandBuildingClass::rttiHashCommandBuildingClass("CommandBuildingClass");

const char CommandBuildingClass::rttiNameCommandBuildingClass[] = "CommandBuildingClass";

PblHash CommandBuilding::rttiHashCommandBuilding("CommandBuilding");

const char CommandBuilding::rttiNameCommandBuilding[] = "CommandBuilding";

CommandBuilding::~CommandBuilding()
{
    NetGame::Destroyed(this);
}

void CommandBuilding::Respawn()
{
    EntityBuilding::Respawn();
    if (!mPost->IsThreadActive())
    {
        if (!NetGame::IsEnabled() || !NetGame::IsClient())
        {
            NetGame::CreateEvent_ChangeTeam(mPost, (unsigned __int64)-1);
        }
        mPost->Respawn();
    }
}

CommandBuilding::CommandBuilding(CommandBuildingClass* pClass, const EntityDesc& desc)
    : EntityBuildingAnimated(pClass, desc)
{
    mClass = pClass;
    mPost = CommandPost::BuildPost(this, pClass);
    NetGame::Created(this);
}

void CommandBuilding::Init()
{
    EntityBuildingAnimated::Init();
    if (mState == STATE_ALIVE)
    {
        mPost->Respawn();
    }
}

void CommandBuilding::Kill()
{
    EntityBuildingAnimated::Kill();
    if (mPost->IsThreadActive())
    {
        if (!NetGame::IsEnabled() || !NetGame::IsClient())
        {
            NetGame::CreateEvent_ChangeTeam(mPost, (unsigned __int64)-1);
        }
        mPost->Kill();
    }
}

void CommandBuilding::SetProperty(unsigned int uProperty, const char* pszValue)
{
    GameObject::SetProperty(uProperty, pszValue);
    mPost->SetProperty(uProperty, pszValue);
}

void CommandBuilding::SetTeam(int iTeam)
{
    int iOldTeam = mTeam;
    GameObject::SetTeam(iTeam);
    mPerceivedTeam = iTeam;
    mPost->SetTeam(iOldTeam, iTeam);
}

EntityType CommandBuilding::GetEntityType() const
{
    return ENT_POST;
}

void CommandBuildingClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    EntityBuildingAnimatedClass::SetProperty(uProperty, pszValue);
    CommandPostClass::SetProperty(uProperty, pszValue, mModel ? mModel->_mLod[0] : 0, 0);
}

EntityClass* CommandBuildingClass::Derive(unsigned int uHash)
{
    return new CommandBuildingClass(this, uHash);
}

Entity* CommandBuildingClass::Build(const EntityDesc& desc)
{
    CommandBuilding* pBuilding = new CommandBuilding(this, desc);
    if (pBuilding)
    {
        pBuilding->AddStaticToCollisionManager();
        pBuilding->ActivatePhysics();
        if (!NetGame::IsEnabled() || !NetGame::IsClient())
        {
            pBuilding->BuildEffects();
        }
    }
    return pBuilding;
}
