#include <string.h>
#include "EntityBuildingAnimatedArmed.h"
#include "Controllable.h"
#include "NetGame.h"
#include "MountedTurret.h"
#include "RedEngineFL/Application/pc/pcRedShadowProxy.h"
#include "GameModel.h"

static int sCurrentSection = -1;

EntityBuildingAnimatedArmedClass::EntityBuildingAnimatedArmedClass(unsigned int uHash)
    : EntityBuildingAnimatedClass(uHash)
{
    memset(mTurretClass, 0, sizeof(mTurretClass));
    sCurrentSection = -1;
    mRespawnTime = 120.0f;
}

EntityBuildingAnimatedArmedClass::~EntityBuildingAnimatedArmedClass()
{
}

void EntityBuildingAnimatedArmedClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty == 0xD89B1A5Cu  )
    {
        int iSection;
        switch ((unsigned int)PblHash(pszValue))
        {
        case 0xEA20FEF2u:
        case 0xFB2AA4B7u:   iSection = 0; break;
        case 0xE920FD5Fu:   iSection = 1; break;
        case 0xE820FBCCu:   iSection = 2; break;
        case 0xE720FA39u:   iSection = 3; break;
        case 0xE620F8A6u:   iSection = 4; break;
        case 0xE520F713u:   iSection = 5; break;
        case 0xE420F580u:   iSection = 6; break;
        case 0xF3210D1Du:   iSection = 7; break;
        case 0xDBAA7975u:
            sCurrentSection = -1;
            return;
        default:
            sCurrentSection = -1;
            return;
        }
        sCurrentSection = iSection;
        if (!mTurretClass[sCurrentSection])
        {
            mTurretClass[sCurrentSection] = new MountedTurretClass(mId);
        }
        return;
    }
    if (sCurrentSection < 0 ||
        !mTurretClass[sCurrentSection]->SetProperty(
            uProperty, pszValue, mModel ? mModel->_mLod[0] : 0))
    {
        EntityBuildingAnimatedClass::SetProperty(uProperty, pszValue);
    }
}

Entity* EntityBuildingAnimatedArmedClass::Build(const EntityDesc& desc)
{
    EntityBuildingAnimatedArmed* pBuilding = new EntityBuildingAnimatedArmed(this, desc);
    if (pBuilding)
    {
        ((CollisionObject*)pBuilding)->AddStaticToCollisionManager();
        pBuilding->ActivatePhysics();
        if (!NetGame::IsEnabled() || !NetGame::IsClient())
        {
            ((EntityGeometry*)pBuilding)->BuildEffects();
        }
    }
    return pBuilding;
}

PblHash EntityBuildingAnimatedArmedClass::rttiHashEntityBuildingAnimatedArmedClass("EntityBuildingAnimatedArmedClass");

const char EntityBuildingAnimatedArmedClass::rttiNameEntityBuildingAnimatedArmedClass[] = "EntityBuildingAnimatedArmedClass";

EntityBuildingAnimatedArmedClass::EntityBuildingAnimatedArmedClass(EntityBuildingAnimatedArmedClass* pBase,
                                                                   unsigned int uHash)
    : EntityBuildingAnimatedClass(pBase, uHash)
{
    sCurrentSection = -1;
    memcpy(mTurretClass, pBase->mTurretClass, sizeof(mTurretClass));
}

EntityClass* EntityBuildingAnimatedArmedClass::Derive(unsigned int uHash)
{
    return new EntityBuildingAnimatedArmedClass(this, uHash);
}

EntityBuildingAnimatedArmed::EntityBuildingAnimatedArmed(
    EntityBuildingAnimatedArmedClass* pClass, const EntityDesc& desc)
    : EntityBuildingAnimated(pClass, desc), mNumTurrets(0)
{
    for (int i = 0; i < kMaxTurrets; ++i)
    {
        if (pClass->mTurretClass[i])
        {
            mTurret[mNumTurrets] = new MountedTurret(this, pClass->mTurretClass[i], &mPose);
            mControllableList.AddLast(&mTurret[mNumTurrets]->mNode, (Controllable*)mTurret[mNumTurrets]);
            ++mNumTurrets;
        }
    }
    NetGame::Created(this);
}

EntityBuildingAnimatedArmed::~EntityBuildingAnimatedArmed()
{
    NetGame::Destroyed(this);
    while (mNumTurrets)
    {
        --mNumTurrets;
        mControllableList.Remove(&mTurret[mNumTurrets]->mNode);
        delete mTurret[mNumTurrets];
    }
}

void EntityBuildingAnimatedArmed::Init()
{
    EntityBuildingAnimated::Init();
    for (int i = 0; i < mNumTurrets; ++i)
    {
        if (mTurret[i])
        {
            mTurret[i]->Init();
        }
    }
    if (mpShadow)
    {
        mpShadow->Deactivate();
    }
}

void EntityBuildingAnimatedArmed::ActivatePhysics()
{
    ActivateThread(0, PER_TURN);
    if (!mState)
    {
        for (int i = 0; i < mNumTurrets; ++i)
        {
            if (mTurret[i])
            {
                mTurret[i]->ActivatePhysics();
            }
        }
    }
}

void EntityBuildingAnimatedArmed::DeactivatePhysics()
{
    if (!mState)
    {
        for (int i = 0; i < mNumTurrets; ++i)
        {
            if (mTurret[i])
            {
                mTurret[i]->DeactivatePhysics();
            }
        }
    }
    ((Thread*)this)->DeactivateThread();
}

bool EntityBuildingAnimatedArmed::Update(float fDeltaTime)
{
    Damageable::UpdateStatus(fDeltaTime);
    return EntityBuildingAnimated::Update(fDeltaTime);
}

void EntityBuildingAnimatedArmed::Kill()
{
    if (mState == STATE_DEAD)
    {
        return;
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->Kill();
        mTurret[i]->DeactivatePhysics();
    }
    EntityBuildingAnimated::Kill();
}

void EntityBuildingAnimatedArmed::Respawn()
{
    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->ActivatePhysics();
    }
    EntityBuilding::Respawn();
}

void EntityBuildingAnimatedArmed::Render(unsigned char uFlags, float fDist, unsigned int uMask)
{
    if (!mClass->m_bDynamicLighting)
    {
        uMask |= 0x80;
    }
    else
    {
        uMask &= ~0x80;
    }

    PblMatrix mSaved[8];
    if (mNumTurrets > 0)
    {
        PblMatrix mInverse = mMatrix.GetInverseFast();
        for (int i = 0; i < mNumTurrets; ++i)
        {
            if (mTurret[i])
            {
                mTurret[i]->Render(mMatrix, mInverse, mPose, uMask, mSaved[i]);
            }
        }
    }

    EntityBuildingAnimated::Render(uFlags, fDist, uMask);
    if (mNumTurrets > 0)
    {
        for (int i = 0; i < mNumTurrets; ++i)
        {
            if (mTurret[i])
            {
                mTurret[i]->PostRender(mSaved[i]);
            }
        }
    }
}

static inline Controllable* TurretControllable(MountedTurret* pTurret)
{
    return (Controllable*)pTurret;
}

PblHash EntityBuildingAnimatedArmed::rttiHashEntityBuildingAnimatedArmed("EntityBuildingAnimatedArmed");

const char EntityBuildingAnimatedArmed::rttiNameEntityBuildingAnimatedArmed[] = "EntityBuildingAnimatedArmed";

GameObjectType EntityBuildingAnimatedArmed::GetGameObjectType()
{
    return (GameObjectType)(GO_BUILDING | GO_ARMEDBUILDING);
}

EntityType EntityBuildingAnimatedArmed::GetEntityType() const
{
    return ENT_ARMED;
}

Trackable* EntityBuildingAnimatedArmed::GetTrackable()
{
    for (int i = 0; i < mNumTurrets; i++)
    {
        Controllable* pPilot = mTurret[i]->GetPilot();
        if (pPilot && pPilot->mPlayerId >= 0 && NetGame::GetJoystickIndex(pPilot->mPlayerId) >= 0)
        {
            return mTurret[i];
        }
    }
    return 0;
}

int EntityBuildingAnimatedArmed::GetTurretCount() const
{
    return mNumTurrets;
}

const Controllable* EntityBuildingAnimatedArmed::GetTurretPtr(int iIndex) const
{
    return TurretControllable(mTurret[iIndex]);
}

unsigned int EntityBuildingAnimatedArmed::GetRtti()
{
    return EntityBuildingAnimatedArmed::rttiHashEntityBuildingAnimatedArmed;
}
