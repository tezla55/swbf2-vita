#include "EntityTerrain.h"
#include "CollisionManager.h"
#include "CollisionModel.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"

extern PblVector3 gVectorZero;

EntityTerrain::EntityTerrain()
    : CollisionObject(COLL_TERRAIN, 0, 0, 0)
{
    SetCollisionCenter(gVectorZero);
    SetCollisionRadius(10000.0f);
    CollisionManager::SetTerrain(this);
}

bool EntityTerrain::CheckForCollision(CollisionObject* pObject, Restrictor* pRestrictor)
{
    if (!RedTerrain::_bEnable)
    {
        return false;
    }

    const CollisionModel* pModel = pObject->mCollisionModel;
    bool bCollided = false;
    CollisionObjectType eType = COLL_TERRAIN;
    if (!pModel->PrepareCollision(pObject, mCollisionModel, this, pModel->GetCollisionMask(eType),
                                  CollisionMask(1)))
    {
        return false;
    }

    if (pModel)
    {
        const CollisionResult* pResult = pModel->CollideTerrain(pObject, pObject->GetMatrix(), pObject->GetPose());
        while (pResult)
        {
            if (pObject->CollisionCallback(pResult, this, pRestrictor))
            {
                bCollided = true;
            }
            CollisionModel::RegisterCollision(pResult->mColliderId, 0);
            pResult = pModel->CollideTerrain(pObject, pObject->GetMatrix(), pObject->GetPose());
        }
    }
    return bCollided;
}

float EntityTerrain::RayHit(const PblVector3& vStart, const PblVector3& vDir, float fLength,
                            PblVector3* pNormal, int* pMaterial, bool)
{
    if (!RedTerrain::_bEnable)
    {
        return 1.0f;
    }
    float fHit;
    {
        PblVector3 vEnd = vStart + vDir * fLength;
        fHit = RedTerrain::RayHit(vStart, vEnd, 0.1f, 3.0f);
    }
    if (fHit < 1.0f && pNormal)
    {
        float fDist = fHit * fLength;
        PblVector3 vHit = vStart + vDir * fDist;
        *pNormal = RedTerrain::GetInterpolatedNormal(vHit.x, vHit.z);
        if (pMaterial)
        {
            *pMaterial = 0;
        }
    }
    return fHit;
}

bool EntityTerrain::RayTest(const PblVector3& vStart, const PblVector3& vDir, float fLength)
{
    if (!RedTerrain::_bEnable)
    {
        return false;
    }
    PblVector3 vNormal;
    return RayHit(vStart, vDir, fLength, &vNormal, 0, false) < 1.0f;
}

EntityTerrain::~EntityTerrain()
{
}

const PblVector3& EntityTerrain::GetPosition() const
{
    return gVectorZero;
}

const PblMatrix& EntityTerrain::GetMatrix() const
{
    return *reinterpret_cast<const PblMatrix*>(&gMatrixIdentity);
}

const CollisionObject* EntityTerrain::GetCollisionObject() const
{
    return this;
}

CollisionObject* EntityTerrain::GetCollisionObject()
{
    return this;
}
