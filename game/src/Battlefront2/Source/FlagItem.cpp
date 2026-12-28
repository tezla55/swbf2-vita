#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "FlagItem.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "GameModel.h"
#include "EntityItem.h"
#include "Cloth.h"
#include "CameraManager.h"
#include "Team.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "PebbleFL/Common/PblList.h"
#include "NetGame.h"
#include "Character.h"
#include "Controllable.h"
#include "TriggerRegionManager.h"
#include "RedEngineFL/Util/RedRegion.h"
#include "EventManager_Timer.h"
#include "EventInfo.h"
#include "ControllerManager.h"
#include "CollisionBody.h"
#include "CollisionManager.h"
#include "EntityLight.h"
#include "ItemTimerDisplay.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "EntityDroideka.h"
#include "HUDGameEvents.h"
#include "NetComm.h"
#include "PlayerStats.h"
#include "Trackable.h"
#include "RedEngineFL/Portals/Portal.h"
#include <d3dx9math.h>
#include <float.h>

extern PblVector3 gVectorZero;

namespace EventManager
{
namespace FlagEvent
{
extern Event<FlagItem, Character> mPickUp;
extern Event<FlagItem, Character> mDrop;
extern Event<FlagItem, char> mReset;
}

template <>
void Event<FlagItem, Character>::Callback::Trigger(FlagItem& item, Character& param);
template <>
void Event<FlagItem, char>::Callback::Trigger(FlagItem& item, char& param);
}

extern int gSpawnInvicibility;
#include "GameLoop.h"

namespace
{
CollisionObject* FlagCollision(FlagItem* pItem)
{
    return (CollisionObject*)pItem;
}

}

GameObject* FlagItem::GetCarrier()
{
    FlagItem* pItem = this;
    Character* pCarrier = reinterpret_cast<EntityItem*>(pItem)->mOwner;
    if (!pCarrier)
    {
        return 0;
    }
    if (pCarrier->mVehicle)
    {
        return ((Trackable*)pCarrier->mVehicle)->GetGameObject();
    }
    if (pCarrier->mUnit)
    {
        return ((Trackable*)pCarrier->mUnit)->GetGameObject();
    }
    ResetFlag();
    return 0;
}

bool FlagItem::Drop()
{
    FlagItem* pItem = this;
    if (!NetGame::IsEnabled() || !netEnabledNext || !netClientActive)
    {
        EventManager::FlagEvent::mDrop.mRoot.Trigger(*pItem, *reinterpret_cast<EntityItem*>(pItem)->mOwner);
    }

    AI::EventInfo event(AI::EVT_CTF_FlagDrop, reinterpret_cast<GameObject*>(pItem));
    ControllerManager::BroadcastEvent(&event, 1000);

    Character* pCarrier = reinterpret_cast<EntityItem*>(pItem)->mOwner;
    if (pCarrier && pCarrier->mUnit)
    {
        const PblVector3& vPos = pCarrier->mUnit->GetMatrix().GetTranslation();
        PblVector3 vDropPos(vPos.x + 0.0f, vPos.y + 1.0f, vPos.z + 0.0f);
        static_cast<CollisionObject*>(pItem)->SetMatrix(PblMatrix(pItem->mStartRotation, vDropPos));
        reinterpret_cast<EntityItem*>(pItem)->mVelocity.Reset();
    }

    pItem->mLastCarrier = reinterpret_cast<EntityItem*>(pItem)->mOwner;
    pItem->ClearCarrierFlagItem();
    reinterpret_cast<EntityItem*>(pItem)->mOwner = 0;
    reinterpret_cast<EntityItem*>(pItem)->mStationary = false;
    if (pItem->mDroppedInLandingZoneModel && pItem->IsInLandingZone())
    {
        reinterpret_cast<EntityGeometry*>(pItem)->SetModel(pItem->mDroppedInLandingZoneModel);
    }
    else if (pItem->mDroppedModel)
    {
        reinterpret_cast<EntityGeometry*>(pItem)->SetModel(pItem->mDroppedModel);
    }
    else
    {
        ((RedSceneObject*)pItem)->Activate();
        pItem->SetupCollisionGeometry();
    }

    if (reinterpret_cast<EntityItem*>(pItem)->m_pLight)
    {
        reinterpret_cast<EntityItem*>(pItem)->m_pLight->TurnOn();
    }
    if (pItem->mHomeRegion)
    {
        EntityItemClass* pClass = reinterpret_cast<EntityItem*>(pItem)->mClass;
        reinterpret_cast<EntityItem*>(pItem)->mLifeTimer = pClass->mLifeSpan;
        if (pClass->mLifeSpan < FLT_MAX)
        {
            ItemTimerDisplay::AddItemTimer(reinterpret_cast<EntityItem*>(pItem));
        }
    }
    else
    {
        reinterpret_cast<EntityItem*>(pItem)->mLifeTimer = 60.0f;
    }
    return true;
}

void FlagItem::ResetFlag()
{
    FlagItem* pItem = this;
    const PblMatrix mStart(pItem->mStartRotation, pItem->mStartPosition);
    SetMatrix(mStart);
    pItem->mLastPosition = pItem->mStartPosition;

    if (!NetGame::IsEnabled() || !netEnabledNext || !netClientActive)
    {
        EventManager::FlagEvent::mReset.mRoot.Trigger(*pItem, EventManager::noContext);
    }
    AI::EventInfo event(AI::EVT_CTF_FlagKill, reinterpret_cast<GameObject*>(pItem));
    ControllerManager::BroadcastEvent(&event, 1000);

    pItem->mLastCarrier = 0;
    pItem->ClearCarrierFlagItem();
    reinterpret_cast<EntityItem*>(pItem)->mOwner = 0;
    reinterpret_cast<EntityItem*>(pItem)->mStationary = false;
    if (pItem->mDroppedInLandingZoneModel && pItem->IsInLandingZone())
    {
        reinterpret_cast<EntityGeometry*>(pItem)->SetModel(pItem->mDroppedInLandingZoneModel);
    }
    else if (pItem->mDroppedModel)
    {
        reinterpret_cast<EntityGeometry*>(pItem)->SetModel(pItem->mDroppedModel);
    }
    else
    {
        ((RedSceneObject*)pItem)->Activate();
        pItem->SetupCollisionGeometry();
    }
    reinterpret_cast<EntityGeometry*>(pItem)->SetVelocity(gVectorZero);
    if (reinterpret_cast<EntityItem*>(pItem)->m_pLight)
    {
        reinterpret_cast<EntityItem*>(pItem)->m_pLight->TurnOn();
    }
    pItem->mIsAlive = true;
    pItem->mCurHealth = pItem->mMaxHealth;
    reinterpret_cast<EntityItem*>(pItem)->mLifeTimer = FLT_MAX;
    pItem->mMoved = false;
    if (reinterpret_cast<EntityItem*>(pItem)->mClass->mLifeSpan < FLT_MAX)
    {
        ItemTimerDisplay::RemoveItemTimer(reinterpret_cast<EntityItem*>(pItem));
    }
}

void FlagItem::SetupCollisionGeometry()
{
    CollisionPrimitive primitive;
    primitive.SetSphere(mModel->_mModel->_BoundingSphere.GetRadius());

    PblMatrix matrix;
    matrix = gMatrixIdentity;
    memcpy(&matrix.m[3][0], &mModel->_mModel->_BoundingSphere.GetCenter(), sizeof(PblVector3));
    matrix.m[3][3] = 1.0f;

    CollisionModel* pModel = &mCollisionModel;
    pModel->ClearAll(true);
    pModel->AddBody(new CollisionBodyPrimitive(primitive, 0, matrix, 0));

    const float fRadius = mModel->_mModel->_BoundingSphere.GetRadius();
    SetCollisionRadius(fRadius);
    Set2DCollisionRadius(fRadius);
    SetCollisionCenter(mMatrix.GetTranslation());
    SetCollisionModel(pModel);
    RecalculateAABB();
    RemoveFromCollisionManager();
    AddItemToCollisionManager();
}

void FlagItem::ClearCarrierFlagItem()
{
    Character* pCarrier = reinterpret_cast<EntityItem*>(this)->mOwner;
    if (pCarrier)
    {
        pCarrier->mCarriedFlagPtr = 0;
    }
}

bool FlagItem::IsInLandingZone() const
{
    TriggerRegionManager* pManager = TriggerRegionManager::sInstance;
    if (pManager->mLandingRegionsExist)
    {
        for (int i = 0; i < 32; ++i)
        {
            TriggerRegionManager::TriggerRegionData* pData = pManager->GetTriggerRegionData(i);
            if (pData && pData->mType == TriggerRegionManager::TRIGGER_LANDING &&
                pData->mRegion->IsPointInside(GetMatrix().GetTranslation()))
            {
                return true;
            }
        }
    }
    return false;
}

namespace EventManager
{

template <>
void Event<FlagItem, Character>::Callback::Trigger(FlagItem& item, Character& param)
{
    AddRef();
    if ((*this)(item, param))
    {
        Callback* pChild = (Callback*)mChild;
        if (pChild)
        {
            pChild->AddRef();
        }
        while (pChild)
        {
            if (!pChild->IsAlive())
            {
                pChild->Release();
                break;
            }
            Callback* pNext = (Callback*)pChild->mSibling;
            if (pNext)
            {
                pNext->AddRef();
            }
            pChild->Trigger(item, param);
            pChild->Release();
            pChild = pNext;
        }
    }
    Release();
}

template <>
void Event<FlagItem, char>::Callback::Trigger(FlagItem& item, char& param)
{
    AddRef();
    if ((*this)(item, param))
    {
        Callback* pChild = (Callback*)mChild;
        if (pChild)
        {
            pChild->AddRef();
        }
        while (pChild)
        {
            if (!pChild->IsAlive())
            {
                pChild->Release();
                break;
            }
            Callback* pNext = (Callback*)pChild->mSibling;
            if (pNext)
            {
                pNext->AddRef();
            }
            pChild->Trigger(item, param);
            pChild->Release();
            pChild = pNext;
        }
    }
    Release();
}
}

extern PblVector3 gVectorZero;

FlagItemClass::FlagItemClass(unsigned int uHash)
    : EntityItemClass(uHash)
{
    mCarriedModel = 0;
    mDroppedInLandingZoneModel = 0;
    mCarriedOffset = gVectorZero;
    memset(mTeamColorize, 0, sizeof(mTeamColorize));
    mCarriedSoldierBoneHash = 0xE5B51072u  ;
    mCarriedDroidekaBoneHash = 0x698AED8Au  ;
}

PblHash FlagItem::rttiHashFlagItem("FlagItem");

const char FlagItem::rttiNameFlagItem[] = "FlagItem";

PblHash FlagItemClass::rttiHashFlagItemClass("FlagItemClass");

const char FlagItemClass::rttiNameFlagItemClass[] = "FlagItemClass";

MemoryPool FlagItem::sMemoryPool("FlagItem", sizeof(FlagItem));

PblList<FlagItem> FlagItem::sHostList;

PblList<FlagItem> FlagItem::sClientList;

PblList<FlagItem>* FlagItem::sList;

FlagItem::FlagGameplayType FlagItem::sFlagGameplayType;

void FlagItem::RenderHelper(unsigned char ucLod, float fAlpha, unsigned int uiFlags)
{
    if (((const FlagItemClass*)mEntityClass)->mTeamColorize[mOwner != 0])
    {
        int iLocal = NetGame::GetLocalIndex(CameraManager::sInstance->mUpdatedCameraId);
        int iSpectator = NetGame::GetSpectator(iLocal);
        if (iSpectator >= 0)
        {
            iLocal = iSpectator;
        }
        Team* pTeam;
        Character* pCharacter = Character::GetPtr(iLocal);
        if (pCharacter && pCharacter->mPlayerId == iLocal)
        {
            pTeam = pCharacter->mTeamPtr;
        }
        else
        {
            pTeam = Team::sTeams[1];
        }
        const int iFlagTeam = mTeam;
        RedColor color = pTeam->GetColor(iFlagTeam);
        const float fLife = mLifeTimer;
        const float fFade = fLife + 1.0f > 1.0f ? 1.0f : fLife + 1.0f;
        color.a = (unsigned char)((int)(color.a * fAlpha * fFade));
        const PblMatrix mWorld = mMatrix;
        if (mModel->mClothCount)
        {
            mModel->Render(ucLod, fAlpha, &mWorld, 0, RedColor(RedColor::WHITE, color.a), uiFlags, 0);
            for (unsigned int i = 0; i < mModel->mClothCount; ++i)
            {
                if (mClothPiece[i])
                {
                    mClothPiece[i]->Render(mWorld, 0, ucLod, color, uiFlags, 1);
                }
            }
        }
        else
        {
            mModel->Render(ucLod, fAlpha, &mWorld, 0, color, uiFlags, 0);
        }
    }
    else
    {
        reinterpret_cast<EntityItem*>(this)->EntityItem::Render(ucLod, fAlpha, uiFlags);
        if (mModel->mClothCount)
        {
            const PblMatrix mWorld = mMatrix;
            const float fLife = mLifeTimer;
            const float fFade = fLife + 1.0f > 1.0f ? 1.0f : fLife + 1.0f;
            const float fClothAlpha = fFade * fAlpha;
            for (unsigned int i = 0; i < mModel->mClothCount; ++i)
            {
                if (mClothPiece[i])
                {
                    mClothPiece[i]->Render(mWorld, 0, ucLod,
                                      RedColor(RedColor::WHITE, (unsigned char)((int)(fClothAlpha * 255.0f))),
                                      uiFlags, 1);
                }
            }
        }
    }
}

EntityType FlagItem::GetEntityType() const
{
    return ENT_FLAG;
}

bool FlagItem::AddToTeamManager() const
{
    return false;
}

void FlagItem::Reset()
{
    sHostList.Clear();
    sClientList.Clear();
    sFlagGameplayType = (FlagGameplayType)0;
}

template void PblList<FlagItem>::Clear();

void FlagItem::Create()
{
    sList = &sHostList;
}

void FlagItem::Destroy()
{
}

void FlagItem::DestroyClient()
{
}

void FlagItem::CreateClient()
{
    if (!NetGame::IsHost() && NetGame::IsOneWorld())
    {
        while (sList->GetCount())
        {
            delete sList->GetFirst()->_pObject;
        }
    }
}

void FlagItem::EnterClient()
{
    sList = &sClientList;
}

void FlagItem::LeaveClient()
{
    sList = &sHostList;
}

FlagItemClass::FlagItemClass(FlagItemClass* pBase, unsigned int uHash)
    : EntityItemClass(pBase, uHash)
{
    mCarriedModel = pBase->mCarriedModel;
    mDroppedInLandingZoneModel = pBase->mDroppedInLandingZoneModel;
    mCarriedOffset = pBase->mCarriedOffset;
    memcpy(mTeamColorize, pBase->mTeamColorize, sizeof(mTeamColorize));
    mCarriedSoldierBoneHash = pBase->mCarriedSoldierBoneHash;
    mCarriedDroidekaBoneHash = pBase->mCarriedDroidekaBoneHash;
    mPickupSound = pBase->mPickupSound;
    mDropSound = pBase->mDropSound;
    mAmbientSound = pBase->mAmbientSound;
}

FlagItemClass::~FlagItemClass()
{
}

void FlagItemClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x05CEA8DE:
        mCarriedModel = const_cast<GameModel*>(GameModel::Find(PblHash(pszValue)));
        break;
    case 0x0E0C4B60:
        mDroppedInLandingZoneModel = const_cast<GameModel*>(GameModel::Find(PblHash(pszValue)));
        break;
    case 0x58A48A9E:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mCarriedOffset.x = x;
        mCarriedOffset.y = y;
        mCarriedOffset.z = z;
        break;
    }
    case 0xDA070BBA:
        mTeamColorize[0] = atoi(pszValue) != 0;
        break;
    case 0xCC229F56:
        mTeamColorize[1] = atoi(pszValue) != 0;
        break;
    case 0x759C8F54:
        mPickupSound.SetID(pszValue, false, false);
        break;
    case 0x5B2F29F3:
        mDropSound.SetID(pszValue, false, false);
        break;
    case 0x65A920BA:
        mAmbientSound.SetID(pszValue, false, false);
        break;
    case 0x826BFFDA:
        mCarriedSoldierBoneHash = PblTEMPHash(pszValue);
        break;
    case 0x4B80027B:
        mCarriedDroidekaBoneHash = PblTEMPHash(pszValue);
        break;
    default:
        EntityItemClass::SetProperty(uProperty, pszValue);
        break;
    }
}

EntityClass* FlagItemClass::Derive(unsigned int uHash)
{
    return new FlagItemClass(this, uHash);
}

FlagItem::FlagItem(FlagItemClass* pClass, const EntityDesc& desc)
    : EntityItem(pClass, desc), mStartRotation(desc.mMatrix),
      mStartPosition(desc.mMatrix.GetTranslation())
{
    mLifeTimer = FLT_MAX;
    NetGame::Created(this);
    mDroppedModel = mModel;
    mCarriedModel = pClass->mCarriedModel;
    mDroppedInLandingZoneModel = pClass->mDroppedInLandingZoneModel;
    mLastCarrier = 0;
    SetupCollisionGeometry();
    mIsAlive = true;
    mCarriedTimer = FLT_MAX;
    mHomeRegion = 0;
    mAllowTeamPickup = true;
    mAllowAIPickup = true;
    mMoved = false;
    sList->Add(&mNode, this);

    SetPortalActive(false);
    pvs::IManager::GetInstance().UnregisterDynamic(*this);

    unsigned int i = 0;
    memset(mClothPiece, 0, sizeof(mClothPiece));
    for (; i < mModel->mClothCount; ++i)
    {
        EntityClass* pClothClass = EntityClass::Find(mModel->mClothList[i]);
        if (pClothClass)
        {
            mClothPiece[i] = (EntityCloth*)pClothClass->Build(desc);
        }
    }

    mCarriedSoldierBoneHash = pClass->mCarriedSoldierBoneHash;
    mCarriedDroidekaBoneHash = pClass->mCarriedDroidekaBoneHash;
}

FlagItem::~FlagItem()
{
    for (unsigned int i = 0; i < mModel->mClothCount; ++i)
    {
        delete mClothPiece[i];
    }
    ClearCarrierFlagItem();
    NetGame::Destroyed(this);
    mAmbientSound.Stop(true);
    sList->Remove(&mNode);
    if (mClass->mLifeSpan < FLT_MAX)
    {
        ItemTimerDisplay::RemoveItemTimer(this);
    }
}

bool FlagItem::PickUp(GameObject* pObject)
{
    if (!NetGame::IsPreGame())
    {
        bool bDroidekaBusy = false;
        if (pObject->IsRtti(EntityDroideka::rttiHashEntityDroideka))
        {
            const int iState = reinterpret_cast<EntityDroideka*>(pObject)->mState;
            bDroidekaBusy = (iState == 12 || iState == 11 || iState == 13);
        }
        if (!bDroidekaBusy)
        {
            Controllable* pControllable = pObject->GetControllable();
            if (pControllable && (mAllowAIPickup || pControllable->mPlayerId >= 0))
            {
                Character* pCharacter = pControllable->mCharacter;
                if (pCharacter)
                {
                    for (PblList<FlagItem>::Itor i = sList->Begin(); i; ++i)
                    {
                        if (i->mOwner == pCharacter)
                        {
                            return false;
                        }
                    }
                    if (!pCharacter->mRemote && (IsASpaceMap() || !pCharacter->mVehicle) &&
                        !(pCharacter->mPlayerId >= 0 && NetGame::IsEnabled() &&
                          NetComm::GetTime() - pCharacter->mSpawnTime < (float)gSpawnInvicibility))
                    {
                        mOwner = pCharacter;
                        mStationary = true;
                        pCharacter->mCarriedFlagPtr = this;
                        Character::GetPlayerStats(mOwner).PointsProcess(0x1a, 0);
                        if (mCarriedModel)
                        {
                            SetModel(mCarriedModel);
                        }
                        else
                        {
                            ((RedSceneObject*)this)->Deactivate();
                        }
                        if (m_pLight)
                        {
                            m_pLight->TurnOff();
                        }
                        mLifeTimer = FLT_MAX;
                        mMoved = true;
                        if (mClass->mLifeSpan < FLT_MAX)
                        {
                            ItemTimerDisplay::RemoveItemTimer(this);
                        }

                        AI::EventInfo event(AI::EVT_CTF_FlagPickup, this);
                        ControllerManager::BroadcastEvent(&event, 1000);
                        if (sFlagGameplayType == FLAG_GAMEPLAY_1FLAG)
                        {
                            mCarriedTimer = 180.0f;
                        }
                        RemoveFromCollisionManager();
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

void FlagItem::Kill()
{
    if (mHomeRegion)
    {
        ResetFlag();
        return;
    }
    mIsAlive = false;
    ClearCarrierFlagItem();
    GameObject::Kill();
}

void FlagItem::CheckFloatingInSpace()
{
    if (!mStationary && IsASpaceMap() && !IsInLandingZone())
    {
        mStationary = true;
        CollisionManager::DeactivateItem(this);
    }
}

bool FlagItem::IsASpaceMap()
{
    return TriggerRegionManager::sInstance->mLandingRegionsExist;
}

void FlagItem::BroadcastMessage(unsigned int uHash)
{
    if (NetGame::IsEnabled())
    {
        const bool bLocal = NetGame::IsClient() ||
                            (NetGame::IsOneWorld() && NetGame::IsHost() && !NetGame::IsDedicated());
        if (!NetGame::IsClient())
        {
            NetGame::CreateEvent_ScriptMessage(uHash, 0xffffffff);
        }
        if (!bLocal)
        {
            return;
        }
    }
    HUD::GameEvents::DisplayCenterMessage(uHash, 0xffffffff, &RedColor::YELLOW);
}

bool FlagItem::Update(float fDeltaTime)
{
    if (!mIsAlive)
    {
        return false;
    }

    FlagItem* pItem = this;
    if (mOwner)
    {
        Controllable* pControllable = mOwner->mVehicle ? mOwner->mVehicle : mOwner->mUnit;
        if (pControllable)
        {
            GameObject* pCarrier = ((Trackable*)pControllable)->GetGameObject();
            if (pCarrier)
            {
                if (!pCarrier->IsAlive())
                {
                    pItem->Drop();
                }
                if (!NetGame::IsEnabled() || !netEnabledNext || !netClientActive)
                {
                    if (sFlagGameplayType == FLAG_GAMEPLAY_1FLAG)
                    {
                        mCarriedTimer -= fDeltaTime;
                        if (mCarriedTimer < 0.0f)
                        {
                            mCarriedTimer = FLT_MAX;
                            pItem->BroadcastMessage(0x8dbebf7f  );
                            pItem->ResetFlag();
                        }
                    }
                }
                if (!GameLoop::mbHistoricalRules && IsASpaceMap() && pItem->IsInLandingZone())
                {
                    pItem->ResetFlag();
                    if (sFlagGameplayType == FLAG_GAMEPLAY_1FLAG ||
                        sFlagGameplayType == FLAG_GAMEPLAY_2FLAG)
                    {
                        pItem->BroadcastMessage(0x7e6537bc  );
                    }
                }
            }
        }
        else
        {
            pItem->ResetFlag();
        }
    }

    const PblVector3& vPos = mMatrix.GetTranslation();
    if (mAmbientSound.GetPlaying())
    {
        mAmbientSound.Update(&((FlagItemClass*)mClass)->mAmbientSound, &vPos, &mVelocity);
    }
    else
    {
        mAmbientSound.Play(&((FlagItemClass*)mClass)->mAmbientSound, &vPos, &mVelocity, true);
    }

    if (!EntityItem::Update(fDeltaTime) && !mOwner)
    {
        pItem->ResetFlag();
        if (sFlagGameplayType == FLAG_GAMEPLAY_1FLAG || sFlagGameplayType == FLAG_GAMEPLAY_2FLAG)
        {
            pItem->BroadcastMessage(0x7e6537bc  );
        }
    }
    pItem->CheckFloatingInSpace();

    SetCollisionCenter(vPos);
    RecalculateAABB();
    return true;
}

bool FlagItem::CollisionCallback(const CollisionResult* pResult, CollisionObject* pOther,
                                 Restrictor* pRestrictor)
{
    if (IsAlive() && !mOwner &&
        (mStationary || mClass->mLifeSpan - mLifeTimer > 0.5f))
    {
        GameObject* pObject = pOther->GetGameObject();
        if (pObject && pObject->IsAlive() &&
            (((pObject->mTeam ^ mTeam) & 0xf) || (mAllowTeamPickup && mMoved)) &&
            PickUp(pObject))
        {
            EventManager::FlagEvent::mPickUp.Trigger(*this, *mOwner);
            return true;
        }
    }
    return EntityItem::CollisionCallback(pResult, pOther, pRestrictor);
}

void FlagItem::InstantDeath(const DamageOwner&, bool)
{
    ResetFlag();
}

void FlagItem::Render(unsigned char ucLod, float fAlpha, unsigned int uiFlags)
{
    if (!mOwner)
    {
        RenderHelper(ucLod, fAlpha, uiFlags);
    }
}

void FlagItem::SetModel(const GameModel* pModel)
{
    if (mModel == pModel)
    {
        EntityGeometry::SetModel(pModel);
    }
    else
    {
        for (unsigned int i = 0; i < mModel->mClothCount; ++i)
        {
            delete mClothPiece[i];
            mClothPiece[i] = 0;
        }
        EntityGeometry::SetModel(pModel);
        if (mModel->mClothCount)
        {
            EntityDesc desc;
            desc.mMatrix = ((CollisionObject*)this)->GetMatrix();
            for (unsigned int i = 0; i < mModel->mClothCount; ++i)
            {
                EntityClass* pClothClass = EntityClass::Find(mModel->mClothList[i]);
                if (pClothClass)
                {
                    mClothPiece[i] = (EntityCloth*)pClothClass->Build(desc);
                }
            }
        }
    }
    SetupCollisionGeometry();
}

void FlagItem::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x0D83E25A:
        mHomeRegionId = PblHash(pszValue);
        mHomeRegion = RedRegion::Find(mHomeRegionId);
        break;
    case 0x05CEA8DE:
        mCarriedModel = const_cast<GameModel*>(GameModel::Find(PblHash(pszValue)));
        SetupCollisionGeometry();
        break;
    case 0x0E0C4B60:
        mDroppedInLandingZoneModel = const_cast<GameModel*>(GameModel::Find(PblHash(pszValue)));
        SetupCollisionGeometry();
        break;
    case 0x47C86B4A:
        GameObject::SetProperty(uProperty, pszValue);
        mDroppedModel = mModel;
        SetupCollisionGeometry();
        break;
    case 0x4B80027B:
        mCarriedDroidekaBoneHash = PblTEMPHash(pszValue);
        break;
    case 0x826BFFDA:
        mCarriedSoldierBoneHash = PblTEMPHash(pszValue);
        break;
    case 0xDFDB1D8B:
        mAllowTeamPickup = atoi(pszValue) != 0;
        break;
    case 0xF412DC9C:
        mAllowAIPickup = atoi(pszValue) != 0;
        break;
    default:
        GameObject::SetProperty(uProperty, pszValue);
        break;
    }
}

Entity* FlagItemClass::Build(const EntityDesc& desc)
{
    if (FlagItem::sMemoryPool.IsFull())
    {
        return 0;
    }

    FlagItem* pFlag = new FlagItem(this, desc);
    if (pFlag)
    {
        pFlag->AddItemToCollisionManager();
        pFlag->ActivateThread(0, (ThreadType)2);
        pFlag->BuildEffects();
    }
    return pFlag;
}
