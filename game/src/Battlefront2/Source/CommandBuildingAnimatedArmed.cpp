#include "CommandBuildingAnimatedArmed.h"
#include "GameModel.h"
#include "NetGame.h"

CommandBuildingAnimatedArmedClass::CommandBuildingAnimatedArmedClass(unsigned int uHash)
    : EntityBuildingAnimatedArmedClass(uHash), CommandPostClass(uHash)
{
}

PblHash CommandBuildingAnimatedArmed::rttiHashCommandBuildingAnimatedArmed("CommandBuildingAnimatedArmed");

const char CommandBuildingAnimatedArmed::rttiNameCommandBuildingAnimatedArmed[] = "CommandBuildingAnimatedArmed";

PblHash CommandBuildingAnimatedArmedClass::rttiHashCommandBuildingAnimatedArmedClass("CommandBuildingAnimatedArmedClass");

const char CommandBuildingAnimatedArmedClass::rttiNameCommandBuildingAnimatedArmedClass[] = "CommandBuildingAnimatedArmedClass";

CommandBuildingAnimatedArmedClass::CommandBuildingAnimatedArmedClass(CommandBuildingAnimatedArmedClass* pBase,
                                                                     unsigned int uHash)
    : EntityBuildingAnimatedArmedClass(pBase, uHash), CommandPostClass(pBase, uHash)
{
}

CommandBuildingAnimatedArmedClass::~CommandBuildingAnimatedArmedClass()
{
}

void CommandBuildingAnimatedArmedClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    EntityBuildingAnimatedArmedClass::SetProperty(uProperty, pszValue);
    CommandPostClass::SetProperty(uProperty, pszValue, mModel ? mModel->GetRedModel(0) : 0, 0);
}

EntityClass* CommandBuildingAnimatedArmedClass::Derive(unsigned int uHash)
{
    return new CommandBuildingAnimatedArmedClass(this, uHash);
}

EntityType CommandBuildingAnimatedArmed::GetEntityType() const
{
    return ENT_POST;
}

CommandBuildingAnimatedArmed::CommandBuildingAnimatedArmed(CommandBuildingAnimatedArmedClass* pClass,
                                                           const EntityDesc& desc)
    : EntityBuildingAnimatedArmed(pClass, desc)
{
    mClass = pClass;
    mPost = CommandPost::BuildPost(this, pClass);
}

CommandBuildingAnimatedArmed::~CommandBuildingAnimatedArmed()
{
}

void CommandBuildingAnimatedArmed::Init()
{
    EntityBuildingAnimatedArmed::Init();
    if (mState == STATE_ALIVE)
    {
        mPost->Respawn();
    }
}

void CommandBuildingAnimatedArmed::Kill()
{
    EntityBuildingAnimatedArmed::Kill();
    mPost->Kill();
}

void CommandBuildingAnimatedArmed::Respawn()
{
    EntityBuildingAnimatedArmed::Respawn();
    mPost->Respawn();
}

void CommandBuildingAnimatedArmed::SetProperty(unsigned int uProperty, const char* pszValue)
{
    GameObject::SetProperty(uProperty, pszValue);
    mPost->SetProperty(uProperty, pszValue);
}

void CommandBuildingAnimatedArmed::SetTeam(int iTeam)
{
    int iOldTeam = mTeam;
    GameObject::SetTeam(iTeam);
    mPost->SetTeam(iOldTeam, iTeam);
}

Entity* CommandBuildingAnimatedArmedClass::Build(const EntityDesc& desc)
{
    CommandBuildingAnimatedArmed* pBuilding = new CommandBuildingAnimatedArmed(this, desc);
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
