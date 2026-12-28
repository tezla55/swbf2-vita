#include "CommandFlyer.h"
#include "CollisionManager.h"
#include "GameModel.h"
#include "NetGame.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"

MemoryPool CommandFlyer::sMemoryPool("CommandFlyer", sizeof(CommandFlyer));

PblHash CommandFlyer::rttiHashCommandFlyer("CommandFlyer");
const char CommandFlyer::rttiNameCommandFlyer[] = "CommandFlyer";

CommandFlyerClass::CommandFlyerClass(unsigned int uHash)
    : EntityFlyerClass(uHash), CommandPostClass(uHash)
{
    mIsNeutralWhenEmpty = false;
}

PblHash CommandFlyerClass::rttiHashCommandFlyerClass("CommandFlyerClass");

const char CommandFlyerClass::rttiNameCommandFlyerClass[] = "CommandFlyerClass";

unsigned int CommandFlyerClass::GetRtti()
{
    return CommandFlyerClass::rttiHashCommandFlyerClass;
}

CommandFlyerClass::CommandFlyerClass(CommandFlyerClass* pBase, unsigned int uHash)
    : EntityFlyerClass(pBase, uHash), CommandPostClass(pBase, uHash)
{
}

void CommandFlyerClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    EntityFlyerClass::SetProperty(uProperty, pszValue);
    CommandPostClass::SetProperty(uProperty, pszValue, mModel ? mModel->_mLod[0] : 0, 0);
}

EntityClass* CommandFlyerClass::Derive(unsigned int uHash)
{
    return new CommandFlyerClass(this, uHash);
}

Entity* CommandFlyerClass::Build(const EntityDesc& desc)
{
    if (!mFlyingCollisionInited)
    {
        mFlyingCollisionModel = mCollisionModel;
        CollisionMask mask = mCollisionModel.GetCollisionMask(COLL_ORDNANCE);
        CollisionMask special = mCollisionModel.GetCollisionMask(COLL_SPECIAL);
        for (int i = 0; i < 64; ++i)
        {
            if (special.IsSet(i))
            {
                mask.SetId(i);
            }
        }
        mFlyingCollisionModel.SetCollisionMask(COLL_ORDNANCE, mask);
        mFlyingCollisionInited = true;
    }

    if (CommandFlyer::sMemoryPool.IsFull())
    {
        return 0;
    }

    CommandFlyer* pFlyer = new CommandFlyer(this, desc);
    if (pFlyer)
    {
        pFlyer->AddSoftToCollisionManager();
        pFlyer->ActivatePhysics();
        pFlyer->BuildEffects();
    }
    return pFlyer;
}

EntityType CommandFlyer::GetEntityType() const
{
    return ENT_POST_FLYER;
}

CommandFlyer::CommandFlyer(CommandFlyerClass* pClass, const EntityDesc& desc)
    : EntityFlyer(pClass, desc)
{
    mClass = pClass;
    mbHasTakenOffBefore = false;
    mPost = CommandPost::BuildPost(this, pClass);
    mPost->mIsAISpawnPoint = true;
}

CommandFlyer::~CommandFlyer()
{
    if (mPost)
    {
        mPost->Kill();
    }
}

void CommandFlyer::Init()
{
    EntityFlyer::Init();
    mPost->Respawn();
}

void CommandFlyer::Kill()
{
    EntityFlyer::Kill();
    mPost->Kill();
}

void CommandFlyer::Respawn()
{
    mPost->Respawn();
    GameObject::Respawn();
}

void CommandFlyer::SetProperty(unsigned int uProperty, const char* pszValue)
{
    GameObject::SetProperty(uProperty, pszValue);
    mPost->SetProperty(uProperty, pszValue);
}

bool CommandFlyer::Update(float fDeltaTime)
{
    if (IsLanded())
    {
        if (!mPost->mbIsEnabled)
        {
            EnablePost(true);
        }
    }
    else if (mPost->mbIsEnabled)
    {
        EnablePost(false);
    }
    return EntityFlyer::Update(fDeltaTime);
}

void CommandFlyer::SetTeam(int iTeam)
{
    int iOldTeam = mTeam;
    GameObject::SetTeam(iTeam);
    mPost->SetTeam(iOldTeam, iTeam);
}

void CommandFlyer::EnablePost(bool bEnable)
{
    mPost->mbIsEnabled = bEnable;
    mPost->mIsAISpawnPoint = bEnable;
    if (!bEnable)
    {
        mbHasTakenOffBefore = true;
    }
}
