#include <d3dx9math.h>
#include <float.h>
#include <math.h>
#include <string.h>

#include "RedSpotLight.h"
#include "RedCamera.h"
#include "RedColor.h"
#include "RedEngineFL/Application/pc/pcRedDebug.h"
#include "PebbleFL/Common/PblMath.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

extern PblVector3 gVectorZero;

static const float EPSILON = 0.0001f;
static const float SPOT_LIGHT_VISIBILITY_RADIUS_FUDGE = 10.0f;

RedSpotLight::RedSpotLight(const RedColorValue& color, const PblVector3& vDirection,
                           const PblVector3& vPosition, float fRadius, float fFalloff)
    : RedLight(TYPE_SPOT)
    , m_fFalloff(fFalloff)
    , m_fRadius(fRadius)
    , m_vDirection(vDirection)
    , m_vPos(vPosition)
    , m_mProjection(gMatrixIdentity)
    , m_bProjectionDirty(true)
    , m_bBidirectional(false)
{

    memset(&m_d3dLight, 0, sizeof(m_d3dLight));
    m_d3dLight.Type = D3DLIGHT_SPOT;
    m_d3dLight.Range = 1.0f;
    m_d3dLight.Falloff = 1.0f;
    m_d3dLight.Attenuation2 = 1.0f;

    SetPosition(vPosition);
    SetRadius(fRadius);
    SetColor(color);
    SetFalloff(fFalloff);
    SetDirection(vDirection);
    SetInnerConeAngle(PblMath::fHalfPi * 0.5f);
    SetOuterConeAngle(PblMath::fHalfPi);

    m_mProjection.m[3][2] = 1.0f;
    m_mProjection.m[3][3] = 0.0f;
    _RecalculateProjectionMatrix();
}

RedSpotLight::~RedSpotLight()
{
}

bool RedSpotLight::AABBIntersect(const PblVector3& vMin, const PblVector3& vMax) const
{
    return true;
}

void RedSpotLight::DebugDraw() const
{
    PblVector3 vXAxis = CrossProduct(gVectorUnitX, m_vDirection);
    if (SquaredLength(vXAxis) > 0.99f)
    {
        vXAxis = Normalize(vXAxis);
    }
    else
    {
        vXAxis = Normalize(CrossProduct(gVectorUnitY, m_vDirection));
    }
    PblVector3 vYAxis = Normalize(m_vDirection);
    PblMatrix mWorld(vXAxis, vYAxis, CrossProduct(vYAxis, vXAxis), m_vPos);
    RedDebug::DrawCone(mWorld, m_fRadius, 0.0f, m_fTanHalfOuterConeAngle * m_fRadius, m_color);
    RedDebug::DrawCone(mWorld, m_fRadius, 0.0f, m_fTanHalfInnerConeAngle * m_fRadius, m_color);
    if (m_bBidirectional)
    {
        mWorld.SetYAxis(-mWorld.GetYAxis());
        RedDebug::DrawCone(mWorld, m_fRadius, 0.0f, m_fTanHalfOuterConeAngle * m_fRadius, m_color);
        RedDebug::DrawCone(mWorld, m_fRadius, 0.0f, m_fTanHalfInnerConeAngle * m_fRadius, m_color);
    }
}

const PblMatrix& RedSpotLight::GetProjectionMatrix() const
{
    if (m_bProjectionDirty)
    {
        _RecalculateProjectionMatrix();
    }
    return m_mProjection;
}

bool RedSpotLight::IsVisible(const RedCamera* pCamera) const
{
    return pCamera->ClassifySphere(m_vPos, m_fRadius + SPOT_LIGHT_VISIBILITY_RADIUS_FUDGE, -1.0f)
        != RedCamera::VISIBILITY_NONE;
}

void RedSpotLight::SetColor(const RedColorValue& color)
{
    m_color = color;
    m_d3dLight.Diffuse = *(const D3DCOLORVALUE*)&color;
    float fScale = (m_fRadius * 0.5f) * (m_fRadius * 0.5f);
    m_d3dLight.Diffuse.r = fScale * m_d3dLight.Diffuse.r;
    m_d3dLight.Diffuse.g *= fScale;
    m_d3dLight.Diffuse.b *= fScale;
    m_d3dLight.Specular = m_d3dLight.Diffuse;
}

void RedSpotLight::SetDirection(const PblVector3& vDirection)
{
    float fLengthSq = vDirection.x * vDirection.x + vDirection.y * vDirection.y
                    + vDirection.z * vDirection.z;

    if (EPSILON >= fabs(fLengthSq - 1.0f))
    {
        m_vDirection = vDirection;
    }
    else
    {
        m_vDirection = Normalize(vDirection);
    }

    m_d3dLight.Direction = *(const D3DVECTOR*)&m_vDirection;
    m_bProjectionDirty = true;
}

void RedSpotLight::SetFalloff(float fFalloff)
{
    m_fFalloff = fFalloff;
    m_d3dLight.Falloff = fFalloff;
}

void RedSpotLight::SetInnerConeAngle(float fAngle)
{
    float fHalfAngle = fAngle * 0.5f;
    m_fCosHalfInnerConeAngle = cosf(fHalfAngle);
    m_fTanHalfInnerConeAngle = tanf(fHalfAngle);
    m_bProjectionDirty = true;
}

void RedSpotLight::SetOuterConeAngle(float fAngle)
{
    float fHalfAngle = fAngle * 0.5f;
    m_fCosHalfOuterConeAngle = cosf(fHalfAngle);
    m_fTanHalfOuterConeAngle = tanf(fHalfAngle);
    m_bProjectionDirty = true;
    m_d3dLight.Phi = fAngle;
    m_fShadowRadius = m_fRadius / m_fCosHalfOuterConeAngle;
}

void RedSpotLight::SetPosition(const PblVector3& vPosition)
{
    m_vPos = vPosition;
    m_d3dLight.Position = *(const D3DVECTOR*)&vPosition;
    m_bProjectionDirty = true;
}

void RedSpotLight::SetRadius(float fRadius)
{
    m_fRadius = fRadius;
    m_d3dLight.Range = (fRadius * 0.5f) * (fRadius * 0.5f) * fRadius;
    m_fRadiusInv = (fRadius > 0.0f) ? 1.0f / fRadius : FLT_MAX;
    m_fRadiusInvSq = (fRadius > 0.0f) ? m_fRadiusInv * m_fRadiusInv : FLT_MAX;
    m_fShadowRadius = fRadius / m_fCosHalfOuterConeAngle;
    m_bProjectionDirty = true;
}

bool RedSpotLight::SphereIntersect(const PblVector3& vCenter, float fRadius) const
{
    PblVector3 vDir = m_vDirection;
    PblVector3 vToCenter;
    float fAxisDist = 0.0f;

    if (m_bBidirectional)
    {
        vToCenter = vCenter - m_vPos;
        fAxisDist = DotProduct(vToCenter, vDir);
        if (fAxisDist < 0.0f)
        {
            vDir *= -1.0f;
        }
    }

    float fSin = m_fTanHalfOuterConeAngle * m_fCosHalfOuterConeAngle;
    float fPullBack = fRadius / fSin;
    PblVector3 vApex = vCenter - vDir * fPullBack;
    PblVector3 vD = vCenter - vApex;
    float fDot = DotProduct(vD, vDir);

    if (fDot > 0.0f
        && fDot * fDot >= SquaredLength(vD) * (m_fCosHalfOuterConeAngle * m_fCosHalfOuterConeAngle))
    {
        if (!m_bBidirectional)
        {
            vToCenter = vCenter - m_vPos;
            fAxisDist = -DotProduct(vDir, vToCenter);
        }

        float fLengthSq = SquaredLength(vToCenter);
        if (fAxisDist > 0.0f && fAxisDist * fAxisDist >= fSin * fSin * fLengthSq)
        {
            return fRadius * fRadius >= fLengthSq;
        }
        return true;
    }
    return false;
}

void RedSpotLight::_RecalculateProjectionMatrix() const
{
    PblMatrix mProj;
    memcpy(&mProj, &gMatrixIdentity, sizeof(mProj));
    mProj.m[3][3] = 0.0f;

    const float fScale = (1.0f / m_fTanHalfOuterConeAngle) * 0.5f;
    mProj.m[0][0] = fScale;
    mProj.m[1][1] = fScale;
    mProj.m[2][0] = 0.5f;
    mProj.m[2][1] = 0.5f;
    mProj.m[2][2] = 0.0f;
    mProj.m[2][3] = 1.0f;

    const float fDot = DotProduct(m_vDirection, gVectorUnitY);

    PblMatrix mView;
    if ((float)fabs((double)fDot) > 0.99f)
    {
        mView = DirectionMatrix(m_vDirection, gVectorUnitX, m_vPos);
    }
    else
    {
        mView = DirectionMatrix(m_vDirection, gVectorUnitY, m_vPos);
    }
    m_mProjection = mView.GetInverseFast() * mProj;
    m_bProjectionDirty = false;
}

RedSpotLight RedSpotLight::BLACK(RedColorValue::BLACK, gVectorUnitZ, gVectorZero, 1.0f, 1.0f);
