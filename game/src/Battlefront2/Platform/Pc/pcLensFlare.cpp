extern "C" void R0FlareSample(void* src, void* dst, int outX, int outY, int inX, int inY);
extern "C" int R0SceneLogNow(void); extern "C" void Stage4Log(const char*, ...);
extern "C" unsigned R0FlareFrame(void); extern "C" unsigned g_r0FlareLogEvery; extern int g_r0FlarePvs;
extern int g_r0FlareMerge;
extern int g_r0HaloSplit;
extern int g_r0HaloProbe;
extern "C" void R0HaloPush(const void* dst, int slot, int group, int rays, int col, const float* wp, float vz, float size, float hit, const long* rc);
#include <d3dx9math.h>
#include "Battlefront2/Source/LensFlare.h"
#include <math.h>

#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexBuffer.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcFlareShader.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcSampleShader.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "RedEngineFL/Portals/Portal.h"
#include "Battlefront2/Source/CollisionManager.h"
#include "Battlefront2/Source/CollisionObject.h"

static RedTexture* s_sampleTex;

static RedTexture* s_intensityTex;

static pcRedShader* s_pClearShader;

static pcSampleShader* s_pSampleShader;

static pcRedPrimitive* s_samplePoints;

static pcFlareShader* s_pFlareShader;

static pcFlareShader* s_pFillShader;

struct CompressedPosXY
{
    short x;
    short y;
    static void SetBoundingBox(const PblBox& box)
    {
        s_vMin = box.GetMin();
        s_vScale = (box.GetMax() - box.GetMin()) / 65535.0f;
        s_vScaleInv = PblVector3(1.0f / s_vScale.x, 1.0f / s_vScale.y, 1.0f / s_vScale.z);
    }

    static PblVector3 s_vMin;
    static PblVector3 s_vScale;
    static PblVector3 s_vScaleInv;
};

PblVector3 CompressedPosXY::s_vMin;

PblVector3 CompressedPosXY::s_vScale = { 1.0f / 65535.0f, 1.0f / 65535.0f, 1.0f / 65535.0f };

PblVector3 CompressedPosXY::s_vScaleInv = { 65535.0f, 65535.0f, 65535.0f };

static PblBox s_boundingBox(-2200.0f, -2200.0f, -2200.0f, 2200.0f, 2200.0f, 2200.0f);

static const float kfFadeDrawDistance = 0.9f;

static const float kfFadeDrawDistanceSquared = kfFadeDrawDistance * kfFadeDrawDistance;

static const float kfFadeDrawDistanceFactor = 1.0f / (1.0f - kfFadeDrawDistanceSquared);

struct FlareCompressedVertex
{
    CompressedPos pos;
    RedColor color;
    CompressedTexCoord uv;
};

struct FlareVertex
{
    PosXYZ pos;
    RedColor color;
    TexCoord uv;
};

template <class VERTEX>
void LensFlare::EmitRing(VERTEX*& pVertices, const PblVector3& vPosition, float fAngle,
              float fInnerRadius, float fMiddleRadius, float fOuterRadius,
              const RedColor& innerColor, const RedColor& middleColor,
              const RedColor& outerColor, int iSegments, float fU, float fV)
{
    float fSin, fCos;
    PblMath::SinCos(&fSin, &fCos, fAngle);
    PblVector3 tempPos = vPosition + PblVector3(fCos * fInnerRadius, fSin * fInnerRadius, 0.0f);
    pVertices->pos.SetPos(tempPos);
    ++pVertices;
    for (int i = 0; i <= iSegments; ++i)
    {
        PblMath::SinCos(&fSin, &fCos, (float)i * 6.2831855f / (float)iSegments + fAngle);
        PblVector3 vSegPos[3] = {
            vPosition + PblVector3(fCos * fInnerRadius, fSin * fInnerRadius, 0.0f),
            vPosition + PblVector3(fCos * fMiddleRadius, fSin * fMiddleRadius, 0.0f),
            vPosition + PblVector3(fCos * fOuterRadius, fSin * fOuterRadius, 0.0f)
        };
        pVertices[0].pos.SetPos(vSegPos[0]);
        pVertices[0].color = innerColor;
        pVertices[0].uv.SetUV(fU, fV);
        pVertices[1].pos.SetPos(vSegPos[1]);
        pVertices[1].color = middleColor;
        pVertices[1].uv.SetUV(fU, fV);
        if (i == 0)
        {
            pVertices[2 * iSegments + 2].pos.SetPos(vSegPos[1]);
            pVertices[2 * iSegments + 2].color = middleColor;
            pVertices[2 * iSegments + 2].uv.SetUV(fU, fV);
        }
        pVertices[2 * iSegments + 3].pos.SetPos(vSegPos[1]);
        pVertices[2 * iSegments + 3].color = middleColor;
        pVertices[2 * iSegments + 3].uv.SetUV(fU, fV);
        pVertices[2 * iSegments + 4].pos.SetPos(vSegPos[2]);
        pVertices[2 * iSegments + 4].color = outerColor;
        pVertices[2 * iSegments + 4].uv.SetUV(fU, fV);
        pVertices += 2;
    }
    pVertices += 2 * iSegments + 3;
    PblMath::SinCos(&fSin, &fCos, fAngle);
    tempPos = vPosition + PblVector3(fCos * fOuterRadius, fSin * fOuterRadius, 0.0f);
    pVertices->pos.SetPos(tempPos);
    ++pVertices;
}

template void LensFlare::EmitRing<FlareVertex>(FlareVertex*&, const PblVector3&, float,
                        float, float, float, const RedColor&, const RedColor&,
                        const RedColor&, int, float, float);

template void LensFlare::EmitRing<FlareCompressedVertex>(FlareCompressedVertex*&, const PblVector3&, float,
                        float, float, float, const RedColor&, const RedColor&,
                        const RedColor&, int, float, float);

static short CompressedPos_Encode(float f, float fMin, float fScaleInv)
{
    return (short)((f - fMin) * fScaleInv - 32767.5f);
}

static void CompressedPos_SetPos(CompressedPos& pos, float fX, float fY, float fZ)
{
    pos.x = CompressedPos_Encode(fX, CompressedPos::s_vMin.x, CompressedPos::s_vScaleInv.x);
    pos.y = CompressedPos_Encode(fY, CompressedPos::s_vMin.y, CompressedPos::s_vScaleInv.y);
    pos.z = CompressedPos_Encode(fZ, CompressedPos::s_vMin.z, CompressedPos::s_vScaleInv.z);
}

template <>
void LensFlareEffect::LensFlareList::Render<FlareCompressedVertex, 37506>() const;
template <>
void LensFlareEffect::LensFlareList::Render<FlareVertex, 642>() const;

static void R0FlarePvsReset();

void LensFlareEffect::PlatformInit()
{

    const int iSampleSize = g_r0FlareMerge ? 128 : 64;
    s_sampleTex = new RedTexture(iSampleSize, iSampleSize, D3DFMT_A8R8G8B8, 1, D3DUSAGE_RENDERTARGET,
                                 D3DPOOL_DEFAULT, 0);
    s_intensityTex = new RedTexture(16, 16, D3DFMT_A8R8G8B8, 1, D3DUSAGE_RENDERTARGET,
                                    D3DPOOL_DEFAULT, 0);
    s_pClearShader = pcRedShader::Create(0x5c6e1222  , 3, 0, 0, 0x80000,
                                         RedColor::WHITE, RedColor::BLACK, 32.0f);

    if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_UNCOMPRESSED)
    {
        s_samplePoints = pcRedPrimitive::Create(D3DPT_POINTLIST, 2, 12, 256, 0, true);
        float* v = (float*)s_samplePoints->BeginVertexData();
        if (!v)
        {
            return;
        }
        for (int i = 0; i < 16; i++)
        {
            for (int j = 0; j < 16; j++)
            {
                v[0] = (float)i;
                v[1] = (float)j;
                v[2] = 0.0f;
                v += 3;
            }
        }
        s_samplePoints->EndVertexData();

        s_pFlareShader = (pcFlareShader*)pcRedShader::Create(
            kuiFlareShader, 0x282, 0, 0, 0x130040, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pFlareShader->SetTexture(s_intensityTex);
        s_pFillShader = (pcFlareShader*)pcRedShader::Create(
            kuiFlareShader, 0x82, 0, 0, 0x10040, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pSampleShader = (pcSampleShader*)pcRedShader::Create(
            kuiSampleShader, 2, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pSampleShader->SetInputTexture(s_sampleTex);
        s_pSampleShader->SetScale(1.0f / 255.0f);
        s_pSampleShader->SetOutputPosition(0.0f, 0.0f);
    }
    else
    {
        s_samplePoints = pcRedPrimitive::Create(D3DPT_POINTLIST, 0x1002, 8, 256, 0, true);
        s_samplePoints->m_bbox = PblBox(0.0f, 0.0f, 0.0f, 17.0f, 17.0f, 0.0f);
        CompressedPos::SetBoundingBox(PblBox(0.0f, 0.0f, 0.0f, 17.0f, 17.0f, 0.0f));
        short* v = (short*)s_samplePoints->BeginVertexData();
        if (!v)
        {
            return;
        }
        for (int i = 0; i < 16; i++)
        {
            for (int j = 0; j < 16; j++)
            {
                v[0] = (short)(((float)i - CompressedPos::s_vMin.x) * CompressedPos::s_vScaleInv.x - 32767.5f);
                v[1] = (short)(((float)j - CompressedPos::s_vMin.y) * CompressedPos::s_vScaleInv.y - 32767.5f);
                v[2] = (short)((0.0f - CompressedPos::s_vMin.z) * CompressedPos::s_vScaleInv.z - 32767.5f);
                v += 4;
            }
        }
        s_samplePoints->EndVertexData();

        s_pFlareShader = (pcFlareShader*)pcRedShader::Create(
            kuiFlareShader, 0x9282, 0, 0, 0x130040, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pFlareShader->SetTexture(s_intensityTex);
        s_pFillShader = (pcFlareShader*)pcRedShader::Create(
            kuiFlareShader, 0x1082, 0, 0, 0x10040, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pSampleShader = (pcSampleShader*)pcRedShader::Create(
            kuiSampleShader, 0x1002, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pSampleShader->SetInputTexture(s_sampleTex);
        s_pSampleShader->SetScale(1.0f / 255.0f);
        s_pSampleShader->SetOutputPosition(0.0f, 0.0f);
    }

}

void LensFlareEffect::PlatformCleanup()
{
    R0FlarePvsReset();
    if (s_samplePoints)
    {
        s_samplePoints->Release();
        s_samplePoints = 0;
    }
    delete s_sampleTex;
    delete s_intensityTex;
    if (s_pClearShader)
    {
        s_pClearShader->Release();
        s_pClearShader = 0;
    }
    if (s_pFlareShader)
    {
        s_pFlareShader->Release();
        s_pFlareShader = 0;
    }
    if (s_pSampleShader)
    {
        s_pSampleShader->Release();
        s_pSampleShader = 0;
    }
    if (s_pFillShader)
    {
        s_pFillShader->Release();
        s_pFillShader = 0;
    }
    _List.Cleanup();
}

template <class LIST, class VERTEX, unsigned FMT> static void R0RenderMerged(const LIST& list);

void LensFlareEffect::Render(int value)
{
    if (value & 0x200000)
    {
        return;
    }
    if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_UNCOMPRESSED)
    {
        if (g_r0FlareMerge) R0RenderMerged<LensFlareEffect::LensFlareList, FlareVertex, 642>(_List);
        else _List.Render<FlareVertex, 642>();
    }
    else
    {
        if (g_r0FlareMerge) R0RenderMerged<LensFlareEffect::LensFlareList, FlareCompressedVertex, 37506>(_List);
        else _List.Render<FlareCompressedVertex, 37506>();
    }
}

static bool IsFlareVisible(const LensFlare* pFlare, unsigned int uiView, const PblMatrix& mView,
                           float fNear, float fFar, float fWidth, float fHeight,
                           PblVector3& vPosition, float& fSize, float& fSquaredDistance)
{
    if (pFlare->GetColor().a == 0)
    {
        return false;
    }
    if (pFlare->IsHiddenInView(uiView))
    {
        return false;
    }

    vPosition = mView.ApplyTransform(pFlare->m_mWorldMatrix.GetTranslation());
    fSize = pFlare->GetSize();

    if (fNear > -vPosition.z || -vPosition.z > fFar)
    {
        return false;
    }

    if (pFlare->GetSquaredDrawDistance() > 0.0f)
    {
        fSquaredDistance = vPosition.x * vPosition.x + vPosition.y * vPosition.y +
                           vPosition.z * vPosition.z;
        if (!(fSquaredDistance < pFlare->GetSquaredDrawDistance()))
        {
            return false;
        }
    }
    else
    {
        fSquaredDistance = 0.0f;
    }

    if (((float)fabs(vPosition.x) - fSize) * fNear * 2.0f > -(vPosition.z * fWidth))
    {
        return false;
    }
    if (((float)fabs(vPosition.y) - fSize) * fNear * 2.0f > -(vPosition.z * fHeight))
    {
        return false;
    }
    return true;
}

static void SetFillVertex(FlareCompressedVertex& vertex, float fX, float fY, float fZ)
{
    CompressedPos_SetPos(vertex.pos, fX, fY, fZ);
    vertex.color = RedColor::WHITE;
}

template <>
void LensFlare::Emit<FlareCompressedVertex>(FlareCompressedVertex*& pVertices,
                                           const PblVector3& pos, float fU,
                                           float fV, float fFade)
{
    const float angle = ((pos.y * 2.0f * 3.1415901f + pos.x * 3.1415901f) / pos.z)
                      + _fSize * 1.0472f + _fRandomRotOffset;
    float fSin[2], fCos[2];
    PblMath::SinCos(&fSin[0], &fCos[0], angle);
    PblMath::SinCos(&fSin[1], &fCos[1], 1.0472f - angle);
    const float size = _fSize * 2.0f;
    PblVector3 vVert[6];
    vVert[0] = pos + PblVector3(fCos[0] * size, fSin[0] * (size * 2.0f), 0.0f);
    vVert[1] = pos + PblVector3((fCos[0] * -0.5f - fSin[0] * 0.866f) * size,
                               (fCos[0] * 0.866f - fSin[0] * 0.5f) * (size * 2.0f), 0.0f);
    vVert[2] = pos + PblVector3((fCos[0] * -0.5f - fSin[0] * -0.866f) * size,
                               (fSin[0] * -0.5f - fCos[0] * 0.866f) * (size * 2.0f), 0.0f);
    vVert[3] = pos + PblVector3(fCos[1] * (size * 3.5f), fSin[1] * size, 0.0f);
    vVert[4] = pos + PblVector3((fCos[1] * -0.5f - fSin[1] * 0.866f) * (size * 3.5f),
                               (fCos[1] * 0.866f - fSin[1] * 0.5f) * size, 0.0f);
    vVert[5] = pos + PblVector3((fCos[1] * -0.5f - fSin[1] * -0.866f) * (size * 3.5f),
                               (fSin[1] * -0.5f - fCos[1] * 0.866f) * size, 0.0f);

    RedColor faded(_color, (unsigned char)(int)((float)_color.a * fFade));
    RedColor black(RedColor::BLACK, 0);
    pVertices[0].pos.SetPos(vVert[0].x, vVert[0].y, vVert[0].z);
    pVertices[0].uv.SetUV(fU, fV);
    pVertices[0].color = black;
    pVertices[1] = pVertices[0];
    pVertices[2].pos.SetPos(vVert[1].x, vVert[1].y, vVert[1].z);
    pVertices[2].uv.SetUV(fU, fV);
    pVertices[2].color = black;
    pVertices[3].pos.SetPos(pos.x, pos.y, pos.z);
    pVertices[3].uv.SetUV(fU, fV);
    pVertices[3].color = faded;
    pVertices[4].pos.SetPos(vVert[2].x, vVert[2].y, vVert[2].z);
    pVertices[4].uv.SetUV(fU, fV);
    pVertices[4].color = black;
    pVertices[5].pos.SetPos(vVert[0].x, vVert[0].y, vVert[0].z);
    pVertices[5].uv.SetUV(fU, fV);
    pVertices[5].color = black;
    pVertices[6] = pVertices[5];
    pVertices[7].pos.SetPos(vVert[3].x, vVert[3].y, vVert[3].z);
    pVertices[7].uv.SetUV(fU, fV);
    pVertices[7].color = black;
    pVertices[8] = pVertices[7];
    pVertices[9].pos.SetPos(vVert[4].x, vVert[4].y, vVert[4].z);
    pVertices[9].uv.SetUV(fU, fV);
    pVertices[9].color = black;
    pVertices[10].pos.SetPos(pos.x, pos.y, pos.z);
    pVertices[10].uv.SetUV(fU, fV);
    pVertices[10].color = faded;
    pVertices[11].pos.SetPos(vVert[5].x, vVert[5].y, vVert[5].z);
    pVertices[11].uv.SetUV(fU, fV);
    pVertices[11].color = black;
    pVertices[12].pos.SetPos(vVert[3].x, vVert[3].y, vVert[3].z);
    pVertices[12].uv.SetUV(fU, fV);
    pVertices[12].color = black;
    pVertices[13] = pVertices[12];
    pVertices += 14;

    RedColor clear(_color, 0);
    RedColor half(_color, _color.a >> 1);
    EmitRing(pVertices, pos, angle, 0.0f, _fSize, _fSize * 4.0f,
             _color, half, clear, 12, fU, fV);
}

static void SetFillVertex(FlareVertex& vertex, float fX, float fY, float fZ)
{
    vertex.pos.x = fX;
    vertex.pos.y = fY;
    vertex.pos.z = fZ;
    vertex.color = RedColor::WHITE;
}

template <>
void LensFlare::Emit<FlareVertex>(FlareVertex*& pVertices, const PblVector3& pos, float fU,
                                  float fV, float fFade)
{
    const float angle = ((pos.y * 2.0f * 3.1415901f + pos.x * 3.1415901f) / pos.z)
                      + _fSize * 1.0472f + _fRandomRotOffset;
    float fSin[2], fCos[2];
    PblMath::SinCos(&fSin[0], &fCos[0], angle);
    PblMath::SinCos(&fSin[1], &fCos[1], 1.0472f - angle);
    const float size = _fSize * 2.0f;
    const float size2 = size * 2.0f;
    const float size35 = size * 3.5f;
    PblVector3 v0 = pos + PblVector3(fCos[0] * size, fSin[0] * size2, 0.0f);
    PblVector3 v1 = pos + PblVector3((fCos[0] * -0.5f - fSin[0] * 0.866f) * size,
                                     (fCos[0] * 0.866f - fSin[0] * 0.5f) * size2, 0.0f);
    PblVector3 v2 = pos + PblVector3((fCos[0] * -0.5f - fSin[0] * -0.866f) * size,
                                     (fSin[0] * -0.5f - fCos[0] * 0.866f) * size2, 0.0f);
    PblVector3 v3 = pos + PblVector3(fCos[1] * size35, fSin[1] * size, 0.0f);
    PblVector3 v4 = pos + PblVector3((fCos[1] * -0.5f - fSin[1] * 0.866f) * size35,
                                     (fCos[1] * 0.866f - fSin[1] * 0.5f) * size, 0.0f);
    PblVector3 v5 = pos + PblVector3((fCos[1] * -0.5f - fSin[1] * -0.866f) * size35,
                                     (fSin[1] * -0.5f - fCos[1] * 0.866f) * size, 0.0f);

    RedColor faded(_color, (unsigned char)(int)((float)_color.a * fFade));
    RedColor black(RedColor::BLACK, 0);
    pVertices[0].pos.SetPos(v0.x, v0.y, v0.z);
    pVertices[0].uv.SetUV(fU, fV);
    pVertices[0].color = black;
    pVertices[1] = pVertices[0];
    pVertices[2].pos.SetPos(v1.x, v1.y, v1.z);
    pVertices[2].uv.SetUV(fU, fV);
    pVertices[2].color = black;
    pVertices[3].pos.SetPos(pos.x, pos.y, pos.z);
    pVertices[3].uv.SetUV(fU, fV);
    pVertices[3].color = faded;
    pVertices[4].pos.SetPos(v2.x, v2.y, v2.z);
    pVertices[4].uv.SetUV(fU, fV);
    pVertices[4].color = black;
    pVertices[5].pos.SetPos(v0.x, v0.y, v0.z);
    pVertices[5].uv.SetUV(fU, fV);
    pVertices[5].color = black;
    pVertices[6] = pVertices[5];
    pVertices[7].pos.SetPos(v3.x, v3.y, v3.z);
    pVertices[7].uv.SetUV(fU, fV);
    pVertices[7].color = black;
    pVertices[8] = pVertices[7];
    pVertices[9].pos.SetPos(v4.x, v4.y, v4.z);
    pVertices[9].uv.SetUV(fU, fV);
    pVertices[9].color = black;
    pVertices[10].pos.SetPos(pos.x, pos.y, pos.z);
    pVertices[10].uv.SetUV(fU, fV);
    pVertices[10].color = faded;
    pVertices[11].pos.SetPos(v5.x, v5.y, v5.z);
    pVertices[11].uv.SetUV(fU, fV);
    pVertices[11].color = black;
    pVertices[12].pos.SetPos(v3.x, v3.y, v3.z);
    pVertices[12].uv.SetUV(fU, fV);
    pVertices[12].color = black;
    pVertices[13] = pVertices[12];
    pVertices += 14;

    RedColor clear(_color, 0);
    RedColor half(_color, _color.a >> 1);
    EmitRing(pVertices, pos, angle, 0.0f, _fSize, _fSize * 4.0f,
             _color, half, clear, 12, fU, fV);
}

template <>
void LensFlareEffect::LensFlareList::Render<FlareVertex, 642>() const
{
    const PblMatrix& mView = RedRenderer::GetCamera()->GetMatrixInverse();
    RedRenderer::GetCamera();
    float fNear;
    float fFar;
    float fWidth;
    float fHeight;
    RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
    const unsigned int uiView = FLRenderer::GetCurrentViewport();
    float fViewMinX;
    float fViewMinY;
    float fViewMaxX;
    float fViewMaxY;
    RedRenderer::pcGetViewportExtents(fViewMinX, fViewMinY, fViewMaxX, fViewMaxY);

    PblVector3 vPosition;
    float fSize = 0.0f;
    float fSquaredDistance = 0.0f;
    Itor it(*this);
    for (; it; ++it)
    {
        if (IsFlareVisible(it, uiView, mView, fNear, fFar, fWidth, fHeight, vPosition, fSize,
                           fSquaredDistance))
        {
            break;
        }
    }
    if (!it)
    {
        return;
    }

    do
    {
        int iNumFlares = 0;
        pcRedVertexBuffer* pFlareBuffer = pcRedVertexBuffer::Create(1920, sizeof(FlareVertex), false, true);
        pcRedVertexBuffer* pFillBuffer = pcRedVertexBuffer::Create(96, sizeof(FlareVertex), false, true);
        pcRedVertexBuffer* pClearBuffer = pcRedVertexBuffer::Create(96, 4 * sizeof(float), false, true);

        CompressedPos::SetBoundingBox(s_boundingBox);
        CompressedPosXY::SetBoundingBox(PblBox(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f));

        unsigned int uiFlareStart;
        unsigned int uiFillStart;
        unsigned int uiClearStart;
        FlareVertex* pFlareVertices = (FlareVertex*)pFlareBuffer->Lock(1920, uiFlareStart);
        FlareVertex* const pFlareBase = pFlareVertices;
        FlareVertex* pFillVertices = (FlareVertex*)pFillBuffer->Lock(96, uiFillStart);
        FlareVertex* const pFillBase = pFillVertices;
        PblVector4* pClearVertices = (PblVector4*)pClearBuffer->Lock(96, uiClearStart);
        PblVector4* const pClearBase = pClearVertices;

        RECT destRects[16];
        RECT sourceRects[16];
        float fSampleY = 0.0f;
        float fSampleX = 0.0f;
        float fU = 0.03125f;
        float fV = 0.03125f;
        do
        {
            float fFade = 1.0f;
            if (fSquaredDistance > it->GetSquaredDrawDistance() * kfFadeDrawDistanceSquared)
            {
                fFade = (1.0f - fSquaredDistance / it->GetSquaredDrawDistance()) * kfFadeDrawDistanceFactor;
            }

            const float fMinX = vPosition.x - fSize;
            const float fMinY = vPosition.y - fSize;
            const PblVector3 vScreenMin = RedRenderer::TransformCameraPointToScreenSpace(
                PblVector3(fMinX, fMinY, vPosition.z));
            const float fMaxX = vPosition.x + fSize;
            const float fMaxY = vPosition.y + fSize;
            const PblVector3 vScreenMax = RedRenderer::TransformCameraPointToScreenSpace(
                PblVector3(fMaxX, fMaxY, vPosition.z));

            pClearVertices[0].Set(vScreenMin.x - 2.0f, vScreenMax.y - 2.0f, 0.0f, 1.0f);
            pClearVertices[1].Set(vScreenMin.x - 2.0f, vScreenMin.y + 2.0f, 0.0f, 1.0f);
            pClearVertices[2].Set(vScreenMax.x + 2.0f, vScreenMax.y - 2.0f, 0.0f, 1.0f);
            pClearVertices[3].Set(vScreenMin.x - 2.0f, vScreenMin.y + 2.0f, 0.0f, 1.0f);
            pClearVertices[4].Set(vScreenMax.x + 2.0f, vScreenMax.y - 2.0f, 0.0f, 1.0f);
            pClearVertices[5].Set(vScreenMax.x + 2.0f, vScreenMin.y + 2.0f, 0.0f, 1.0f);
            pClearVertices += 6;

            const float fZ = vPosition.z + fSize;
            SetFillVertex(pFillVertices[0], fMinX, fMaxY, fZ);
            SetFillVertex(pFillVertices[1], fMaxX, fMaxY, fZ);
            SetFillVertex(pFillVertices[2], fMaxX, fMinY, fZ);
            SetFillVertex(pFillVertices[3], fMinX, fMaxY, fZ);
            SetFillVertex(pFillVertices[4], fMaxX, fMinY, fZ);
            SetFillVertex(pFillVertices[5], fMinX, fMinY, fZ);
            pFillVertices += 6;

            RECT source;
            source.left = (int)vScreenMin.x;
            source.top = (int)vScreenMax.y;
            source.right = (int)vScreenMax.x + 1;
            source.bottom = (int)vScreenMin.y + 1;
            RECT dest;
            dest.left = (int)fSampleX;
            dest.top = (int)fSampleY;
            fSampleX += 16.0f;
            dest.right = (int)fSampleX;
            dest.bottom = (int)(fSampleY + 16.0f);
            if (fViewMinX > (float)source.left)
            {
                source.left = (int)fViewMinX;
            }
            if ((float)source.right > fViewMaxX)
            {
                source.right = (int)fViewMaxX;
            }
            if (fViewMinY > (float)source.top)
            {
                source.top = (int)fViewMinY;
            }
            if ((float)source.bottom > fViewMaxY)
            {
                source.bottom = (int)fViewMaxY;
            }
            sourceRects[iNumFlares] = source;
            destRects[iNumFlares] = dest;

            it->Emit(pFlareVertices, vPosition, fU, fV, fFade);

            fU += 0.0625f;
            if (fU >= 1.0f)
            {
                fV += 0.0625f;
                fU = 0.03125f;
            }
            if (fSampleX >= 64.0f)
            {
                fSampleY += 16.0f;
                fSampleX = 0.0f;
            }

            ++iNumFlares;
            for (++it; it; ++it)
            {
                if (IsFlareVisible(it, uiView, mView, fNear, fFar, fWidth, fHeight, vPosition,
                                   fSize, fSquaredDistance))
                {
                    break;
                }
            }
        } while (iNumFlares < 16 && it);

        if (R0SceneLogNow()) Stage4Log("R0FLAREGRP list=%p n=%d more=%d", (const void*)this, iNumFlares, it ? 1 : 0);
        const int iNumFillVertices = pFillVertices - pFillBase;
        const int iNumFlareVertices = pFlareVertices - pFlareBase;
        const int iNumClearVertices = pClearVertices - pClearBase;
        pFillBuffer->Unlock();
        pFlareBuffer->Unlock();
        pClearBuffer->Unlock();

        pcRedPrimitive* pFlarePrimitive = pcRedPrimitive::Create(
            D3DPT_TRIANGLESTRIP, iNumFlareVertices - 2, 642, iNumFlareVertices, uiFlareStart,
            pFlareBuffer, 0, 0);
        pFlarePrimitive->m_bbox = s_boundingBox;
        pcRedPrimitive* pFillPrimitive = pcRedPrimitive::Create(
            D3DPT_TRIANGLELIST, iNumFillVertices / 3, 642, iNumFillVertices, uiFillStart,
            pFillBuffer, 0, 0);
        pFillPrimitive->m_bbox = s_boundingBox;
        pcRedPrimitive* pClearPrimitive = pcRedPrimitive::Create(
            D3DPT_TRIANGLELIST, iNumClearVertices / 3, 3, iNumClearVertices, uiClearStart,
            pClearBuffer, 0, 0);

        RedColor clearColor = { 0, 0, 0, 0 };
        RedRenderer::pcRenderPrimitive(pClearPrimitive, s_pClearShader, gMatrixIdentity,
                                       clearColor, 0x200, 0, 0, 0);
        RedColor fillColor(RedColor::BLACK, 255);
        RedRenderer::pcRenderPrimitive(pFillPrimitive, s_pFillShader,
                                       RedRenderer::GetCamera()->GetMatrix(), fillColor, 0x200, 0, 0, 0);

        IDirect3DSurface9* pBackBuffer;
        RedRenderer::pcGetDevice()->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer);
        IDirect3DSurface9* pSampleSurface;
        ((IDirect3DTexture9*)s_sampleTex->m_pTexture)->GetSurfaceLevel(0, &pSampleSurface);
        RedRenderer::pcGetDevice()->ColorFill(pSampleSurface, 0, 0);
        for (int i = 0; i < iNumFlares; i++)
        {
            RedRenderer::pcGetDevice()->StretchRect(pBackBuffer, &sourceRects[i], pSampleSurface,
                                                    &destRects[i], D3DTEXF_NONE);
        }
        pBackBuffer->Release();
        pSampleSurface->Release();

        RedTexture* pRenderTarget = RedRenderer::pcGetRenderTarget();
        IDirect3DSurface9* pDepthTarget = RedRenderer::pcGetDepthTarget();
        RedViewport viewport;
        RedRenderer::pcGetViewport(viewport);
        RedRenderer::pcSetRenderTarget(s_intensityTex, 0);
        RedColor intensityClear(RedColor::BLACK, 0);
        RedRenderer::pcClear(1, intensityClear, 1.0f, 0);

        float fOutputX = 0.0f;
        float fOutputY = 0.0f;
        float fInputX = 0.0f;
        float fInputY = 0.0f;
        for (int i = 0; i < iNumFlares; i++)
        {
            s_pSampleShader->SetOutputPosition(fOutputX, fOutputY);
            s_pSampleShader->SetInputOffset(fInputX, fInputY);
            R0FlareSample(s_sampleTex->m_pTexture, s_intensityTex->m_pTexture, (int)fOutputX, (int)fOutputY,
                          (int)fInputX, (int)fInputY);
            fOutputX += 1.0f;
            if (fOutputX >= 16.0f)
            {
                fOutputY += 1.0f;
                fOutputX = 0.0f;
            }
            fInputX += 16.0f;
            if (fInputX >= 64.0f)
            {
                fInputY += 16.0f;
                fInputX = 0.0f;
            }
        }

        RedRenderer::pcSetRenderTarget(pRenderTarget, pDepthTarget);
        RedRenderer::pcSetViewport(viewport);
        RedRenderer::pcRenderPrimitive(pFlarePrimitive, s_pFlareShader,
                                       RedRenderer::GetCamera()->GetMatrix(), RedColor::WHITE, 0x200, 0, 0, 0);

        pFlarePrimitive->Release();
        pFillPrimitive->Release();
        pClearPrimitive->Release();
        pFlareBuffer->Release();
        pFillBuffer->Release();
        pClearBuffer->Release();
    } while (it);
}

template <>
void LensFlareEffect::LensFlareList::Render<FlareCompressedVertex, 37506>() const
{
    const PblMatrix& mView = RedRenderer::GetCamera()->GetMatrixInverse();
    RedRenderer::GetCamera();
    float fNear;
    float fFar;
    float fWidth;
    float fHeight;
    RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
    const unsigned int uiView = FLRenderer::GetCurrentViewport();
    float fViewMinX;
    float fViewMinY;
    float fViewMaxX;
    float fViewMaxY;
    RedRenderer::pcGetViewportExtents(fViewMinX, fViewMinY, fViewMaxX, fViewMaxY);

    PblVector3 vPosition;
    float fSize = 0.0f;
    float fSquaredDistance = 0.0f;
    Itor it(*this);
    for (; it; ++it)
    {
        if (IsFlareVisible(it, uiView, mView, fNear, fFar, fWidth, fHeight, vPosition, fSize,
                           fSquaredDistance))
        {
            break;
        }
    }
    if (!it)
    {
        return;
    }

    do
    {
        int iNumFlares = 0;
        pcRedVertexBuffer* pFlareBuffer = pcRedVertexBuffer::Create(1920, sizeof(FlareCompressedVertex), false, true);
        pcRedVertexBuffer* pFillBuffer = pcRedVertexBuffer::Create(96, sizeof(FlareCompressedVertex), false, true);
        pcRedVertexBuffer* pClearBuffer = pcRedVertexBuffer::Create(96, 4 * sizeof(float), false, true);

        CompressedPos::SetBoundingBox(s_boundingBox);
        CompressedPosXY::SetBoundingBox(PblBox(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f));

        unsigned int uiFlareStart;
        unsigned int uiFillStart;
        unsigned int uiClearStart;
        FlareCompressedVertex* pFlareVertices = (FlareCompressedVertex*)pFlareBuffer->Lock(1920, uiFlareStart);
        FlareCompressedVertex* const pFlareBase = pFlareVertices;
        FlareCompressedVertex* pFillVertices = (FlareCompressedVertex*)pFillBuffer->Lock(96, uiFillStart);
        FlareCompressedVertex* const pFillBase = pFillVertices;
        PblVector4* pClearVertices = (PblVector4*)pClearBuffer->Lock(96, uiClearStart);
        PblVector4* const pClearBase = pClearVertices;

        RECT destRects[16];
        RECT sourceRects[16];
        float fSampleY = 0.0f;
        float fSampleX = 0.0f;
        float fU = 0.03125f;
        float fV = 0.03125f;
        do
        {
            float fFade = 1.0f;
            if (fSquaredDistance > it->GetSquaredDrawDistance() * kfFadeDrawDistanceSquared)
            {
                fFade = (1.0f - fSquaredDistance / it->GetSquaredDrawDistance()) * kfFadeDrawDistanceFactor;
            }

            const float fMinX = vPosition.x - fSize;
            const float fMinY = vPosition.y - fSize;
            const PblVector3 vScreenMin = RedRenderer::TransformCameraPointToScreenSpace(
                PblVector3(fMinX, fMinY, vPosition.z));
            const float fMaxX = vPosition.x + fSize;
            const float fMaxY = vPosition.y + fSize;
            const PblVector3 vScreenMax = RedRenderer::TransformCameraPointToScreenSpace(
                PblVector3(fMaxX, fMaxY, vPosition.z));

            pClearVertices[0].Set(vScreenMin.x - 2.0f, vScreenMax.y - 2.0f, 0.0f, 1.0f);
            pClearVertices[1].Set(vScreenMin.x - 2.0f, vScreenMin.y + 2.0f, 0.0f, 1.0f);
            pClearVertices[2].Set(vScreenMax.x + 2.0f, vScreenMax.y - 2.0f, 0.0f, 1.0f);
            pClearVertices[3].Set(vScreenMin.x - 2.0f, vScreenMin.y + 2.0f, 0.0f, 1.0f);
            pClearVertices[4].Set(vScreenMax.x + 2.0f, vScreenMax.y - 2.0f, 0.0f, 1.0f);
            pClearVertices[5].Set(vScreenMax.x + 2.0f, vScreenMin.y + 2.0f, 0.0f, 1.0f);
            pClearVertices += 6;

            const float fZ = vPosition.z + fSize;
            SetFillVertex(pFillVertices[0], fMinX, fMaxY, fZ);
            SetFillVertex(pFillVertices[1], fMaxX, fMaxY, fZ);
            SetFillVertex(pFillVertices[2], fMaxX, fMinY, fZ);
            SetFillVertex(pFillVertices[3], fMinX, fMaxY, fZ);
            SetFillVertex(pFillVertices[4], fMaxX, fMinY, fZ);
            SetFillVertex(pFillVertices[5], fMinX, fMinY, fZ);
            pFillVertices += 6;

            RECT source;
            source.left = (int)vScreenMin.x;
            source.top = (int)vScreenMax.y;
            source.right = (int)vScreenMax.x + 1;
            source.bottom = (int)vScreenMin.y + 1;
            RECT dest;
            dest.left = (int)fSampleX;
            dest.top = (int)fSampleY;
            fSampleX += 16.0f;
            dest.right = (int)fSampleX;
            dest.bottom = (int)(fSampleY + 16.0f);
            if (fViewMinX > (float)source.left)
            {
                source.left = (int)fViewMinX;
            }
            if ((float)source.right > fViewMaxX)
            {
                source.right = (int)fViewMaxX;
            }
            if (fViewMinY > (float)source.top)
            {
                source.top = (int)fViewMinY;
            }
            if ((float)source.bottom > fViewMaxY)
            {
                source.bottom = (int)fViewMaxY;
            }
            sourceRects[iNumFlares] = source;
            destRects[iNumFlares] = dest;

            it->Emit(pFlareVertices, vPosition, fU, fV, fFade);

            fU += 0.0625f;
            if (fU >= 1.0f)
            {
                fV += 0.0625f;
                fU = 0.03125f;
            }
            if (fSampleX >= 64.0f)
            {
                fSampleY += 16.0f;
                fSampleX = 0.0f;
            }

            ++iNumFlares;
            for (++it; it; ++it)
            {
                if (IsFlareVisible(it, uiView, mView, fNear, fFar, fWidth, fHeight, vPosition,
                                   fSize, fSquaredDistance))
                {
                    break;
                }
            }
        } while (iNumFlares < 16 && it);

        if (R0SceneLogNow()) Stage4Log("R0FLAREGRP list=%p n=%d more=%d", (const void*)this, iNumFlares, it ? 1 : 0);
        const int iNumFillVertices = pFillVertices - pFillBase;
        const int iNumFlareVertices = pFlareVertices - pFlareBase;
        const int iNumClearVertices = pClearVertices - pClearBase;
        pFillBuffer->Unlock();
        pFlareBuffer->Unlock();
        pClearBuffer->Unlock();

        pcRedPrimitive* pFlarePrimitive = pcRedPrimitive::Create(
            D3DPT_TRIANGLESTRIP, iNumFlareVertices - 2, 37506, iNumFlareVertices, uiFlareStart,
            pFlareBuffer, 0, 0);
        pFlarePrimitive->m_bbox = s_boundingBox;
        pcRedPrimitive* pFillPrimitive = pcRedPrimitive::Create(
            D3DPT_TRIANGLELIST, iNumFillVertices / 3, 37506, iNumFillVertices, uiFillStart,
            pFillBuffer, 0, 0);
        pFillPrimitive->m_bbox = s_boundingBox;
        pcRedPrimitive* pClearPrimitive = pcRedPrimitive::Create(
            D3DPT_TRIANGLELIST, iNumClearVertices / 3, 3, iNumClearVertices, uiClearStart,
            pClearBuffer, 0, 0);

        RedColor clearColor = { 0, 0, 0, 0 };
        RedRenderer::pcRenderPrimitive(pClearPrimitive, s_pClearShader, gMatrixIdentity,
                                       clearColor, 0x200, 0, 0, 0);
        RedColor fillColor(RedColor::BLACK, 255);
        RedRenderer::pcRenderPrimitive(pFillPrimitive, s_pFillShader,
                                       RedRenderer::GetCamera()->GetMatrix(), fillColor, 0x200, 0, 0, 0);

        IDirect3DSurface9* pBackBuffer;
        RedRenderer::pcGetDevice()->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer);
        IDirect3DSurface9* pSampleSurface;
        ((IDirect3DTexture9*)s_sampleTex->m_pTexture)->GetSurfaceLevel(0, &pSampleSurface);
        RedRenderer::pcGetDevice()->ColorFill(pSampleSurface, 0, 0);
        for (int i = 0; i < iNumFlares; i++)
        {
            RedRenderer::pcGetDevice()->StretchRect(pBackBuffer, &sourceRects[i], pSampleSurface,
                                                    &destRects[i], D3DTEXF_NONE);
        }
        pBackBuffer->Release();
        pSampleSurface->Release();

        RedTexture* pRenderTarget = RedRenderer::pcGetRenderTarget();
        IDirect3DSurface9* pDepthTarget = RedRenderer::pcGetDepthTarget();
        RedViewport viewport;
        RedRenderer::pcGetViewport(viewport);
        RedRenderer::pcSetRenderTarget(s_intensityTex, 0);
        RedColor intensityClear(RedColor::BLACK, 0);
        RedRenderer::pcClear(1, intensityClear, 1.0f, 0);

        float fOutputX = 0.0f;
        float fOutputY = 0.0f;
        float fInputX = 0.0f;
        float fInputY = 0.0f;
        for (int i = 0; i < iNumFlares; i++)
        {
            s_pSampleShader->SetOutputPosition(fOutputX, fOutputY);
            s_pSampleShader->SetInputOffset(fInputX, fInputY);
            R0FlareSample(s_sampleTex->m_pTexture, s_intensityTex->m_pTexture, (int)fOutputX, (int)fOutputY,
                          (int)fInputX, (int)fInputY);
            fOutputX += 1.0f;
            if (fOutputX >= 16.0f)
            {
                fOutputY += 1.0f;
                fOutputX = 0.0f;
            }
            fInputX += 16.0f;
            if (fInputX >= 64.0f)
            {
                fInputY += 16.0f;
                fInputX = 0.0f;
            }
        }

        RedRenderer::pcSetRenderTarget(pRenderTarget, pDepthTarget);
        RedRenderer::pcSetViewport(viewport);
        RedRenderer::pcRenderPrimitive(pFlarePrimitive, s_pFlareShader,
                                       RedRenderer::GetCamera()->GetMatrix(), RedColor::WHITE, 0x200, 0, 0, 0);

        pFlarePrimitive->Release();
        pFillPrimitive->Release();
        pClearPrimitive->Release();
        pFlareBuffer->Release();
        pFillBuffer->Release();
        pClearBuffer->Release();
    } while (it);
}

struct R0FlareEmit
{
    template <class VERTEX> static void Emit(LensFlare* f, VERTEX*& p, const PblVector3& pos, float fU, float fV, float fFade) { f->Emit(p, pos, fU, fV, fFade); }
    static PblVector3 Pos(const LensFlare* f) { return f->m_mWorldMatrix.GetTranslation(); }
};

static const unsigned s_flareRoomsKnown[] = { 0x66da14caU };
struct R0FlareRooms { const LensFlare* f; float x, y, z, r; int n; pvs::Sector* s[4]; };
static R0FlareRooms s_flareRooms[512];
static const void* s_flareRoomsMap = 0; static int s_flareRoomsN = 0; static bool s_flareRoomsOk = false;
static void R0FlarePvsReset() { memset(s_flareRooms, 0, sizeof(s_flareRooms)); s_flareRoomsMap = 0; s_flareRoomsN = 0; s_flareRoomsOk = false; }
static unsigned R0Fnv32(unsigned h, const void* p, int n) { for (int i = 0; i < n; ++i) h = (h ^ ((const unsigned char*)p)[i]) * 16777619u; return h; }
static bool R0FlareRoomSeen(const LensFlare* f, float r)
{
    pvs::Manager& m = (pvs::Manager&)pvs::IManager::GetInstance();
    if (!g_r0FlarePvs || !m.IsActive() || m.sectors_._numElements <= 0) return true;
    const void* pMap = (const void*)m.sectors_[0];
    if (pMap != s_flareRoomsMap || m.sectors_._numElements != s_flareRoomsN)
    {
        R0FlarePvsReset();
        s_flareRoomsMap = pMap; s_flareRoomsN = m.sectors_._numElements;
        unsigned h = 2166136261u;
        bool bWhole = true;
        for (int i = 0; i < m.sectors_._numElements; ++i)
        {
            pvs::Sector* p = m.sectors_[i];
            if (!p) { bWhole = false; continue; }
            h = R0Fnv32(h, &p->bound_.min_, 4); h = R0Fnv32(h, &p->bound_.max_, 4);
            for (int k = 0; k < p->bound_.points_._numElements; ++k) { h = R0Fnv32(h, &p->bound_.points_[k].x, 4); h = R0Fnv32(h, &p->bound_.points_[k].y, 4); }
        }
        for (int i = 0; i < m.portals_._numElements; ++i)
        {
            pvs::Portal* p = m.portals_[i];
            if (!p) { bWhole = false; continue; }
            float c[4] = { 0.0f, 0.0f, 0.0f, 1e9f };
            const int n = p->poly_.points_._numElements;
            for (int k = 0; k < n; ++k)
            {
                const geo::Vector3<float>& q = p->poly_.points_[k];
                h = R0Fnv32(h, &q.x, 4); h = R0Fnv32(h, &q.y, 4); h = R0Fnv32(h, &q.z, 4);
                c[0] += q.x / n; c[1] += q.y / n; c[2] += q.z / n; if (q.y < c[3]) c[3] = q.y;
            }
            if (g_r0FlarePvs == 2) Stage4Log("R0FLAREPORTAL i=%d c=%.2f,%.2f,%.2f floor=%.2f n=%.3f,%.3f,%.3f", i, c[0], c[1], c[2], c[3], p->norm_.x, p->norm_.y, p->norm_.z);
        }
        for (unsigned i = 0; i < sizeof(s_flareRoomsKnown) / sizeof(s_flareRoomsKnown[0]); ++i) if (bWhole && h == s_flareRoomsKnown[i]) s_flareRoomsOk = true;
        Stage4Log("R0FLAREPVS rooms=%d portals=%d hash=%08x whole=%d checked=%d", m.sectors_._numElements, m.portals_._numElements, h, bWhole ? 1 : 0, s_flareRoomsOk ? 1 : 0);
    }
    if (!s_flareRoomsOk && g_r0FlarePvs != 2) return true;
    const PblVector3 p = R0FlareEmit::Pos(f);
    R0FlareRooms& c = s_flareRooms[((unsigned)(size_t)f >> 4) & 511];
    if (c.f != f || c.x != p.x || c.y != p.y || c.z != p.z || c.r != r)
    {

        c.f = f; c.x = p.x; c.y = p.y; c.z = p.z; c.r = r; c.n = 0;
        geo::Vector3<float> v; v.x = p.x; v.y = p.y; v.z = p.z;
        const geo::Sphere sphere(v, r);
        bool bRoot = false;
        for (int i = 0; i < m.sectors_._numElements; ++i)
            if (m.sectors_[i] && m.sectors_[i]->Overlap(sphere))
            {
                if (c.n == 3) { c.n = 0; bRoot = false; break; }
                c.s[c.n++] = m.sectors_[i];
                if (!m.sectors_[i]->Contains(v)) bRoot = true;
            }
        if (bRoot) c.s[c.n++] = &m.rootSect_;
    }
    if (c.n == 0) return true;
    for (int i = 0; i < c.n; ++i) if (c.s[i]->GetTravMark()) return true;
    return false;
}

struct R0FlareGroup
{
    struct Halo { float wp[3], vz, size, hit; int rays, col; } halo[16];
    int n;
    RECT source[16], fill[16];
    float depth[16];
    unsigned int uiLate, uiVertexFormat, uiFillStart, uiClearStart;
    pcRedVertexBuffer *pFlareBuffer, *pFillBuffer, *pClearBuffer;
    pcRedPrimitive *pFlare, *pFill, *pClear;
};

static bool R0Touch(const RECT& a, const RECT& b) { return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom; }
static bool R0GroupsOverlap(const R0FlareGroup& a, const R0FlareGroup& b)
{
    for (int i = 0; i < a.n; ++i)
        for (int j = 0; j < b.n; ++j)
            if (R0Touch(a.source[i], b.fill[j]) || R0Touch(b.source[j], a.fill[i])) return true;
    return false;
}

static unsigned int R0LateFlares(const R0FlareGroup& g)
{
    if (g_r0HaloSplit == 2) return (1u << g.n) - 1;
    unsigned int uiLate = 0;
    for (int b = 0; b < g.n; ++b)
    {
        const int iWide = (g.source[b].right - g.source[b].left) * 2;
        if (iWide <= 0) continue;
        for (int a = 0; a < g.n; ++a)
            if (g.depth[a] + 1.0f < g.depth[b] && g.source[a].right - g.source[a].left >= (iWide > 16 ? iWide : 16) && R0Touch(g.source[b], g.fill[a]))
            {
                uiLate |= 1u << b;
                break;
            }
    }
    return uiLate;
}

static void R0FlushFlareGroups(R0FlareGroup* g, int iFirst, int iEnd)
{
    RedColor clearColor = { 0, 0, 0, 0 };
    RedColor fillColor(RedColor::BLACK, 255);
    for (int k = iFirst; k < iEnd; ++k)
        RedRenderer::pcRenderPrimitive(g[k].pClear, s_pClearShader, gMatrixIdentity, clearColor, 0x200, 0, 0, 0);
    for (int k = iFirst; k < iEnd; ++k)
        RedRenderer::pcRenderPrimitive(g[k].pFill, s_pFillShader, RedRenderer::GetCamera()->GetMatrix(), fillColor, 0x200, 0, 0, 0);

    IDirect3DSurface9* pBackBuffer;
    RedRenderer::pcGetDevice()->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer);
    IDirect3DSurface9* pSampleSurface;
    ((IDirect3DTexture9*)s_sampleTex->m_pTexture)->GetSurfaceLevel(0, &pSampleSurface);
    RedRenderer::pcGetDevice()->ColorFill(pSampleSurface, 0, 0);
    unsigned int uiAnyLate = 0;
    for (int k = iFirst; k < iEnd; ++k) uiAnyLate |= g[k].uiLate;
    for (int iPass = 0; iPass < (uiAnyLate ? 2 : 1); ++iPass)
    {

    if (iPass)
        for (int iStep = 0; iStep < 2; ++iStep)
            for (int k = iFirst; k < iEnd; ++k)
                for (int i = 0; i < g[k].n; ++i)
                    if (g[k].uiLate >> i & 1)
                    {
                        pcRedPrimitive* p = iStep ? pcRedPrimitive::Create(D3DPT_TRIANGLELIST, 2, g[k].uiVertexFormat, 6, g[k].uiFillStart + i * 6, g[k].pFillBuffer, 0, 0)
                                                  : pcRedPrimitive::Create(D3DPT_TRIANGLELIST, 2, 3, 6, g[k].uiClearStart + i * 6, g[k].pClearBuffer, 0, 0);
                        p->m_bbox = s_boundingBox;
                        if (iStep) RedRenderer::pcRenderPrimitive(p, s_pFillShader, RedRenderer::GetCamera()->GetMatrix(), fillColor, 0x200, 0, 0, 0);
                        else RedRenderer::pcRenderPrimitive(p, s_pClearShader, gMatrixIdentity, clearColor, 0x200, 0, 0, 0);
                        p->Release();
                    }
    for (int k = iFirst; k < iEnd; ++k)
        for (int i = 0; i < g[k].n; ++i)
        {
            if ((g[k].uiLate >> i & 1) != (unsigned int)iPass) continue;
            RECT dest;
            dest.left = (k & 1) * 64 + (i & 3) * 16;
            dest.top = (k >> 1) * 64 + (i >> 2) * 16;
            dest.right = dest.left + 16;
            dest.bottom = dest.top + 16;
            RedRenderer::pcGetDevice()->StretchRect(pBackBuffer, &g[k].source[i], pSampleSurface, &dest, D3DTEXF_NONE);
        }
    }
    pBackBuffer->Release();
    pSampleSurface->Release();

    RedTexture* pRenderTarget = RedRenderer::pcGetRenderTarget();
    IDirect3DSurface9* pDepthTarget = RedRenderer::pcGetDepthTarget();
    RedViewport viewport;
    RedRenderer::pcGetViewport(viewport);
    RedRenderer::pcSetRenderTarget(s_intensityTex, 0);
    RedColor intensityClear(RedColor::BLACK, 0);
    RedRenderer::pcClear(1, intensityClear, 1.0f, 0);
    for (int k = iFirst; k < iEnd; ++k)
        for (int i = 0; i < g[k].n; ++i)

            if (!(g[k].source[i].left < g[k].source[i].right && g[k].source[i].top < g[k].source[i].bottom))
            {
                if (g_r0HaloProbe) { const R0FlareGroup::Halo& h = g[k].halo[i]; const RECT& r = g[k].source[i]; Stage4Log("R0HALOSKIP f=%u slot=%d,%d rays=%d col=%08x pos=%.2f,%.2f,%.2f vz=%.2f size=%.3f src=%ld,%ld-%ld,%ld", R0FlareFrame(), i, k, h.rays, (unsigned)h.col, h.wp[0], h.wp[1], h.wp[2], h.vz, h.size, (long)r.left, (long)r.top, (long)r.right, (long)r.bottom); }
            }
            else
            {
            if (g_r0HaloProbe) { const R0FlareGroup::Halo& h = g[k].halo[i]; R0HaloPush(s_intensityTex->m_pTexture, i, k, h.rays, h.col, h.wp, h.vz, h.size, h.hit, (const long*)&g[k].source[i]); }
            R0FlareSample(s_sampleTex->m_pTexture, s_intensityTex->m_pTexture, i, k,
                          (k & 1) * 64 + (i & 3) * 16, (k >> 1) * 64 + (i >> 2) * 16);
            }
    RedRenderer::pcSetRenderTarget(pRenderTarget, pDepthTarget);
    RedRenderer::pcSetViewport(viewport);

    for (int k = iFirst; k < iEnd; ++k)
    {
        RedRenderer::pcRenderPrimitive(g[k].pFlare, s_pFlareShader, RedRenderer::GetCamera()->GetMatrix(), RedColor::WHITE, 0x200, 0, 0, 0);
        g[k].pFlare->Release();
        g[k].pFill->Release();
        g[k].pClear->Release();
        g[k].pFlareBuffer->Release();
        g[k].pFillBuffer->Release();
        g[k].pClearBuffer->Release();
    }
}

template <class LIST, class VERTEX, unsigned FMT>
static void R0RenderMerged(const LIST& list)
{
    const PblMatrix& mView = RedRenderer::GetCamera()->GetMatrixInverse();
    float fNear, fFar, fWidth, fHeight;
    RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
    const unsigned int uiView = FLRenderer::GetCurrentViewport();
    float fViewMinX, fViewMinY, fViewMaxX, fViewMaxY;
    RedRenderer::pcGetViewportExtents(fViewMinX, fViewMinY, fViewMaxX, fViewMaxY);

    PblVector3 vPosition;
    float fSize = 0.0f;
    float fSquaredDistance = 0.0f;
    static R0FlareGroup s_g[4];
    int iFirst = 0, k = 0, iTotal = 0, iTrips = 0, iHidden = 0; bool bHid = false;
    typename LIST::Itor it(list);
    for (; it; ++it)
        if (IsFlareVisible(it, uiView, mView, fNear, fFar, fWidth, fHeight, vPosition, fSize, fSquaredDistance))
                { bHid = !R0FlareRoomSeen(it, fSize); if (!bHid || g_r0FlarePvs == 2) break; ++iHidden; }
    while (it)
    {
        R0FlareGroup& g = s_g[k];
        g.n = 0;
        g.pFlareBuffer = pcRedVertexBuffer::Create(1920, sizeof(VERTEX), false, true);
        g.pFillBuffer = pcRedVertexBuffer::Create(96, sizeof(VERTEX), false, true);
        g.pClearBuffer = pcRedVertexBuffer::Create(96, 4 * sizeof(float), false, true);
        CompressedPos::SetBoundingBox(s_boundingBox);
        CompressedPosXY::SetBoundingBox(PblBox(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f));
        unsigned int uiFlareStart, uiFillStart, uiClearStart;
        VERTEX* pFlareVertices = (VERTEX*)g.pFlareBuffer->Lock(1920, uiFlareStart);
        VERTEX* const pFlareBase = pFlareVertices;
        VERTEX* pFillVertices = (VERTEX*)g.pFillBuffer->Lock(96, uiFillStart);
        PblVector4* pClearVertices = (PblVector4*)g.pClearBuffer->Lock(96, uiClearStart);
        const float fV = 0.03125f + 0.0625f * (float)k;
        do
        {
            float fFade = 1.0f;
            if (fSquaredDistance > it->GetSquaredDrawDistance() * kfFadeDrawDistanceSquared)
                fFade = (1.0f - fSquaredDistance / it->GetSquaredDrawDistance()) * kfFadeDrawDistanceFactor;

            const float fMinX = vPosition.x - fSize, fMinY = vPosition.y - fSize;
            const float fMaxX = vPosition.x + fSize, fMaxY = vPosition.y + fSize;
            const PblVector3 vScreenMin = RedRenderer::TransformCameraPointToScreenSpace(PblVector3(fMinX, fMinY, vPosition.z));
            const PblVector3 vScreenMax = RedRenderer::TransformCameraPointToScreenSpace(PblVector3(fMaxX, fMaxY, vPosition.z));

            pClearVertices[0].Set(vScreenMin.x - 2.0f, vScreenMax.y - 2.0f, 0.0f, 1.0f);
            pClearVertices[1].Set(vScreenMin.x - 2.0f, vScreenMin.y + 2.0f, 0.0f, 1.0f);
            pClearVertices[2].Set(vScreenMax.x + 2.0f, vScreenMax.y - 2.0f, 0.0f, 1.0f);
            pClearVertices[3].Set(vScreenMin.x - 2.0f, vScreenMin.y + 2.0f, 0.0f, 1.0f);
            pClearVertices[4].Set(vScreenMax.x + 2.0f, vScreenMax.y - 2.0f, 0.0f, 1.0f);
            pClearVertices[5].Set(vScreenMax.x + 2.0f, vScreenMin.y + 2.0f, 0.0f, 1.0f);
            pClearVertices += 6;

            const float fGrow = -vPosition.z > fSize * 2.0f ? -vPosition.z / (-vPosition.z - fSize) : 2.0f;
            const float fMidX = (vScreenMin.x + vScreenMax.x) * 0.5f, fMidY = (vScreenMin.y + vScreenMax.y) * 0.5f;
            RECT& c = g.fill[g.n];
            c.left = (int)floorf(fMidX - (fMidX - vScreenMin.x) * fGrow) - 1;
            c.top = (int)floorf(fMidY - (fMidY - vScreenMax.y) * fGrow) - 1;
            c.right = (int)ceilf(fMidX + (vScreenMax.x - fMidX) * fGrow) + 1;
            c.bottom = (int)ceilf(fMidY + (vScreenMin.y - fMidY) * fGrow) + 1;

            const float fZ = vPosition.z + fSize;
            SetFillVertex(pFillVertices[0], fMinX, fMaxY, fZ);
            SetFillVertex(pFillVertices[1], fMaxX, fMaxY, fZ);
            SetFillVertex(pFillVertices[2], fMaxX, fMinY, fZ);
            SetFillVertex(pFillVertices[3], fMinX, fMaxY, fZ);
            SetFillVertex(pFillVertices[4], fMaxX, fMinY, fZ);
            SetFillVertex(pFillVertices[5], fMinX, fMinY, fZ);
            pFillVertices += 6;

            g.depth[g.n] = -vPosition.z;
            RECT& source = g.source[g.n];
            source.left = (int)vScreenMin.x;
            source.top = (int)vScreenMax.y;
            source.right = (int)vScreenMax.x + 1;
            source.bottom = (int)vScreenMin.y + 1;
            if (fViewMinX > (float)source.left) source.left = (int)fViewMinX;
            if ((float)source.right > fViewMaxX) source.right = (int)fViewMaxX;
            if (fViewMinY > (float)source.top) source.top = (int)fViewMinY;
            if ((float)source.bottom > fViewMaxY) source.bottom = (int)fViewMaxY;

            if (g_r0FlarePvs == 2 && (R0FlareFrame() % g_r0FlareLogEvery) == 0) Stage4Log("R0FLAREPVSCHK f=%u slot=%d,%d hidden=%d src=%ld,%ld-%ld,%ld z=%.2f size=%.3f world=%.2f,%.2f,%.2f", R0FlareFrame(), g.n, k, bHid ? 1 : 0, (long)source.left, (long)source.top, (long)source.right, (long)source.bottom, vPosition.z, fSize, R0FlareEmit::Pos(it).x, R0FlareEmit::Pos(it).y, R0FlareEmit::Pos(it).z);
            if (g_r0HaloProbe)
            {
                R0FlareGroup::Halo& h = g.halo[g.n];
                const PblVector3 wp = R0FlareEmit::Pos(it); const RedColor& c = it->GetColor();
                h.wp[0] = wp.x; h.wp[1] = wp.y; h.wp[2] = wp.z; h.vz = vPosition.z; h.size = fSize; h.rays = -1;
                h.col = ((int)(c.a * fFade) << 24) | (c.r << 16) | (c.g << 8) | c.b;
                if (R0FlareFrame() % g_r0HaloProbe == 0)
                {
                    const PblMatrix& mCam = RedRenderer::GetCamera()->GetMatrix();
                    h.rays = 0;
                    CollisionObject* pHit = 0;
                    h.hit = CollisionManager::RayHit(mCam.GetTranslation(), mCam.ApplyTransform(PblVector3(vPosition.x, vPosition.y, fZ)), pHit, 0, 0, 0, COLL_STATIC | COLL_TERRAIN, false);
                    for (int r = 0; r < 25; ++r)
                    {
                        const PblVector3 q = mCam.ApplyTransform(PblVector3(vPosition.x + fSize * ((r % 5) - 2) * 0.48f, vPosition.y + fSize * ((r / 5) - 2) * 0.48f, fZ));
                        if (!CollisionManager::RayTest(mCam.GetTranslation(), q, 0, 0, COLL_STATIC | COLL_TERRAIN)) ++h.rays;
                    }
                }
            }
            R0FlareEmit::Emit((LensFlare*)it, pFlareVertices, vPosition, 0.03125f + 0.0625f * (float)g.n, fV, fFade);

            ++g.n;
            for (++it; it; ++it)
                if (IsFlareVisible(it, uiView, mView, fNear, fFar, fWidth, fHeight, vPosition, fSize, fSquaredDistance))
                { bHid = !R0FlareRoomSeen(it, fSize); if (!bHid || g_r0FlarePvs == 2) break; ++iHidden; }
        } while (g.n < 16 && it);

        const int iNumFlareVertices = pFlareVertices - pFlareBase;
        g.pFillBuffer->Unlock();
        g.pFlareBuffer->Unlock();
        g.pClearBuffer->Unlock();
        g.pFlare = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, iNumFlareVertices - 2, FMT, iNumFlareVertices, uiFlareStart, g.pFlareBuffer, 0, 0);
        g.pFlare->m_bbox = s_boundingBox;
        g.pFill = pcRedPrimitive::Create(D3DPT_TRIANGLELIST, g.n * 2, FMT, g.n * 6, uiFillStart, g.pFillBuffer, 0, 0);
        g.pFill->m_bbox = s_boundingBox;
        g.pClear = pcRedPrimitive::Create(D3DPT_TRIANGLELIST, g.n * 2, 3, g.n * 6, uiClearStart, g.pClearBuffer, 0, 0);
        iTotal += g.n;
        g.uiVertexFormat = FMT; g.uiFillStart = uiFillStart; g.uiClearStart = uiClearStart;
        g.uiLate = g_r0HaloSplit ? R0LateFlares(g) : 0;

        for (int e = iFirst; e < k; ++e)
            if (R0GroupsOverlap(s_g[e], g)) { R0FlushFlareGroups(s_g, iFirst, k); iFirst = k; ++iTrips; break; }
        if (++k == 4) { R0FlushFlareGroups(s_g, iFirst, k); iFirst = k = 0; ++iTrips; }
    }
    if (k > iFirst) { R0FlushFlareGroups(s_g, iFirst, k); ++iTrips; }
    if (R0SceneLogNow())
    {
        pvs::Manager& m = (pvs::Manager&)pvs::IManager::GetInstance();
        int iSeen = 0;
        for (int i = 0; i < m.sectors_._numElements; ++i) if (m.sectors_[i] && m.sectors_[i]->GetTravMark()) ++iSeen;
        Stage4Log("R0FLAREGRP n=%d groups=%d trips=%d hidden=%d pvs=%d rooms=%d seen=%d", iTotal, (iTotal + 15) / 16, iTrips, iHidden, m.IsActive() ? 1 : 0, m.sectors_._numElements, iSeen);
    }
}
