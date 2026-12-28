#include "pcRedShadowProxy.h"

#include "Battlefront2/Source/Battlefront2Lod.h"

#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedStencilShadow.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"

#include <math.h>
#include <d3dx9math.h>

#include "RedEngineFL/Application/RedTerrain.h"

PblList<RedShadowProxy> RedShadowProxy::_sShadowItemsList;

class RedNoLodData : public RedLodData
{
public:
    RedNoLodData();
};
extern RedNoLodData rednoloddata;

RedShadowProxy::RedShadowProxy()
    : RedSceneObject(&rednoloddata)
{
    m_fShadowLength = 0.0f;
    mMatrix = 0;
    mModel = 0;
}

RedShadowProxy::~RedShadowProxy()
{
    if (mObjectNode.IsInList())
    {
        _sShadowItemsList.Remove(&mObjectNode);
    }
}

void RedShadowProxy::BuildData(const RedModel* pModel, const PblMatrix* pMatrix, float fLength,
                               const PblVector3& vPos)
{
    if (!pModel || !pModel->_pStencilShadow)
    {
        return;
    }

    RedDirectionalLight* pLight = RedLight::GetGlobalDirectionalLight(0);
    if (!pLight->IsShadowCaster())
    {
        pLight = RedLight::GetGlobalDirectionalLight(1)->IsShadowCaster()
                     ? RedLight::GetGlobalDirectionalLight(1)
                     : NULL;
    }

    const PblBox& box = pModel->_BoundingBox;

    if (pLight)
    {
        float fMaxHit = 0.0f;
        for (int i = 0; i < 8; ++i)
        {
            PblVector3 vStart = pMatrix->ApplyTransform(box.GetBoxCorner(i));
            PblVector3 vEnd = vStart + pLight->m_vDirection * 500.0f;
            float fHit = RedTerrain::RayHit(vStart, vEnd, 0.05f, 5.0f);
            if (fHit <= 1.0f && fHit > fMaxHit)
            {
                fMaxHit = fHit;
            }
        }

        float fHeight = box._vMax.y - box._vMin.y;
        float fLen;
        if (pLight->m_vDirection.y < -0.5f)
        {
            fLen = fHeight / -pLight->m_vDirection.y;
        }
        else
        {
            fLen = fHeight * 2.0f;
        }

        if (fMaxHit == 1.0f)
        {
            m_fShadowLength = fLen + 10.0f;
        }
        else
        {
            m_fShadowLength = fMaxHit * 500.0f + 2.0f;
        }
    }
    else
    {
        m_fShadowLength = Length(box._vMin - box._vMax) * 2.0f;
    }

    float fShadowLength = m_fShadowLength;
    float fMaxLength = Length(box._vMin - box._vMax) * 3.0f;
    if (fMaxLength > fShadowLength)
    {
        fMaxLength = fShadowLength;
    }
    m_fShadowLength = fMaxLength;

    m_vCasterCenter = pMatrix->ApplyTransform((box._vMax + box._vMin) * 0.5f);

    m_fCasterRadius = Length((box._vMax - box._vMin) * 0.5f);

    if (pLight)
    {
        float fHalf = m_fShadowLength * 0.5f;
        PblVector3 vRenderPos = m_vCasterCenter + pLight->m_vDirection * fHalf;
        SetRenderPos(vRenderPos);
    }
    else
    {
        SetRenderPos(m_vCasterCenter);
    }
    SetRenderRadius(m_fShadowLength * 0.5f + m_fCasterRadius);

    _uiRenderFlags &= ~2u;
    Activate();

    mModel = const_cast<RedModel*>(pModel);
    mMatrix = const_cast<PblMatrix*>(pMatrix);
    _sShadowItemsList.Add(&mObjectNode, this);
}

void RedShadowProxy::AddToScene2()
{
    for (PblList<RedShadowProxy>::Itor it(_sShadowItemsList); (RedShadowProxy*)it; ++it)
    {
        it->Activate();
    }
}

void RedShadowProxy::RemoveFromScene2()
{
    for (PblList<RedShadowProxy>::Itor it(_sShadowItemsList); (RedShadowProxy*)it; ++it)
    {
        it->Deactivate();
    }
}

void RedShadowProxy::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    if (RedStencilShadow::GetShadowEnable() && !(uiFlags & 0x200000) &&
        mModel && mModel->_pStencilShadow)
    {
        RedStencilShadow::VisibilityTestT test = RedStencilShadow::ShadowVolumeVisibilityTest(
            m_vCasterCenter, m_fCasterRadius, m_fShadowLength);
        if (test != RedStencilShadow::TEST_NOT_VISIBLE)
        {
            if (test == RedStencilShadow::TEST_CONTAINS_CAMERA)
            {
                RedRenderer::SetStencilShadowZFail(true);
            }
            else
            {
                RedRenderer::SetStencilShadowZFail(false);
            }
            RedRenderer::SetStencilShadowLength(m_fShadowLength);
            mModel->_pStencilShadow->Render(mMatrix, NULL, NULL, true);
            RedRenderer::SetStencilShadowZFail(true);
        }
    }
}

void RedShadowProxy::CleanUp()
{
}

void RedShadowProxy::Reset()
{
    _sShadowItemsList.Clear();
}
