#include <d3dx9math.h>
#include <math.h>

#include <string.h>

#include "RedInterfaceScreen.h"
#include "Red3DModelElementLite.h"
#include "RedHotSpot.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "PebbleFL/Common/PblMath.h"

class PblMatrix;
extern PblMatrix gMatrixIdentity;

float RedInterfaceScreen::sSQRT3 = (float)sqrt(3.0);

RedDirectionalLight RedInterfaceScreen::s_directionalLight[2];

RedLightingState RedInterfaceScreen::s_lightingState;

RedInterfaceScreen RedInterfaceScreen::s_screenFull;

const float RedInterfaceScreen::sfNear = 1.0f;
const float RedInterfaceScreen::sfFar = 10000.0f;

float RedInterfaceScreen::sfHeight = RedInterfaceScreen::sSQRT3 * 0.5f;

float RedInterfaceScreen::sfWidth = RedInterfaceScreen::sSQRT3 * (2.0f / 3.0f);

float gRedInterfaceTranslateX = 1.0f;

float gRedInterfaceTranslateY = 1.0f;

float gRedInterfaceTranslateZ = 1.0f;

float gRedInterfaceScaleX = 1.0f;

float gRedInterfaceScaleY = 1.0f;

RedInterfaceScreen::RedInterfaceScreen()
    : m_uiWidthInPixels(0),
      m_uiHeightInPixels(0),
      m_fSafeZoneOffsetX(0.0f),
      m_fSafeZoneOffsetY(0.0f),
      m_fSafeZoneWidth(1.0f),
      m_fSafeZoneHeight(1.0f)
{
    s_directionalLight[0].SetShadowCaster(false);
    s_directionalLight[0].SetSpecularCaster(true);
    s_directionalLight[1].SetShadowCaster(false);
    s_directionalLight[1].SetSpecularCaster(false);

    memset(&s_lightingState, 0, sizeof(s_lightingState));
    s_lightingState.pDirectionalFactor[0] = 1.0f;
    s_lightingState.pDirectionalFactor[1] = 1.0f;
    s_lightingState.pDirectionalLights[0] = &s_directionalLight[0];
    s_lightingState.pDirectionalLights[1] = &s_directionalLight[1];
    s_lightingState.numDirectionalLights = 2;

    if (s_directionalLight[0].IsSpecularCaster())
    {
        ++s_lightingState.numSpecularLights;
    }
    if (s_directionalLight[1].IsSpecularCaster())
    {
        ++s_lightingState.numSpecularLights;
    }
}

const float RedInterfaceScreen::LEFT = 0.0f;

const float RedInterfaceScreen::TOP = 0.0f;

const float RedInterfaceScreen::RIGHT = 1.0f;

const float RedInterfaceScreen::BOTTOM = 1.0f;

const float RedInterfaceScreen::CENTER = 0.5f;

float RedInterfaceScreen::s_fScreenBottomV = 1.0f;

void RedInterfaceScreen::SetDimensions(unsigned int uiWidth, unsigned int uiHeight)
{
    m_uiWidthInPixels = uiWidth;
    m_uiHeightInPixels = uiHeight;
}

void RedInterfaceScreen::SetSafeZone(float fPercent)
{
    fPercent = Clamp(fPercent, 0.0f, 1.0f);

    m_fSafeZoneHeight = fPercent;
    m_fSafeZoneWidth = fPercent;

    float fMargin = (1.0f - fPercent) * 0.5f;
    m_fSafeZoneOffsetY = fMargin;
    m_fSafeZoneOffsetX = fMargin;
}

void RedInterfaceScreen::SetSafeZone(float fWidth, float fHeight, float fOffsetX, float fOffsetY)
{
    float fRight = Clamp(fWidth + fOffsetX, 0.0f, 1.0f);
    float fBottom = Clamp(fHeight + fOffsetY, 0.0f, 1.0f);

    m_fSafeZoneOffsetX = Clamp(fOffsetX, 0.0f, 1.0f);
    m_fSafeZoneOffsetY = Clamp(fOffsetY, 0.0f, 1.0f);

    m_fSafeZoneWidth = Max(fRight - m_fSafeZoneOffsetX, 0.0f);
    m_fSafeZoneHeight = Max(fBottom - m_fSafeZoneOffsetY, 0.0f);
}

static const float kInv255 = 1.0f / 255.0f;

RedScreenGroupElement::RedScreenGroupElement(const char* pcName)
    : RedGroupElement(pcName)
{
    m_bUseSafeZone = false;
    m_bUsePerspectiveHack = false;

    m_fScreenRelativeY = 0.0f;
    m_fScreenRelativeX = 0.0f;
}

RedScreenGroupElement::RedScreenGroupElement()
{
    m_bUseSafeZone = false;
    m_bUsePerspectiveHack = false;

    m_fScreenRelativeY = 0.0f;
    m_fScreenRelativeX = 0.0f;
}

void RedScreenGroupElement::AddToRedScreen()
{
    RedInterfaceScreen::s_screenFull.AddElement(this);
}

bool RedInterfaceScreen::AddElement(RedScreenGroupElement* pElement)
{
    PblList<RedScreenGroupElement>::Node* pNode =
        (PblList<RedScreenGroupElement>::Node*)&pElement->m_groupNode;
    if (pNode->_pList)
    {
        return false;
    }

    const unsigned char uOrder = pElement->m_zorder;
    PblList<RedScreenGroupElement>::Itor it = m_children.Begin();
    while (it != m_children.End())
    {
        unsigned char uOther = it->m_zorder;
        if (uOrder > uOther)
        {
            break;
        }
        ++it;
    }

    m_children.AddBefore(it.GetNode(), pNode, pElement);
    return true;
}

void RedInterfaceElement::Render(const PblMatrix& mParent, const RedColor& color)
{
    if (!m_bEnabled)
    {
        return;
    }

    PblMatrix mContext = m_mLocal * mParent;

    mContext.m[3][0] = floorf(mContext.m[3][0] + 0.5f);
    mContext.m[3][1] = floorf(mContext.m[3][1] + 0.5f);

    mContext.m[3][3] = 1.0f;

    RenderUsingContext(mContext, m_color * color);

    if (m_pHotSpot)
    {
        m_pHotSpot->SetContext(mContext);
    }
}

void RedInterfaceScreen::Render() const
{
    const bool bShadowMap = RedShadowMap::IsShadowMapEnabled();
    if (bShadowMap)
    {
        RedShadowMap::_bShadowMapEnable = false;
    }
    const bool bFog = RedRenderer::GetFogEnable();
    RedRenderer::SetFogEnable(false);
    const RedCamera* pOldCamera = RedRenderer::GetCamera();

    static RedCamera camera;
    camera.SetMatrix(gMatrixIdentity);
    camera.SetFrustum(sfNear, sfFar, sfWidth,
                      (float)m_uiHeightInPixels * sfWidth * sfHeight /
                          ((float)m_uiWidthInPixels * sfHeight));
    RedRenderer::SetCamera(&camera);

    const float fNearSceneStart = RedRenderer::pcGetNearSceneStart();
    const float fNearSceneEnd = RedRenderer::pcGetNearSceneEnd();
    RedRenderer::pcSetNearSceneStart(0.0f);
    RedRenderer::pcSetNearSceneEnd(0.0f);
    RedRenderer::BeginScene();
    RedHotSpot::UpdateCamera();

    gRedInterfaceScaleX = gRedInterfaceTranslateZ = 640.0f / (float)GetScreenWidth();
    gRedInterfaceScaleY = 480.0f / (float)GetScreenHeight();
    const float fDepth = (float)m_uiWidthInPixels / sfWidth;

    float fScaleX, fScaleY, fUnitX, fUnitY;
    GetScale(fScaleX, fScaleY, fUnitX, fUnitY);

    PblMatrix mScreen;
    PblMatrix mPerspective;

    mPerspective.m[1][1] = gRedInterfaceScaleY * fUnitY;
    mPerspective.m[0][0] = gRedInterfaceScaleX * fUnitX;
    mPerspective.m[0][1] = 0.0f;
    mPerspective.m[0][2] = 0.0f;
    mPerspective.m[0][3] = 0.0f;
    mPerspective.m[1][0] = 0.0f;
    mPerspective.m[1][2] = 0.0f;
    mPerspective.m[1][3] = 0.0f;
    mPerspective.m[2][0] = 0.0f;
    mPerspective.m[2][1] = 0.0f;
    mPerspective.m[2][2] = 1.0f;
    mPerspective.m[2][3] = 0.0f;
    mPerspective.m[3][0] = 0.0f;
    mPerspective.m[3][1] = 0.0f;
    mPerspective.m[3][2] = 0.0f;
    mPerspective.m[3][3] = 1.0f;

    mScreen.m[0][0] = fUnitX;
    mScreen.m[0][1] = 0.0f;
    mScreen.m[0][2] = 0.0f;
    mScreen.m[0][3] = 0.0f;
    mScreen.m[1][0] = 0.0f;
    mScreen.m[1][1] = fUnitY;
    mScreen.m[1][2] = 0.0f;
    mScreen.m[1][3] = 0.0f;
    mScreen.m[2][0] = 0.0f;
    mScreen.m[2][1] = 0.0f;
    mScreen.m[2][2] = 1.0f;
    mScreen.m[2][3] = 0.0f;
    mScreen.m[3][0] = 0.0f;
    mScreen.m[3][1] = 0.0f;
    mScreen.m[3][2] = 0.0f;
    mScreen.m[3][3] = 1.0f;

    for (PblList<RedScreenGroupElement>::Itor it = m_children.Begin(); it != m_children.End(); ++it)
    {
        RedScreenGroupElement* pGroup = it;
        float fX, fY;
        if (pGroup->m_bUseSafeZone)
        {
            fX = m_fSafeZoneWidth * pGroup->m_fScreenRelativeX + m_fSafeZoneOffsetX;
            fY = m_fSafeZoneHeight * pGroup->m_fScreenRelativeY + m_fSafeZoneOffsetY;
        }
        else
        {
            fX = pGroup->m_fScreenRelativeX;
            fY = pGroup->m_fScreenRelativeY;
        }

        const bool bPerspective = pGroup->m_bUsePerspectiveHack;
        Red3DModelElementLite::SetPerspectiveHack(bPerspective);
        if (bPerspective)
        {
            mPerspective[3] = PblVector3(
                gRedInterfaceScaleX * fScaleX * (fX - 0.5f) * gRedInterfaceTranslateX,
                gRedInterfaceScaleY * fScaleY * (fY - 0.5f) * gRedInterfaceTranslateY,
                -(gRedInterfaceTranslateZ * fDepth));
            mPerspective.m[3][3] = 1.0f;
        }
        else
        {
            mScreen[3] = PblVector3((fX - 0.5f) * fScaleX, (fY - 0.5f) * fScaleY, -fDepth);
            mScreen.m[3][3] = 1.0f;
        }
        it->Render(it->m_bUsePerspectiveHack ? mPerspective : mScreen, RedColor::WHITE);
    }

    RedRenderer::EndScene();
    RedRenderer::SetCamera(pOldCamera);
    RedRenderer::pcSetNearSceneStart(fNearSceneStart);
    RedRenderer::pcSetNearSceneEnd(fNearSceneEnd);
    RedRenderer::SetFogEnable(bFog);
    if (bShadowMap)
    {
        RedShadowMap::_bShadowMapEnable = true;
    }
}

bool RedDirectionalLight::AABBIntersect(const PblVector3& vMin, const PblVector3& vMax) const
{
    return true;
}

const PblMatrix& RedDirectionalLight::GetProjectionMatrix() const
{
    if (m_bProjectionDirty)
    {
        _RecalculateProjectionMatrix();
    }
    return (const PblMatrix&)m_mProjection;
}

void RedInterfaceScreen::GetSafeArea(float& fLeft, float& fTop, float& fRight, float& fBottom)
{
    float fWidth, fHeight, fOffsetX, fOffsetY;
    GetSafeZone(fWidth, fHeight, fOffsetX, fOffsetY);

    fLeft = (float)GetScreenWidth() * fOffsetX;
    fRight = (fWidth + fOffsetX) * (float)GetScreenWidth();
    fTop = (float)GetScreenHeight() * fOffsetY;
    fBottom = (fHeight + fOffsetY) * (float)GetScreenHeight();
}

void RedInterfaceScreen::GetSafeZone(float& fWidth, float& fHeight, float& fOffsetX, float& fOffsetY) const
{
    fOffsetX = m_fSafeZoneOffsetX;
    fOffsetY = m_fSafeZoneOffsetY;
    fWidth = m_fSafeZoneWidth;
    fHeight = m_fSafeZoneHeight;
}

void RedInterfaceScreen::GetScale(float& fScaleX, float& fScaleY, float& fUnitX, float& fUnitY) const
{
    fScaleX = (float)m_uiWidthInPixels;
    fScaleY = -(float)m_uiHeightInPixels;
    fUnitX = 1.0f;
    fUnitY = -1.0f;
}

RedInterfaceScreen::~RedInterfaceScreen()
{
    RemoveAllElements();
}

void RedInterfaceScreen::RemoveAllElements()
{
    while (m_children.GetCount())
    {
        m_children.GetFirst()->_pObject->Cleanup();
        m_children.Remove(m_children.GetFirst());
    }
}

bool RedInterfaceScreen::RemoveElement(RedScreenGroupElement* pElement)
{
    PblList<RedScreenGroupElement>::Node* pNode =
        (PblList<RedScreenGroupElement>::Node*)&pElement->m_groupNode;
    if (pNode->_pList != &m_children)
    {
        return false;
    }

    m_children.Remove(pNode);
    return true;
}

void RedScreenGroupElement::RemoveFromRedScreen()
{
    RedInterfaceScreen::s_screenFull.RemoveElement(this);
}

bool RedDirectionalLight::SphereIntersect(const PblVector3& vCenter, float fRadius) const
{
    return true;
}
