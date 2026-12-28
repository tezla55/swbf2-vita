#include "EntityWater.h"
#include "CollisionManager.h"
#include "RedEngineFL/Application/RedWater.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"

extern PblVector3 gVectorZero;

EntityWater::EntityWater()
    : CollisionObject(COLL_WATER, 0, 0, 0)
{
    totalTime = 0.0f;
    SetCollisionCenter(gVectorZero);
    SetCollisionRadius(10000.0f);
    CollisionManager::SetWater(this);
    ActivateThread(10000, PER_LOCAL_TURN);
}

bool EntityWater::Update(float fDeltaTime)
{
    totalTime += fDeltaTime;
    return RedWater::Update(totalTime);
}

float EntityWater::RayHit(const PblVector3& vStart, const PblVector3& vDir, float fLength, PblVector3* pNormal,
                          int* pBodyId, bool bOrdnance)
{
    float fHit = RedWater::RayHit(vStart, vDir, fLength, pNormal);
    if (pBodyId)
    {
        *pBodyId = 0;
    }
    return fHit;
}

EntityWater::~EntityWater()
{
    DeactivateThread();
}

const PblVector3& EntityWater::GetPosition() const
{
    return gVectorZero;
}

const PblMatrix& EntityWater::GetMatrix() const
{
    return *reinterpret_cast<const PblMatrix*>(&gMatrixIdentity);
}

bool EntityWater::RayTest(const PblVector3& vStart, const PblVector3& vEnd, float fMaxT)
{
    PblVector3 vNormal;
    return RayHit(vStart, vEnd, fMaxT, &vNormal, 0, false) < 1.0f;
}

const CollisionObject* EntityWater::GetCollisionObject() const
{
    return this;
}

CollisionObject* EntityWater::GetCollisionObject()
{
    return this;
}
