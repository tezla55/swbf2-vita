#include "EntityRemoteTerminal.h"

#include "AILowLevel.h"
#include "CollisionObject.h"
#include "Damageable.h"
#include "Entity.h"
#include "EntitySoldier.h"
#include "NetGame.h"
#include "UnitController.h"
#include "Character.h"
#include "GameModel.h"
#include "PlayerController.h"
#include "UnitStationaryController.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "CollisionBody.h"
#include "CollisionMesh.h"
#include "CollisionModel.h"
#include "CollisionPrimitive.h"
#include "TargetManager.h"
#include "VehicleManager.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include <d3dx9math.h>

class PblMatrix;
extern PblMatrix gMatrixIdentity;

EntityRemoteTerminalClass::EntityRemoteTerminalClass(unsigned int uHash)
    : GameObjectClass(uHash)
{
    m_bDynamicLighting = true;
    mHealthType = HEALTH_TYPE_VEHICLE;
    mPilotType = PILOT_VEHICLE;
    mLODClass = 1;
    mHoldForPlayer = true;
    mCollisionModel.mDenyFlyerLand = true;
}

EntityRemoteTerminalClass::~EntityRemoteTerminalClass() {}

PblHash EntityRemoteTerminalClass::rttiHashEntityRemoteTerminalClass("EntityRemoteTerminalClass");

const char EntityRemoteTerminalClass::rttiNameEntityRemoteTerminalClass[] = "EntityRemoteTerminalClass";

PblHash EntityRemoteTerminal::rttiHashEntityRemoteTerminal("EntityRemoteTerminal");

const char EntityRemoteTerminal::rttiNameEntityRemoteTerminal[] = "EntityRemoteTerminal";

MemoryPool EntityRemoteTerminal::sMemoryPool("EntityRemoteTerminal", sizeof(EntityRemoteTerminal));

namespace
{

inline Damageable* GameObjectDamageable(GameObject* pObject)
{
    return (Damageable*)pObject;
}
inline unsigned int GameObjectHandleId(GameObject* pObject)
{
    return pObject->GetHandleId();
}

inline GameObject* HandleObject(PblHandle<GameObject>& handle)
{
    if (handle.mObject && GameObjectHandleId(handle.mObject) != handle.mSavedHandleId)
    {
        handle.mObject = 0;
        handle.mSavedHandleId = 0;
    }
    return handle.mObject;
}

inline Controllable* AsControllable(EntityRemoteTerminal* pTerminal)
{
    return (Controllable*)pTerminal;
}

inline const Controllable* SoldierControllable(const EntitySoldier* pSoldier)
{
    return (const Controllable*)pSoldier;
}

inline Controllable* SoldierControllable(EntitySoldier* pSoldier)
{
    return (Controllable*)pSoldier;
}

inline EntitySoldier* PilotSoldier(Controllable* pPilot)
{
    return pPilot ? (EntitySoldier*)pPilot : 0;
}

}

EntityRemoteTerminal::EntityRemoteTerminal(EntityRemoteTerminalClass* pClass, const EntityDesc& desc)
    : GameObject(pClass, desc, COLL_RIGID, &pClass->mModel->_mLodData)
    , Controllable(pClass, desc.mPlayerId)
{
    mControllableList.AddLast(&this->Controllable::mNode, this);
    mClass = pClass;
    ((RedSceneObject*)this)->Activate();
    TargetManager::AddTarget(this, true);
    ClearControllable();
    VehicleManager::Add(this);
    NetGame::Created(this);
    mRemoteGameObjectHash = 0;
    mNextLinkedTerminalHash = 0;
    mPrevLinkedTerminalHash = 0;
    mRemoteGameObject.mObject = 0;
    mRemoteGameObject.mSavedHandleId = 0;
    mNextLinkedTerminal = 0;
    mPrevLinkedTerminal = 0;
}

EntityRemoteTerminal::~EntityRemoteTerminal()
{
    NetGame::Destroyed(this);
    mControllableList.Remove(&this->Controllable::mNode);
    TargetManager::RemoveTarget(this);
    VehicleManager::Remove(this);
}

void EntityRemoteTerminal::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    if (!mClass->m_bDynamicLighting)
    {
        uiFlags |= 0x80;
    }
    else
    {
        uiFlags &= ~0x80;
    }
    SetupShadow(this, mModel, ucViewport, uiFlags, 0);

    RedColor color;
    color.b = 0xff;
    color.g = 0xff;
    color.r = 0xff;
    color.a = (unsigned char)(int)(fDist * 255.0f);
    if (!mModel)
    {
        return;
    }
    mModel->Render(ucViewport, fDist, GetRenderMatrix(), GetRenderPose(), color, uiFlags | 0x1000000, 0);

    PblMatrix mWorld;
    if ((uiFlags & 0x200000) ||
        !FLRenderer::IsReflected(*(const PblVector3*)&_Sphere, _Sphere.w, mWorld, false))
    {
        return;
    }
    mWorld = *GetRenderMatrix() * mWorld;
    uiFlags = (uiFlags & ~0x10000) | 0x10000100;
    mModel->Render(ucViewport, fDist, &mWorld, GetRenderPose(), color, uiFlags, 0);
}

const Entity* EntityRemoteTerminal::GetEntity() const
{
    return reinterpret_cast<const Entity*>(this);
}

Entity* EntityRemoteTerminal::GetEntity()
{
    return reinterpret_cast<Entity*>(this);
}

const GameObject* EntityRemoteTerminal::GetGameObject() const
{
    return reinterpret_cast<const GameObject*>(this);
}

GameObject* EntityRemoteTerminal::GetGameObject()
{
    return reinterpret_cast<GameObject*>(this);
}

const PblMatrix& EntityRemoteTerminal::GetMatrix() const
{
    return mMatrix;
}

const PblMatrix* EntityRemoteTerminal::GetRenderMatrix() const
{
    return &mMatrix;
}

const RedPose* EntityRemoteTerminal::GetRenderPose() const
{
    return GetPose();
}

void EntityRemoteTerminal::SetMatrix(const PblMatrix& matrix)
{
    mMatrix = matrix;
    PblVector3 vCenter;
    D3DXVec3TransformCoord((D3DXVECTOR3*)&vCenter, (const D3DXVECTOR3*)&mModel->_mModel->_BoundingSphere,
                           (const D3DXMATRIX*)&mMatrix);
    SetCollisionCenter(vCenter);
    RecalculateAABB();
}

Trackable* EntityRemoteTerminal::GetTrackable()
{
    return (Trackable*)this;
}

Controllable* EntityRemoteTerminal::GetControllable()
{
    return this ? AsControllable(this) : 0;
}

const Controllable* EntityRemoteTerminal::GetControllable() const
{
    return this ? AsControllable(const_cast<EntityRemoteTerminal*>(this)) : 0;
}

GameObjectType EntityRemoteTerminal::GetGameObjectType()
{
    return GO_VEHICLE;
}

EntityType EntityRemoteTerminal::GetEntityType() const
{
    return ENT_ARMED;
}

float EntityRemoteTerminal::GetMaxSpeed() const
{
    return 0.0f;
}

float EntityRemoteTerminal::GetMaxStrafe() const
{
    return 0.0f;
}

GameObject* EntityRemoteTerminal::GetRemoteGameObject()
{
    if (!mRemoteGameObject)
    {
        EntityEx* pEntity = EntityEx::mIdMap.Find(mRemoteGameObjectHash);
        if (pEntity)
        {
            mRemoteGameObject = pEntity->GetGameObject();
        }
    }
    return mRemoteGameObject;
}

void EntityRemoteTerminal::Init()
{
    reinterpret_cast<GameObject*>(this)->GameObject::Init();
    if (!NetGame::IsEnabled() || !NetGame::IsClient())
    {
        for (PblList<Controllable>::Itor it(GetControllableList()); (Controllable*)it; ++it)
        {
            it->SetupController();
        }
    }
}

const ControllableClass* EntityRemoteTerminal::GetControllableClass() const
{
    return mClass;
}

ControllableClass* EntityRemoteTerminal::GetControllableClass()
{
    return mClass;
}

bool EntityRemoteTerminal::UpdateIndirect(float fDeltaTime)
{
    UnitControllerPtr(mCtrl)->mLowLevel
        .UpdateIndirect(fDeltaTime);
    return true;
}

bool EntityRemoteTerminal::Update(float fDeltaTime)
{
    if (NetGame::IsSkipped(reinterpret_cast<GameObject*>(this), fDeltaTime))
    {
        return true;
    }

    UpdateHealthRemote(0.0f);

    if (!(NetGame::IsEnabled() && NetGame::IsClient()) && mPilot &&
        mPilot->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        GameObject* pRemote = GetRemoteGameObject();
        if (pRemote)
        {
            const PblList<Controllable>& list = pRemote->GetControllableList();
            if (list.GetCount() > 0)
            {
                Controllable* pRemoteControl = list.GetFirst()->_pObject;
                if (pRemoteControl)
                {
                    EntitySoldier* pSoldier = PilotSoldier(mPilot);
                    if (pRemoteControl->mControlUse.IsPressed())
                    {
                        pSoldier->ExitVehicle(true, true);
                    }
                    else if (pRemoteControl->mControlSwitch[0] != 0.0f)
                    {
                        EntityRemoteTerminal* pTerminal = pRemoteControl->mControlSwitch[0] > 0.0f
                                                              ? GetNextAvailableTerminal(pSoldier)
                                                              : GetPrevAvailableTerminal(pSoldier);
                        if (pTerminal)
                        {
                            pSoldier->ExitVehicle(true, true);
                            pSoldier->EnterVehicle(reinterpret_cast<GameObject*>(pTerminal));
                        }
                    }
                }
            }
        }
    }

    PblVector3 vOffset(0.0f, 0.0f, 0.0f);
    mClass->UpdatePilotAnimation(mPilot, GetRenderPose(), mMatrix, vOffset, fDeltaTime, -1.0f, -1.0f, -1.0f);
    return true;
}

void EntityRemoteTerminal::UpdateHealthRemote(float fAddHealth)
{
    GameObject* pRemote = GetRemoteGameObject();
    if (pRemote)
    {
        float fHealth = pRemote->mCurHealth;
        float fMaxHealth = pRemote->mMaxHealth;
        if (fAddHealth != 0.0f)
        {
            float fNewHealth = fHealth + fAddHealth;
            if (fNewHealth < 0.0f)
            {
                fNewHealth = 0.0f;
            }
            else if (fNewHealth > fMaxHealth)
            {
                fNewHealth = fMaxHealth;
            }
            pRemote->SetCurHealth(fNewHealth, true, 0);
            fHealth = pRemote->mCurHealth;
        }
        if (fHealth == fMaxHealth)
        {
            mIsAlive = 1;
        }

        float fOldHealth = mCurHealth;
        mMaxHealth = fMaxHealth;
        SetCurHealth(fHealth, false, 0);
        mHealthType = pRemote->mHealthType;
        if (fOldHealth != fHealth)
        {
            Damageable::HealthChangeCallback(false, fOldHealth - fHealth);
        }
    }
    else
    {
        mCurHealth = 0.0f;
    }

    if (mCurHealth <= 0.0f)
    {
        Controllable* pPilot = mPilot;
        if (pPilot)
        {
            pPilot->Kill();
        }
    }
}

void EntityRemoteTerminal::HealthChangeCallback(bool bUnused, float fDelta)
{
    if (!GetRemoteGameObject())
    {
        mCurHealth = 0.0f;
        return;
    }
    mCurHealth -= fDelta;
    if (mCurHealth < 0.0f)
    {
        mCurHealth = 0.0f;
    }
    if (fDelta < 0.0f)
    {
        UpdateHealthRemote(-fDelta);
    }
}

void EntityRemoteTerminal::SetupController()
{
    Controller* pController = 0;
    if (mPlayerId >= 0)
    {
        pController = new PlayerController(this);
        Track(mPlayerId);
    }
    else if (mPilot && !(NetGame::IsEnabled() && NetGame::IsClient()))
    {
        pController = new UnitStationaryController(this);
    }
    if (pController)
    {
        AddController(pController, mPilot->mPlayerId < 0);
    }
    ClearControllable();
}

void EntityRemoteTerminal::SetPilot(Controllable* pPilot)
{
    if (pPilot)
    {
        Controllable::SetPilot(pPilot);
        GameObject* pRemote = GetRemoteGameObject();
        if (pRemote)
        {
            for (PblList<Controllable>::Itor it(pRemote->GetControllableList()); (Controllable*)it; ++it)
            {
                if (it->mPilotType != PILOT_REMOTE)
                {
                    it->mPilotType = PILOT_REMOTE;
                }
            }
            pPilot->EnterRemote(pRemote);
        }
    }
    else
    {
        if (mPilot && mCharacter && mCharacter->mRemote)
        {
            mPilot->ExitRemote();
        }
        Controllable::SetPilot(0);
    }
}

bool EntityRemoteTerminal::IsTerminalAvailable(const EntitySoldier* pSoldier)
{
    GameObject* pRemote = GetRemoteGameObject();
    return pRemote && pSoldier->CanEnterRemote(pRemote);
}

EntityRemoteTerminal* EntityRemoteTerminal::GetNextAvailableTerminal(const EntitySoldier* pSoldier)
{
    int iCount = 0;
    EntityRemoteTerminal* pTerminal = GetNextLinkedTerminal();
    while (pTerminal && pTerminal != this && iCount < 20)
    {
        if (pTerminal->IsTerminalAvailable(pSoldier))
        {
            return pTerminal;
        }
        ++iCount;
        pTerminal = pTerminal->GetNextLinkedTerminal();
    }
    return 0;
}

EntityRemoteTerminal* EntityRemoteTerminal::GetPrevAvailableTerminal(const EntitySoldier* pSoldier)
{
    for (EntityRemoteTerminal* pTerminal = GetPrevLinkedTerminal();
         pTerminal && pTerminal != this;
         pTerminal = pTerminal->GetPrevLinkedTerminal())
    {
        if (pTerminal->IsTerminalAvailable(pSoldier))
        {
            return pTerminal;
        }
    }
    return 0;
}

void EntityRemoteTerminal::ActivatePhysics()
{
    ActivateThread(0, PER_TURN);
}

void EntityRemoteTerminal::DeactivatePhysics()
{
    DeactivateThread();
}

void EntityRemoteTerminal::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x5B36F215u:
        mPrevLinkedTerminalHash = PblHash(pszValue);
        GetPrevLinkedTerminal();
        break;
    case 0xB7BC02ADu:
        mNextLinkedTerminalHash = PblHash(pszValue);
        GetNextLinkedTerminal();
        break;
    case 0xD50DB89Eu:
        mRemoteGameObjectHash = PblHash(pszValue);
        GetRemoteGameObject();
        break;
    default:
        reinterpret_cast<GameObject*>(this)->GameObject::SetProperty(uProperty, pszValue);
        break;
    }
}

static unsigned int sSoftCollisionMask;

static unsigned int sOrdnanceCollisionMask;

void EntityRemoteTerminalClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x47c86b4a:
    {
        GameObjectClass::SetProperty(0x47c86b4a  , pszValue);
        sSoftCollisionMask = 0;
        sOrdnanceCollisionMask = 0;
        int iNumBodies = mCollisionModel.GetNumBodies();
        const CollisionMesh* pMesh = CollisionMesh::Find(PblHash(pszValue));
        if (pMesh)
        {
            mCollisionModel.AddBody(new CollisionBodyMesh(pMesh, "CollisionMesh", gMatrixIdentity, 0));
            int iMaskId = mCollisionModel.GetMaskId(0x29173102  );
            if (iMaskId >= 0)
            {
                sSoftCollisionMask |= 1 << iMaskId;
                sOrdnanceCollisionMask |= 1 << iMaskId;
            }
        }
        if (iNumBodies == 0 && mModel)
        {
            const PblBox& box = mModel->_mModel->_TotalBoundingBox;
            PblVector3 vCenter = (box._vMin + box._vMax) * 0.5f;
            PblVector3 vHalf = (box._vMax - box._vMin) * 0.5f;
            CollisionPrimitive primitive;
            PblMatrix matrix = gMatrixIdentity;
            primitive.SetAACylinder((vHalf.x + vHalf.z) * 0.5f, vHalf.y * 2.0f);
            matrix.SetTranslation(vCenter);
            mCollisionModel.AddBody(new CollisionBodyPrimitive(primitive, "main_body", matrix, 0));
        }
        if (pMesh)
        {
            mCollisionModel.SetCollisionMask(COLL_SOFT, CollisionMask(sSoftCollisionMask));
            mCollisionModel.SetCollisionMask(COLL_ORDNANCE, CollisionMask(sOrdnanceCollisionMask));
        }
        mCollisionModel.mIsFlyerFlag = true;
        break;
    }
    case 0x5233b817:
        mVehicleType = GameObjectClass::FindVehicleType(pszValue);
        break;
    default:
        if (!ControllableClass::SetProperty(uProperty, pszValue, mModel ? mModel->GetRedModel(0) : 0))
        {
            GameObjectClass::SetProperty(uProperty, pszValue);
        }
        break;
    }
}

int EntityRemoteTerminalClass::GetVehicleType() const
{
    return mVehicleType;
}

EntityRemoteTerminalClass::EntityRemoteTerminalClass(EntityRemoteTerminalClass* pBase, unsigned int uHash)
    : GameObjectClass(pBase, uHash), ControllableClass(pBase)
{
    mVehicleType = 9;
    mLODClass = 1;
}

EntityClass* EntityRemoteTerminalClass::Derive(unsigned int uHash)
{
    return new EntityRemoteTerminalClass(this, uHash);
}

Entity* EntityRemoteTerminalClass::Build(const EntityDesc& desc)
{
    if (EntityRemoteTerminal::sMemoryPool.mUsed >= EntityRemoteTerminal::sMemoryPool.mCount)
    {
        return 0;
    }

    EntityRemoteTerminal* pTerminal = new EntityRemoteTerminal(this, desc);
    if (pTerminal)
    {
        pTerminal->AddStaticToCollisionManager();
        pTerminal->ActivatePhysics();
        if (!NetGame::IsEnabled() || !NetGame::IsClient())
        {
            pTerminal->BuildEffects();
        }
    }
    return pTerminal;
}
