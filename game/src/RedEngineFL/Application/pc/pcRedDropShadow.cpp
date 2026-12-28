#include <d3dx9math.h>
#include "pcRedDropShadow.h"

#include <math.h>

#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblRef.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "RedEngineFL/Application/pc/pcRenderStateHelpers.h"
#include "RedEngineFL/Graphics/RedAmbientLight.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedStencilShadow.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcParticleShader.h"

extern PblMatrix gMatrixIdentity;

DropShadowRenderable* RedDropShadowManager::_Instance;

static float MIN_COS_VIEW_ANGLE = 0.05f;

static float FADE_COS_VIEW_ANGLE = 0.15f;

static const unsigned int kuiShader = PblHash("Particle");

namespace DropShadowVertex
{
struct VertexC
{
    void SetPos(const PblVector3& v) { pos = v; }
    void SetUV(float fU, float fV)
    {
        uv.u = (short)(fU * 2048.0f);
        uv.v = (short)(fV * 2048.0f);
    }

    PblVector3 pos;
    RedColor color;
    CompressedTexCoord uv;
};

struct VertexU
{
    void SetPos(const PblVector3& v) { pos = v; }
    void SetUV(float fU, float fV)
    {
        u = fU;
        v = fV;
    }

    PblVector3 pos;
    RedColor color;
    float u;
    float v;
};
}

DropShadowRenderable::DropShadowRenderable()
{
    mShadowSize = 1.6f;
    mShadowOffset = 0.1f;
    mPosOffset = 0.1f;
    m_uiTexture = 0;
    m_pShader = 0;
    mShadowCount = 0;
}

void RedDropShadowManager::Init()
{
    _Instance = new DropShadowRenderable();
}

DropShadowRenderable::~DropShadowRenderable()
{
    if (m_pShader)
    {
        m_pShader->Release();
    }
}

void DropShadowRenderable::AddShadow(unsigned int uiTexture, const PblVector3& vPos,
                                     const PblVector3& vNormal, const PblVector3& vDir,
                                     float fStart, float fEnd, float, float fAlpha)
{
    const float fDot = DotProduct(vNormal, vDir);
    const PblVector3 vProj = vDir * vNormal.y - gVectorUnitY * fDot;
    const float fLengthSq = SquaredLength(vProj);
    if (0.0f > fLengthSq)
    {
        return;
    }

    const PblMatrix& camMatrix = RedRenderer::GetCamera()->_Matrix;
    const PblVector3 vViewDir = Normalize(vPos - camMatrix[3]);
    const float fCosView = -DotProduct(vNormal, vViewDir);
    if (MIN_COS_VIEW_ANGLE >= fCosView)
    {
        return;
    }

    if (++mShadowCount > 32)
    {
        mShadowCount = 32;
    }
    _DropShadow& shadow = mShadowsList[mShadowCount - 1];

    float fLength = sqrt(fLengthSq);
    PblVector3 vProjDir = vProj * (1.0f / fLength);

    float fScale = 2.0f;
    if (!(fLength > -fDot * 2.0f))
    {
        fScale = 1.0f / -fDot * fLength;
    }

    const PblVector3 vWidthDir = Normalize(CrossProduct(vDir, vNormal));

    if (FADE_COS_VIEW_ANGLE > fCosView)
    {
        fAlpha = (fCosView - MIN_COS_VIEW_ANGLE) / (FADE_COS_VIEW_ANGLE - MIN_COS_VIEW_ANGLE) * fAlpha;
    }
    RedColor color;
    color.b = 0;
    color.g = 0;
    color.r = 0;
    color.a = (unsigned char)(int)(fAlpha * 255.0f);
    shadow.color = color;

    const PblMatrix& camMatrix2 = RedRenderer::GetCamera()->_Matrix;
    float fOffset = (fStart - mPosOffset) * fScale * mShadowSize;
    const PblVector3 vStart = vProjDir * fOffset + vPos + camMatrix2[2] * mShadowOffset;
    float fRun = fEnd - fStart;
    vProjDir = vProjDir * fScale * fRun * mShadowSize;

    shadow.vtxpos[0] = vStart - vWidthDir;
    shadow.vtxpos[1] = vWidthDir + vStart;
    shadow.vtxpos[2] = vWidthDir + vStart + vProjDir;
    shadow.vtxpos[3] = vStart - vWidthDir + vProjDir;

    if (uiTexture != m_uiTexture)
    {
        m_uiTexture = uiTexture;
        if (m_pShader)
        {
            m_pShader->Release();
            m_pShader = 0;
        }
        if (m_uiTexture)
        {
            if (RedRenderer::pcGetGeometryMode())
            {
                m_pShader = pcRedShader::Create(kuiShader, 0x8282, &m_uiTexture, 1, 0x10004,
                                                RedColor::WHITE, RedColor::BLACK, 32.0f);
            }
            else
            {
                m_pShader = pcRedShader::Create(kuiShader, 0x282, &m_uiTexture, 1, 0x10004,
                                                RedColor::WHITE, RedColor::BLACK, 32.0f);
            }
        }
    }
}

extern "C" void Stage2Log(const char* fmt, ...);
static unsigned s_r0dsAdd, s_r0dsAddOff, s_r0dsDrawn, s_r0dsCalls;

void DropShadowRenderable::Render(int value)
{
    unsigned int uFlags = (unsigned int)value;
    if (++s_r0dsCalls % 300 == 1)
        Stage2Log("R0DROPSH calls=%u queued=%u (quality off %u) drawn=%u now=%d flags=0x%x", s_r0dsCalls, s_r0dsAdd,
                  s_r0dsAddOff, s_r0dsDrawn, mShadowCount, uFlags);
    if (mShadowCount > 0) s_r0dsDrawn += mShadowCount;
    if (mShadowCount <= 0)
    {
        return;
    }

    PblBox box = RedRenderer::GetCamera()->GetCameraBox();
    box._vMax = box._vMax + PblVector3(20.0f, 20.0f, 20.0f);
    box._vMin = box._vMin - PblVector3(20.0f, 20.0f, 20.0f);

    unsigned short usNumVertices = (unsigned short)(mShadowCount * 4);
    unsigned short usNumIndices = (unsigned short)(mShadowCount * 6 - 2);
    pcRedPrimitive* pPrimitive;
    if (RedRenderer::pcGetGeometryMode())
    {
        pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x8282, sizeof(DropShadowVertex::VertexC),
                                            usNumVertices, usNumIndices, false);
    }
    else
    {
        pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x282, sizeof(DropShadowVertex::VertexU),
                                            usNumVertices, usNumIndices, false);
    }
    pPrimitive->SetBoundingBox(box);

    void* pVertices = pPrimitive->BeginVertexData();
    if (!pVertices)
    {
        return;
    }
    unsigned short* pIndices = pPrimitive->BeginIndexData();

    float fShade = 1.0f;
    if (!RedStencilShadow::GetShadowEnable())
    {
        const RedColorValue& sun = ((RedLight*)RedLight::m_sGlobalDirectionals[0])->m_color;
        const RedColorValue& amb = ((RedLight*)RedLight::m_sGlobalAmbient)->m_color;
        RedColor sunColor = sun;
        RedColor ambColor = amb;
        float fSun = (sunColor.r * 0.32f + sunColor.g * 0.43f + sunColor.b * 0.25f) / 255.0f;
        float fAmb = (ambColor.r * 0.32f + ambColor.g * 0.43f + ambColor.b * 0.25f) / 255.0f;
        ((pcParticleShader*)m_pShader)->SetShadowMode(false);
        fShade = fSun / (fAmb + fSun);
    }
    else
    {
        ((pcParticleShader*)m_pShader)->SetShadowMode(true);
    }

    unsigned short usBase = 0;
    if (RedRenderer::pcGetGeometryMode())
    {
        DropShadowVertex::VertexC* pVertex = (DropShadowVertex::VertexC*)pVertices;
        for (int i = 0; i < mShadowCount; ++i)
        {
            const DropShadowRenderable::_DropShadow& shadow = mShadowsList[i];
            RedColor color(shadow.color, (unsigned char)(int)(shadow.color.a * fShade));
            pVertex[0].SetPos(shadow.vtxpos[0]);
            pVertex[0].color = color;
            pVertex[0].SetUV(0.8f, 1.0f);
            pVertex[1].SetPos(shadow.vtxpos[1]);
            pVertex[1].color = color;
            pVertex[1].SetUV(0.2f, 1.0f);
            pVertex[2].SetPos(shadow.vtxpos[2]);
            pVertex[2].color = color;
            pVertex[2].SetUV(0.2f, 0.0f);
            pVertex[3].SetPos(shadow.vtxpos[3]);
            pVertex[3].color = color;
            pVertex[3].SetUV(0.8f, 0.0f);
            pVertex += 4;
            if (usBase)
            {
                pIndices[0] = pIndices[-1];
                pIndices[1] = usBase;
                pIndices += 2;
            }
            pIndices[0] = usBase;
            pIndices[1] = (unsigned short)(usBase + 1);
            pIndices[2] = (unsigned short)(usBase + 3);
            pIndices[3] = (unsigned short)(usBase + 2);
            pIndices += 4;
            usBase += 4;
        }
    }
    else
    {
        DropShadowVertex::VertexU* pVertex = (DropShadowVertex::VertexU*)pVertices;
        for (int i = 0; i < mShadowCount; ++i)
        {
            const DropShadowRenderable::_DropShadow& shadow = mShadowsList[i];
            RedColor color(shadow.color, (unsigned char)(int)(shadow.color.a * fShade));
            pVertex[0].SetPos(shadow.vtxpos[0]);
            pVertex[0].color = color;
            pVertex[0].SetUV(0.8f, 1.0f);
            pVertex[1].SetPos(shadow.vtxpos[1]);
            pVertex[1].color = color;
            pVertex[1].SetUV(0.2f, 1.0f);
            pVertex[2].SetPos(shadow.vtxpos[2]);
            pVertex[2].color = color;
            pVertex[2].SetUV(0.2f, 0.0f);
            pVertex[3].SetPos(shadow.vtxpos[3]);
            pVertex[3].color = color;
            pVertex[3].SetUV(0.8f, 0.0f);
            pVertex += 4;
            if (usBase)
            {
                pIndices[0] = pIndices[-1];
                pIndices[1] = usBase;
                pIndices += 2;
            }
            pIndices[0] = usBase;
            pIndices[1] = (unsigned short)(usBase + 1);
            pIndices[2] = (unsigned short)(usBase + 3);
            pIndices[3] = (unsigned short)(usBase + 2);
            pIndices += 4;
            usBase += 4;
        }
    }

    pPrimitive->EndVertexData();
    pPrimitive->EndIndexData();

    RedRenderer::pcRenderPrimitive(pPrimitive,
                                   m_pShader,
                                   gMatrixIdentity,
                                   RedColor::WHITE,
                                   uFlags | 0x10, 0, 0, 0);
    pPrimitive->Release();
    mShadowCount = 0;
}

void RedDropShadowManager::AddShadow(unsigned int uiTexture, const PblVector3& vPos,
                                     const PblVector3& vNormal, const PblVector3& vDir,
                                     float fStart, float fEnd, float fArg7, float fAlpha)
{
    if (RedRenderer::pcGetRenderOptions().shadowQuality) ++s_r0dsAdd; else ++s_r0dsAddOff;
    if (RedRenderer::pcGetRenderOptions().shadowQuality)
    {
        _Instance->AddShadow(uiTexture, vPos, vNormal, vDir, fStart, fEnd, fArg7, fAlpha);
    }
}

void RedDropShadowManager::Cleanup()
{
    FLRenderer::RemoveRenderable(_Instance);
    delete _Instance;
    _Instance = 0;
}

void RedDropShadowManager::Render(unsigned int value)
{

    if (RedDropShadowManager::_Instance)
    {
        RedDropShadowManager::_Instance->Render((int)value);
    }
}
