#include <float.h>
#include <string.h>

#include "RedOmniLight.h"
#include "RedCamera.h"
#include "RedColor.h"
#include "RedEngineFL/Application/pc/pcRedDebug.h"

class PblMatrix;
extern PblMatrix gMatrixIdentity;

static const float POINT_LIGHT_VISIBILITY_RADIUS_FUDGE = 10.0f;

MemoryPool RedOmniLight::sMemoryPool("RedOmniLight", sizeof(RedOmniLight));

RedOmniLight RedOmniLight::BLACK(PblVector3(0.0f, 0.0f, 0.0f), 0.0f,
                                 RedColorValue(RedColor::BLACK));

RedOmniLight::RedOmniLight(const PblVector3& pos, float fRadius, const RedColorValue& color)
    : RedLight(TYPE_POINT), m_mProjection(gMatrixIdentity), m_bProjectionDirty(true)
{
    memset(&m_d3dLight, 0, sizeof(m_d3dLight));
    m_d3dLight.Type = D3DLIGHT_POINT;
    m_d3dLight.Range = 1.0f;
    m_d3dLight.Falloff = 1.0f;
    m_d3dLight.Attenuation2 = 1.0f;

    SetPosition(pos);
    SetRadius(fRadius);
    SetColor(color);
    _RecalculateProjectionMatrix();
}

RedOmniLight::~RedOmniLight()
{
}

void RedOmniLight::DebugDraw() const
{
    RedDebug::DrawSphere(m_pos, m_radius, m_color);
}

bool RedOmniLight::IsVisible(const RedCamera* pCamera) const
{
    return pCamera->ClassifySphere(m_pos, m_radius + POINT_LIGHT_VISIBILITY_RADIUS_FUDGE, -1.0f)
        != RedCamera::VISIBILITY_NONE;
}

void RedOmniLight::SetColor(const RedColorValue& color)
{
    float fScale = (m_radius * 0.5f) * (m_radius * 0.5f);
    m_color = color;
    m_d3dLight.Diffuse = color;
    m_d3dLight.Diffuse.r *= fScale;
    m_d3dLight.Diffuse.g *= fScale;
    m_d3dLight.Diffuse.b *= fScale;
    m_d3dLight.Specular = m_d3dLight.Diffuse;
}

void RedOmniLight::SetPosition(const PblVector3& pos)
{
    m_pos = pos;
    m_d3dLight.Position = *(const D3DVECTOR*)&pos;
    m_bProjectionDirty = true;
}

void RedOmniLight::SetRadius(float fRadius)
{
    m_radius = fRadius;
    m_d3dLight.Range = (fRadius * 0.5f) * (fRadius * 0.5f) * fRadius;
    m_fRadiusInv = (fRadius > 0.0f) ? 1.0f / fRadius : FLT_MAX;
    m_fRadiusInvSq = (fRadius > 0.0f) ? m_fRadiusInv * m_fRadiusInv : FLT_MAX;
    m_bProjectionDirty = true;
}

void RedOmniLight::_RecalculateProjectionMatrix() const
{
    m_mProjection = gMatrixIdentity;
    if (m_radius > 0.0f)
    {
        float fInv = 1.0f / m_radius;
        m_mProjection.m[0][0] = fInv;
        m_mProjection.m[1][1] = fInv;
        m_mProjection.m[2][2] = fInv;
        m_mProjection.SetTranslation(-m_pos * fInv);
    }
    m_bProjectionDirty = false;
}
