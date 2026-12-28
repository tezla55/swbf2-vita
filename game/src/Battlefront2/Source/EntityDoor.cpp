#include <d3dx9math.h>
#include "EntityDoor.h"
#include "PebbleFL/Common/PblVector.h"

#include <stdio.h>
#include <stdlib.h>

#include "NetGame.h"
#include "RedEngineFL/Util/RedAnimation.h"
#include "RedEngineFL/Application/pc/pcRedShadowProxy.h"
#include "Zephyr/Source/ZephyrPoseStatic.h"
#include "GameModel.h"
#include "GameObject.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Portals/Portal.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"

extern bool netFrameLock;

void EntityDoor::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    if (!((const EntityPropClass*)mEntityClass)->m_bDynamicLighting)
    {
        uiFlags |= 0x80u;
    }
    else
    {
        uiFlags &= ~0x80u;
    }
    SetupShadow(0, mModel, ucViewport, uiFlags, 0);

    float fPoseTime = mZephyrPoseDyn.m_fCurT;
    if (NetGame::IsEnabled() && !netFrameLock && !mIsLocked)
    {
        const float fRenderDt = mRenderDt;
        float fStep = fRenderDt * NetGame::GetTurnRatio();
        float fInterpolated;
        if (mIsOpen)
        {
            fInterpolated = mLastAnimTime + fStep;
            fInterpolated = 1.0f > fInterpolated ? fInterpolated : 1.0f;
        }
        else
        {
            fInterpolated = mLastAnimTime - fStep;
            fInterpolated = fInterpolated > 0.0f ? fInterpolated : 0.0f;
        }
        mZephyrPoseDyn.SetCurTime(fInterpolated);
        mZephyrPoseDyn.Update(0.0f);
        ZephyrPoseStatic<32> kPose;
        mZephyrSkeleton.Open(*mZephyrSkeleton.m_pShared, kPose);
        kPose.Open(mZephyrSkeleton);
        kPose.Set(mZephyrPoseDyn, true);
        mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
        mPose.ConvertFromZephyrPose(mZephyrSkeleton);
    }

    GetModel()->Render(ucViewport, fDist, &mMatrix, &mPose, RedColor(255, 255, 255, 255),
                       uiFlags | 0x01000000u, 0);
    if (!(uiFlags & 0x00200000u))
    {
        PblMatrix reflection;
        if (FLRenderer::IsReflected(GetCollisionCenter(), GetCollisionRadius(), reflection, false))
        {
            reflection = mMatrix * reflection;
            GetModel()->Render(ucViewport, fDist, &reflection, &mPose, RedColor::WHITE,
                               (uiFlags & 0xeffefeffu) | 0x10000100u, 0);
        }
    }

    if (NetGame::IsEnabled() && !netFrameLock && !mIsLocked)
    {
        mZephyrPoseDyn.SetCurTime(fPoseTime);
        mZephyrPoseDyn.Update(0.0f);
        ZephyrPoseStatic<32> kPose;
        mZephyrSkeleton.Open(*mZephyrSkeleton.m_pShared, kPose);
        kPose.Open(mZephyrSkeleton);
        kPose.Set(mZephyrPoseDyn, true);
        mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
        mPose.ConvertFromZephyrPose(mZephyrSkeleton);
    }
    mJustRendered = true;
}

EntityDoor::~EntityDoor()
{
}

namespace AI
{

enum AIAffil
{
    AFFIL_ENEMY = 1,
    AFFIL_NEUTRAL = 2,
    AFFIL_ALLY = 4,
    AFFIL_ALLYNEUTRAL = 6,
    AFFIL_ALL = 7
};
}

class Team;

namespace ControllerManager
{

int GetUnitsInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                    int iMax, const Team* pTeam, AI::AIAffil eAffil);
}

PblHash EntityDoor::rttiHashEntityDoor("EntityDoor");

const char EntityDoor::rttiNameEntityDoor[] = "EntityDoor";

PblHash EntityDoorClass::rttiHashEntityDoorClass("EntityDoorClass");

const char EntityDoorClass::rttiNameEntityDoorClass[] = "EntityDoorClass";

PblHashTable<EntityDoor, 32> EntityDoor::msHostDoors;

PblHashTable<EntityDoor, 32> EntityDoor::msClientDoors;

PblHashTable<EntityDoor, 32>* EntityDoor::mspDoors = &EntityDoor::msHostDoors;

PblHashTable<EntityDoor, 32>::Itor EntityDoor::msDoorIter;

void EntityDoor::ResetDoorList()
{
    mspDoors = &msHostDoors;
    msHostDoors.Clear();
    msClientDoors.Clear();
}

EntityDoorClass::EntityDoorClass(unsigned int uHash)
    : EntityPropClass(uHash)
{
    mAnimObj = 0;
    mAnimation = 0;
    memset(mAnimationTriggers, 0, sizeof(mAnimationTriggers));
}

unsigned int EntityDoor::GetRtti()
{
    return rttiHashEntityDoor;
}

EntityClass* EntityDoor::GetEntityClass()
{
    return (EntityClass*)mAnimatedClass;
}

const EntityClass* EntityDoor::GetEntityClass() const
{
    return (const EntityClass*)mAnimatedClass;
}

const RedPose* EntityDoor::GetPose() const
{
    return &mPose;
}

EntityDoor::EntityDoor(EntityDoorClass* pClass, const EntityDesc& desc)
    : EntityProp(pClass, desc)
{
    hasPortal_ = true;
    portal_ = 0;
    mAnimObj = pClass->mAnimObj;
    mOpenTrigger = false;
    mIsOpen = false;
    mIsLocked = false;
    mJustRendered = false;
    mAnimatedClass = pClass;
    mTimeSinceLastTriggered = 500.0f;
    mLastAnimTime = 0.0f;
    mRenderDt = 0.0f;
    if (mShadowProxy)
    {
        mShadowProxy->RemoveFromScene();
    }

    const ZephyrSkeletonShared* pShared = mAnimatedClass->mAnimObj->GetZephyrSkeletonShared();
    ZephyrPoseStatic<32> kPose;
    mZephyrSkeleton.Open(*pShared, kPose);
    kPose.Open(mZephyrSkeleton);
    mZephyrPoseDyn.Open(mZephyrSkeleton);
    mZephyrPoseDyn.SetLoop(false);
    mZephyrPoseDyn.SetAnimation(mAnimatedClass->mAnimation, 30.0f);
    mZephyrPoseDyn.SetCurTime(0.0f);
    mZephyrPoseDyn.Update(0.0f);
    kPose.Set(mZephyrPoseDyn, true);
    mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
    mPose.ConvertFromZephyrPose(mZephyrSkeleton);

    if (mId && !mspDoors->Find(mId))
    {
        mspDoors->Store(mId, this);
    }
}

void EntityDoor::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x295eb940:
    {
        float fRatio;
        sscanf(pszValue, "%f", &fRatio);
        mZephyrPoseDyn.SetCurTime(fRatio);
        mZephyrPoseDyn.Update(0.0f);
        break;
    }

    case 0x9dd5da63:
        mIsLocked = atoi(pszValue) != 0;
        if (NetGame::IsEnabled())
        {
            NetGame::CreateEvent_UpdateDoorState(reinterpret_cast<EntityEx*>(this)->mId,
                                                 0xffffffffffffffffULL);
        }
        break;

    case 0xd55de4cf:
        mOpenTrigger = atoi(pszValue) != 0;
        break;

    default:
        reinterpret_cast<EntityProp*>(this)->EntityProp::SetProperty(uProperty, pszValue);
        break;
    }
}

bool EntityDoor::Update(float fDeltaTime)
{
    if (hasPortal_ && !portal_)
    {
        const PblSphere sphere = GetCollisionSphere();
        const geo::Sphere kSphere(geo::Vector3<float>(sphere.x, sphere.y, sphere.z), sphere.w);
        portal_ = pvs::IManager::GetInstance().FindNearestPortal(kSphere, 10.5f);
        hasPortal_ = portal_ != 0;
    }

    float fTime = mTimeSinceLastTriggered + fDeltaTime;
    mTimeSinceLastTriggered = fTime < 500.0f ? fTime : 500.0f;

    bool bTriggered = mOpenTrigger;
    if (!NetGame::IsEnabled() && ++mTriggerSkipCnt != 0)
    {
        bTriggered = mTriggerSkipLastResult;
    }
    else
    {
        for (int i = 0; i < 3; ++i)
        {
            if (!mAnimatedClass->mAnimationTriggers[i].mTriggerPoint)
            {
                continue;
            }
            PblMatrix mBone;
            if (!GetModel()->GetRedModel(0)->GetBoneMatrix(mAnimatedClass->mAnimationTriggers[i].mTriggerPoint, mBone))
            {
                continue;
            }
            const PblMatrix mWorld = mBone * mMatrix;

            GameObject* apUnits[20];
            int iCount;
            if (NetGame::IsEnabled() && netEnabledNext && netClientActive)
            {
                iCount = NetGame::GetObjectsInRange(mWorld.GetTranslation(),
                                    mAnimatedClass->mAnimationTriggers[i].mTriggerRadius, apUnits, 20, 0,
                                    COLL_SOFT);
            }
            else
            {
                iCount = ControllerManager::GetUnitsInRange(mWorld.GetTranslation(),
                                                            mAnimatedClass->mAnimationTriggers[i].mTriggerRadius,
                                                            apUnits, 20, 0, AI::AFFIL_ALL);
            }
            if (iCount > 0)
            {
                for (int j = 0; j < iCount; ++j)
                {
                    if (apUnits[j]->GetObjectData(0) == 2)
                    {
                        bTriggered = true;
                        break;
                    }
                }
            }
        }
        mTriggerSkipLastResult = bTriggered;
    }

    float fLastTime = mZephyrPoseDyn.m_fCurT;
    float fStep = (fDeltaTime * 30.0f) / (float)(mAnimatedClass->mAnimation->m_u16NumFrames - 1);
    if (bTriggered)
    {
        if (mIsLocked)
        {
            if (mTimeSinceLastTriggered > 3.0f)
            {
                mAnimatedClass->mLockedSound.Play(&mMatrix.GetTranslation(), 0, false, true);
            }
        }
        else
        {
            if (mJustRendered || !mIsOpen)
            {
                mLastAnimTime = fLastTime;
                mRenderDt = fStep;
                mJustRendered = false;
            }
            else
            {
                mRenderDt += fStep;
            }
            float fTimeNew = fLastTime + fStep;
            mZephyrPoseDyn.SetCurTime(1.0f > fTimeNew ? fTimeNew : 1.0f);
            if (!mIsOpen)
            {
                mAnimatedClass->mOpenSound.Play(&mMatrix.GetTranslation(), 0, false, true);
                mIsOpen = true;
            }
        }
    }
    else
    {
        if (mIsOpen || mJustRendered)
        {
            mLastAnimTime = fLastTime;
            mRenderDt = fStep;
            mJustRendered = false;
        }
        else
        {
            mRenderDt += fStep;
        }
        float fTimeNew = fLastTime - fStep;
        mZephyrPoseDyn.SetCurTime(fTimeNew > 0.0f ? fTimeNew : 0.0f);
        if (mIsOpen)
        {
            mAnimatedClass->mCloseSound.Play(&mMatrix.GetTranslation(), 0, false, true);
            mIsOpen = false;
        }
    }

    if (portal_)
    {
        ((pvs::IPortal*)portal_)->SetActive(mZephyrPoseDyn.m_fCurT > 0.0f);
    }

    if (mIsOpen || fLastTime - mZephyrPoseDyn.m_fCurT > 0.0f)
    {
        mZephyrPoseDyn.Update(0.0f);
        ZephyrPoseStatic<32> kPose;
        mZephyrSkeleton.Open(*mZephyrSkeleton.m_pShared, kPose);
        kPose.Open(mZephyrSkeleton);
        kPose.Set(mZephyrPoseDyn, true);
        mZephyrSkeleton.BuildWorldMatrices(gMatrixIdentity);
        mPose.ConvertFromZephyrPose(mZephyrSkeleton);
    }

    if (bTriggered)
    {
        mTimeSinceLastTriggered = 0.0f;
    }
    return true;
}

void EntityDoor::EnterClient()
{
    if (!NetGame::IsOneWorld())
    {
        mspDoors = &msClientDoors;
    }
}

void EntityDoor::LeaveClient()
{
    if (!NetGame::IsOneWorld())
    {
        mspDoors = &msHostDoors;
    }
}

EntityDoor* EntityDoor::Find(unsigned int uHash)
{
    return mspDoors->Find(uHash);
}

void EntityDoor::BeginIter()
{
    msDoorIter = mspDoors->Begin();
}

EntityDoor* EntityDoor::GetCurrentIter()
{
    EntityDoor* pDoor = msDoorIter;
    if (pDoor != mspDoors->End())
    {
        return pDoor;
    }
    return 0;
}

void EntityDoor::IncrementIter()
{
    ++msDoorIter;
}

EntityDoorClass::EntityDoorClass(EntityDoorClass* pBase, unsigned int uHash)
    : EntityPropClass(pBase, uHash)
{
    mAnimObj = pBase->mAnimObj;
    mAnimation = pBase->mAnimation;
    memcpy(mAnimationTriggers, pBase->mAnimationTriggers, sizeof(mAnimationTriggers));
}

EntityDoorClass::~EntityDoorClass()
{
}

bool EntityDoorClass::InitAnimations(const char* pszName)
{
    mAnimObj = RedAnimation::Find(PblHash(pszName));
    return mAnimObj ? true : false;
}

void EntityDoorClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x323f7450:
        mOpenSound.SetID(pszValue, false, false);
        break;

    case 0x4fcf4562:
        mCloseSound.SetID(pszValue, false, false);
        break;

    case 0x027b5cb2:
        mLockedSound.SetID(pszValue, false, false);
        break;

    case 0x1d56b73b:
    {
        char acName[256];
        float fRadius;
        sscanf(pszValue, "%s %f", acName, &fRadius);
        for (int i = 0; i < 3; i++)
        {
            if (!mAnimationTriggers[i].mTriggerPoint)
            {
                mAnimationTriggers[i].mTriggerPoint = PblTEMPHash(acName);
                mAnimationTriggers[i].mTriggerRadius = fRadius;
                break;
            }
        }
        break;
    }

    case 0xe145ee5d:
        if (mAnimObj)
        {
            mAnimation = (ZephyrAnim*)mAnimObj->FindAnimation(pszValue);
        }
        break;

    case 0x98557a5e:
        InitAnimations(pszValue);
        break;

    default:
        EntityPropClass::SetProperty(uProperty, pszValue);
        break;
    }
}

EntityClass* EntityDoorClass::Derive(unsigned int uHash)
{
    return new EntityDoorClass(this, uHash);
}

Entity* EntityDoorClass::Build(const EntityDesc& desc)
{
    EntityDoor* pDoor = new EntityDoor(this, desc);
    pDoor->AddStaticToCollisionManager();
    pDoor->ActivateThread(0, PER_LOCAL_TURN);
    pDoor->BuildEffects();
    return pDoor;
}
