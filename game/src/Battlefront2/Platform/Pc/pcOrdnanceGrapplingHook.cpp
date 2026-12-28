#include <d3dx9math.h>
#include <math.h>

#include "Battlefront2/Source/OrdnanceGrapplingHook.h"
#include "Battlefront2/Source/GameObject.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "pcSunFlare.h"

pcRedShader* OrdnanceGrapplingHook::sShader;

static RedColor kCableColor = { 0xcc, 0xcc, 0xcc, 0xff };

struct CableCompressedVertex
{
    CompressedPos pos;
    RedColor color;
    CompressedTexCoord uv;
};
struct CableVertex
{
    PblVector3 pos;
    RedColor color;
    TexCoord uv;
};

pcRedPrimitive* sCreateGrapplingHookGeometry(const PblBox& box, const PblVector3& vStart,
                            const PblVector3& vEnd, int iSegments, const TexCoord* pTexCoords,
                            float fAlpha, const PblVector3& vDirection,
                            const PblVector3& vWaveDirection, const PblVector3& vOffset,
                            float fWaveHeight, float fWaveLength, bool bWavy, float fLength)
{
    pcRedPrimitive* pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x282, sizeof(CableVertex),
                                                         2 * iSegments + 2, 0, false);
    pPrimitive->m_bbox = box;
    CableVertex* pVertices = (CableVertex*)pPrimitive->BeginVertexData();
    if (pVertices)
    {
        const float fSegmentLength = fLength / (float)iSegments;
        for (int i = 0; i <= iSegments; ++i)
        {
            float fRatio = (float)i / (float)iSegments;
            float fDistance = (float)i * fSegmentLength;
            PblVector3 vCenter = vStart + vDirection * fDistance;
            if (i == iSegments)
            {
                vCenter = vEnd;
            }
            if (bWavy)
            {
                float fWave = PblMath::Sin((float)i * 6.2831855f * fSegmentLength)
                            * (fWaveHeight / fWaveLength)
                            * PblMath::Sin(fRatio * 3.1415927f);
                vCenter += vWaveDirection * fWave;
            }

            CableVertex& front = pVertices[i * 2];
            CableVertex& back = pVertices[i * 2 + 1];
            const PblVector3 vFront = vCenter + vOffset * 0.02f;
            front.pos = vFront;
            front.uv = (i & 1) ? pTexCoords[2] : pTexCoords[0];
            front.color = RedColor(kCableColor, (unsigned char)(int)(fAlpha * 255.0f));
            back.pos = vFront - vOffset * 0.04f;
            back.uv = (i & 1) ? pTexCoords[3] : pTexCoords[1];
            back.color = RedColor(kCableColor, (unsigned char)(int)(fAlpha * 255.0f));
        }
        pPrimitive->EndVertexData();
    }
    return pPrimitive;
}

pcRedPrimitive* sCreateGrapplingHookCompressedGeometry(const PblBox& box, const PblVector3& vStart,
                           const PblVector3& vEnd, int iSegments, const TexCoord* pTexCoords,
                           float fAlpha, const PblVector3& vDirection,
                           const PblVector3& vWaveDirection, const PblVector3& vOffset,
                           float fWaveHeight, float fWaveLength, bool bWavy, float fLength)
{
    pcRedPrimitive* pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x9282, sizeof(CableCompressedVertex),
                                                         2 * iSegments + 2, 0, false);
    pPrimitive->m_bbox = box;

    CompressedPos::SetBoundingBox(box);

    CableCompressedVertex* pVertices = (CableCompressedVertex*)pPrimitive->BeginVertexData();
    if (!pVertices)
    {
        return pPrimitive;
    }
    const float fSegmentLength = fLength / (float)iSegments;
    for (int i = 0; i <= iSegments; ++i)
    {
        float fRatio = (float)i / (float)iSegments;
        float fDistance = (float)i * fSegmentLength;
        PblVector3 vCenter = vStart + vDirection * fDistance;
        if (i == iSegments)
        {
            vCenter = vEnd;
        }
        if (bWavy)
        {
            float fWave = PblMath::Sin((float)i * 6.2831855f * fSegmentLength)
                        * (fWaveHeight / fWaveLength)
                        * PblMath::Sin(fRatio * 3.1415927f);
            vCenter += vWaveDirection * fWave;
        }

        const PblVector3 vFront = vCenter + vOffset * 0.02f;

        CableCompressedVertex& front = pVertices[i * 2];
        CableCompressedVertex& back = pVertices[i * 2 + 1];
        front.pos.SetPos(vFront);
        front.uv.SetUV((i & 1) == 0 ? pTexCoords[0].u : pTexCoords[2].u,
                       (i & 1) == 0 ? pTexCoords[0].v : pTexCoords[2].v);
        front.color = RedColor(kCableColor, (unsigned char)(int)(fAlpha * 255.0f));

        back.pos.SetPos(vFront - vOffset * 0.04f);
        back.uv.SetUV((i & 1) == 0 ? pTexCoords[1].u : pTexCoords[3].u,
                      (i & 1) == 0 ? pTexCoords[1].v : pTexCoords[3].v);
        back.color = RedColor(kCableColor, (unsigned char)(int)(fAlpha * 255.0f));
    }
    pPrimitive->EndVertexData();
    return pPrimitive;
}

void OrdnanceGrapplingHook::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    if (!mOwner)
    {
        return;
    }

    const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();
    PblVector3 vCameraRight = mCamera.GetXAxis();
    PblVector3 vStart = GetPosition();
    PblVector3 vEnd = mOwner->GetMatrix().ApplyTransform(mWeaponOffset);
    if (mState == HOOK_LIFTING)
    {
        vEnd = vEnd + mVelocity * mDeltaTime;
    }

    PblVector3 vDirection = vEnd - vStart;
    const PblVector3 vUp(0.0f, 1.0f, 0.0f);
    PblVector3 vSide = CrossProduct(vDirection, vUp);
    PblVector3 vWave = CrossProduct(vSide, vDirection);
    PblVector3 vWaveDirection;
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vWaveDirection), reinterpret_cast<const D3DXVECTOR3*>(&vWave));

    float fLength = PblMath::Sqrt(vDirection.x * vDirection.x + vDirection.y * vDirection.y
                          + vDirection.z * vDirection.z);
    if (fLength < 0.0001f)
    {
        return;
    }
    vDirection = vDirection / fLength;

    int iSegments = Clamp((int)(fLength * 8.0f), 2, 80);
    if (iSegments < 2)
    {
        return;
    }
    if (mMaxLifetime < 0.0001f)
    {
        return;
    }

    float fMinX, fMaxX;
    if (vEnd.x > vStart.x)
    {
        fMinX = vStart.x;
        fMaxX = vEnd.x;
    }
    else
    {
        fMinX = vEnd.x;
        fMaxX = vStart.x;
    }
    float fMinY, fMaxY;
    if (vEnd.y > vStart.y)
    {
        fMinY = vStart.y;
        fMaxY = vEnd.y;
    }
    else
    {
        fMinY = vEnd.y;
        fMaxY = vStart.y;
    }
    float fMinZ, fMaxZ;
    if (vEnd.z > vStart.z)
    {
        fMinZ = vStart.z;
        fMaxZ = vEnd.z;
    }
    else
    {
        fMinZ = vEnd.z;
        fMaxZ = vStart.z;
    }
    PblBox box;
    box._vMin = PblVector3(fMinX - 1.0f, fMinY - 1.0f, fMinZ - 1.0f);
    box._vMax = PblVector3(fMaxX + 1.0f, fMaxY + 1.0f, fMaxZ + 1.0f);
    TexCoord uv[4] = { { 0.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f } };

    pcRedPrimitive* pPrimitive;
    if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_UNCOMPRESSED)
    {
        pPrimitive = sCreateGrapplingHookGeometry(box, vStart, vEnd, iSegments, uv, fDist, vDirection,
                                vWaveDirection, vCameraRight, mLifeTime, mMaxLifetime,
                                mState == HOOK_ATTACHING, fLength);
    }
    else
    {
        pPrimitive = sCreateGrapplingHookCompressedGeometry(box, vStart, vEnd, iSegments, uv, fDist, vDirection,
                                vWaveDirection, vCameraRight, mLifeTime, mMaxLifetime,
                                mState == HOOK_ATTACHING, fLength);
    }

    RedRenderer::pcRenderPrimitive(pPrimitive,
                                   sShader,
                                   gMatrixIdentity, RedColor::WHITE,
                                   0x1000010, 0, 0, 0);
    pPrimitive->Release();
}

void OrdnanceGrapplingHook::PlatformInit()
{
    unsigned int uiFormat =
        RedRenderer::pcGetGeometryMode() != GEOMETRYMODE_UNCOMPRESSED ? 0x9282 : 0x282;
    sShader = pcRedShader::Create(0x8a8743bf  , uiFormat,
                                  &sTextureHash, 1, 0x10004, RedColor::WHITE, RedColor::BLACK,
                                  32.0f);
}

void OrdnanceGrapplingHook::PlatformCleanup()
{
    if (sShader)
    {
        sShader->Release();
        sShader = 0;
    }
}
