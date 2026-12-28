#include "stage4_prof.h"
#include <d3dx9math.h>
#include "EntityBuilding.h"
#include "PebbleFL/Common/PblVector.h"

#include <float.h>
#include <stdio.h>
#include <stdlib.h>

#include "CameraManager.h"
#include "Character.h"
#include "CollisionBody.h"
#include "CollisionMesh.h"
#include "CollisionManager.h"
#include "CollisionObject.h"
#include "Damageable.h"
#include "EntityHologram.h"
#include "EntityBuildingAnimated.h"
#include "Explosion.h"
#include "GameLoop.h"
#include "GameModel.h"
#include "NetGame.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PathFinder.h"
#include "ProceduralAnimation.h"

#include "TargetManager.h"
#include "Team.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Application/pc/pcRedShadowProxy.h"
#include "RedEngineFL/Graphics/RedModel.h"

const PblMatrix& EntityBuilding::GetBBoxMatrix() const
{
    return mMatrix;
}

extern PblVector3 gVectorZero;

EntityBuildingClass::EntityBuildingClass(unsigned int uHash)
    : GameObjectClass(uHash)
{
    mExplosionOffset = PblVector3(0.0f, 0.0f, 0.0f);
    mHealthType = HEALTH_TYPE_BUILDING;
    mDestroyedModel = 0;
    mUnbuiltModel = 0;
    mLodType = 1;
    mLODClass = 1;
    mExplosion = 0;
    mRespawnTime = FLT_MAX;
    m_pHologramClass = 0;
    mAutoCreateBarrier = false;
    mDisableBarrierWhenDead = false;
    mColorizeByTeam = false;
    mBarrierZ = -1.0f;
    mBarrierX = -1.0f;
    mBarrierOZ = 0.0f;
    mBarrierOX = 0.0f;
    mIsDestructable = (uHash == PblHash("destructablebuilding"));
}

const PblBox& EntityBuilding::GetBBox() const
{
    return GetModel()->_mModel->_TotalBoundingBox;
}

PblHash EntityBuildingClass::rttiHashEntityBuildingClass("EntityBuildingClass");

const char EntityBuildingClass::rttiNameEntityBuildingClass[] = "EntityBuildingClass";

PblHash EntityBuilding::rttiHashEntityBuilding("EntityBuilding");

const char EntityBuilding::rttiNameEntityBuilding[] = "EntityBuilding";

bool EntityBuildingClass::IsDestructableBuilding()
{
    return mIsDestructable;
}

EntityBuildingClass::EntityBuildingClass(EntityBuildingClass* pBase, unsigned int uHash)
    : GameObjectClass(pBase, uHash)
{
    mDestroyedModel = pBase->mDestroyedModel;
    mUnbuiltModel = pBase->mUnbuiltModel;
    mLodType = pBase->mLodType;
    mLODClass = mLodType;
    mExplosion = pBase->mExplosion;
    mExplosionOffset = pBase->mExplosionOffset;
    mRespawnTime = pBase->mRespawnTime;
    m_pHologramClass = pBase->m_pHologramClass;
    mAutoCreateBarrier = pBase->mAutoCreateBarrier;
    mDisableBarrierWhenDead = pBase->mDisableBarrierWhenDead;
    mColorizeByTeam = pBase->mColorizeByTeam;
    mBarrierX = pBase->mBarrierX;
    mBarrierZ = pBase->mBarrierZ;
    mBarrierOX = pBase->mBarrierOX;
    mBarrierOZ = pBase->mBarrierOZ;
    mIsDestructable = pBase->mIsDestructable;
}

EntityBuildingClass::~EntityBuildingClass()
{
}

EntityClass* EntityBuildingClass::Derive(unsigned int uHash)
{
    return new EntityBuildingClass(this, uHash);
}

Entity* EntityBuildingClass::Build(const EntityDesc& desc)
{
    if (!mModel)
    {
        return 0;
    }

    EntityBuilding* pBuilding = new EntityBuilding(this, desc);
    if (pBuilding)
    {
        ((CollisionObject*)pBuilding)->AddStaticToCollisionManager();
        if (!NetGame::IsEnabled() || !NetGame::IsClient())
        {
            ((EntityGeometry*)pBuilding)->BuildEffects();
        }
    }
    return (Entity*)pBuilding;
}

void EntityBuildingClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x47c86b4a:
    {
        GameObjectClass::SetProperty(uProperty, pszValue);
        const CollisionMesh* pMesh = CollisionMesh::_HashTable.Find(PblHash(pszValue));
        if (pMesh)
        {
            mCollisionModel.AddBody(new CollisionBodyMesh(pMesh, "CollisionMesh", gMatrixIdentity, 0));
            PblBox box = pMesh->GetWorldspaceAABB(gMatrixIdentity);
            if (mBarrierX <= 0.0f)
            {
                mBarrierX = box._vMax.x - box._vMin.x;
                mBarrierOX = (box._vMin.x + box._vMax.x) * 0.5f;
            }
            if (mBarrierZ <= 0.0f)
            {
                mBarrierZ = box._vMax.z - box._vMin.z;
                mBarrierOZ = (box._vMin.z + box._vMax.z) * 0.5f;
            }
        }
        break;
    }

    case 0x5dc6e917:
    {
        mDestroyedModel = (GameModel*)GameModel::Find(PblHash(pszValue));
        const CollisionMesh* pMesh = CollisionMesh::Find(PblHash(pszValue));
        if (pMesh)
        {
            mDestroyedCollisionModel.AddBody(new CollisionBodyMesh(pMesh, "DestroyedCollisionMesh", gMatrixIdentity, 0));
        }

        CollisionBodyPrimitive* pPrimitive;
        int i = 0;
        do
        {
            char acName[128];
            _snprintf(acName, 127, "%s%d", pszValue, i);
            pPrimitive = CollisionBodyPrimitive::_HashTable.Find(PblHash(acName));
            if (pPrimitive)
            {
                mDestroyedCollisionModel.AddBody(pPrimitive);
            }
            i++;
        } while (pPrimitive);
        break;
    }

    case 0x97c931c5:
    {
        mUnbuiltModel = GameModel::_HashTable.Find(PblHash(pszValue));
        const CollisionMesh* pMesh = CollisionMesh::_HashTable.Find(PblHash(pszValue));
        if (pMesh)
        {
            mUnbuiltCollisionModel.AddBody(new CollisionBodyMesh(pMesh, "UnbuiltCollisionMesh", gMatrixIdentity, 0));
        }
        break;
    }

    case 0x48542041:
        m_pHologramClass = EntityHologramClass::Find(PblHash(pszValue));
        break;

    case 0x02bb1fe0:
    case 0x9b30e763:
        if (*pszValue)
        {
            mExplosion = ExplosionClass::Find(PblHash(pszValue));
        }
        else
        {
            mExplosion = 0;
        }
        break;

    case 0xc5637083:
        if (*pszValue)
        {
            float x = 0.0f, y = 0.0f, z = 0.0f;
            sscanf(pszValue, "%f %f %f", &x, &y, &z);
            mExplosionOffset.x = x;
            mExplosionOffset.y = y;
            mExplosionOffset.z = z;
        }
        break;

    case 0xbd94b44e:
        sscanf(pszValue, "%f", &mRespawnTime);
        break;

    case 0x66aab312:
        mBuiltSound.SetID(pszValue, false, false);
        break;

    case 0xeba16fe4:
        mAmbientBuildingSound.SetID(pszValue, false, false);
        break;

    case 0xc1f062c6:
        mAutoCreateBarrier = atoi(pszValue) != 0;
        break;

    case 0x43de19e2:
        mDisableBarrierWhenDead = atoi(pszValue) != 0;
        break;

    case 0x22f50f8a:
    {
        int iValue = 0;
        sscanf(pszValue, "%i", &iValue);
        mColorizeByTeam = iValue != 0;
        break;
    }

    case 0xf52eced4:
        if (*pszValue)
        {
            sscanf(pszValue, "%f %f", &mBarrierX, &mBarrierZ);
            mBarrierOZ = 0.0f;
            mBarrierOX = 0.0f;
        }
        break;

    default:
        GameObjectClass::SetProperty(uProperty, pszValue);
        break;
    }
}

const PblVector3& EntityGeometry::GetVelocity() const
{
    return gVectorZero;
}

bool GameObject::AddToTeamManager() const
{
    return true;
}

EntityBuilding::EntityBuilding(EntityBuildingClass* pClass, const EntityDesc& desc)
    : GameObject(pClass, desc, COLL_STATIC, &pClass->mModel->_mLodData)
{
    mClass = pClass;
    if (pClass->mUnbuiltModel)
    {
        mState = STATE_UNBUILT;
        SetHealthType(HEALTH_TYPE_BUILDING_UNBUILT);
        SetModel(mClass->mUnbuiltModel);
        SetCollisionModel(&mClass->mUnbuiltCollisionModel);

        SetCollisionCenter(mMatrix.ApplyTransform(mModel->GetBoundingSphere().GetCenter()));
        SetCollisionRadius(Max(mModel->GetBoundingSphere().GetRadius(), mClass->mPotentialCollisionRadius));
        RecalculateAABB();
        SetRenderPos(GetCollisionCenter());
        SetRenderRadius(GetCollisionRadius());

        mIsAlive = false;
        SetCurHealth(0.0f, false, 0);
        SetAddHealth(0.0f);
        SetCurShield(0.0f, false, 0);
        SetMaxShield(0.0f);
        mAddShield = 0.0f;

        if (pClass->m_pHologramClass)
        {
            EntityDesc hologramDesc;
            PblMatrix mBone;
            if (mClass->mUnbuiltModel->_mLod[0]->GetBoneMatrix(0xD1E4CC7A  , mBone))
            {
                hologramDesc.mMatrix = mBone * GetCollisionObject()->GetMatrix();
            }
            else
            {
                hologramDesc.mMatrix = GetCollisionObject()->GetMatrix();
            }
            m_pHologram = (EntityHologram*)pClass->m_pHologramClass->Build(hologramDesc);
        }
        else
        {
            m_pHologram = 0;
        }
    }
    else
    {
        mState = STATE_ALIVE;
        m_pHologram = 0;
    }

    TargetManager::AddTarget(this, false);

    mpShadow = 0;
    if ((!NetGame::IsEnabled() || NetGame::OnClient()) && !mClass->mDestroyedModel && !mClass->mUnbuiltModel)
    {
        mpShadow = new RedShadowProxy;
        mpShadow->BuildData(mModel->GetRedModel(0), &mMatrix, GetCollisionRadius(), GetCollisionCenter());
    }

    RecalculateAABB();
    SetTestBBox(GetCollisionRadius() > 10.0f);
    AddToScene();
    PAAnimationGroup::GeometryCreated(desc.mNameId, this, mMatrix);

    mObstacle = 0;
    if (mClass->mAutoCreateBarrier)
    {
        PathFinder::CreateGameObjectBarrier(mObstacle, this, mClass->mBarrierX * 0.5f, mClass->mBarrierZ * 0.5f,
                                            mClass->mBarrierOX, mClass->mBarrierOZ, 1);
    }
    if (mClass->mIsDestructable)
    {
        NetGame::Created(this);
    }
}

EntityBuilding::~EntityBuilding()
{
    NetGame::Destroyed(this);
    if (mObstacle)
    {
        PathFinder::DeleteGameObjectBarrier(mObstacle);
    }
    TargetManager::RemoveTarget(this);
    delete mpShadow;
    delete m_pHologram;
}

bool EntityBuilding::IsUnbuilt() const
{
    return mState == STATE_UNBUILT;
}

float EntityBuilding::GetMaxSpeed() const
{
    return 0.0f;
}

float EntityBuilding::GetMaxStrafe() const
{
    return 0.0f;
}

Controllable* EntityBuilding::GetControllable()
{
    const PblList<Controllable>& list = GetControllableList();
    if (list.GetCount() == 1)
    {
        return list.GetFirst()->_pObject;
    }
    return 0;
}

const Controllable* EntityBuilding::GetControllable() const
{
    const PblList<Controllable>& list = GetControllableList();
    if (list.GetCount() == 1)
    {
        return list.GetFirst()->_pObject;
    }
    return 0;
}

GameObjectType EntityBuilding::GetGameObjectType()
{
    return GO_BUILDING;
}

EntityType EntityBuilding::GetEntityType() const
{
    return ENT_BUILDING;
}

const PblMatrix* EntityBuilding::GetRenderMatrix() const
{
    return &mMatrix;
}

const RedPose* EntityBuilding::GetRenderPose() const
{
    return GetPose();
}

static inline GameObject* GetHandleObject(PblHandle<GameObject>& handle)
{
    if (handle.mObject &&
        handle.mObject->GetHandleId() !=
            handle.mSavedHandleId)
    {
        handle.mObject = 0;
        handle.mSavedHandleId = 0;
    }
    return handle.mObject;
}

void EntityBuilding::ClientKill()
{
    EntityBuildingClass* pClass = mClass;
    if (!pClass->mExplosion)
    {
        return;
    }
    DamageOwner& damageOwner = mDamageOwner;
    DamageOwner owner(damageOwner.mCharacter, damageOwner.mGameObject, damageOwner.mTeam, pClass,
                      0, 1.0f);
    PblVector3 vPos;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vPos), reinterpret_cast<const D3DXVECTOR3*>(&mClass->mExplosionOffset), reinterpret_cast<const D3DXMATRIX*>(&mMatrix));
    pClass->mExplosion->CreateExplosion(vPos, owner, false, COLL_UNKNOWN);
}

void EntityBuilding::HealthChangeCallback(bool bArg, float fDelta)
{
    bool bClient = NetGame::IsEnabled() && NetGame::IsClient();
    if (mCurHealth <= 0.0f)
    {
        mCurHealth = 0.0f;
        if (mState == STATE_ALIVE)
        {
            Kill();
        }
    }
    else if (mCurHealth >= mMaxHealth)
    {
        mCurHealth = mMaxHealth;
        if (!bClient && mState != STATE_ALIVE)
        {
            Respawn();
        }
    }
    Damageable::HealthChangeCallback(bArg, fDelta);
}

void EntityBuilding::Kill()
{
    if (mState == STATE_DEAD || mState == STATE_UNBUILT)
    {
        return;
    }

    mIsAlive = false;
    mCreatedTime = GameLoop::GetMissionTime();

    if (mClass->mDestroyedModel || mClass->mUnbuiltModel)
    {
        if (mClass->mDestroyedModel)
        {
            mState = STATE_DEAD;
            if (mClass->mHealthType == HEALTH_TYPE_BUILDING)
            {
                mHealthType = HEALTH_TYPE_BUILDING_DEAD;
            }
            SetModel(mClass->mDestroyedModel);
            SetCollisionModel(&mClass->mDestroyedCollisionModel);
            if (m_pHologram)
            {
                m_pHologram->TurnOnNow();
            }
        }
        else
        {
            mState = STATE_UNBUILT;
            if (mClass->mHealthType == HEALTH_TYPE_BUILDING)
            {
                mHealthType = HEALTH_TYPE_BUILDING_UNBUILT;
            }
            SetModel(mClass->mUnbuiltModel);
            SetCollisionModel(&mClass->mUnbuiltCollisionModel);
            if (m_pHologram)
            {
                m_pHologram->TurnOn();
            }
        }

        SetMatrix(mMatrix);
        PblVector3 vCenter;
        D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vCenter), reinterpret_cast<const D3DXVECTOR3*>(&mModel->_mModel->_BoundingSphere.GetCenter()), reinterpret_cast<const D3DXMATRIX*>(&mMatrix));
        SetCollisionCenter(vCenter);
        float fRadius = mModel->_mModel->_BoundingSphere.GetRadius();
        if (!(fRadius > mClass->mPotentialCollisionRadius))
        {
            fRadius = mClass->mPotentialCollisionRadius;
        }
        SetCollisionRadius(fRadius);
        RecalculateAABB();
        SetRenderPos(GetCollisionCenter());
        SetRenderRadius(GetCollisionRadius());
        if (TreeGrid* pTreeGrid = CollisionManager::GetTreeGrid())
        {
            pTreeGrid->Update(this, GetCollisionCenter(), GetCollisionRadius() * 2.0f);
        }
        if (mpShadow)
        {
            mpShadow->Reset();
            mpShadow->BuildData(mModel->GetRedModel(0), &mMatrix, GetCollisionRadius(), GetCollisionCenter());
        }
    }
    else
    {

        mClass->mSoundDeath.Play(&mMatrix.GetTranslation(), 0, false, true);
        mAmbientSound.Stop(true);
        mState = STATE_DEAD;
        if (mClass->mHealthType == HEALTH_TYPE_BUILDING)
        {
            mHealthType = HEALTH_TYPE_BUILDING_DEAD;
        }
        RemoveFromScene();
        RemoveFromCollisionManager();
    }

    EntityBuildingClass* pClass = mClass;
    if (pClass->mExplosion)
    {
        DamageOwner& damageOwner = mDamageOwner;
        DamageOwner owner(damageOwner.mCharacter, damageOwner.mGameObject, damageOwner.mTeam,
                          pClass, 0, 1.0f);
        PblVector3 vPos;
        D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vPos), reinterpret_cast<const D3DXVECTOR3*>(&mClass->mExplosionOffset), reinterpret_cast<const D3DXMATRIX*>(&mMatrix));
        pClass->mExplosion->CreateExplosion(vPos, owner, false, COLL_UNKNOWN);
    }

    CreateChunkCluster(1.0f);
    mAddHealth = mMaxHealth / mClass->mRespawnTime;
    SetCurShield(0.0f, false, 0);
    mMaxShield = 0.0f;
    mAddShield = 0.0f;
    if (mObstacle && mClass->mDisableBarrierWhenDead)
    {
        mObstacle->SetEnabled(false);
    }
    GameObject::Kill();
}

void EntityBuilding::Respawn()
{
    if (mState == STATE_ALIVE)
    {
        return;
    }

    mIsAlive = true;
    mState = STATE_ALIVE;
    mCreatedTime = GameLoop::GetMissionTime();

    mClass->mBuiltSound.Play(&mMatrix.GetTranslation(), 0, false, true);
    if (mClass->mHealthType == HEALTH_TYPE_BUILDING)
    {
        SetHealthType(HEALTH_TYPE_BUILDING);
    }
    if (mObstacle && mClass->mDisableBarrierWhenDead)
    {
        mObstacle->SetEnabled(true);
    }

    if (mClass->mDestroyedModel || mClass->mUnbuiltModel)
    {
        SetModel(mClass->mModel);
        SetCollisionModel(&mClass->mCollisionModel);
        if (mpShadow)
        {
            mpShadow->Reset();
            mpShadow->BuildData(mModel->GetRedModel(0), &mMatrix, GetCollisionRadius(), GetCollisionCenter());
        }
        if (m_pHologram)
        {
            m_pHologram->TurnOnNow();
        }

        SetMatrix(mMatrix);
        SetCollisionCenter(mMatrix.ApplyTransform(mModel->GetBoundingSphere().GetCenter()));
        SetCollisionRadius(Max(mModel->GetBoundingSphere().GetRadius(), mClass->mPotentialCollisionRadius));
        RecalculateAABB();
        SetRenderPos(GetCollisionCenter());
        SetRenderRadius(GetCollisionRadius());
        if (TreeGrid* pTreeGrid = CollisionManager::GetTreeGrid())
        {
            pTreeGrid->Update(this, GetCollisionCenter(), GetCollisionRadius() * 2.0f);
        }
    }
    else
    {
        AddToScene();
        AddStaticToCollisionManager();
    }

    SetAddHealth(mClass->mAddHealth);
    ResetStatus();
    SetCurShield(mClass->mAddShield > 0.0f ? 0.0f : mClass->mMaxShield, false, 0);
    SetMaxShield(mClass->mMaxShield);
    mAddShield = mClass->mAddShield;
    GameObject::Respawn();
}

bool EntityBuilding::ApplyDamage(const DamageDesc& damage, const PblVector3& vDir, const PblVector3& vPos,
                                 int iBodyPart, unsigned int uFlags)
{
    if (NetGame::IsPreGame())
    {
        return true;
    }
    if (Damageable::ApplyDamage(damage, vDir, vPos, iBodyPart, uFlags))
    {
        mClass->mSoundHurt.Play(&mMatrix.GetTranslation(), 0, false, true);
        return true;
    }
    return false;
}

void EntityBuilding::SetPosition(const PblVector3& vPos)
{
    EntityGeometry::SetPosition(vPos);
}

void EntityBuilding::SetMatrix(const PblMatrix& matrix)
{
    EntityGeometry::SetMatrix(matrix);
}

void EntityBuilding::RecalculateAABB()
{
    const PblBox& modelBox = mModel->_mModel->_TotalBoundingBox;
    mAABB = modelBox.GetTransformedBox(mMatrix);
}

void EntityBuilding::Update(float fDeltaTime)
{
    S4P_SCOPE(s4p_bldg, PF_BUILDING);
    bool bPlaying = mAmbientSound.GetPlaying();
    PblVector3 vPos;
    vPos = mMatrix.GetTranslation();
    if (mIsAlive)
    {
        if (!bPlaying)
        {
            return;
        }
        mAmbientSound.Play(&mClass->mAmbientBuildingSound, &vPos, NULL, true);
    }
    if (bPlaying)
    {
        mAmbientSound.Update(&mClass->mAmbientBuildingSound, &vPos, NULL);
    }
}

void EntityBuilding::Render(unsigned char uFlags, float fDist, unsigned int uMask)
{

    Update(0.0f);

    if (!mClass->m_bDynamicLighting)
    {
        uMask |= 0x80;
    }
    else
    {
        uMask &= ~0x80;
    }
    if (mpShadow && mpShadow->IsInScene())
    {
        uMask &= ~0x10000;
    }
    else
    {
        SetupShadow(this, mModel, uFlags, uMask, 0);
    }

    RedColor color;
    color.b = 0xff;
    color.g = 0xff;
    color.r = 0xff;
    color.a = (unsigned char)(int)(fDist * 255.0f);
    if (mClass->mColorizeByTeam)
    {
        int iPlayer = NetGame::GetLocalIndex(CameraManager::sInstance->mUpdatedCameraId);
        int iSpectator = NetGame::GetSpectator(iPlayer);
        if (iSpectator >= 0)
        {
            iPlayer = iSpectator;
        }
        Character* pCharacter = Character::GetPtr(iPlayer);
        Team* pTeam = pCharacter && pCharacter->mPlayerId == iPlayer ? pCharacter->mTeamPtr : Team::sTeams[1];

        color *= pTeam->GetColor(GetGameObject()->GetTeam());
    }

    if (!mModel)
    {
        return;
    }

    mModel->Render(uFlags, fDist, GetRenderMatrix(), GetRenderPose(), color, uMask | 0x1000000, NULL);
    if (uMask & 0x200000)
    {
        return;
    }

    PblMatrix mReflection;
    if (FLRenderer::IsReflected(GetCollisionCenter(), GetCollisionRadius(), mReflection, false))
    {
        PblMatrix mWorld = *GetRenderMatrix() * mReflection;
        mReflection = mWorld;
        mModel->Render(uFlags, fDist, &mReflection, GetRenderPose(), color,
                       (uMask & ~0x10000) | 0x10000100, NULL);
    }
}
