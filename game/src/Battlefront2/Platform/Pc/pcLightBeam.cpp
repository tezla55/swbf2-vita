#include <math.h>
#include <d3dx9math.h>

#include "Battlefront2/Source/LightBeam.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblRef.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "pcSunFlare.h"
#include "pcLightBeam.h"

unsigned short s_auiBeamIndices[38];

float s_afBeamAlpha[13];

PblVector3 s_avBeamRadius[6];

unsigned short s_auiHaloIndices[66];

PblVector3 s_avHaloRadius[32];

static bool InitStaticData()
{
    unsigned short* pIndex = s_auiBeamIndices;
    unsigned short i;

    *pIndex++ = 8;
    *pIndex++ = 7;
    for (i = 0; i < 3; i++)
    {
        *pIndex++ = 2 - i;
        *pIndex++ = 6 - i;
    }
    *pIndex++ = 3;
    *pIndex++ = 3;
    *pIndex++ = 9;
    *pIndex++ = 9;
    for (i = 0; i < 6; i++)
    {
        *pIndex++ = i + 3;
        *pIndex++ = i + 10;
    }
    *pIndex++ = 15;
    *pIndex++ = 15;
    for (i = 0; i < 6; i++)
    {
        *pIndex++ = 21 - i;
        *pIndex++ = 14 - i;
    }

    s_afBeamAlpha[0] = 0.0f;
    for (i = 0; i < 6; i++)
    {
        const float f = (float)i;

        float x = (f + 0.5f) * (1.0f / 3.0f) - 1.0f;
        if (x < 0.001f)
        {
            x -= 1.0f / 18.0f;
        }
        else if (x > 0.001f)
        {
            x += 1.0f / 18.0f;
        }
        s_avBeamRadius[i] = PblVector3(x, (float)sqrt((double)(1.0f - x * x)), 0.0f);

        float a = f * 0.4f - 1.0f;
        s_afBeamAlpha[2 * i + 1] = (float)sqrt((double)(1.0f - a * a));
        a = (f + 1.0f) * (1.0f / 3.0f) - 1.0f;
        s_afBeamAlpha[2 * i + 2] = (float)sqrt((double)(1.0f - a * a));
    }

    pIndex = s_auiHaloIndices;
    *pIndex++ = 1;
    *pIndex++ = 2;
    *pIndex++ = 0;
    for (i = 3; i < 17; i += 2)
    {
        *pIndex++ = i;
        *pIndex++ = i;
        *pIndex++ = i + 1;
        *pIndex++ = 0;
    }
    *pIndex++ = 1;
    for (i = 0; i < 16; i++)
    {
        *pIndex++ = i + 1;
        *pIndex++ = i + 17;
    }
    *pIndex++ = 1;
    *pIndex++ = 17;

    const float fStep = PblMath::fTwoPi * (1.0f / 16.0f);
    for (i = 0; i < 16; i++)
    {
        float fSin, fCos;
        PblMath::SinCos(&fSin, &fCos, (float)i * fStep);
        s_avHaloRadius[i] = PblVector3(-fSin, fCos, 0.0f);
        PblMath::SinCos(&fSin, &fCos, ((float)i + 0.5f) * fStep);
        s_avHaloRadius[16 + i] = PblVector3(-fSin, fCos, 0.0f);
    }

    return true;
}

void LightBeamEffect::_PlatformInit()
{
    InitStaticData();

    if (m_pShader)
    {
        m_pShader->Release();
    }

    if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_COMPRESSED)
    {
        m_pShader = pcRedShader::Create(0xe8651328  , 0x1082, 0, 0, 0x10040,
                                        RedColor::WHITE, RedColor::BLACK, 32.0f);
    }
    else
    {
        m_pShader = pcRedShader::Create(0xe8651328  , 0x82, 0, 0, 0x10040,
                                        RedColor::WHITE, RedColor::BLACK, 32.0f);
    }
}

void VertexC::SetPos(const PblVector3& v)
{
    const float x = v.x;
    const float z = v.z;
    const float y = v.y;
    pos.x = (short)((x - CompressedPos::s_vMin.x) * CompressedPos::s_vScaleInv.x - 32767.5f);
    pos.y = (short)((y - CompressedPos::s_vMin.y) * CompressedPos::s_vScaleInv.y - 32767.5f);
    pos.z = (short)((z - CompressedPos::s_vMin.z) * CompressedPos::s_vScaleInv.z - 32767.5f);
}

namespace
{

struct VertexU
{
    PblVector3 pos;
    RedColor color;

    void SetPos(const PblVector3& v) { pos = v; }
    void SetColor(const RedColor& c) { color = c; }
};

}

void LightBeamEffect::RenderLightBeam(const LightBeam* pBeam, unsigned int uiFlags) const
{
    float fNear, fFar, fWidth, fHeight;
    RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
    const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();
    const PblMatrix& mCameraInverse = RedRenderer::GetCamera()->GetMatrixInverse();
    const RedCamera* pEyeCamera = RedRenderer::GetCamera();
    const unsigned int uiViewport = FLRenderer::GetCurrentViewport();

    if (pBeam->_color.a == 0)
    {
        return;
    }
    if (const_cast<LightBeam*>(pBeam)->IsHiddenInView(uiViewport))
    {
        return;
    }

    const PblVector3 vHead = pBeam->m_mWorldMatrix.ApplyTransform(pBeam->_vHeadPosition);
    const float fDistSq = SquaredLength(vHead - pEyeCamera->GetMatrix().GetTranslation());
    if (pBeam->_fSquaredDrawDistance > 0.0f && fDistSq >= pBeam->_fSquaredDrawDistance)
    {
        return;
    }

    PblVector3 vView = mCameraInverse.ApplyTransform(vHead);

    float fRadius;
    if (pBeam->_fLength > 0.0f)
    {
        const float fLength = pBeam->_fLength + pBeam->_fFadeLength;
        float fSize = pBeam->_fTailSizeZ;
        if (pBeam->_fTailSizeX > fSize)
        {
            fSize = pBeam->_fTailSizeX;
        }
        fSize *= 2.0f;
        if (fLength > fSize)
        {
            fRadius = fSize * 0.5f * fSize / fLength + fLength;
        }
        else
        {
            fRadius = fLength * 0.5f * fLength / fSize + fSize;
        }
        if (fNear >= fRadius - vView.z)
        {
            return;
        }
        if (-vView.z - fRadius >= fFar)
        {
            return;
        }
    }
    else
    {
        fRadius = pBeam->_fTailSizeX + pBeam->_fFadeLength;
        if (fNear >= -vView.z)
        {
            return;
        }
        if (-vView.z - fRadius >= fFar)
        {
            return;
        }
    }
    if (((float)fabs((double)(vView.x)) - fRadius) * fNear * 2.0f > -(vView.z * fWidth))
    {
        return;
    }
    if (((float)fabs((double)(vView.y)) - fRadius) * fNear * 2.0f > -(vView.z * fHeight))
    {
        return;
    }

    LensFlare& flare = const_cast<LensFlare&>(pBeam->_Flare);

    if (pBeam->_fLength > 0.0f)
    {

        __declspec(align(16)) PblMatrix mBeam;
        mBeam[1] = pBeam->m_mWorldMatrix.ApplyRotation(pBeam->_vDirection);
        mBeam.m[1][3] = 0.0f;

        const PblVector3& vCamPos = mCamera.GetTranslation();
        PblVector3 vSide = vHead - vCamPos;
        D3DXVec3Normalize((D3DXVECTOR3*)&vSide, (const D3DXVECTOR3*)&CrossProduct(vSide, mBeam.GetYAxis()));
        mBeam[0] = vSide;
        mBeam.m[0][3] = 0.0f;
        mBeam[2] = CrossProduct(mBeam.GetYAxis(), mBeam.GetXAxis());
        mBeam.m[2][3] = 0.0f;
        mBeam.SetTranslation(vHead);

        float fHeadSize = pBeam->_fHeadSizeX;
        float fTailSize = pBeam->_fTailSizeX;
        if (pBeam->_fHeadSizeX != pBeam->_fHeadSizeZ || pBeam->_fTailSizeX != pBeam->_fTailSizeZ)
        {
            const PblMatrix& mWorld = pBeam->m_mWorldMatrix;
            const float fAcrossX = (float)fabs((double)DotProduct(vSide, mWorld.GetXAxis()));
            const float fAcrossZ = (float)fabs((double)DotProduct(vSide, mWorld.GetZAxis()));
            if (pBeam->_fHeadSizeX != pBeam->_fHeadSizeZ)
            {
                fHeadSize = (float)sqrt((double)(pBeam->_fHeadSizeX * pBeam->_fHeadSizeX * fAcrossX * fAcrossX
                                                 + pBeam->_fHeadSizeZ * pBeam->_fHeadSizeZ * fAcrossZ * fAcrossZ));
            }
            if (pBeam->_fTailSizeX != pBeam->_fTailSizeZ)
            {
                fTailSize = (float)sqrt((double)(pBeam->_fTailSizeX * pBeam->_fTailSizeX * fAcrossX * fAcrossX
                                                 + pBeam->_fTailSizeZ * pBeam->_fTailSizeZ * fAcrossZ * fAcrossZ));
            }
        }

        const float fAlong = DotProduct(mBeam.GetYAxis(), vCamPos - vHead);
        const float fAlongT = fAlong / pBeam->_fLength;
        const float fOffSq = fDistSq - fAlong * fAlong;
        const float fOffDist = (float)sqrt((double)fOffSq) - fNear;
        const float fDist = (float)sqrt((double)fDistSq);
        const float fCos = fDist > fHeadSize ? fAlong / fDist : fAlong / fHeadSize;

        float fWidthAtEye;
        if (!(fAlong <= 0.0f) && !(fHeadSize > fTailSize))
        {
            fWidthAtEye = (fTailSize - fHeadSize) * fAlongT + fHeadSize;
        }
        else
        {
            fWidthAtEye = fHeadSize;
        }

        if (!(fCos <= 0.0f) && !(pBeam->_fFlareIntensity <= 0.0f))
        {
            float fConeCos = pBeam->_fFlareCosAngle;
            const float fConeStart = fConeCos > 0.5f ? fConeCos * 0.5f : 0.0f;
            if (!(fConeCos > 0.1f))
            {
                fConeCos = 0.1f;
            }
            if (fConeStart >= fCos)
            {
                RedColor flareColor = pBeam->_color;
                flareColor.a = 0;
                flare.SetColor(flareColor);
                flare.SetSize(fHeadSize * 0.5f);
            }
            else
            {
                float fFlare;
                if (fConeCos >= fCos)
                {
                    const float t = (fCos - fConeStart) / (fConeCos - fConeStart);
                    fFlare = t * 0.5f * t;
                }
                else
                {
                    const float t = (1.0f - fCos) / (1.0f - fConeCos);
                    fFlare = 1.0f - t * 0.5f * t;
                }
                const float fFlareRange = (pBeam->_fLength + pBeam->_fFadeLength) * 2.0f;
                if (fDist > fFlareRange)
                {
                    fFlare = fFlareRange / fDist * fFlare;
                }
                RedColor color = pBeam->_color;
                color.a = (unsigned char)PblMath::Round(pBeam->_color.a * fFlare * pBeam->_fFlareIntensity);
                flare.SetColor(color);
                if (fTailSize > fHeadSize)
                {
                    const float fOff = fOffSq / (fWidthAtEye * fWidthAtEye);
                    if (fOff < 4.0f)
                    {
                        flare.SetSize((1.0f - fOff * 0.25f) * ((fTailSize - fHeadSize) * 0.5f) + fHeadSize * 0.5f);
                    }
                    else
                    {
                        flare.SetSize(fHeadSize * 0.5f);
                    }
                }
                else
                {
                    flare.SetSize(fHeadSize * 0.5f);
                }
            }
        }
        else
        {
            RedColor flareColor = pBeam->_color;
            flareColor.a = 0;
            flare.SetColor(flareColor);
            flare.SetSize(fHeadSize * 0.5f);
        }

        float fIntensity = (1.0f - fCos * fCos) * pBeam->_fBeamIntensity;
        if (fOffDist < 0.0f)
        {
            fIntensity = 0.0f;
        }
        else if (fWidthAtEye > fOffDist)
        {
            fIntensity *= fOffDist / fWidthAtEye;
        }
        if (pBeam->_fSquaredDrawDistance > 0.0f && fDistSq > pBeam->_fSquaredDrawDistance * (0.9f * 0.9f))
        {
            fIntensity *= (1.0f - fDistSq / pBeam->_fSquaredDrawDistance) * (1.0f / (1.0f - 0.9f * 0.9f));
        }
        if (pBeam->_color.a * fIntensity <= 0.5f / 255.0f)
        {
            return;
        }

        RedColor edgeColor = pBeam->_color;
        edgeColor.a = 0;
        const float fFadeWidth = (float)fabs((double)(fCos)) * (fTailSize - pBeam->_fFadeLength) + pBeam->_fFadeLength;
        const float fFadeIntensity = pBeam->_fFadeAmount * fIntensity;
        const float fMaxSize = (fTailSize > fHeadSize ? fTailSize : fHeadSize) * 1.01f;
        const PblBox box(-fMaxSize, -0.01f, -1.0f,
                         fMaxSize, (pBeam->_fLength + fFadeWidth) * 1.01f, 1.0f);

        pcRedPrimitive* pPrimitive;
        if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_COMPRESSED)
        {
            pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x1082, sizeof(VertexC), 22, 38, false);
            CompressedPos::SetBoundingBox(box);
        }
        else
        {
            pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x82, sizeof(VertexU), 22, 38, false);
        }
        pPrimitive->m_bbox = box;
        unsigned short* pIndices = pPrimitive->BeginIndexData();
        void* pVertexData = pPrimitive->BeginVertexData();
        if (!pVertexData)
        {
            return;
        }

        int i;
        if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_COMPRESSED)
        {
            VertexC* pVertex = (VertexC*)pVertexData;
            for (i = 0; i < 3u; i++, pVertex++)
            {
                pVertex->SetPos(PblVector3(((float)i * 0.59999973f - 0.6f) * fHeadSize, 0.0f, 0.0f));
                pVertex->SetColor(edgeColor);
            }
            for (i = 0; i < 6u; i++, pVertex++)
            {
                pVertex->SetPos(PblVector3(((float)i * 0.4f - 1.0f) * fHeadSize, fHeadSize * 0.2f, 0.0f));
                RedColor color = pBeam->_color;
                color.a = (unsigned char)(int)(pBeam->_color.a * fIntensity * s_afBeamAlpha[2 * i + 1]);
                pVertex->SetColor(color);
            }
            const float fLength = pBeam->_fLength;
            for (i = 0; i < 7u; i++, pVertex++)
            {
                pVertex->SetPos(PblVector3(((float)i * (1.0f / 3.0f) - 1.0f) * fTailSize, fLength, 0.0f));
                RedColor color = pBeam->_color;
                color.a = (unsigned char)(int)(pBeam->_color.a * fFadeIntensity * s_afBeamAlpha[2 * i]);
                pVertex->SetColor(color);
            }
            for (i = 0; i < 6u; i++, pVertex++)
            {
                const float x = s_avBeamRadius[i].x * fTailSize;
                const float y = s_avBeamRadius[i].y * fFadeWidth + fLength;
                const float z = 0.0f;
                pVertex->pos.x = (short)((x - CompressedPos::s_vMin.x) * CompressedPos::s_vScaleInv.x - 32767.5f);
                pVertex->pos.y = (short)((y - CompressedPos::s_vMin.y) * CompressedPos::s_vScaleInv.y - 32767.5f);
                pVertex->pos.z = (short)((z - CompressedPos::s_vMin.z) * CompressedPos::s_vScaleInv.z - 32767.5f);
                pVertex->SetColor(edgeColor);
            }
        }
        else
        {
            VertexU* pVertex = (VertexU*)pVertexData;
            for (i = 0; i < 3u; i++, pVertex++)
            {
                pVertex->SetPos(PblVector3(((float)i * 0.59999973f - 0.6f) * fHeadSize, 0.0f, 0.0f));
                pVertex->SetColor(edgeColor);
            }
            for (i = 0; i < 6u; i++, pVertex++)
            {
                pVertex->SetPos(PblVector3(((float)i * 0.4f - 1.0f) * fHeadSize, fHeadSize * 0.2f, 0.0f));
                RedColor color = pBeam->_color;
                color.a = (unsigned char)(int)(pBeam->_color.a * fIntensity * s_afBeamAlpha[2 * i + 1]);
                pVertex->SetColor(color);
            }
            const float fLength = pBeam->_fLength;
            for (i = 0; i < 7u; i++, pVertex++)
            {
                pVertex->SetPos(PblVector3(((float)i * (1.0f / 3.0f) - 1.0f) * fTailSize, fLength, 0.0f));
                RedColor color = pBeam->_color;
                color.a = (unsigned char)(int)(pBeam->_color.a * fFadeIntensity * s_afBeamAlpha[2 * i]);
                pVertex->SetColor(color);
            }
            for (i = 0; i < 6u; i++, pVertex++)
            {
                pVertex->SetPos(PblVector3(s_avBeamRadius[i].x * fTailSize,
                                           s_avBeamRadius[i].y * fFadeWidth + fLength, 0.0f));
                pVertex->SetColor(edgeColor);
            }
        }
        for (i = 0; i < 38u; i++)
        {
            *pIndices++ = s_auiBeamIndices[i];
        }

        pPrimitive->EndIndexData();
        pPrimitive->EndVertexData();
        RedRenderer::pcRenderPrimitive(pPrimitive, m_pShader,
                                       mBeam, RedColor::WHITE,
                                       uiFlags, 0, 0, 0);
        pPrimitive->Release();
    }
    else
    {

        const float fInner = pBeam->_fTailSizeX;
        float fFade = 1.0f;
        const float fDepth = -vView.z - fNear;
        const float fOuterRadius = fInner + pBeam->_fFadeLength;
        if (fOuterRadius > fDepth)
        {
            if (fInner > fDepth)
            {
                return;
            }
            fFade = (fDepth - fInner) / (fOuterRadius - fInner);
        }
        const float fAlpha = pBeam->_color.a * fFade;
        RedColor flareColor = pBeam->_color;
        flareColor.a = (unsigned char)PblMath::Round(pBeam->_fFlareIntensity * fAlpha);
        const unsigned char ucAlpha = (unsigned char)PblMath::Round(pBeam->_fBeamIntensity * fAlpha);
        flare.SetColor(flareColor);
        flare.SetSize(pBeam->_fHeadSizeX);
        if (!ucAlpha)
        {
            return;
        }

        RedColor centerColor = pBeam->_color;
        centerColor.a = ucAlpha;
        RedColor innerColor = pBeam->_color;
        innerColor.a = (unsigned char)(int)(ucAlpha * pBeam->_fFadeAmount);
        RedColor edgeColor = pBeam->_color;
        edgeColor.a = 0;
        const PblVector3 vCenter(0.0f, 0.0f, fInner);
        const float fBound = fOuterRadius * 1.01f;
        const PblBox box(-fBound, -fBound, -fBound, fBound, fBound, fBound);

        pcRedPrimitive* pPrimitive;
        if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_COMPRESSED)
        {
            pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x1082, sizeof(VertexC), 33, 66, false);
            CompressedPos::SetBoundingBox(box);
        }
        else
        {
            pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x82, sizeof(VertexU), 33, 66, false);
        }
        pPrimitive->m_bbox = box;
        unsigned short* pIndices = pPrimitive->BeginIndexData();
        void* pVertexData = pPrimitive->BeginVertexData();
        if (!pVertexData)
        {
            return;
        }

        int i;
        if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_COMPRESSED)
        {
            VertexC* pVertex = (VertexC*)pVertexData;
            pVertex->SetPos(vCenter);
            pVertex->SetColor(centerColor);
            pVertex++;
            for (i = 0; i < 16u; i++, pVertex++)
            {
                pVertex->SetPos(vCenter + s_avHaloRadius[i] * fInner);
                pVertex->SetColor(innerColor);
            }
            for (i = 0; i < 16u; i++, pVertex++)
            {
                const PblVector3& r = s_avHaloRadius[16 + i];
                pVertex->SetPos(PblVector3(r.x * fOuterRadius, r.y * fOuterRadius, fOuterRadius * r.z));
                pVertex->SetColor(edgeColor);
            }
        }
        else
        {
            VertexU* pVertex = (VertexU*)pVertexData;
            pVertex->SetPos(vCenter);
            pVertex->SetColor(centerColor);
            pVertex++;
            for (i = 0; i < 16u; i++, pVertex++)
            {
                pVertex->SetPos(vCenter + s_avHaloRadius[i] * fInner);
                pVertex->SetColor(innerColor);
            }
            for (i = 0; i < 16u; i++, pVertex++)
            {
                const PblVector3& r = s_avHaloRadius[16 + i];
                pVertex->SetPos(PblVector3(r.x * fOuterRadius, r.y * fOuterRadius, fOuterRadius * r.z));
                pVertex->SetColor(edgeColor);
            }
        }
        for (i = 0; i < 66u; i++)
        {
            *pIndices++ = s_auiHaloIndices[i];
        }

        pPrimitive->EndIndexData();
        pPrimitive->EndVertexData();

        __declspec(align(16)) PblMatrix mHalo = mCamera;
        mHalo.SetTranslation(vHead);
        RedRenderer::pcRenderPrimitive(pPrimitive, m_pShader,
                                       mHalo, RedColor::WHITE,
                                       uiFlags, 0, 0, 0);
        pPrimitive->Release();
    }
}

void LightBeamEffect::_PlatformCleanup()
{
    if (m_pShader)
    {
        m_pShader->Release();
        m_pShader = 0;
    }
}
