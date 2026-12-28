#include <string.h>
#include <stdlib.h>

#include "EntityBuildingArmed.h"
#include "Controllable.h"
#include "Character.h"
#include "GameModel.h"
#include "MountedTurret.h"
#include "NetGame.h"
#include "PlayerStats.h"
#include "RedEngineFL/Application/pc/pcRedShadowProxy.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedStencilShadow.h"
#include "CollisionManager.h"
#include "FLEffect.h"
#include "Trackable.h"

static int sCurrentSection = -1;

EntityBuildingArmedClass::EntityBuildingArmedClass(unsigned int uHash)
    : EntityBuildingClass(uHash)
{
    memset(mTurretClass, 0, sizeof(mTurretClass));
    sCurrentSection = -1;
    mRespawnTime = 120.0f;
}

EntityBuildingArmedClass::~EntityBuildingArmedClass()
{
}

PblHash EntityBuildingArmed::rttiHashEntityBuildingArmed("EntityBuildingArmed");

const char EntityBuildingArmed::rttiNameEntityBuildingArmed[] = "EntityBuildingArmed";

PblHash EntityBuildingArmedClass::rttiHashEntityBuildingArmedClass("EntityBuildingArmedClass");

const char EntityBuildingArmedClass::rttiNameEntityBuildingArmedClass[] = "EntityBuildingArmedClass";

EntityBuildingArmedClass::EntityBuildingArmedClass(EntityBuildingArmedClass* pBase, unsigned int uHash)
    : EntityBuildingClass(pBase, uHash)
{
    memcpy(mTurretClass, pBase->mTurretClass, sizeof(mTurretClass));
    sCurrentSection = -1;
}

EntityClass* EntityBuildingArmedClass::Derive(unsigned int uHash)
{
    return new EntityBuildingArmedClass(this, uHash);
}

Entity* EntityBuildingArmedClass::Build(const EntityDesc& desc)
{
    EntityBuildingArmed* pBuilding = new EntityBuildingArmed(this, desc);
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

EntityType EntityBuildingArmed::GetEntityType() const
{
    return ENT_ARMED;
}

void EntityBuildingArmedClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty == 0xd89b1a5cu  )
    {
        switch (PblHash(pszValue))
        {
        case 0xfb2aa4b7:
        case 0xea20fef2:
            sCurrentSection = 0;
            break;
        case 0xe920fd5f:
            sCurrentSection = 1;
            break;
        case 0xe820fbcc:
            sCurrentSection = 2;
            break;
        case 0xe720fa39:
            sCurrentSection = 3;
            break;
        case 0xe620f8a6:
            sCurrentSection = 4;
            break;
        case 0xe520f713:
            sCurrentSection = 5;
            break;
        case 0xe420f580:
            sCurrentSection = 6;
            break;
        case 0xf3210d1d:
            sCurrentSection = 7;
            break;
        case 0xdbaa7975:
            sCurrentSection = -1;
            return;
        default:
            sCurrentSection = -1;
            return;
        }
        if (!mTurretClass[sCurrentSection])
        {
            mTurretClass[sCurrentSection] = new MountedTurretClass(mId);
        }
        return;
    }

    if (sCurrentSection >= 0 &&
        mTurretClass[sCurrentSection]->SetProperty(uProperty, pszValue, mModel ? mModel->GetRedModel(0) : 0))
    {
        return;
    }
    EntityBuildingClass::SetProperty(uProperty, pszValue);
}

static inline Controllable* TurretControllable(MountedTurret* pTurret)
{
    return (Controllable*)pTurret;
}

EntityBuildingArmed::EntityBuildingArmed(EntityBuildingArmedClass* pClass, const EntityDesc& desc)
    : EntityBuilding(pClass, desc)
{
    mNumTurrets = 0;
    for (int i = 0; i < kMaxTurrets; ++i)
    {
        if (pClass->mTurretClass[i])
        {
            mTurret[mNumTurrets] = new MountedTurret(this, pClass->mTurretClass[i], &mPose);
            MountedTurret* pTurret = mTurret[mNumTurrets];
            mControllableList.AddLast(&pTurret->mNode, pTurret);
            ++mNumTurrets;
        }
    }
    mModel->GetRedModel(0)->SetupPose(mPose);
    mSmokePlume = PblHandle<FLEffectObject>();
    mNoAIBoard = false;
    NetGame::Created(this);
}

EntityBuildingArmed::~EntityBuildingArmed()
{
    NetGame::Destroyed(this);
    if (mSmokePlume)
    {
        mSmokePlume->DeactivateEffect();
    }
    while (mNumTurrets)
    {
        --mNumTurrets;
        mControllableList.Remove(&mTurret[mNumTurrets]->mNode);
        delete mTurret[mNumTurrets];
    }
}

void EntityBuildingArmed::Init()
{
    GameObject::Init();
    for (int i = 0; i < mNumTurrets; ++i)
    {
        if (mTurret[i])
        {
            mTurret[i]->Init();
        }
    }
    if (mModel->GetRedModel(0)->_pStencilShadow)
    {
        RedDirectionalLight* pLight = NULL;
        if (RedLight::GetGlobalDirectionalLight(0)->IsShadowCaster())
        {
            pLight = RedLight::GetGlobalDirectionalLight(0);
        }
        else if (RedLight::GetGlobalDirectionalLight(1)->IsShadowCaster())
        {
            pLight = RedLight::GetGlobalDirectionalLight(1);
        }
        if (pLight)
        {
            const PblVector3& vDir = pLight->m_vDirection;
            float fGrow = vDir.y < -0.5f ? _Sphere.w / (vDir.y * -2.0f) : _Sphere.w;
            SetRenderPos(GetRenderPos() + vDir * fGrow);
            SetRenderRadius(_Sphere.w + fGrow);
            SetTestBBox(false);
        }
    }
    if (mpShadow)
    {
        mpShadow->RemoveFromScene();
    }
    if (!NetGame::IsEnabled() || !NetGame::IsClient())
    {
        for (PblList<Controllable>::Itor it(GetControllableList()); it; ++it)
        {
            it->SetupController();
        }
    }
}

void EntityBuildingArmed::ActivatePhysics()
{
    ActivateThread(0, PER_TURN);
    if (mState == STATE_ALIVE)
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

void EntityBuildingArmed::DeactivatePhysics()
{
    if (mState == STATE_ALIVE)
    {
        for (int i = 0; i < mNumTurrets; ++i)
        {
            if (mTurret[i])
            {
                mTurret[i]->DeactivatePhysics();
            }
        }
    }
    DeactivateThread();
}

void EntityBuildingArmed::Kill()
{
    if (mState == STATE_DEAD)
    {
        return;
    }

    if (mNumTurrets > 0 && mDamageOwner.mCharacter && GetControllable() &&
        GetControllable()->mPilotType == PILOT_SELF &&
        GetTeam() != mDamageOwner.mTeam)
    {
        Character::GetPlayerStats(mDamageOwner.mCharacter).PointsProcess(13, 0);
    }

    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->Kill();
        mTurret[i]->DeactivatePhysics();
    }
    EntityBuilding::Kill();
}

const MountedTurretClass* EntityBuildingArmedClass::GetTurretClass(int iIndex) const
{
    return mTurretClass[iIndex];
}

void EntityBuildingArmed::Respawn()
{
    if (mSmokePlume)
    {
        mSmokePlume->DeactivateEffect();
        mSmokePlume = 0;
    }

    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->ActivatePhysics();
    }

    if (!NetGame::IsEnabled() || !NetGame::IsClient())
    {
        for (PblList<Controllable>::Itor it(GetControllableList()); it; ++it)
        {
            Controllable* pControllable = it;
            if (!pControllable->IsSelfPilotable())
            {
                continue;
            }
            if (pControllable->mPilotType == PILOT_SELF ||
                (pControllable->mPilotType == PILOT_VEHICLESELF && pControllable->mPilot == pControllable) ||
                !pControllable->mPilot)
            {
                pControllable->SetPilot(pControllable);
            }
        }
    }

    EntityBuilding::Respawn();
}

void EntityBuildingArmed::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty != 0x966F4238u  )
    {
        reinterpret_cast<GameObject*>(this)->GameObject::SetProperty(uProperty, pszValue);
        return;
    }
    mNoAIBoard = atoi(pszValue) != 0;
}

Controllable* EntityBuildingArmed::GetControllable()
{
    const PblList<Controllable>& list = GetControllableList();
    if (list.GetCount() == 1)
    {
        return list.GetFirst()->_pObject;
    }
    return 0;
}

const Controllable* EntityBuildingArmed::GetControllable() const
{
    const PblList<Controllable>& list = GetControllableList();
    if (list.GetCount() == 1)
    {
        return list.GetFirst()->_pObject;
    }
    return 0;
}

GameObjectType EntityBuildingArmed::GetGameObjectType()
{
    return (GameObjectType)(GO_BUILDING | GO_ARMEDBUILDING);
}

Trackable* EntityBuildingArmed::GetTrackable()
{
    for (int i = 0; i < mNumTurrets; i++)
    {
        Controllable* pPilot = mTurret[i]->GetPilot();
        if (pPilot && pPilot->mPlayerId >= 0 &&
            (NetGame::GetSpectator(NetGame::GetLocalIndex(0)) == pPilot->mPlayerId ||
             NetGame::GetJoystickIndex(pPilot->mPlayerId) >= 0))
        {
            return mTurret[i];
        }
    }
    return 0;
}

int EntityBuildingArmed::GetTurretCount() const
{
    return mNumTurrets;
}

const Controllable* EntityBuildingArmed::GetTurretPtr(int iIndex) const
{
    return TurretControllable(mTurret[iIndex]);
}

const RedPose* EntityBuildingArmed::GetPose() const
{
    return &mPose;
}

void EntityBuildingArmed::Render(unsigned char uFlags, float fDist, unsigned int uMask)
{
    if (GetTrackable())
    {
        for (int i = 0; i < GetTurretCount(); ++i)
        {
            if (GetTurretPtr(i))
            {
                const Controllable* pTurret;
                Trackable* pTrackable = GetTrackable();
                pTurret = GetTurretPtr(i);
                if (!pTrackable->RenderTrackable(pTurret->mPlayerId))
                {
                    return;
                }
            }
        }
    }

    RedColor color;
    color.b = 0xff;
    color.g = 0xff;
    color.r = 0xff;
    color.a = (unsigned char)(int)(fDist * 255.0f);

    if (!mModel)
    {
        return;
    }

    if (!mClass->m_bDynamicLighting)
    {
        uMask |= 0x80;
    }
    else
    {
        uMask &= ~0x80;
    }

    float fNear, fFar, fWidth, fHeight;
    RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
    const PblMatrix& mView = RedRenderer::GetCamera()->GetMatrix();
    if (GetModel()->GetRedModel(0)->_pStencilShadow && RedStencilShadow::GetShadowEnable())
    {
        RedDirectionalLight* pLight = NULL;
        if (RedLight::GetGlobalDirectionalLight(0)->IsShadowCaster())
        {
            pLight = RedLight::GetGlobalDirectionalLight(0);
        }
        else if (RedLight::GetGlobalDirectionalLight(1)->IsShadowCaster())
        {
            pLight = RedLight::GetGlobalDirectionalLight(1);
        }
        float fLength;
        if (pLight)
        {
            uMask |= 0x10000;
            float fMinLength = _Sphere.w * -2.0f / pLight->m_vDirection.y;
            const PblVector3& vDir = pLight->m_vDirection;
            PblVector3 vStart = GetRenderPos();
            vStart.y += _Sphere.w;
            const GameObject* pIgnore = this;
            CollisionObject* pHit;
            fLength = CollisionManager::RayHit(vStart, vDir, 50.0f, pHit, NULL, &pIgnore, 1, 0x90, false) * 50.0f;
            if (fMinLength > fLength)
            {
                fLength = fMinLength;
            }
        }
        else
        {
            fLength = _Sphere.w * 2.0f;
        }

        static float fMaxShadowLength =
            ((const EntityGeometryClass*)mEntityClass)->mMaxShadowLength;
        float fShadowLength = fMaxShadowLength;
        if (!(fShadowLength > 0.0f) || fShadowLength > fLength)
        {
            fShadowLength = fLength;
        }
        RedRenderer::SetStencilShadowLength(fShadowLength);
        PblVector3 vOffset = mView.GetTranslation() - mView.GetZAxis() * fNear - GetRenderPos();
        float fReach = _Sphere.w + fLength + fWidth * 1.33f;
        RedRenderer::SetStencilShadowZFail(fReach * fReach > SquaredLength(vOffset));
    }
    else
    {
        uMask &= ~0x10000;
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

    mModel->Render(uFlags, fDist, &mMatrix, &mPose, color, uMask, NULL);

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

bool EntityBuildingArmed::Update(float fDeltaTime)
{
    if (NetGame::IsSkipped(this, fDeltaTime))
    {
        return true;
    }

    UpdateStatus(fDeltaTime);
    EntityBuilding::Update(fDeltaTime);

    return IsAlive() || mClass->mDestroyedModel || mClass->mUnbuiltModel || NetGame::IsEnabled();
}
