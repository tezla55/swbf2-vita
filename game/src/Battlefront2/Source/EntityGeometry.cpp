#include "PebbleFL/Common/PblMath.h"
#include "EntityGeometry.h"
#include "PebbleFL/Common/PblVector.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <d3dx9math.h>

#include "AttachedEffects.h"
#include "CollisionBody.h"
#include "CollisionManager.h"
#include "CollisionMesh.h"
#include "CollisionObject.h"
#include "CollisionPrimitive.h"
#include "GameModel.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "ProceduralAnimation.h"
#include "RedEngineFL/Application/pc/pcRedDropShadow.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedStencilShadow.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Util/RedSceneObject.h"
#include "Chunk.h"
#include "RedEngineFL/Graphics/RedPose.h"
#include "NetGame.h"
#include "PebbleFL/Common/PblRandom.h"

PblHash EntityGeometryClass::rttiHashEntityGeometryClass("EntityGeometryClass");

const char EntityGeometryClass::rttiNameEntityGeometryClass[] = "EntityGeometryClass";

PblHash EntityGeometry::rttiHashEntityGeometry("EntityGeometry");

const char EntityGeometry::rttiNameEntityGeometry[] = "EntityGeometry";

void EntityGeometry::SetupPose(RedPose& pose) const
{
    mModel->GetRedModel(0)->SetupPose(pose);
}

EntityGeometry::EntityGeometry(EntityGeometryClass* pClass, const EntityDesc& desc,
                               CollisionObjectType eType, const RedLodData* pLodData)
    : EntityEx(desc.mNameId, pClass),
      CollisionObject(eType, &pClass->mCollisionModel, pClass, pClass),
      RedSceneObject(pLodData)
{
    m_pAttachedEffects = 0;
    if (pClass)
    {
        _fPriorityMod = pClass->_fPriorityMod;
        if (_fPriorityMod > 1.0f)
        {
            _fPriorityMod += 0.001f;
        }
    }
    mModel = pClass->mModel;
    mMatrix = desc.mMatrix;

    PblVector3 vCenter;
    D3DXVec3TransformCoord((D3DXVECTOR3*)&vCenter,
                           (const D3DXVECTOR3*)&mModel->_mModel->_BoundingSphere.GetCenter(),
                           (const D3DXMATRIX*)&mMatrix);
    SetCollisionCenter(vCenter);

    float fRadius = mModel->_mModel->_BoundingSphere.GetRadius();
    if (!(fRadius > pClass->mPotentialCollisionRadius))
    {
        fRadius = pClass->mPotentialCollisionRadius;
    }
    SetCollisionRadius(fRadius);
    Set2DCollisionRadius(fRadius);
    RecalculateAABB();

    const PblBox& box = mModel->_mModel->_TotalBoundingBox;
    float fDimX = box._vMax.x - box._vMin.x;
    float fDimY = box._vMax.y - box._vMin.y;
    float fDimZ = box._vMax.z - box._vMin.z;
    SetMass(fDimY * fDimX * fDimZ + 0.0001f);

    SetRenderPos(GetCollisionCenter());
    SetRenderRadius(GetCollisionRadius());

    float fSmallest = fDimZ > fDimY ? fDimY : fDimZ;
    mSmallestCollisionDim = fSmallest > fDimX ? fDimX : fSmallest;
}

EntityGeometry::~EntityGeometry()
{
    PAAnimationGroup::GeometryDeleted(this);
    delete m_pAttachedEffects;
}

void EntityGeometry::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x47c86b4a:
    {
        const GameModel* pModel = GameModel::Find(PblHash(pszValue));
        if (pModel)
        {
            SetModel(pModel);
            PblVector3 vCenter;
            D3DXVec3TransformCoord((D3DXVECTOR3*)&vCenter,
                                   (const D3DXVECTOR3*)&mModel->_mModel->_BoundingSphere.GetCenter(),
                                   (const D3DXMATRIX*)&mMatrix);
            SetCollisionCenter(vCenter);
            float fRadius = mModel->_mModel->_BoundingSphere.GetRadius();
            EntityGeometryClass* pClass = (EntityGeometryClass*)mEntityClass;
            if (!(fRadius > pClass->mPotentialCollisionRadius))
            {
                fRadius = pClass->mPotentialCollisionRadius;
            }
            SetCollisionRadius(fRadius);
            RecalculateAABB();
            SetRenderPos(GetCollisionCenter());
            SetRenderRadius(GetCollisionRadius());
        }
        break;
    }
    case 0x235baa54:
        _fPriorityMod = (float)atof(pszValue);
        break;
    case 0x6ca8a6d1:
        if (atoi(pszValue))
        {
            if (!_bActive)
            {
                Activate();
            }
        }
        else if (_bActive)
        {
            Deactivate();
        }
        break;
    case 0xbc85e3be:
        if (atoi(pszValue))
        {
            if (!IsInCollisionList())
            {
                switch (GetCollisionType())
                {
                case COLL_ITEM:     AddItemToCollisionManager(); break;
                case COLL_SOFT:     this->AddSoftToCollisionManager(); break;
                case COLL_ASTEROID: AddAsteroidToCollisionManager(); break;
                case COLL_RIGID:    this->AddRigidToCollisionManager(); break;
                case COLL_STATIC:   AddStaticToCollisionManager(); break;
                case COLL_ATTACHED: AddAttachedToCollisionManager(); break;
                case COLL_SHIELD:   AddShieldToCollisionManager(); break;
                }
            }
        }
        else if (IsInCollisionList())
        {
            RemoveFromCollisionManager();
        }
        break;
    }
}

void EntityGeometry::BuildEffects()
{
    EntityGeometryClass* pClass = (EntityGeometryClass*)mEntityClass;
    delete m_pAttachedEffects;
    m_pAttachedEffects = 0;
    if (pClass->m_pAttachedEffectsClass)
    {
        m_pAttachedEffects = pClass->m_pAttachedEffectsClass->BuildEffects(this);
    }
}

float EntityGeometry::GetSmallestCollisionDim() const
{
    if (!mModel)
    {
        return GetCollisionRadius() * 2.0f;
    }
    return mSmallestCollisionDim;
}

int EntityGeometry::GetTargetBodyID(const PblVector3& vPos, const PblVector3& vDir) const
{
    if (mCollisionModel->GetNumBodies() > 0 &&
        !mCollisionModel->GetCollisionMask(COLL_TARGETABLE).IsEmpty())
    {
        return mCollisionModel->GetTargetBodyID(vPos, vDir, mMatrix, GetPose());
    }
    return -1;
}

PblVector3 EntityGeometry::GetTargetPoint(const PblVector3& vPos, const PblVector3& vDir,
                                          int iBodyId) const
{
    if (iBodyId >= 0)
    {
        return mCollisionModel->GetWorldMatrix(iBodyId, mMatrix, GetPose()).GetTranslation();
    }

    if (mCollisionModel->GetNumBodies() > 0 &&
        !mCollisionModel->GetCollisionMask(COLL_TARGETABLE).IsEmpty())
    {
        return mCollisionModel->GetTargetPoint(vPos, vDir, mMatrix, GetPose());
    }

    PblVector3 vOffset;
    D3DXVec3TransformNormal(
        (D3DXVECTOR3*)&vOffset,
        (const D3DXVECTOR3*)&((EntityGeometryClass*)mEntityClass)->GetTargetPointOffset(),
        (const D3DXMATRIX*)&GetMatrix());
    return GetCollisionCenter() + vOffset;
}

PblVector3 EntityGeometry::GetTargetPointMissVector() const
{
    return PblVector3(0.0f, 0.0f, 0.0f);
}

bool EntityGeometry::SetupShadow(const GameObject* pObject, const GameModel* pModel, unsigned char ucLod,
                                 unsigned int& uFlags, unsigned int uShadowTexture)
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
        if (ucLod == 0 && !(uFlags & 0x220000) && pModel->GetRedModel(0)->_pStencilShadow &&
            RedStencilShadow::GetShadowEnable())
        {
            const PblVector3& vLightDir = pLight->m_vDirection;
            float fMinLength = _Sphere.w * -2.0f / vLightDir.y;
            if (fMinLength < 6.0f)
            {
                fMinLength = 6.0f;
            }
            uFlags |= 0x10000;

            PblVector3 vStart = GetRenderPos();
            PblVector3 vDir = pLight->m_vDirection;
            vStart -= vDir * (_Sphere.w * 2.0f);
            const GameObject* pIgnore = pObject;
            CollisionObject* pHit;
            float fLength = CollisionManager::RayHit(vStart, vDir, 50.0f, pHit, NULL, &pIgnore, pIgnore != NULL,
                                                     0x90, false) * 50.0f;
            if (fMinLength > fLength)
            {
                fLength = fMinLength;
            }

            float fNear, fFar, fWidth, fHeight;
            RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
            const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();
            const PblVector3 vDelta = mCamera.GetTranslation() - mCamera.GetZAxis() * fNear - GetRenderPos();
            float fReach = _Sphere.w + fLength + fWidth * 1.33f;
            RedRenderer::SetStencilShadowLength(fLength);
            RedRenderer::SetStencilShadowZFail(SquaredLength(vDelta) < fReach * fReach);
            uFlags |= 0x10000;
            return true;
        }

        uFlags &= ~0x10000;
        if (uShadowTexture)
        {
            PblVector3 vDown(-gVectorUnitY.x, -gVectorUnitY.y, -gVectorUnitY.z);
            PblVector3 vPos = GetRenderPos();
            float fRadius = GetCollisionRadius();
            if (const RedModel* pRedModel = pModel->GetRedModel(ucLod))
            {
                fRadius = pRedModel->_BoundingSphere.w;
            }
            PblVector3 vNormal = gVectorUnitY;
            const GameObject* pIgnore = pObject;
            CollisionObject* pHit;
            float fHit = CollisionManager::RayHit(vPos, vDown, 5.0f, pHit, &vNormal, &pIgnore, pIgnore != NULL,
                                                  0x90, false);
            if (fHit < 1.0f)
            {
                float fAlpha = 1.0f - RedRenderer::GetShadowIntensity();
                float fDist = fHit * 5.0f;
                PblVector3 vHit = vPos + vDown * fDist;
                const PblVector3& vDir = pLight->m_vDirection;
                PblVector3 vShadowNormal = PblVector3(0.0f, 0.8f, 0.0f) - vDir * 0.2f;
                float fStart = vPos.y - fRadius - vHit.y;
                if (-vDir.x * vShadowNormal.x - vShadowNormal.z * vDir.z > -vDir.x * vNormal.x - vNormal.z * vDir.z)
                {
                    RedDropShadowManager::AddShadow(uShadowTexture, vHit, vShadowNormal, vDir, fStart,
                                                    fStart + fRadius * 2.0f, fRadius * 2.0f, fAlpha);
                }
            }
        }
        return false;
    }
    uFlags &= ~0x10000;
    return false;
}

extern "C" int g_r0LightReuse;
void EntityGeometry::SetupLightingState(unsigned int& uFlags)
{

    const int iReuse = g_r0LightReuse;
    g_r0LightReuse = 0;
    float fRadius = GetCollisionRadius();
    const PblVector3& vCenter = GetCollisionCenter();
    PblSphere sphere;
    sphere.Set(vCenter.x, vCenter.y, vCenter.z, fRadius);
    RedRenderer::SetLightingState(*RedLight::GetLightingState(sphere, 4, (uFlags & 0x80) != 0, false, false));
    g_r0LightReuse = iReuse;
    uFlags |= 0x80000000;
}

EntityGeometryClass::EntityGeometryClass(unsigned int uHash)
    : EntityClass(uHash)
{
    _fPriorityMod = 1.0f;
    mModel = 0;

    memset(mChunkAttachPoints, 0, sizeof(mChunkAttachPoints));

    mLODClass = 1;
    mHitLocations = 0;
    mNumHitLocations = 0;

    memset(mChunkDescriptors, 0, sizeof(mChunkDescriptors));
    memset(mFullChunkCollisions, 0, sizeof(mFullChunkCollisions));

    for (int i = 0; i < kMaxChunks; ++i)
    {
        mInitialChunkSpeed[i] = -1.0f;
        mChunkVelocityFactor[i] = 1.0f;
        mChunkUpFactor[i] = 0.25f;
    }

    mPotentialCollisionRadius = 0.0f;
    m_bDynamicLighting = false;
    m_pAttachedEffectsClass = 0;
    mMaxShadowLength = -1.0f;

    mTargetPointOffset.z = 0.0f;
    mTargetPointOffset.y = 0.0f;
    mTargetPointOffset.x = 0.0f;
}

void ChunkDescriptor::Init()
{
    mMatrix.Reset();

    mVelocity.z = 0.0f;
    mVelocity.y = 0.0f;
    mVelocity.x = 0.0f;
    mModel = 0;
    mPrimitive = 0;
    mMaxTerrainCollisions = 0;
    mTerrainImpactEffect = 0;
    mPhysicsType = 0;
    mOmega.z = 0.0f;
    mOmega.y = 0.0f;
    mOmega.x = 0.0f;
    mFullCollisionModel = 0;
    mCoefficientOfRestitution = 0.0f;
    mCoefficientOfFriction = 0.0f;
    mSimpleFrictionConstant = 0.0f;
    mMinDeathCollisionSpeed = 0.0f;
    mForceZeroYAxisVelocity = false;
    memset(mTrailEffect, 0, sizeof(mTrailEffect));
    memset(mSmokeEffect, 0, sizeof(mSmokeEffect));
    memset(mTrailAttachPoints, 0, sizeof(mTrailAttachPoints));
    memset(mSmokeAttachPoints, 0, sizeof(mSmokeAttachPoints));
    mGravity = PblVector3(0.0f, -9.8f, 0.0f);
    mNoBuildingCollisions = false;
    mKeepSoldierCollisions = false;
    mLinearDamping = 0.0f;
    mAngularDamping = 0.0f;
    mMaxStaticLifetime = -1.0f;
}

static int sCurrentChunk = -1;

static int sCurrentTrail = -1;

static int sCurrentSmoke = -1;

static unsigned int sOrdnanceCollisionMask;

static unsigned int sStaticCollisionMask;

static unsigned int sTerrainCollisionMask;

static unsigned int sTargetableCollisionMask;

static unsigned int sSoftCollisionMask;

static unsigned int sRigidCollisionMask;

EntityGeometryClass::EntityGeometryClass(EntityGeometryClass* pBase, unsigned int uHash)
    : EntityClass(pBase, uHash),
      FoleyFXCollideeClass(pBase),
      FoleyFXColliderClass(pBase)
{
    _fPriorityMod = 1.0f;
    mModel = pBase->mModel;

    memcpy(mChunkDescriptors, pBase->mChunkDescriptors, sizeof(mChunkDescriptors));
    memcpy(mFullChunkCollisions, pBase->mFullChunkCollisions, sizeof(mFullChunkCollisions));
    memcpy(mChunkAttachPoints, pBase->mChunkAttachPoints, sizeof(mChunkAttachPoints));

    mLODClass = pBase->mLODClass;

    memcpy(mInitialChunkSpeed, pBase->mInitialChunkSpeed, sizeof(mInitialChunkSpeed));
    memcpy(mChunkVelocityFactor, pBase->mChunkVelocityFactor, sizeof(mChunkVelocityFactor));
    memcpy(mChunkUpFactor, pBase->mChunkUpFactor, sizeof(mChunkUpFactor));

    mNumHitLocations = pBase->mNumHitLocations;
    mHitLocations = 0;
    if (mNumHitLocations > 0)
    {
        mHitLocations = new HitLocationData[10];
        memcpy(mHitLocations, pBase->mHitLocations, mNumHitLocations * sizeof(HitLocationData));
    }

    mPotentialCollisionRadius = pBase->mPotentialCollisionRadius;
    m_bDynamicLighting = pBase->m_bDynamicLighting;
    m_pAttachedEffectsClass = pBase->m_pAttachedEffectsClass;
    mMaxShadowLength = pBase->mMaxShadowLength;
    mTargetPointOffset = pBase->mTargetPointOffset;
}

EntityGeometryClass::~EntityGeometryClass()
{
    for (int i = 0; i < kMaxChunks; ++i)
    {
        if (mChunkDescriptors[i])
        {
            if (mChunkDescriptors[i]->mPrimitive)
            {
                delete mChunkDescriptors[i]->mPrimitive;
                mChunkDescriptors[i]->mPrimitive = 0;
            }
            delete mChunkDescriptors[i];
        }
        delete mFullChunkCollisions[i];
    }
    delete m_pAttachedEffectsClass;
}

void EntityGeometryClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty == 0xda1de03d  )
    {
        switch (PblHash(pszValue))
        {
        case 0x80bf3dc2:
        case 0xa00e8589:
            sCurrentChunk = 0;
            break;
        case 0x9d0e80d0:   sCurrentChunk = 1; break;
        case 0x9e0e8263:   sCurrentChunk = 2; break;
        case 0xa30e8a42:   sCurrentChunk = 3; break;
        case 0xa40e8bd5:   sCurrentChunk = 4; break;
        case 0xa10e871c:   sCurrentChunk = 5; break;
        case 0xa20e88af:   sCurrentChunk = 6; break;
        case 0xa70e908e:   sCurrentChunk = 7; break;
        case 0xa80e9221:   sCurrentChunk = 8; break;
        default: sCurrentChunk = -1; break;
        }
    }

    switch (uProperty)
    {
    case 0x47c86b4a:
    {
        mModel = const_cast<GameModel*>(GameModel::Find(PblHash(pszValue)));

        CollisionBodyPrimitive* pPrimitive;
        int i = 0;
        do
        {
            char acName[128];
            _snprintf(acName, 127, "%s%d", pszValue, i);
            acName[127] = 0;
            pPrimitive = CollisionBodyPrimitive::Find(PblHash(acName));
            if (pPrimitive)
            {
                mCollisionModel.AddBody(pPrimitive);
            }
            ++i;
        } while (pPrimitive);

        sTerrainCollisionMask = 0;
        sStaticCollisionMask = 0;
        sRigidCollisionMask = 0;
        sSoftCollisionMask = 0;
        sOrdnanceCollisionMask = 0;
        sTargetableCollisionMask = 0;
        break;
    }

    case 0x235baa54:
        _fPriorityMod = (float)atof(pszValue);
        break;
    case 0x2c88f5bd:
        sscanf(pszValue, "%f", &mMaxShadowLength);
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

    case 0xe3019fc9:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mTargetPointOffset.x = x;
        mTargetPointOffset.y = y;
        mTargetPointOffset.z = z;
        break;
    }

    case 0xced77479:
    {
        float fMultiplier = 1.0f;
        char acName[64];
        sscanf(pszValue, "%s %f", acName, &fMultiplier);
        if (mNumHitLocations < 10)
        {
            int iBodyId = mCollisionModel.GetMaskId(PblHash(acName));
            if (iBodyId >= 0 && fMultiplier != 1.0f)
            {
                if (!mHitLocations)
                {
                    mHitLocations = new HitLocationData[10];
                }
                mHitLocations[mNumHitLocations].mBodyId = iBodyId;
                mHitLocations[mNumHitLocations].mDamageMultiplier = fMultiplier;
                ++mNumHitLocations;
            }
        }
        break;
    }

    case 0x6d8fe606:
        mCollisionModel.mDenyFlyerLand = atoi(pszValue) != 0;
        break;
    case 0xd9d02e03:
        mCollisionModel.mDeathOnFlyerLand = atoi(pszValue) != 0;
        break;

    case 0x9828f43f:
        AddBuildingCollision(pszValue);
        break;
    case 0xde5365a1:
        AddVehicleCollision(pszValue);
        break;
    case 0xafe693ce:
        AddTerrainCollision(pszValue);
        break;
    case 0xfb2bdf07:
        AddOrdnanceCollision(pszValue);
        break;
    case 0x5dfdc07f:
        AddSoldierCollision(pszValue);
        break;
    case 0xd23dbaf8:
        AddTargetableCollision(pszValue);
        break;

    case 0xda328455:
    {
        if ((unsigned int)sCurrentChunk > 9)
        {
            break;
        }
        mChunkDescriptors[sCurrentChunk] = new ChunkDescriptor;
        mFullChunkCollisions[sCurrentChunk] = new CollisionModel;
        mChunkDescriptors[sCurrentChunk]->Init();
        mChunkDescriptors[sCurrentChunk]->mCoefficientOfRestitution = 0.6f;
        mChunkDescriptors[sCurrentChunk]->mCoefficientOfFriction = 0.7f;
        mChunkDescriptors[sCurrentChunk]->mSimpleFrictionConstant = 0.0f;
        mChunkDescriptors[sCurrentChunk]->mMinDeathCollisionSpeed = -1.0f;
        mChunkDescriptors[sCurrentChunk]->mForceZeroYAxisVelocity = false;
        mChunkDescriptors[sCurrentChunk]->mLinearDamping = 0.001f;
        mChunkDescriptors[sCurrentChunk]->mAngularDamping = 0.004f;
        mChunkDescriptors[sCurrentChunk]->mModel = const_cast<GameModel*>(GameModel::Find(PblHash(pszValue)));

        char acName[128];
        CollisionBodyPrimitive* pPrimitive;
        int i = 0;
        do
        {
            _snprintf(acName, 127, "%s%d", pszValue, i);
            acName[127] = 0;
            pPrimitive = CollisionBodyPrimitive::_HashTable.Find(PblHash(acName));
            if (pPrimitive)
            {
                mFullChunkCollisions[sCurrentChunk]->AddBody(pPrimitive);
            }
            ++i;
        } while (pPrimitive);

        if (!mFullChunkCollisions[sCurrentChunk]->GetNumBodies())
        {
            const CollisionMesh* pMesh = CollisionMesh::Find(PblHash(pszValue));
            mFullChunkCollisions[sCurrentChunk]->AddBody(
                new CollisionBodyMesh(pMesh, pszValue, gMatrixIdentity, 0));
        }

        _snprintf(acName, 127, "%s0", pszValue);
        acName[127] = 0;
        mChunkDescriptors[sCurrentChunk]->mPrimitive = CollisionBodyPrimitive::Find(PblHash(acName));
        _snprintf(acName, 127, "%s1", pszValue);
        acName[127] = 0;
        if (!mChunkDescriptors[sCurrentChunk]->mPrimitive || CollisionBodyPrimitive::Find(PblHash(acName)))
        {
            PblBox box = mChunkDescriptors[sCurrentChunk]->mModel->_mModel->_TotalBoundingBox;
            PblVector3 vCenter = (box._vMin + box._vMax) * 0.5f;

            CollisionPrimitive primitive;
            PblMatrix matrix = gMatrixIdentity;
            float fHalfX = (float)fabs((double)(box._vMax.x - box._vMin.x)) * 0.5f;
            float fHalfY = (float)fabs((double)(box._vMax.y - box._vMin.y)) * 0.5f;
            float fHalfZ = (float)fabs((double)(box._vMax.z - box._vMin.z)) * 0.5f;
            primitive.SetSphere(PblMath::Sqrt(fHalfX * fHalfX + fHalfY * fHalfY + fHalfZ * fHalfZ));
            matrix[3] = vCenter;
            matrix.m[3][3] = 1.0f;
            mChunkDescriptors[sCurrentChunk]->mPrimitive = new CollisionBodyPrimitive(primitive, "", matrix, 0);
        }
        sCurrentSmoke = 0;
        sCurrentTrail = 0;
        break;
    }

    case 0x74e63ee8:
    case 0x07d00083:
    case 0x330acaab:
    case 0x8cf29543:
    case 0x7cdccf2a:
    case 0xfec8cea9:
    {
        PblVector3 vCenter = mModel->_mModel->_BoundingSphere.GetCenter();

        char acName[32];
        char acType[32];
        char acParent[32];
        float x, y, z, a, b, c;
        sscanf(pszValue, "%s %s %s %f %f %f %f %f %f", acName, acType, acParent, &x, &y, &z, &a, &b, &c);

        PblMatrix matrix = gMatrixIdentity;
        PblVector3 vPos;
        vPos.x = x;
        matrix.m[3][0] = vPos.x;
        vPos.y = y;
        matrix.m[3][1] = vPos.y;
        vPos.z = z;
        matrix.m[3][2] = vPos.z;
        matrix.m[3][3] = 1.0f;

        CollisionPrimitive primitive;

        float fRadius;
        switch (PblTEMPHash(acType))
        {
        case 0x1ccafdcc:
            primitive.SetBox(a, b, c, -1.0f);
            fRadius = (float)sqrt((double)(a * a + b * b + c * c)) + Length(vCenter - vPos);
            break;
        case 0x4a182b8f:
            primitive.SetCylinder(a, b);
            fRadius = (float)sqrt((double)(a * 2.0f * a + b * 0.25f * b)) + Length(vCenter - vPos);
            break;
        case 0x73f51491:
            primitive.SetAACylinder(a, b);
            fRadius = (float)sqrt((double)(a * 2.0f * a + b * 0.25f * b)) + Length(vCenter - vPos);
            break;
        default:
            primitive.SetSphere(a);
            fRadius = Length(vCenter - vPos) + a;
            break;
        }
        mPotentialCollisionRadius = __max(mPotentialCollisionRadius, fRadius);

        CollisionMask terrainMask = mCollisionModel.GetCollisionMask(COLL_TERRAIN);
        CollisionMask staticMask = mCollisionModel.GetCollisionMask(COLL_STATIC);
        CollisionMask rigidMask = mCollisionModel.GetCollisionMask(COLL_RIGID);
        CollisionMask softMask = mCollisionModel.GetCollisionMask(COLL_SOFT);
        CollisionMask ordnanceMask = mCollisionModel.GetCollisionMask(COLL_ORDNANCE);
        CollisionMask targetableMask = mCollisionModel.GetCollisionMask(COLL_TARGETABLE);

        mCollisionModel.AddBody(new CollisionBodyPrimitive(primitive, acName, matrix, PblTEMPHash(acParent)));

        int iMaskId = mCollisionModel.GetMaskId(PblHash(acName));
        if (iMaskId >= 0)
        {
            switch (uProperty)
            {
            case 0x74e63ee8:   targetableMask.SetId(iMaskId); break;
            case 0x330acaab:   ordnanceMask.SetId(iMaskId); break;
            case 0x07d00083:   softMask.SetId(iMaskId); break;
            case 0x7cdccf2a:   terrainMask.SetId(iMaskId); break;
            case 0x8cf29543:   staticMask.SetId(iMaskId); break;
            case 0xfec8cea9:   rigidMask.SetId(iMaskId); break;
            }
            mCollisionModel.SetCollisionMask(COLL_TERRAIN, terrainMask);
            mCollisionModel.SetCollisionMask(COLL_STATIC, staticMask);
            mCollisionModel.SetCollisionMask(COLL_RIGID, rigidMask);
            mCollisionModel.SetCollisionMask(COLL_SOFT, softMask);
            mCollisionModel.SetCollisionMask(COLL_ORDNANCE, ordnanceMask);
            mCollisionModel.SetCollisionMask(COLL_TARGETABLE, targetableMask);
        }
        break;
    }

    case 0x0a157be2:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            unsigned short usCount;
            sscanf(pszValue, "%hu", &usCount);
            mChunkDescriptors[sCurrentChunk]->mMaxTerrainCollisions = (unsigned char)usCount;
        }
        break;
    case 0x048f1226:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            mChunkDescriptors[sCurrentChunk]->mTerrainImpactEffect = PblHash(pszValue);
        }
        break;
    case 0xc8e32dc3:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            switch (PblHash(pszValue))
            {
            case 0xff79b33c:   mChunkDescriptors[sCurrentChunk]->mPhysicsType = 0; break;
            case 0xd290c23b:   mChunkDescriptors[sCurrentChunk]->mPhysicsType = 2; break;
            case 0x2648cd55:   mChunkDescriptors[sCurrentChunk]->mPhysicsType = 3; break;
            case 0x493ea232:   mChunkDescriptors[sCurrentChunk]->mPhysicsType = 4; break;
            default: mChunkDescriptors[sCurrentChunk]->mPhysicsType = 1; break;
            }
        }
        break;
    case 0x166f6939:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            float x, y, z;
            sscanf(pszValue, "%f %f %f", &x, &y, &z);
            ChunkDescriptor* pDescriptor = mChunkDescriptors[sCurrentChunk];
            pDescriptor->mOmega.x = x;
            pDescriptor->mOmega.y = y;
            pDescriptor->mOmega.z = z;
        }
        break;
    case 0xd0259d88:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            float x, y, z;
            sscanf(pszValue, "%f %f %f", &x, &y, &z);
            ChunkDescriptor* pDescriptor = mChunkDescriptors[sCurrentChunk];
            pDescriptor->mGravity.x = x;
            pDescriptor->mGravity.y = y;
            pDescriptor->mGravity.z = z;
        }
        break;
    case 0xc2f5ffd5:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            sscanf(pszValue, "%f", &mChunkDescriptors[sCurrentChunk]->mCoefficientOfRestitution);
        }
        break;
    case 0xb94ae34e:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            sscanf(pszValue, "%f", &mChunkDescriptors[sCurrentChunk]->mCoefficientOfFriction);
        }
        break;
    case 0x1cdaebc2:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            sscanf(pszValue, "%f", &mChunkDescriptors[sCurrentChunk]->mSimpleFrictionConstant);
        }
        break;
    case 0xed35b79b:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            sscanf(pszValue, "%f", &mChunkDescriptors[sCurrentChunk]->mMinDeathCollisionSpeed);
        }
        break;
    case 0x4f17fc11:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            sscanf(pszValue, "%f", &mChunkDescriptors[sCurrentChunk]->mMaxStaticLifetime);
        }
        break;
    case 0xfeb5ed07:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            sscanf(pszValue, "%f", &mChunkDescriptors[sCurrentChunk]->mLinearDamping);
        }
        break;
    case 0x0e3bec8e:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            sscanf(pszValue, "%f", &mChunkDescriptors[sCurrentChunk]->mAngularDamping);
        }
        break;
    case 0xc74f3df1:
        mChunkDescriptors[sCurrentChunk]->mKeepSoldierCollisions = atoi(pszValue) != 0;
        break;
    case 0x945d1d15:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            sscanf(pszValue, "%f", &mInitialChunkSpeed[sCurrentChunk]);
        }
        break;
    case 0xb3574d92:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            sscanf(pszValue, "%f", &mChunkVelocityFactor[sCurrentChunk]);
        }
        break;
    case 0xc316ae10:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            sscanf(pszValue, "%f", &mChunkUpFactor[sCurrentChunk]);
        }
        break;
    case 0xebf014fd:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            mChunkAttachPoints[sCurrentChunk] = PblTEMPHash(pszValue);
        }
        break;

    case 0x94f0544b:
        if ((unsigned int)sCurrentChunk <= 9 && (unsigned int)sCurrentTrail <= 2)
        {
            mChunkDescriptors[sCurrentChunk]->mTrailEffect[sCurrentTrail] = PblHash(pszValue);
            ++sCurrentTrail;
        }
        break;
    case 0xa8fb54e9:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            unsigned int uTrail = sCurrentTrail - 1;
            if (uTrail <= 2)
            {
                mChunkDescriptors[sCurrentChunk]->mTrailAttachPoints[uTrail] = PblTEMPHash(pszValue);
            }
        }
        break;
    case 0xd350c3de:
        if ((unsigned int)sCurrentChunk <= 9 && (unsigned int)sCurrentSmoke <= 2)
        {
            mChunkDescriptors[sCurrentChunk]->mSmokeEffect[sCurrentSmoke] = PblHash(pszValue);
            ++sCurrentSmoke;
        }
        break;
    case 0x472e0410:
        if ((unsigned int)sCurrentChunk <= 9)
        {
            unsigned int uSmoke = sCurrentSmoke - 1;
            if (uSmoke <= 2)
            {
                mChunkDescriptors[sCurrentChunk]->mSmokeAttachPoints[uSmoke] = PblTEMPHash(pszValue);
            }
        }
        break;

    default:
        if (!AttachedEffectsClass::SetProperty(uProperty, pszValue) &&
            !FoleyFXCollideeClass::SetProperty(uProperty, pszValue) &&
            !FoleyFXColliderClass::SetProperty(uProperty, pszValue))
        {
            EntityClass::SetProperty(uProperty, pszValue);
        }
        break;
    }
}

void EntityGeometryClass::PostReadSetup()
{
    m_pAttachedEffectsClass = AttachedEffectsClass::BuildAttachedEffectsClass();
}

int EntityGeometryClass::GetNumChunks()
{
    int iNum = 0;
    for (int i = 0; i < kMaxChunks; ++i)
    {
        if (mChunkDescriptors[i])
        {
            ++iNum;
        }
    }
    return iNum;
}

bool EntityGeometryClass::AddBuildingCollision(const char* pszValue)
{
    unsigned int uName = PblHash(pszValue);
    if (uName != 0xada7afdb   && uName != 0x5c6e1222  )
    {
        int iMaskId = mCollisionModel.GetMaskId(uName);
        if (iMaskId < 0)
        {
            return false;
        }
        sStaticCollisionMask |= 1 << iMaskId;
        mCollisionModel.SetCollisionMask(COLL_STATIC, CollisionMask(sStaticCollisionMask));
    }
    else
    {
        sStaticCollisionMask = 0;
        mCollisionModel.SetCollisionMask(COLL_STATIC, CollisionMask(sStaticCollisionMask));
    }
    return true;
}

bool EntityGeometryClass::AddVehicleCollision(const char* pszValue)
{
    unsigned int uName = PblHash(pszValue);
    if (uName != 0xada7afdb   && uName != 0x5c6e1222  )
    {
        int iMaskId = mCollisionModel.GetMaskId(uName);
        if (iMaskId < 0)
        {
            return false;
        }
        sRigidCollisionMask |= 1 << iMaskId;
        mCollisionModel.SetCollisionMask(COLL_RIGID, CollisionMask(sRigidCollisionMask));
    }
    else
    {
        sRigidCollisionMask = 0;
        mCollisionModel.SetCollisionMask(COLL_RIGID, CollisionMask(sRigidCollisionMask));
    }
    return true;
}

bool EntityGeometryClass::AddTerrainCollision(const char* pszValue)
{
    unsigned int uName = PblHash(pszValue);
    if (uName != 0xada7afdb   && uName != 0x5c6e1222  )
    {
        int iMaskId = mCollisionModel.GetMaskId(uName);
        if (iMaskId < 0)
        {
            return false;
        }
        sTerrainCollisionMask |= 1 << iMaskId;
        mCollisionModel.SetCollisionMask(COLL_TERRAIN, CollisionMask(sTerrainCollisionMask));
    }
    else
    {
        sTerrainCollisionMask = 0;
        mCollisionModel.SetCollisionMask(COLL_TERRAIN, CollisionMask(sTerrainCollisionMask));
    }
    return true;
}

bool EntityGeometryClass::AddOrdnanceCollision(const char* pszValue)
{
    unsigned int uName = PblHash(pszValue);
    if (uName != 0xada7afdb   && uName != 0x5c6e1222  )
    {
        int iMaskId = mCollisionModel.GetMaskId(uName);
        if (iMaskId < 0)
        {
            return false;
        }
        sOrdnanceCollisionMask |= 1 << iMaskId;
        mCollisionModel.SetCollisionMask(COLL_ORDNANCE, CollisionMask(sOrdnanceCollisionMask));
    }
    else
    {
        sOrdnanceCollisionMask = 0;
        mCollisionModel.SetCollisionMask(COLL_ORDNANCE, CollisionMask(sOrdnanceCollisionMask));
    }
    return true;
}

bool EntityGeometryClass::AddSoldierCollision(const char* pszValue)
{
    unsigned int uName = PblHash(pszValue);
    if (uName != 0xada7afdb   && uName != 0x5c6e1222  )
    {
        int iMaskId = mCollisionModel.GetMaskId(uName);
        if (iMaskId < 0)
        {
            return false;
        }
        sSoftCollisionMask |= 1 << iMaskId;
        mCollisionModel.SetCollisionMask(COLL_SOFT, CollisionMask(sSoftCollisionMask));
    }
    else
    {
        sSoftCollisionMask = 0;
        mCollisionModel.SetCollisionMask(COLL_SOFT, CollisionMask(sSoftCollisionMask));
    }
    return true;
}

bool EntityGeometryClass::AddTargetableCollision(const char* pszValue)
{
    unsigned int uName = PblHash(pszValue);
    if (uName != 0xada7afdb   && uName != 0x5c6e1222  )
    {
        int iMaskId = mCollisionModel.GetMaskId(uName);
        if (iMaskId < 0)
        {
            return false;
        }
        sTargetableCollisionMask |= 1 << iMaskId;
        mCollisionModel.SetCollisionMask(COLL_TARGETABLE, CollisionMask(sTargetableCollisionMask));
    }
    else
    {
        sTargetableCollisionMask = 0;
        mCollisionModel.SetCollisionMask(COLL_TARGETABLE, CollisionMask(sTargetableCollisionMask));
    }
    return true;
}

void EntityGeometry::SetPosition(const PblVector3& vPos)
{
    PblMatrix& rMatrix = mMatrix;
    rMatrix[3] = vPos;
    rMatrix.m[3][3] = 1.0f;

    PblVector3 vCenter;
    D3DXVec3TransformCoord((D3DXVECTOR3*)&vCenter,
                           (const D3DXVECTOR3*)&mModel->_mModel->_BoundingSphere.GetCenter(),
                           (const D3DXMATRIX*)&rMatrix);
    SetCollisionCenter(vCenter);
    RecalculateAABB();
    SetRenderPos(GetCollisionCenter());
}

void EntityGeometry::SetMatrix(const PblMatrix& matrix)
{
    mMatrix = matrix;

    PblVector3 vCenter;
    D3DXVec3TransformCoord((D3DXVECTOR3*)&vCenter,
                           (const D3DXVECTOR3*)&mModel->_mModel->_BoundingSphere.GetCenter(),
                           (const D3DXMATRIX*)&mMatrix);
    SetCollisionCenter(vCenter);
    RecalculateAABB();
    SetRenderPos(GetCollisionCenter());
}

void EntityGeometry::CreateChunkCluster(float fScale)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }

    const RedPose* pPose = GetPose();
    RedPose kPose;
    if (!pPose)
    {
        SetupPose(kPose);
        pPose = &kPose;
    }

    EntityGeometryClass* pClass = (EntityGeometryClass*)mEntityClass;
    if (!pClass)
    {
        return;
    }

    int iNumChunks = 0;
    PblVector3 vCenter(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < EntityGeometryClass::kMaxChunks; ++i)
    {
        if (!pClass->mChunkDescriptors[i])
        {
            continue;
        }
        pClass->mChunkDescriptors[i]->mMatrix = mMatrix;
        if (pClass->mChunkAttachPoints[i] && pPose)
        {
            if (const PblMatrix* pAttach = pPose->Find(pClass->mChunkAttachPoints[i]))
            {
                pClass->mChunkDescriptors[i]->mMatrix = *pAttach * mMatrix;
            }
        }
        vCenter += pClass->mChunkDescriptors[i]->mPrimitive->GetWorldMatrix(mMatrix, pPose).GetTranslation();
        ++iNumChunks;
    }
    if (iNumChunks <= 0)
    {
        return;
    }

    float fInvCount = 1.0f / (float)iNumChunks;
    vCenter.z *= fInvCount;
    vCenter.x *= fInvCount;
    ChunkCluster* pCluster = ChunkClusterManager::GetFreeCluster(true);
    if (!pCluster)
    {
        return;
    }
    pCluster->mParentClass = pClass;
    GetGameObject();
    vCenter.y = GetPosition().y;

    for (int i = 0; i < EntityGeometryClass::kMaxChunks; ++i)
    {
        if (!pClass->mChunkDescriptors[i])
        {
            continue;
        }
        pClass->mChunkDescriptors[i]->mFullCollisionModel =
            pClass->mFullChunkCollisions[i]->GetNumBodies() ? pClass->mFullChunkCollisions[i] : 0;
        pClass->mChunkDescriptors[i]->mMatrix = mMatrix;
        const PblVector3& vVelocity = GetVelocity();
        pClass->mChunkDescriptors[i]->mVelocity = vVelocity * pClass->mChunkVelocityFactor[i];
        if (pClass->mChunkAttachPoints[i] && pPose)
        {
            if (const PblMatrix* pAttach = pPose->Find(pClass->mChunkAttachPoints[i]))
            {
                pClass->mChunkDescriptors[i]->mMatrix = *pAttach * mMatrix;
            }
        }

        const PblVector3 vDelta =
            pClass->mChunkDescriptors[i]->mPrimitive->GetWorldMatrix(mMatrix, pPose).GetTranslation() - vCenter;
        float fDX = vDelta.x;
        float fDY = vDelta.y;
        float fDZ = vDelta.z;
        float fDistSq = fDX * fDX + fDY * fDY + fDZ * fDZ;
        float fUp = PblMath::Sqrt(fDistSq) * pClass->mChunkUpFactor[i];
        PblVector3 vOut = vDelta + PblVector3(0.0f, fUp, 0.0f);
        PblVector3 vDir;
        D3DXVec3Normalize((D3DXVECTOR3*)&vDir, (const D3DXVECTOR3*)&vOut);

        float fSpeed = pClass->mInitialChunkSpeed[i];
        if (0.0f > fSpeed)
        {
            if (fDistSq > 1.0f && GetCollisionRadius() > 0.0001f)
            {
                float fRadius = GetCollisionRadius();
                float fKick = PblRandom::GetSim().GetFloat() * 15.0f + 15.0f;
                pClass->mChunkDescriptors[i]->mVelocity += vDir * fKick * (1.0f / fRadius);
            }
            if (pClass->mChunkDescriptors[i]->mPhysicsType == PHYSICS_LEAF)
            {
                pClass->mChunkDescriptors[i]->mVelocity *= 0.25f;
            }
            const PblVector3& v = pClass->mChunkDescriptors[i]->mVelocity;
            if (5.0f > PblMath::Sqrt(v.x * v.x + v.y * v.y + v.z * v.z))
            {
                float fPush = PblRandom::GetSim().GetFloat() * 2.0f + 4.0f;
                pClass->mChunkDescriptors[i]->mVelocity = vDir * fPush;
                if (2.0f > pClass->mChunkDescriptors[i]->mVelocity.y)
                {
                    pClass->mChunkDescriptors[i]->mVelocity.y = PblRandom::GetSim().GetFloat() + 2.0f;
                }
            }
        }
        else
        {
            pClass->mChunkDescriptors[i]->mVelocity += fSpeed * vDir;
        }
        pClass->mChunkDescriptors[i]->mVelocity *= fScale;

        ChunkDescriptor kChunk(*pClass->mChunkDescriptors[i]);
        kChunk.mOmega = pClass->mChunkDescriptors[i]->mOmega;
        kChunk.mSimpleFrictionConstant = pClass->mChunkDescriptors[i]->mSimpleFrictionConstant;
        kChunk.mMaxStaticLifetime = pClass->mChunkDescriptors[i]->mMaxStaticLifetime;
        pCluster->AddChunk(kChunk);
    }

    if (NetGame::IsEnabled())
    {
        NetGame::CreateEvent_CreateChunkCluster(pCluster, pClass, (unsigned __int64)-1);
        for (unsigned int i = 0; i < ChunkCluster::kMaxChunks; ++i)
        {
            if (!pCluster->mChunks[i].IsMoving())
            {
                NetGame::CreateEvent_CorrectChunkCluster(pCluster, pClass, i, (unsigned __int64)-1);
            }
        }
    }
}
