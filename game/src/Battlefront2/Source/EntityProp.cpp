#include "PebbleFL/Common/PblMath.h"
#include "GameSoundEngine.h"
#include "EntityProp.h"
#include "PebbleFL/Common/PblVector.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <d3dx9math.h>

#include "Cloth.h"
#include "CollisionBody.h"
#include "CollisionManager.h"
#include "CollisionMesh.h"
#include "CollisionObject.h"
#include "CollisionPrimitive.h"
#include "EntityLight.h"
#include "GameModel.h"
#include "RedEngineFL/Application/pc/pcRedShadowProxy.h"
#include "NetGame.h"
#include "ProceduralAnimation.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblRandom.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Application/pc/pcRedShadowProxy.h"
#include "RedEngineFL/Graphics/RedModel.h"

static unsigned int sTerrainCollisionMask;

static unsigned int sTargetableCollisionMask;

static unsigned int sSoftCollisionMask;

static unsigned int sRigidCollisionMask;

static unsigned int sOrdnanceCollisionMask;

static unsigned int sStaticCollisionMask;

static EntityClass* sPendingAttachedOdfClass;

PblHash EntityProp::rttiHashEntityProp("EntityProp");

const char EntityProp::rttiNameEntityProp[] = "EntityProp";

PblHash EntityPropClass::rttiHashEntityPropClass("EntityPropClass");

const char EntityPropClass::rttiNameEntityPropClass[] = "EntityPropClass";

const PblMatrix& EntityProp::GetBBoxMatrix() const
{
    return mMatrix;
}

const PblBox& EntityProp::GetBBox() const
{
    return GetModel()->_mModel->_TotalBoundingBox;
}

void ConvertHSVtoRGB(float* pR, float* pG, float* pB, float fH, float fS, float fV)
{
    fH *= 6.0f;
    if (fS == 0.0f)
    {
        *pB = fV;
        *pG = fV;
        *pR = fV;
        return;
    }

    int i = (int)fH;
    float f = fH - (float)i;
    float p = fV * (1.0f - fS);
    float q = fV * (1.0f - fS * f);
    float t = fV * (1.0f - fS * (1.0f - f));

    switch (i)
    {
    case 0:
        *pR = fV;
        *pG = t;
        *pB = p;
        break;
    case 1:
        *pR = q;
        *pG = fV;
        *pB = p;
        break;
    case 2:
        *pR = p;
        *pG = fV;
        *pB = t;
        break;
    case 3:
        *pR = p;
        *pG = q;
        *pB = fV;
        break;
    case 4:
        *pR = t;
        *pG = p;
        *pB = fV;
        break;
    default:
        *pR = fV;
        *pG = p;
        *pB = q;
        break;
    }
}

EntityProp::EntityProp(EntityPropClass* pClass, const EntityDesc& desc)
    : EntityGeometry(pClass, desc, COLL_STATIC, &pClass->mModel->_mLodData)
{
    mMoving = false;
    mClass = pClass;

    PblVector3 vMin;
    PblVector3 vMax;
    vMin.x = FLT_MAX;
    vMin.y = FLT_MAX;
    vMin.z = FLT_MAX;
    vMax.x = -FLT_MAX;
    vMax.y = -FLT_MAX;
    vMax.z = -FLT_MAX;
    bool bHaveBody = false;
    CollisionModel* pCollisionModel = mCollisionModel;
    for (int i = 0; i < pCollisionModel->GetNumBodies(); ++i)
    {
        CollisionBody* pBody = pCollisionModel->GetBody(i);
        if (!pBody)
        {
            continue;
        }
        bHaveBody = true;
        if (pBody->bIsMesh)
        {
            CollisionMesh* pMesh = ((CollisionBodyMesh*)pBody)->mMesh;
            PblBox bodyBox = pMesh->GetWorldspaceAABB(pBody->GetWorldMatrix(mMatrix, 0));
            vMin.x = bodyBox._vMin.x > vMin.x ? vMin.x : bodyBox._vMin.x;
            vMin.y = bodyBox._vMin.y > vMin.y ? vMin.y : bodyBox._vMin.y;
            vMin.z = bodyBox._vMin.z > vMin.z ? vMin.z : bodyBox._vMin.z;
            vMax.x = vMax.x > bodyBox._vMax.x ? vMax.x : bodyBox._vMax.x;
            vMax.y = vMax.y > bodyBox._vMax.y ? vMax.y : bodyBox._vMax.y;
            vMax.z = vMax.z > bodyBox._vMax.z ? vMax.z : bodyBox._vMax.z;
        }
        else
        {
            PblBox bodyBox = ((CollisionBodyPrimitive*)pBody)->mPrimitive.GetWorldspaceAABB(
                pBody->GetWorldMatrix(mMatrix, 0));
            vMin.x = bodyBox._vMin.x > vMin.x ? vMin.x : bodyBox._vMin.x;
            vMin.y = bodyBox._vMin.y > vMin.y ? vMin.y : bodyBox._vMin.y;
            vMin.z = bodyBox._vMin.z > vMin.z ? vMin.z : bodyBox._vMin.z;
            vMax.x = vMax.x > bodyBox._vMax.x ? vMax.x : bodyBox._vMax.x;
            vMax.y = vMax.y > bodyBox._vMax.y ? vMax.y : bodyBox._vMax.y;
            vMax.z = vMax.z > bodyBox._vMax.z ? vMax.z : bodyBox._vMax.z;
        }
    }
    if (bHaveBody)
    {
        mAABB._vMin = vMin;
        mAABB._vMax = vMax;
    }

    float fHalfX = (mAABB._vMax.x - mAABB._vMin.x) * 0.5f;
    float fHalfZ = (mAABB._vMax.z - mAABB._vMin.z) * 0.5f;
    float f2dRadius = PblMath::Sqrt(fHalfX * fHalfX + 0.0f + fHalfZ * fHalfZ);
    if (GetCollisionRadius() > f2dRadius)
    {
        Set2DCollisionRadius(f2dRadius);
    }
    SetTestBBox(GetCollisionRadius() > 1.0f);
    AddToScene();

    mShadowProxy = 0;
    const RedModel* pRedModel = mModel->GetRedModel(0);
    if (pRedModel && pRedModel->_pStencilShadow)
    {
        mShadowProxy = new RedShadowProxy;
        mShadowProxy->BuildData(mModel->GetRedModel(0), &mMatrix, GetCollisionRadius(),
                                GetCollisionCenter());
    }

    const RedColor& cMin = pClass->mGeometryColorMin;
    const RedColor& cMax = pClass->mGeometryColorMax;
    PblVector4 vColor;
    float fRandA = PblRandom::_Global.GetFloat();
    float fRandB = PblRandom::_Global.GetFloat();
    float fRandG = PblRandom::_Global.GetFloat();
    float fRandR = PblRandom::_Global.GetFloat();
    vColor.w = (cMax.a - cMin.a) * fRandA + cMin.a;
    vColor.z = (cMax.b - cMin.b) * fRandB + cMin.b;
    vColor.y = (cMax.g - cMin.g) * fRandG + cMin.g;
    vColor.x = (cMax.r - cMin.r) * fRandR + cMin.r;
    if (pClass->mUseHSVFlag)
    {
        ConvertHSVtoRGB(&vColor.x, &vColor.y, &vColor.z, vColor.x, vColor.y, vColor.z);
    }
    mGeometryColor.r = (unsigned char)(int)vColor.x;
    mGeometryColor.g = (unsigned char)(int)vColor.y;
    mGeometryColor.b = (unsigned char)(int)vColor.z;
    mGeometryColor.a = (unsigned char)(int)vColor.w;

    for (unsigned int i = 0; i < mModel->mClothCount; ++i)
    {
        EntityClass* pClothClass = EntityClass::Find(mModel->mClothList[i]);
        if (pClothClass)
        {
            mClothPiece[i] = (EntityCloth*)pClothClass->Build(desc);
        }
    }

    PAAnimationGroup::GeometryCreated(desc.mNameId, this, mMatrix);

    PblVector3 vOffset;
    D3DXVec3TransformNormal((D3DXVECTOR3*)&vOffset, (const D3DXVECTOR3*)&mClass->mSoundOffset,
                            (const D3DXMATRIX*)&mMatrix);
    const PblVector3& vPos = mMatrix.GetTranslation();
    mPrevPos = PblVector3(vOffset.x + vPos.x, vOffset.y + vPos.y, vOffset.z + vPos.z);
}

void EntityProp::Kill()
{
    CollisionObject::RemoveFromCollisionManager();
    Deactivate();
}

EntityProp::~EntityProp()
{
    for (unsigned int i = 0; i < mModel->mClothCount; ++i)
    {
        delete mClothPiece[i];
    }
    delete mShadowProxy;
}

void EntityProp::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty != 0xb2e7fe34  )
    {
        reinterpret_cast<EntityGeometry*>(this)->EntityGeometry::SetProperty(uProperty, pszValue);
        return;
    }

    int r, g, b, a;
    sscanf(pszValue, "%i %i %i %i", &r, &g, &b, &a);
    mGeometryColor.r = (unsigned char)r;
    mGeometryColor.g = (unsigned char)g;
    mGeometryColor.b = (unsigned char)b;
    mGeometryColor.a = (unsigned char)a;
}

void EntityProp::RecalculateAABB()
{
    const PblBox& modelBox = mModel->_mModel->_TotalBoundingBox;
    mAABB = modelBox.GetTransformedBox(mMatrix);
}

void EntityProp::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    if (!((const EntityPropClass*)mEntityClass)->m_bDynamicLighting)
    {
        uiFlags |= 0x80;
    }
    else
    {
        uiFlags &= ~0x80;
    }
    if (mShadowProxy && mShadowProxy->IsInScene())
    {
        uiFlags &= ~0x10000;
    }

    mModel->Render(ucViewport, fDist, &mMatrix, NULL, mGeometryColor, uiFlags | 0x1000000, NULL);

    for (unsigned int i = 0; i < mModel->mClothCount; ++i)
    {
        if (mClothPiece[i])
        {
            mClothPiece[i]->Render(mMatrix, NULL, ucViewport,
                                   RedColor(RedColor::WHITE, (unsigned char)(int)(fDist * 255.0f)),
                                   uiFlags, 1);
        }
    }

    if (((const EntityPropClass*)mEntityClass)->mReflected && !(uiFlags & 0x200000))
    {
        PblMatrix mReflection;
        if (FLRenderer::IsReflected(*(const PblVector3*)&_Sphere, _Sphere.w, mReflection, false))
        {
            PblMatrix mWorld;
            mWorld = mMatrix * mReflection;
            mReflection = mWorld;
            mModel->Render(ucViewport, fDist, &mReflection, NULL, mGeometryColor,
                           (uiFlags & ~0x10000) | 0x10000100, NULL);
        }
    }

    if (!GameSoundEngine::DeferCall(UpdateSoundCall, this))
    {
        UpdateSound();
    }
}

void EntityProp::UpdateSound()
{
    bool movementSounds = mClass->mStopMovementSound.GetProperties() ||
                           mClass->mStartMovementSound.GetProperties() ||
                           mClass->mAttachedSoundOnlyMoving;
    if (!mClass->mAttachedSound.GetProperties() && !movementSounds)
    {
        return;
    }

    PblVector3 pos = mMatrix.GetTranslation() + mMatrix.ApplyRotation(mClass->mSoundOffset);
    float moveDist = movementSounds ? LengthEst(pos - mPrevPos) : 0.0f;

    mPrevPos = Interpolate(mPrevPos, pos, 0.5f);

    if (mAttachedSound.GetPlaying())
    {
        mAttachedSound.Update(&mClass->mAttachedSound, &mPrevPos, 0);
    }
    else if (!mClass->mAttachedSoundOnlyMoving)
    {
        mAttachedSound.Play(&mClass->mAttachedSound, &mPrevPos, 0, true);
    }

    if (mMoving)
    {
        if (moveDist < 0.0001f)
        {
            mClass->mStopMovementSound.Play(&mPrevPos, 0, false, true);
            if (mClass->mAttachedSoundOnlyMoving &&
                !(mAttachedSound.GetPlaying()))
            {
                mAttachedSound.Play(&mClass->mAttachedSound, &mPrevPos, 0, true);
            }
            mMoving = false;
        }
    }
    else if (moveDist > 0.0001f)
    {
        mClass->mStartMovementSound.Play(&mPrevPos, 0, false, true);
        if (mClass->mAttachedSoundOnlyMoving)
        {
            mAttachedSound.Stop(true);
        }
        mMoving = true;
    }
}

EntityPropClass::EntityPropClass(unsigned int uHash)
    : EntityGeometryClass(uHash)
{
    if (mNetIndex != -1)
    {
        --sCounter;
        mNetIndex = -1;
    }

    mSoundOffset.z = 0.0f;
    mSoundOffset.y = 0.0f;
    mSoundOffset.x = 0.0f;
    mUseHSVFlag = false;
    mReflected = false;
    mAttachedSoundOnlyMoving = false;

    RedColor kWhite;
    kWhite.b = 0xFF;
    kWhite.g = 0xFF;
    kWhite.r = 0xFF;
    kWhite.a = 0xFF;
    mGeometryColorMax = kWhite;
    mGeometryColorMin = kWhite;

    mLODClass = 0;
    m_bDynamicLighting = false;
    mDestroyedModel = 0;
    mLowResModel = 0;
    mAttachedOdfs = 0;
    mNumAttachedOdfs = 0;
    mSwingAmount = 0.004f;
    mSwingSpeed = 0.0f;
}

EntityPropClass::~EntityPropClass()
{
    delete[] mAttachedOdfs;
}

EntityPropClass::EntityPropClass(EntityPropClass* pBase, unsigned int uHash)
    : EntityGeometryClass(pBase, uHash)
{
    if (mNetIndex != -1)
    {
        --sCounter;
        mNetIndex = -1;
    }

    m_bDynamicLighting = pBase->m_bDynamicLighting;
    mDestroyedModel = pBase->mDestroyedModel;
    mLowResModel = pBase->mLowResModel;
    mNumAttachedOdfs = pBase->mNumAttachedOdfs;
    if (mNumAttachedOdfs > 0)
    {
        mAttachedOdfs = new AttachedOdfData[16];
        memcpy(mAttachedOdfs, pBase->mAttachedOdfs, mNumAttachedOdfs * sizeof(AttachedOdfData));
    }
    else
    {
        mAttachedOdfs = 0;
    }
    mGeometryColorMin = pBase->mGeometryColorMin;
    mGeometryColorMax = pBase->mGeometryColorMax;
    mUseHSVFlag = pBase->mUseHSVFlag;
    mSwingAmount = pBase->mSwingAmount;
    mSwingSpeed = pBase->mSwingSpeed;
    mReflected = pBase->mReflected;
    FoleyFXCollideeClass::mGroup = pBase->GetFoleyFXGroup();
    FoleyFXColliderClass::mClassID = pBase->GetFoleyFXClassID();
    mAttachedSoundOnlyMoving = pBase->mAttachedSoundOnlyMoving;
    mAttachedSound = pBase->mAttachedSound;
    mStartMovementSound = pBase->mStartMovementSound;
    mStopMovementSound = pBase->mStopMovementSound;
    mSoundOffset = pBase->mSoundOffset;
}

void EntityPropClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x0df468ca:
        mLowResModel = const_cast<RedModel*>(RedModel::Find(PblHash(pszValue)));
        mModel->_mLod[3] = mLowResModel;
        break;

    case 0x1b2cc185:
        mStartMovementSound.SetID(pszValue, false, false);
        break;
    case 0x2f78e0b7:
        mStopMovementSound.SetID(pszValue, false, false);
        break;
    case 0xf350b4e5:
        mAttachedSound.SetID(pszValue, false, false);
        break;

    case 0x35b1cfc2:
    {
        int r, g, b, a;
        sscanf(pszValue, "%i %i %i %i", &r, &g, &b, &a);
        mGeometryColorMax.r = (unsigned char)r;
        mGeometryColorMax.g = (unsigned char)g;
        mGeometryColorMax.b = (unsigned char)b;
        mGeometryColorMax.a = (unsigned char)a;
        break;
    }
    case 0x3f9cc4c8:
    {
        int r, g, b, a;
        sscanf(pszValue, "%i %i %i %i", &r, &g, &b, &a);
        mGeometryColorMin.r = (unsigned char)r;
        mGeometryColorMin.g = (unsigned char)g;
        mGeometryColorMin.b = (unsigned char)b;
        mGeometryColorMin.a = (unsigned char)a;
        break;
    }

    case 0x3be7b80a:
        if (!sPendingAttachedOdfClass)
        {
            EntityGeometryClass::SetProperty(uProperty, pszValue);
        }
        else if (mNumAttachedOdfs < 16)
        {
            if (mNumAttachedOdfs == 0)
            {
                mAttachedOdfs = new AttachedOdfData[16];
            }
            mAttachedOdfs[mNumAttachedOdfs].mClass = sPendingAttachedOdfClass;
            mAttachedOdfs[mNumAttachedOdfs].mDistance = -1.0f;
            char acBone[260];
            sscanf(pszValue, "%s %f", acBone, &mAttachedOdfs[mNumAttachedOdfs].mDistance);
            const RedModel* pRedModel = mModel->GetRedModel(0);
            if (pRedModel->GetBoneMatrix(PblTEMPHash(acBone), mAttachedOdfs[mNumAttachedOdfs].mMatrix))
            {
                ++mNumAttachedOdfs;
            }
        }
        break;

    case 0x47c86b4a:
    {
        mModel = const_cast<GameModel*>(GameModel::Find(PblHash(pszValue)));
        if (mModel && mModel->_mModel->_BoundingSphere.w > 10.0f)
        {
            mLODClass = 1;
        }

        CollisionBodyPrimitive* pPrimitive;
        int i = 0;
        do
        {
            char acName[128];
            _snprintf(acName, 127, "%s%d", pszValue, i);
            acName[127] = 0;
            pPrimitive = CollisionBodyPrimitive::_HashTable.Find(PblHash(acName));
            if (pPrimitive)
            {
                mCollisionModel.AddBody(pPrimitive);
            }
            ++i;
        } while (pPrimitive);

        const CollisionMesh* pMesh = CollisionMesh::Find(PblHash(pszValue));
        if (pMesh)
        {
            mCollisionModel.AddBody(new CollisionBodyMesh(pMesh, "CollisionMesh", gMatrixIdentity, 0));
        }

        sTerrainCollisionMask = 0;
        sStaticCollisionMask = 0;
        sRigidCollisionMask = 0;
        sSoftCollisionMask = 0;
        sOrdnanceCollisionMask = 0;
        sTargetableCollisionMask = 0;
        break;
    }

    case 0x5dc6e917:
        mDestroyedModel = const_cast<RedModel*>(RedModel::Find(PblHash(pszValue)));
        if (mModel && mModel->_mModel->_BoundingSphere.w > 10.0f)
        {
            mLODClass = 1;
        }
        break;

    case 0x5dfdc07f:
    {
        unsigned int uName = PblHash(pszValue);
        if (uName == 0xada7afdb   || uName == 0x5c6e1222  )
        {
            sSoftCollisionMask = 0;
            mCollisionModel.SetCollisionMask(COLL_SOFT, CollisionMask(0));
        }
        else
        {
            int iMaskId = mCollisionModel.GetMaskId(uName);
            if (iMaskId >= 0)
            {
                sSoftCollisionMask |= 1 << iMaskId;
                mCollisionModel.SetCollisionMask(COLL_SOFT, CollisionMask(sSoftCollisionMask));
            }
        }
        break;
    }

    case 0x6a6c7e0d:
        sPendingAttachedOdfClass = 0;
        EntityGeometryClass::SetProperty(uProperty, pszValue);
        break;

    case 0x6d8fe606:
        mCollisionModel.mDenyFlyerLand = atoi(pszValue) != 0;
        break;

    case 0x8123a629:
        mUseHSVFlag = true;
        break;

    case 0x827eb1c9:
    {
        size_t uLength = strlen(pszValue);
        if (uLength)
        {
            if (!_strnicmp(pszValue, "dynamic", uLength))
            {
                m_bDynamicLighting = true;
            }
            else if (!_strnicmp(pszValue, "static", uLength))
            {
                m_bDynamicLighting = false;
            }
        }
        break;
    }

    case 0x862be6b4:
        sscanf(pszValue, "%f", &mSwingSpeed);
        break;
    case 0xbebced85:
        sscanf(pszValue, "%f", &mSwingAmount);
        break;

    case 0x9828f43f:
    {
        int iMaskId = mCollisionModel.GetMaskId(PblHash(pszValue));
        if (iMaskId >= 0)
        {
            sStaticCollisionMask |= 1 << iMaskId;
            mCollisionModel.SetCollisionMask(COLL_STATIC, CollisionMask(sStaticCollisionMask));
        }
        break;
    }

    case 0xa9d0d48b:
    {
        sPendingAttachedOdfClass = 0;
        EntityClass* pClass = EntityClass::Find(PblHash(pszValue));
        if (pClass)
        {
            if (pClass->IsRtti(EntityLightClass::GetRtti()))
            {
                EntityGeometryClass::SetProperty(uProperty, pszValue);
            }
            else
            {
                sPendingAttachedOdfClass = pClass;
            }
        }
        break;
    }

    case 0xafe693ce:
    {
        int iMaskId = mCollisionModel.GetMaskId(PblHash(pszValue));
        if (iMaskId >= 0)
        {
            sTerrainCollisionMask |= 1 << iMaskId;
            mCollisionModel.SetCollisionMask(COLL_TERRAIN, CollisionMask(sTerrainCollisionMask));
        }
        break;
    }

    case 0xba67f8d2:
        mAttachedSoundOnlyMoving = atol(pszValue) != 0;
        break;

    case 0xc3f25cbb:
    {
        int iMaskId = mCollisionModel.GetMaskId(PblHash(pszValue));
        if (iMaskId >= 0)
        {
            sRigidCollisionMask |= 1 << iMaskId;
            mCollisionModel.SetCollisionMask(COLL_RIGID, CollisionMask(sRigidCollisionMask));
            CollisionMask softMask = mCollisionModel.GetCollisionMask(COLL_SOFT);
            CollisionMask ordnanceMask = mCollisionModel.GetCollisionMask(COLL_ORDNANCE);
            softMask.ClearId(iMaskId);
            ordnanceMask.ClearId(iMaskId);
            mCollisionModel.SetCollisionMask(COLL_SOFT, softMask);
            mCollisionModel.SetCollisionMask(COLL_ORDNANCE, ordnanceMask);
        }
        break;
    }

    case 0xcb00fa3b:
    {
        int iReflected = 0;
        sscanf(pszValue, "%i", &iReflected);
        mReflected = iReflected != 0;
        break;
    }

    case 0xd23dbaf8:
    {
        int iMaskId = mCollisionModel.GetMaskId(PblHash(pszValue));
        if (iMaskId >= 0)
        {
            sTargetableCollisionMask |= 1 << iMaskId;
            mCollisionModel.SetCollisionMask(COLL_TARGETABLE, CollisionMask(sTargetableCollisionMask));
        }
        break;
    }

    case 0xd9d02e03:
        mCollisionModel.mDeathOnFlyerLand = atoi(pszValue) != 0;
        break;

    case 0xde5365a1:
    {
        unsigned int uName = PblHash(pszValue);
        if (uName == 0xada7afdb   || uName == 0x5c6e1222  )
        {
            sRigidCollisionMask = 0;
            mCollisionModel.SetCollisionMask(COLL_RIGID, CollisionMask(0));
        }
        else
        {
            int iMaskId = mCollisionModel.GetMaskId(uName);
            if (iMaskId >= 0)
            {
                sRigidCollisionMask |= 1 << iMaskId;
                mCollisionModel.SetCollisionMask(COLL_RIGID, CollisionMask(sRigidCollisionMask));
            }
        }
        break;
    }

    case 0xe6dedb8f:
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mSoundOffset.x = x;
        mSoundOffset.y = y;
        mSoundOffset.z = z;
        break;
    }

    case 0xf31d1478:
        mCollisionModel.mUseVehicleCollisionAgainstFlyers = true;
        break;

    case 0xfb2bdf07:
    {
        unsigned int uName = PblHash(pszValue);
        if (uName == 0xada7afdb   || uName == 0x5c6e1222  )
        {
            sOrdnanceCollisionMask = 0;
            mCollisionModel.SetCollisionMask(COLL_ORDNANCE, CollisionMask(0));
        }
        else
        {
            int iMaskId = mCollisionModel.GetMaskId(uName);
            if (iMaskId >= 0)
            {
                sOrdnanceCollisionMask |= 1 << iMaskId;
                mCollisionModel.SetCollisionMask(COLL_ORDNANCE, CollisionMask(sOrdnanceCollisionMask));
            }
        }
        break;
    }

    case 0x07d00083:
    case 0x330acaab:
    case 0x7cdccf2a:
    case 0x8cf29543:
    case 0xfec8cea9:
    {
        char acName[32];
        char acType[32];
        char acParent[32];
        float x, y, z, a, b, c;
        sscanf(pszValue, "%s %s %s %f %f %f %f %f %f", acName, acType, acParent, &x, &y, &z, &a, &b, &c);

        PblMatrix matrix = gMatrixIdentity;
        matrix.m[3][0] = x;
        matrix.m[3][1] = y;
        matrix.m[3][2] = z;
        matrix.m[3][3] = 1.0f;

        CollisionPrimitive primitive;
        switch (PblTEMPHash(acType))
        {
        case 0x1ccafdcc:
            primitive.SetBox(a, b, c, -1.0f);
            break;
        case 0x4a182b8f:
            primitive.SetCylinder(a, b);
            break;
        case 0x73f51491:
            primitive.SetAACylinder(a, b);
            break;
        default:
            primitive.SetSphere(a);
            break;
        }

        CollisionMask terrainMask = mCollisionModel.GetCollisionMask(COLL_TERRAIN);
        CollisionMask staticMask = mCollisionModel.GetCollisionMask(COLL_STATIC);
        CollisionMask rigidMask = mCollisionModel.GetCollisionMask(COLL_RIGID);
        CollisionMask softMask = mCollisionModel.GetCollisionMask(COLL_SOFT);
        CollisionMask ordnanceMask = mCollisionModel.GetCollisionMask(COLL_ORDNANCE);

        mCollisionModel.AddBody(new CollisionBodyPrimitive(primitive, acName, matrix, PblTEMPHash(acParent)));

        int iMaskId = mCollisionModel.GetMaskId(PblHash(acName));
        if (iMaskId >= 0)
        {
            switch (uProperty)
            {
            case 0x7cdccf2a:   terrainMask.SetId(iMaskId); break;
            case 0x07d00083:   softMask.SetId(iMaskId); break;
            case 0x330acaab:   ordnanceMask.SetId(iMaskId); break;
            case 0x8cf29543:   staticMask.SetId(iMaskId); break;
            case 0xfec8cea9:   rigidMask.SetId(iMaskId); break;
            }
            mCollisionModel.SetCollisionMask(COLL_TERRAIN, terrainMask);
            mCollisionModel.SetCollisionMask(COLL_STATIC, staticMask);
            mCollisionModel.SetCollisionMask(COLL_RIGID, rigidMask);
            mCollisionModel.SetCollisionMask(COLL_SOFT, softMask);
            mCollisionModel.SetCollisionMask(COLL_ORDNANCE, ordnanceMask);
        }
        break;
    }

    default:
        if (!FoleyFXCollideeClass::SetProperty(uProperty, pszValue) &&
            !FoleyFXColliderClass::SetProperty(uProperty, pszValue))
        {
            EntityGeometryClass::SetProperty(uProperty, pszValue);
        }
        break;
    }
}

EntityClass* EntityPropClass::Derive(unsigned int uHash)
{
    return new EntityPropClass(uHash);
}

Entity* EntityPropClass::Build(const EntityDesc& desc)
{
    if (!mModel)
    {
        return 0;
    }

    EntityProp* pProp = new EntityProp(this, desc);
    if (pProp)
    {
        ((CollisionObject*)pProp)->AddStaticToCollisionManager();
        if (!NetGame::IsEnabled() || !NetGame::IsClient())
        {
            for (int i = 0; i < mNumAttachedOdfs; ++i)
            {
                EntityDesc attachDesc;
                PblMatrix matrix;
                matrix = mAttachedOdfs[i].mMatrix * desc.mMatrix;
                attachDesc.mMatrix = matrix;
                Entity* pEntity = mAttachedOdfs[i].mClass->Build(attachDesc);
                if (pEntity && mAttachedOdfs[i].mDistance > -0.0001f)
                {
                    char acDistance[20];
                    _snprintf(acDistance, 19, "%f", mAttachedOdfs[i].mDistance);
                    acDistance[19] = 0;
                    pEntity->SetProperty(0xe6915cf6  , acDistance);
                }
            }
            ((EntityGeometry*)pProp)->BuildEffects();
        }
    }
    return (Entity*)pProp;
}
