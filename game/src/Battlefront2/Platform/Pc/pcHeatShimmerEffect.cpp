#include <d3dx9math.h>
#include "Battlefront2/Source/HeatShimmerEffect.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcRefractionShader.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedTextureTransform.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"

#include <math.h>

float HeatShimmerEffect::s_tileU;

unsigned int HeatShimmerEffect::s_bumpMapHash;

pcRedPrimitive* HeatShimmerEffect::s_pPrimitive;

float HeatShimmerEffect::s_tileV;

pcRefractionShader* HeatShimmerEffect::s_pShimmerShader;

void HeatShimmerEffect::PlatformPreReadInit()
{
    s_pShimmerShader = (pcRefractionShader*)pcRedShader::Create(
        kuiShimmerShader, 0x282, 0, 0, 4, RedColor::WHITE, RedColor::BLACK, 32.0f);
    s_pPrimitive = 0;
    s_tileU = 1.0f;
    s_tileV = 1.0f;
    s_distortionScale = 0.003f;
}

void HeatShimmerEffect::PlatformCleanup()
{
    if (s_pShimmerShader)
    {
        s_pShimmerShader->Release();
        s_pShimmerShader = 0;
    }
    if (s_pPrimitive)
    {
        s_pPrimitive->Release();
        s_pPrimitive = 0;
    }
}

struct HeatShimmerVertexT
{
    PblVector3 pos;
    RedColor color;
    float u, v;
};

void HeatShimmerEffect::PlatformPostReadInit()
{
    const unsigned int uNumVertices = (s_tessellationX + 1) * (s_tessellationY + 1);
    const unsigned int uNumIndices = 2 * s_tessellationX * (s_tessellationY + 2) - 2;
    if (s_pPrimitive)
    {
        s_pPrimitive->Release();
    }
    s_pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x282, sizeof(HeatShimmerVertexT),
                                           uNumVertices, uNumIndices, true);

    const RedCamera* pCamera = RedRenderer::GetCamera();
    const float fHalfWidth = (float)tan((double)(pCamera->GetFOV() * 0.5f)) * 200.0f;
    float fY = s_height + s_posY;
    const float fStartX = -fHalfWidth;
    const float fXStep = (fHalfWidth * 2.0f) / (float)s_tessellationX;
    const float fYStep = -((fY - s_height) / (float)s_tessellationY);
    HeatShimmerVertexT* pVertex = (HeatShimmerVertexT*)s_pPrimitive->BeginVertexData();
    if (pVertex)
    {
        for (unsigned int y = 0; y <= s_tessellationY; ++y)
        {
            float fX = fStartX;
            const float fV = (float)y / (float)s_tessellationY;
            float fFade = 1.0f - fabsf(fV * 2.0f - 1.0f);
            unsigned char ucAlpha = (unsigned char)(int)(fFade * 255.0f);
            for (unsigned int x = 0; x <= s_tessellationX; ++x)
            {
                pVertex->pos.Set(fX, fY, 0.0f);
                pVertex->color = RedColor(RedColor::WHITE, ucAlpha);
                pVertex->u = (float)x / (float)s_tessellationX;
                pVertex->v = fV;
                ++pVertex;
                fX += fXStep;
            }
            fY += fYStep;
        }
        s_pPrimitive->EndVertexData();
        unsigned short* pIndices = s_pPrimitive->BeginIndexData();
        int n = 0;
        for (unsigned int y = 0; y < s_tessellationY; ++y)
        {
            unsigned int x;
            for (x = 0; x <= s_tessellationX; ++x)
            {
                pIndices[n++] = (unsigned short)y * (s_tessellationX + 1) + (unsigned short)x;
                pIndices[n++] = ((unsigned short)y + 1) * (s_tessellationX + 1) + (unsigned short)x;
            }
            if (y != s_tessellationY - 1)
            {
                pIndices[n++] = ((unsigned short)y + 1) * (s_tessellationX + 1) + x - 1;
                pIndices[n++] = ((unsigned short)y + 1) * (s_tessellationX + 1);
            }
        }
        s_pPrimitive->EndIndexData();
        s_pShimmerShader->SetDistortionScale(s_distortionScale);
    }
}

void HeatShimmerEffect::PlatformReadConfigData(PblConfig::Data& data)
{
    if (data.GetId() != 0xa9acf4e1u  )
    {
        return;
    }
    s_bumpMapHash = PblHash(data.GetStringArg(0));
    s_tileU = data.GetNumArgs() > 1 ? data.GetFloatArg(1) : 1.0f;
    s_tileV = data.GetNumArgs() > 2 ? data.GetFloatArg(2) : 1.0f;
}

void HeatShimmerEffect::PlatformRender(unsigned int) const
{
    if (!RedRenderer::pcGetRenderOptions().distortion)
    {
        return;
    }

    const RedCamera* pCamera = RedRenderer::GetCamera();
    const PblMatrix& cameraMatrix = pCamera->GetMatrix();

    static const PblVector3 vUp(0.0f, 1.0f, 0.0f);
    float fAngle;
    if (cameraMatrix[0] == vUp)
    {
        float x = cameraMatrix.m[1][0];
        float y = cameraMatrix.m[1][2];
        fAngle = PblMath::Atan2(y, x);
    }
    else
    {
        float x = cameraMatrix.m[0][0];
        float y = cameraMatrix.m[0][2];
        fAngle = PblMath::Atan2(y, x);
    }
    float fNear, fFar, fWidth, fHeight;
    pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);
    PblVector3 vForward(cameraMatrix.m[2][0], 0.0f, cameraMatrix.m[2][2]);
    PblVector3 vNormalized = Normalize(vForward);
    const PblVector3 vPos = (-vNormalized) * (fFar - 10.0f) + cameraMatrix.GetTranslation();
    PblMatrix world(gMatrixIdentity);
    world.SetRotateY(-fAngle);
    world.SetTranslation(vPos.x, 0.0f, vPos.z, 1.0f);

    RedTextureTransform transform;
    float fScroll = s_shimmerTimeStamp.GetElapsed() * s_scrollSpeed;
    transform.SetOriginScale(0.0f, fScroll - (float)(int)fScroll, s_tileU, s_tileV);
    s_pShimmerShader->SetBumpMap(s_bumpMapHash, &transform);
    s_pShimmerShader->SetRefractionMap(RedRenderer::pcGetBuffer(PC_BUFFER_SKY));
    s_pShimmerShader->SetDistortionScale(s_distortionScale / pCamera->_fZoom);
    RedColor color(RedColor::WHITE, 0xff);
    RedRenderer::pcRenderPrimitive(s_pPrimitive,
                                   s_pShimmerShader,
                                   world,
                                   color, 0x210, 0, 0, 0);
}
