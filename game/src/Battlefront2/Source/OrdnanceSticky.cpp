#include "PebbleFL/Common/PblMath.h"
#include <d3dx9math.h>
#include "OrdnanceSticky.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>

#include "CollisionManager.h"
#include "CollisionModel.h"
#include "Damageable.h"
#include "GameObject.h"
#include "GameLoop.h"
#include "NetGame.h"
#include "NetPredict.h"
#include "StickInfo.h"
#include "RedEngineFL/Application/RedWater.h"
#include "RedEngineFL/Graphics/RedModel.h"

extern bool netIsLateTurn;
extern bool netFrameLock;
extern PblVector3 gVectorZero;

namespace AIUtil
{

    void GrenadeAlert(const PblVector3& vPos, const GameObject* pObject, float* pBeginTime,
                      float* pLastEventTime);
}

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

namespace
{

    Damageable* AsDamageable(GameObject* pObject)
    {
        return (Damageable*)pObject;
    }

    inline unsigned int GameObjectHandleId(const GameObject* pObject)
    {
        return pObject->GetHandleId();
    }
}

PblHash OrdnanceSticky::rttiHashOrdnanceSticky("OrdnanceSticky");

const char OrdnanceSticky::rttiNameOrdnanceSticky[] = "OrdnanceSticky";

PblHash OrdnanceStickyClass::rttiHashOrdnanceStickyClass("OrdnanceStickyClass");

const char OrdnanceStickyClass::rttiNameOrdnanceStickyClass[] = "OrdnanceStickyClass";

OrdnanceStickyClass::OrdnanceStickyClass(unsigned int uHash)
    : OrdnanceShellClass(uHash)
{
    mStartTimerOnContact = true;
    mAlignVertical = true;
    mStickTypes = -1;
}

OrdnanceStickyClass::OrdnanceStickyClass(OrdnanceStickyClass* pBase, unsigned int uHash)
    : OrdnanceShellClass(pBase, uHash)
{
    mSoundCollisionWater = pBase->mSoundCollisionWater;
    mSoundCollisionLeaf = pBase->mSoundCollisionLeaf;
    mSoundCollisionOther = pBase->mSoundCollisionOther;
    mStartTimerOnContact = pBase->mStartTimerOnContact;
    mAlignVertical = pBase->mAlignVertical;
    mStickTypes = pBase->mStickTypes;
}

void OrdnanceStickyClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x2297E47D:
        mSoundCollisionWater.SetID(pszValue, false, false);
        break;
    case 0xB8C524F1:
        mSoundCollisionLeaf.SetID(pszValue, false, false);
        break;
    case 0xEDC6251A:
        mSoundCollisionOther.SetID(pszValue, false, false);
        break;
    case 0x0D0CDE2B:
        mStartTimerOnContact = atoi(pszValue) != 0;
        break;
    case 0xDB873344:
        mAlignVertical = atoi(pszValue) != 0;
        break;
    case 0xD3913CC2:
        mStickTypes = atoi(pszValue) ? -1 : 0;
        break;
    case 0x01E9CAEA:
        if (atoi(pszValue))
        {
            mStickTypes |= 0x1;
        }
        else
        {
            mStickTypes &= ~0x1;
        }
        break;
    case 0xD1B49B73:
        if (atoi(pszValue))
        {
            mStickTypes |= 0x2;
        }
        else
        {
            mStickTypes &= ~0x2;
        }
        break;
    case 0x3B3F45B7:
        if (atoi(pszValue))
        {
            mStickTypes |= 0x4;
        }
        else
        {
            mStickTypes &= ~0x4;
        }
        break;
    case 0x9B4AF9ED:
        if (atoi(pszValue))
        {
            mStickTypes |= 0x8;
        }
        else
        {
            mStickTypes &= ~0x8;
        }
        break;
    case 0x7449C0B3:
        if (atoi(pszValue))
        {
            mStickTypes |= 0x10;
        }
        else
        {
            mStickTypes &= ~0x10;
        }
        break;
    case 0xAD9C5FA5:
        if (atoi(pszValue))
        {
            mStickTypes |= 0x20;
        }
        else
        {
            mStickTypes &= ~0x20;
        }
        break;
    case 0xA8A2AFF4:
        if (atoi(pszValue))
        {
            mStickTypes |= 0x40;
        }
        else
        {
            mStickTypes &= ~0x40;
        }
        break;
    case 0x95706D30:
        if (atoi(pszValue))
        {
            mStickTypes |= 0x80000000;
        }
        else
        {
            mStickTypes &= ~0x80000000;
        }
        break;
    default:
        OrdnanceShellClass::SetProperty(uProperty, pszValue);
        break;
    }
}

OrdnanceClass* OrdnanceStickyClass::Derive(unsigned int uHash)
{
    return new OrdnanceStickyClass(this, uHash);
}

Ordnance* OrdnanceStickyClass::Build(const OrdnanceDesc& desc)
{
    if (Ordnance::sMemoryPool.mUsed >= Ordnance::sMemoryPool.mCount)
    {
        return 0;
    }

    OrdnanceSticky* pSticky = new OrdnanceSticky(this, desc);
    pSticky->ActivateThread(-40, PER_LOCAL_TURN);
    pSticky->AddOrdnanceToCollisionManager();
    return pSticky;
}

OrdnanceSticky::OrdnanceSticky(OrdnanceStickyClass* pClass, const OrdnanceDesc& desc)
    : OrdnanceShell(pClass, desc)
{
    mStickInfo = 0;
    mNumBounces = 0;
    mDecrementLifeTime = !pClass->mStartTimerOnContact;
    mLastEventTime = -1.0f;
    mBeginTime = FLT_MAX;
}

OrdnanceSticky::~OrdnanceSticky()
{
    if (mStickInfo)
    {
        delete mStickInfo;
    }
}

bool OrdnanceSticky::Update(float fDeltaTime)
{
    if (netIsLateTurn)
    {
        return true;
    }
    if (GameLoop::GetMissionTime() > mBeginTime)
    {
        SoundEvent();
    }

    float fWaterHeight;
    if (RedWater::GetWaterHeight(mPosition, fWaterHeight) && fWaterHeight - mPosition.y > 0.0f)
    {
        mVelocity = PblVector3(0.0f, -2.0f, 0.0f);
        if (!mDecrementLifeTime)
        {
            ((OrdnanceStickyClass*)mClass)->mSoundCollisionWater.Play(&mPosition, 0, false, true);
            mDecrementLifeTime = true;
        }
    }

    if (!mStickInfo)
    {
        return OrdnanceShell::Update(fDeltaTime);
    }

    if (mStickInfo->mCollHandle.mObject &&
        GameObjectHandleId(mStickInfo->mCollHandle.mObject) != mStickInfo->mCollHandle.mSavedHandleId)
    {
        delete mStickInfo;
        mStickInfo = 0;
        return OrdnanceShell::Update(fDeltaTime);
    }

    mOldPosition = mPosition;
    mPosition = mStickInfo->mLocalPosition;
    CollisionObject* pObject = mStickInfo->mCollObject;
    CollisionModel* pModel = pObject->mCollisionModel;
    if (pModel)
    {
        PblMatrix mBody = pModel->GetWorldMatrix(mStickInfo->mCollBodyID,
                                                 pObject->GetMatrix(), pObject->GetPose());
        PblVector3 vWorld;
        D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vWorld), reinterpret_cast<const D3DXVECTOR3*>(&mPosition), reinterpret_cast<const D3DXMATRIX*>(&mBody));
        mPosition = vWorld;
    }
    SetRenderPos(mPosition);

    if (fDeltaTime != 0.0f)
    {
        mVelocity = (mPosition - mOldPosition) / fDeltaTime;
    }
    return Ordnance::Update(fDeltaTime);
}

void OrdnanceSticky::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    OrdnanceStickyClass* pClass = (OrdnanceStickyClass*)mClass;
    if (!pClass->mModel)
    {
        return;
    }

    PblMatrix mat;
    StickInfo* pStick = mStickInfo;
    if (pStick)
    {
        if (!pStick->mCollObject)
        {
            return;
        }

        {
            D3DXQUATERNION qRot;
            PblMatrix mRot;
            D3DXMatrixRotationQuaternion(reinterpret_cast<D3DXMATRIX*>(&mRot), D3DXQuaternionNormalize(&qRot, reinterpret_cast<const D3DXQUATERNION*>(&pStick->mLocalRotation)));
            mRot.SetTranslation(pStick->mLocalPosition.x, pStick->mLocalPosition.y, pStick->mLocalPosition.z, 1.0f);
            mat = mRot;
        }

        CollisionObject* pObject = mStickInfo->mCollObject;
        CollisionModel* pModel = pObject->mCollisionModel;
        if (pModel)
        {
            D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mat), reinterpret_cast<const D3DXMATRIX*>(&mat),
                               reinterpret_cast<const D3DXMATRIX*>(&pModel->GetWorldMatrix(mStickInfo->mCollBodyID,
                                                                                            pObject->GetMatrix(), pObject->GetPose())));
        }
    }
    else if (pClass->mAlignVertical)
    {
        PblVector3 vPos = mPosition;
        if (!netFrameLock && NetGame::IsEnabled() &&
            netInterpolator.GetIndex(mInterpIndex, 0, PblHandled::GetHandleId()))
        {
            netInterpolator.GetVec(mInterpIndex, vPos);
        }
        mat = gMatrixIdentity;
        mat.SetTranslation(vPos);
    }
    else
    {
        OrdnanceBullet::Render(ucViewport, fDist, uiFlags);
        return;
    }
    ((OrdnanceStickyClass*)mClass)->mModel->Render(&mat, 0, RedColor::WHITE, uiFlags, 0);
}

bool OrdnanceSticky::CheckCollision()
{
    PblVector3 vStart = GetOldPosition();
    const PblVector3& vEnd = GetPosition();
    const PblVector3 vDelta = vEnd - vStart;
    const float fDist = PblMath::Sqrt(vDelta.x * vDelta.x + vDelta.y * vDelta.y + vDelta.z * vDelta.z);
    if (fDist > 0.0f)
    {
        const float fInv = 1.0f / fDist;
        const PblVector3 vDir = vDelta * fInv;

        CollisionObject* pHitObject = 0;
        const GameObject* pIgnore = GetOwner();
        const float fLength = fDist + 0.2f;
        vStart -= vDir * 0.1f;
        PblVector3 vNormal;
        const float fHit = CollisionManager::RayHit(vStart, vDir, fLength, pHitObject, &vNormal, &pIgnore, 1,
                                                    mCheckStaticCollision ? 0x13BA : 0x132A, true);
        if (fHit < 1.0f)
        {
            const float fAlong = fHit * fLength;
            return !Collide(pHitObject, vDir * fAlong + vStart, vNormal, CollisionManager::GetLastRayHitBodyId());
        }
    }
    return true;
}

bool OrdnanceSticky::Collide(CollisionObject* pObject, const PblVector3& vPos,
                             const PblVector3& vNormal, int iBodyId)
{
    if (mBeginTime > GameLoop::GetMissionTime())
    {
        mBeginTime = GameLoop::GetMissionTime();
    }

    if (pObject->GetCollisionType() == COLL_WATER)
    {
        mVelocity = PblVector3(0.0f, -2.0f, 0.0f);
        ((OrdnanceStickyClass*)mClass)->mSoundCollisionWater.Play(&vPos, 0, false, true);
        mDecrementLifeTime = true;
        return false;
    }
    if (pObject->GetCollisionType() == COLL_LEAFPATCH)
    {
        ((OrdnanceStickyClass*)mClass)->mSoundCollisionLeaf.Play(&vPos, 0, false, true);
        return false;
    }
    ((OrdnanceStickyClass*)mClass)->mSoundCollisionOther.Play(&vPos, 0, false, true);

    bool bStick = false;
    if (pObject->GetCollisionType() == COLL_TERRAIN)
    {
        bStick = (((OrdnanceStickyClass*)mClass)->mStickTypes & 0x80000000) != 0;
    }
    else
    {
        GameObject* pVictim = pObject->GetGameObject();
        if (pVictim)
        {
            bStick = (((OrdnanceStickyClass*)mClass)->mStickTypes &
                      (1 << pVictim->mHealthType)) != 0;
            PblVector3 vDir;
            D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&mVelocity));
            pVictim->ApplyDamage(GetDamage(), vDir, vPos, iBodyId, 0xFFFFFFFF);
        }
    }

    if (bStick && StickInfo::sMemoryPool.mUsed < StickInfo::sMemoryPool.mCount)
    {
        CollisionModel* pModel = pObject->mCollisionModel;

        const PblVector3& vY = gVectorUnitY;
        const float fCrossX = vNormal.y * vY.z - vNormal.z * vY.y;
        const float fCrossY = vNormal.z * vY.x - vNormal.x * vY.z;
        const float fCrossZ = vNormal.x * vY.y - vNormal.y * vY.x;
        PblMatrix mStick(fCrossY * fCrossY + fCrossX * fCrossX + fCrossZ * fCrossZ < 0.0001f
                             ? DirectionMatrix(vNormal, gVectorUnitZ, vPos)
                             : DirectionMatrix(vNormal, gVectorUnitY, vPos));

        mStickInfo = new StickInfo;
        mStickInfo->mCollHandle = pObject->GetGameObject();
        mStickInfo->mCollObject = pObject;
        if (pModel)
        {
            PblMatrix mBody = pModel->GetWorldMatrix(iBodyId, pObject->GetMatrix(), pObject->GetPose());
            mStick *= mBody.GetInverseFast();
            mStickInfo->mCollBodyID = iBodyId;
        }
        else
        {
            mStickInfo->mCollBodyID = -1;
        }
        mStickInfo->mLocalPosition = mStick.GetTranslation();
        mStickInfo->mLocalRotation = PblQuaternion(mStick);

        mPosition = vPos + vNormal * 0.01f;
        mVelocity = gVectorZero;
        CollisionManager::RemoveOrdnance(this);
        mDecrementLifeTime = true;
        return false;
    }

    if (mNumBounces < 4)
    {
        const float fDot = DotProduct(mVelocity, vNormal);
        if (fDot < 0.0f)
        {
            const float fRebound = 0.37f;
            const float fFriction = 1.15f;
            mPosition = vPos + vNormal * 0.1f;

            mVelocity -= fDot * vNormal;
            float fSlow = -fFriction * fDot * (fRebound + 1.0f) /
                          PblMath::Sqrt(mVelocity.x * mVelocity.x + mVelocity.y * mVelocity.y +
                                        mVelocity.z * mVelocity.z);
            fSlow = fSlow < 1.0f ? fSlow : 1.0f;
            mVelocity -= mVelocity * fSlow;

            mVelocity -= (fDot * fRebound) * vNormal;
            if (mVelocity.x * mVelocity.x + mVelocity.y * mVelocity.y + mVelocity.z * mVelocity.z < 1.0f)
            {
                ++mNumBounces;
            }
        }
        else
        {
            mNumBounces = 4;
        }
    }

    if (mNumBounces >= 4)
    {
        CollisionManager::RemoveOrdnance(this);
        mGravity = 0.0f;
        mVelocity.z = 0.0f;
        mVelocity.y = 0.0f;
        mVelocity.x = 0.0f;
        mDecrementLifeTime = true;
    }
    return false;
}

void OrdnanceSticky::SoundEvent()
{
    AIUtil::GrenadeAlert(mPosition, GetOwner(), &mBeginTime, &mLastEventTime);
}

OrdnanceStickyClass::~OrdnanceStickyClass()
{
}
