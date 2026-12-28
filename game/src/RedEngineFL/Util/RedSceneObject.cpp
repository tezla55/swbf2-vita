#include <math.h>
#include <d3dx9math.h>

#include "RedSceneObject.h"
#include "RedSceneManager.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "Battlefront2/Source/Battlefront2Lod.h"

class RedNoLodData : public RedLodData
{
public:
    RedNoLodData();
};

RedNoLodData::RedNoLodData()
{
    _LodClass = -1;
    _LodBitmask = 0;
    _LodCost[0] = -1;
    _LodCost[1] = -1;
    _LodCost[2] = -1;
    mLowRezFlags = 0;
}

RedNoLodData rednoloddata;

namespace FLRenderer
{

unsigned int GetCurrentViewport();
}

bool BoxClipsNearPlane(const RedCamera* pCamera, const PblVector3& vCenter,
                       const PblVector3& vExtents)
{
    const PblMatrix& mView = pCamera->GetMatrixInverse();
    D3DXVECTOR3 vViewCenter;
    D3DXVec3TransformCoord(&vViewCenter, (const D3DXVECTOR3*)&vCenter, (const D3DXMATRIX*)&mView);

    const float fRadius = fabsf(mView.m[0][2]) * vExtents.x
                        + fabsf(mView.m[1][2]) * vExtents.y
                        + fabsf(mView.m[2][2]) * vExtents.z;

    if (pCamera->GetNearPlane() + vViewCenter.z > -fRadius)
    {
        return true;
    }
    return false;
}

RedSceneObject::RedSceneObject(const RedLodData* pLodData)
    : mNextSceneObject(0)
    , mPrevSceneObject(0)
    , mSceneAABox(0)
    , _Sphere(0.0f, 0.0f, 0.0f, -1.0f)
    , _pLodData(const_cast<RedLodData*>(pLodData))
    , _uiRenderFlags(0)
    , _bActive(false)
    , _fPriorityMod(1.0f)
{
    _iFrameNum[0] = (int)0xFAFAFAFA;
}

RedSceneObject::~RedSceneObject()
{
    Deactivate();
}

void RedSceneObject::Activate()
{
    if (!_bActive)
    {
        _bActive = true;
        RedSceneManager::Add(this);
    }
}

void RedSceneObject::Deactivate()
{
    if (_bActive)
    {
        RedSceneManager::Remove(this);
        _bActive = false;
    }
}

bool RedSceneObject::IsClipped() const
{
    return (_uiRenderFlags & 1) != 0;
}

bool RedSceneObject::IsOccluded() const
{
    if (RedRenderer::GetFrameNumber() - _iFrameNum[FLRenderer::GetCurrentViewport()] == 1)
    {
        unsigned int uiPixelCount;
        if (RedRenderer::GetOcclusionQueryPixelCount(
                _uiOcclusionIndex[FLRenderer::GetCurrentViewport()], uiPixelCount) &&
            uiPixelCount == 0)
        {
            return true;
        }
    }
    return false;
}

void RedSceneObject::SetRenderPos(const PblVector3& vPos)
{
    if (!_bActive)
    {
        _Sphere.x = vPos.x;
        _Sphere.y = vPos.y;
        _Sphere.z = vPos.z;
    }
    else if (vPos.x != _Sphere.x || vPos.y != _Sphere.y || vPos.z != _Sphere.z)
    {
        _Sphere.x = vPos.x;
        _Sphere.y = vPos.y;
        _Sphere.z = vPos.z;
        RedSceneManager::Update(this);
    }
}

void RedSceneObject::SetRenderRadius(float fRadius)
{
    if (!_bActive)
    {
        _Sphere.w = fRadius;
    }
    else if (fRadius != _Sphere.w)
    {
        _Sphere.w = fRadius;
        RedSceneManager::Update(this);
    }
}

class PblMatrix;
extern PblMatrix gMatrixIdentity;

float MAX_OCCLUSION_RADIUS = 12.0f;

float MIN_OCCLUSION_RADIUS;

void RedSceneObject::UpdateOcclusionQuery(unsigned int uiViewport)
{
    float fRadius = _Sphere.w;
    if (fRadius > MAX_OCCLUSION_RADIUS || MIN_OCCLUSION_RADIUS > fRadius)
    {
        return;
    }
    PblVector3 vExtents(fRadius, fRadius, fRadius);
    const PblVector3& vCenter = GetRenderPos();
    if (BoxClipsNearPlane(RedRenderer::GetCamera(), vCenter, vExtents))
    {
        return;
    }
    _iFrameNum[FLRenderer::GetCurrentViewport()] = RedRenderer::GetFrameNumber();
    PblMatrix mWorld = gMatrixIdentity;
    mWorld.SetTranslation(vCenter);
    _uiOcclusionIndex[FLRenderer::GetCurrentViewport()] =
        RedRenderer::SubmitOcclusionQuery(mWorld, OCCLUSION_QUERY_BOX, vExtents, false);
}
