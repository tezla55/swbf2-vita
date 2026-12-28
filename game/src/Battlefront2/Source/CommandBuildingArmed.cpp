#include "CommandBuildingArmed.h"
#include "GameModel.h"
#include "NetGame.h"

PblHash CommandBuildingArmed::rttiHashCommandBuildingArmed("CommandBuildingArmed");

const char CommandBuildingArmed::rttiNameCommandBuildingArmed[] = "CommandBuildingArmed";

EntityType CommandBuildingArmed::GetEntityType() const
{
    return ENT_POST;
}

CommandBuildingArmed::CommandBuildingArmed(CommandBuildingArmedClass* pClass, const EntityDesc& desc)
    : EntityBuildingArmed(pClass, desc)
{
    mClass = pClass;
    mPost = CommandPost::BuildPost(this, pClass);
}

CommandBuildingArmed::~CommandBuildingArmed()
{
}

void CommandBuildingArmed::Init()
{
    EntityBuildingArmed::Init();
    if (mState == STATE_ALIVE)
    {
        mPost->Respawn();
    }
}

void CommandBuildingArmed::Kill()
{
    EntityBuildingArmed::Kill();
    mPost->Kill();
}

void CommandBuildingArmed::Respawn()
{
    EntityBuildingArmed::Respawn();
    mPost->Respawn();
}

void CommandBuildingArmed::SetProperty(unsigned int uProperty, const char* pszValue)
{
    EntityBuildingArmed::SetProperty(uProperty, pszValue);
    mPost->SetProperty(uProperty, pszValue);
}

void CommandBuildingArmed::SetTeam(int iTeam)
{
    int iOldTeam = mTeam;
    GameObject::SetTeam(iTeam);
    mPost->SetTeam(iOldTeam, iTeam);
}

CommandBuildingArmedClass::CommandBuildingArmedClass(unsigned int uHash)
    : EntityBuildingArmedClass(uHash), CommandPostClass(uHash)
{
}

CommandBuildingArmedClass::CommandBuildingArmedClass(CommandBuildingArmedClass* pBase, unsigned int uHash)
    : EntityBuildingArmedClass(pBase, uHash), CommandPostClass(pBase, uHash)
{
}

CommandBuildingArmedClass::~CommandBuildingArmedClass()
{
}

PblHash CommandBuildingArmedClass::rttiHashCommandBuildingArmedClass("CommandBuildingArmedClass");

const char CommandBuildingArmedClass::rttiNameCommandBuildingArmedClass[] = "CommandBuildingArmedClass";

void CommandBuildingArmedClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    EntityBuildingArmedClass::SetProperty(uProperty, pszValue);
    CommandPostClass::SetProperty(uProperty, pszValue, mModel ? mModel->_mLod[0] : 0, 0);
}

EntityClass* CommandBuildingArmedClass::Derive(unsigned int uHash)
{
    return new CommandBuildingArmedClass(this, uHash);
}

Entity* CommandBuildingArmedClass::Build(const EntityDesc& desc)
{
    CommandBuildingArmed* pBuilding = new CommandBuildingArmed(this, desc);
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
