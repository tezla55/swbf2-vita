#include <float.h>
#include <math.h>
#include <string.h>
#include <d3dx9math.h>

#include "pcRedStencilShadow.h"

extern "C" { int R0UbOn(void); void R0UbNote(int kind, unsigned a, unsigned b); }
#include "pcRedShader.h"
#include "pcRedRenderer.h"
#include "pcRedAutoSettings.h"
#include "RedEngineFL/Application/pc/pcRenderStateHelpers.h"
#include "pcRedPrimitive.h"
#include "pcRedVertexBuffer.h"
#include "pcRedIndexBuffer.h"
#include "Shaders/pcStencilShadowShader.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Graphics/RedPose.h"
#include "RedEngineFL/Graphics/RedSkeleton.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"

void __cdecl PblTraceP(const char* Format, ...);

static const float kInv255 = 1.0f / 255.0f;

bool RedStencilShadow::s_bShadowsEnabled = true;

static const PblMatrix& _GetSkinMatrix(unsigned int uiNumBones, const unsigned char* puiWeights,
                                       const unsigned char* puiIndices, const PblMatrix* pMatrices);

unsigned int ShadowData::_iShadowMem;

unsigned int ShadowData::_iShadowSilhouetteVertexCount;

PblVector4 RedStencilShadow::s_aTestPlane[5];

PblVector3 RedStencilShadow::s_vNearPlaneCenter;

PblVector3 RedStencilShadow::s_vProjection;

float RedStencilShadow::s_fNearPlaneRadius;

int RedStencilShadow::s_iNumTestPlanes;

float RedStencilShadow::s_fShadowVolumeLength = 50.0f;

float RedStencilShadow::s_fShadowVolumeOffset = 0.1f;

PblVector3 ShadowRenderable::s_vProjectionUnlit(0.0f, -1.0f, 0.0f);

PblVector3 ShadowRenderable::s_vProjectionLit;

void ShadowRenderable::SetWorldMatrix(const PblMatrix& matrix)
{
    const PblVector3 unlit = matrix.GetInverseFast().ApplyRotation(s_vProjectionUnlit);

    if (!m_bSilhouetteChanged || !m_bProjectionChanged)
    {
        const PblVector3& oldUnlit = m_vProjectionUnlitLocal;
        PblVector3 oldDirection;
        PblVector3 newDirection;
        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&oldDirection),
                          reinterpret_cast<const D3DXVECTOR3*>(&oldUnlit));
        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&newDirection),
                          reinterpret_cast<const D3DXVECTOR3*>(&unlit));
        const float cosine = D3DXVec3Dot(reinterpret_cast<const D3DXVECTOR3*>(&newDirection),
                                         reinterpret_cast<const D3DXVECTOR3*>(&oldDirection));
        if (!m_bSilhouetteChanged && 1.0f - cosine > 0.0009f)
        {
            m_bSilhouetteChanged = true;
            m_bProjectionChanged = true;
        }
        else if (1.0f - cosine > 0.0f)
        {
            m_bProjectionChanged = true;
        }

        if (!m_bProjectionChanged)
        {
            const float dx = oldUnlit.x - unlit.x;
            const float dy = oldUnlit.y - unlit.y;
            const float dz = oldUnlit.z - unlit.z;
            if (dy * dy + dx * dx + dz * dz > 1.0f)
            {
                m_bProjectionChanged = true;
            }
        }
    }

    m_mWorldMatrix = matrix;
    m_vProjectionUnlitLocal = unlit;
    m_vProjectionLitLocal = matrix.GetInverseFast().ApplyRotation(s_vProjectionLit);
}

void ShadowRenderable::Render(pcRedShader* pShader, const PblMatrix& matrix,
                              const PblMatrix* pBoneMatrices, int iNumBones,
                              unsigned int uiFlags)
{
    if (RedRenderer::pcGetRenderOptions().shadowQuality != QUALITY2_HIGH)
    {
        return;
    }

    if (pBoneMatrices)
    {
        m_pShadowData->GenerateSkin(pBoneMatrices, iNumBones, uiFlags);
        m_bSilhouetteChanged = true;
        m_bProjectionChanged = true;
    }

    SetWorldMatrix(matrix);

    if (m_bSilhouetteChanged)
    {
        PblVector3 vLight(s_vProjectionUnlit.x - s_vProjectionLit.x,
                          s_vProjectionUnlit.y - s_vProjectionLit.y,
                          s_vProjectionUnlit.z - s_vProjectionLit.z);
        m_pShadowData->GenerateSilhouette(&m_mWorldMatrix, vLight);
        CreateSilhouette();
        m_bSilhouetteChanged = false;
        m_bProjectionChanged = false;
    }

    if (m_bProjectionChanged)
    {
        ProjectEdges();
        m_bProjectionChanged = false;
    }

    PblMatrix mLit = m_mWorldMatrix;
    mLit.m[3][0] += s_vProjectionLit.x;
    mLit.m[3][1] += s_vProjectionLit.y;
    mLit.m[3][2] += s_vProjectionLit.z;
    PblMatrix mUnlit = m_mWorldMatrix;
    mUnlit.m[3][0] += s_vProjectionUnlit.x;
    mUnlit.m[3][1] += s_vProjectionUnlit.y;
    mUnlit.m[3][2] += s_vProjectionUnlit.z;

    if (m_iNumSilhouetteVertices <= 0)
    {
        return;
    }

    const PblVector3* pVertices = m_pShadowData->_pSkinnedVertices;
    if (!pVertices)
    {
        pVertices = m_pShadowData->_pVertices;
    }

    unsigned int uiStartVertex = 0;
    unsigned int uiStartIndexLit = 0;
    unsigned int uiStartIndexUnlit = 0;
    pcRedVertexBuffer* pVertexBuffer =
        pcRedVertexBuffer::Create(m_pShadowData->_iNumVertices, sizeof(PblVector3), false, true);
    memcpy(pVertexBuffer->Lock(m_pShadowData->_iNumVertices, uiStartVertex), pVertices,
           m_pShadowData->_iNumVertices * sizeof(PblVector3));
    pVertexBuffer->Unlock();

    if (m_iNumIndicesCapLit)
    {
        pcRedIndexBuffer* pIndexBuffer = pcRedIndexBuffer::Create(m_iNumIndicesCapLit, false, true);
        memcpy(pIndexBuffer->Lock(m_iNumIndicesCapLit, uiStartIndexLit), m_pIndices,
               m_iNumIndicesCapLit * sizeof(unsigned short));
        pIndexBuffer->Unlock();
        pcRedPrimitive* pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLELIST, m_iNumIndicesCapLit / 3,
                                                       2, m_pShadowData->_iNumVertices,
                                                       uiStartVertex, pVertexBuffer,
                                                       uiStartIndexLit, pIndexBuffer);
        pIndexBuffer->Release();
        RedRenderer::pcRenderPrimitive(pPrim, pShader,
                                       mLit,
                                       RedColor::WHITE, 0, 0, 0, 0);
        pPrim->Release();
    }

    if (m_iNumIndicesCapUnlit)
    {
        pcRedIndexBuffer* pIndexBuffer = pcRedIndexBuffer::Create(m_iNumIndicesCapUnlit, false, true);
        memcpy(pIndexBuffer->Lock(m_iNumIndicesCapUnlit, uiStartIndexUnlit),
               m_pIndices + m_iNumIndicesCapLit, m_iNumIndicesCapUnlit * sizeof(unsigned short));
        pIndexBuffer->Unlock();
        pcRedPrimitive* pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLELIST, m_iNumIndicesCapUnlit / 3,
                                                       2, m_pShadowData->_iNumVertices,
                                                       uiStartVertex, pVertexBuffer,
                                                       uiStartIndexUnlit, pIndexBuffer);
        pIndexBuffer->Release();
        RedRenderer::pcRenderPrimitive(pPrim, pShader,
                                       mUnlit,
                                       RedColor::WHITE, 0, 0, 0, 0);
        pPrim->Release();
    }

    pVertexBuffer->Release();

    if (m_iNumSilhouetteVertices)
    {
        pcRedPrimitive* pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 2, sizeof(PblVector3),
                                                       m_iNumSilhouetteVertices, 0, false);
        memcpy(pPrim->BeginVertexData(), m_pSilhouetteVertices,
               m_iNumSilhouetteVertices * sizeof(PblVector3));
        pPrim->EndVertexData();
        RedRenderer::pcRenderPrimitive(pPrim, pShader,
                                       mLit,
                                       RedColor::WHITE, 0, 0, 0, 0);
        pPrim->Release();
    }
}

void RedStencilShadow::ShadowSegment::Render(const PblMatrix* pMatrix,
                                              const PblMatrix* pBoneMatrices,
                                              int iNumBones, unsigned int uiFlags) const
{
    if (m_uiNumBones > 0)
    {
        if (m_pPrimitive)
        {
            RedRenderer::pcRenderPrimitive(m_pPrimitive, m_pGPUShadowShader, *pMatrix,
                                           RedColor::WHITE, 0, pBoneMatrices, iNumBones, 0);
        }
        else
        {
            m_pShadowRenderable->Render(m_pCPUShadowShader, *pMatrix, pBoneMatrices, iNumBones,
                                        uiFlags);
        }
    }
    else
    {
        if (m_pPrimitive)
        {
            RedRenderer::pcRenderPrimitive(m_pPrimitive, m_pGPUShadowShader, *pMatrix,
                                           RedColor::WHITE, 0, 0, 0, 0);
        }
        else
        {
            m_pShadowRenderable->Render(m_pCPUShadowShader, *pMatrix, 0, 0, 0);
        }
    }
}

void RedStencilShadow::Render(const PblMatrix* pMatrix,
                              const PblMatrix** ppBoneMatrices,
                              const RedPose* pPose, bool bFlag) const
{
    PblMatrix aSkinMatrices[128];
    if (!GetShadowEnable())
    {
        return;
    }

    const PblVector3& direction = RedLight::GetGlobalDirectionalLight(0)->m_vDirection;
    const PblVector3 vLit = s_fShadowVolumeOffset * direction;
    const float fLength = RedRenderer::GetStencilShadowLength() + s_fShadowVolumeOffset;
    ShadowRenderable::s_vProjectionUnlit = fLength * direction;
    ShadowRenderable::s_vProjectionLit = vLit;

    for (PblList<ShadowSegment>::Itor it(m_segmentList); it != m_segmentList.End(); ++it)
    {
        const PblMatrix* pWorld = pMatrix;
        PblMatrix* pSkin = 0;
        unsigned int uNumBones = 0;
        if (it->m_uiNumBones)
        {
            uNumBones = it->m_uiNumBones;
            pSkin = it->m_pPrimitive ?
                RedRenderer::AllocBoneMatricesInCache(uNumBones) : aSkinMatrices;
            if (pPose)
            {
                if (it->m_hardSkin)
                {
                    pPose->GetHardSkinMatrices(pSkin, it->m_puiBoneIndexMap, uNumBones);
                }
                else
                {
                    pPose->GetSkinMatrices(pSkin, it->m_puiBoneIndexMap, uNumBones);
                }
            }
            else
            {
                m_pModel->GetSkeleton()->GetSkinMatrices(pSkin, it->m_puiBoneIndexMap,
                                                         uNumBones);
            }
        }
        else if (pPose)
        {
            const unsigned int uBone = it->m_uiBoneIndex;
            if (ppBoneMatrices)
            {
                if (R0UbOn() && uBone >= 128)
                {
                    R0UbNote(8, uBone, 128u);
                    PblMatrix bone = pPose->_GetBoneMatrix(uBone) * *pMatrix;
                    pWorld = RedRenderer::AllocMatrixInCache(bone);
                    it->Render(pWorld, pSkin, uNumBones, 4);
                    continue;
                }
                if (!ppBoneMatrices[uBone])
                {
                    PblMatrix bone = pPose->_GetBoneMatrix(uBone) * *pMatrix;
                    ppBoneMatrices[uBone] = RedRenderer::AllocMatrixInCache(bone);
                }
                pWorld = ppBoneMatrices[uBone];
            }
            else
            {
                PblMatrix bone = pPose->_GetBoneMatrix(uBone) * *pMatrix;
                pWorld = RedRenderer::AllocMatrixInCache(bone);
            }
        }
        else if (ppBoneMatrices)
        {
            if (R0UbOn() && it->m_uiBoneIndex >= 128)
            {
                R0UbNote(8, it->m_uiBoneIndex, 128u);
            }
            else
            {
                pWorld = ppBoneMatrices[it->m_uiBoneIndex];
            }
        }
        it->Render(pWorld, pSkin, uNumBones, 4);
    }
}

RedStencilShadow::VisibilityTestT RedStencilShadow::ShadowVolumeVisibilityTest(
    const PblVector3& vCenter, float fRadius, float fLength)
{
    const PblVector3 vCasterToNearPlane = s_vNearPlaneCenter - vCenter;
    const float projection = DotProduct(s_vProjection, vCasterToNearPlane);
    const float distanceSq = vCasterToNearPlane.x * vCasterToNearPlane.x +
                             vCasterToNearPlane.y * vCasterToNearPlane.y +
                             vCasterToNearPlane.z * vCasterToNearPlane.z;
    const float radius = s_fNearPlaneRadius + fRadius;
    const float radiusSq = radius * radius;
    if (projection <= 0.0f)
    {
        if (radiusSq > distanceSq)
        {
            return TEST_CONTAINS_CAMERA;
        }
    }
    else if (projection >= fLength)
    {
        if (radiusSq > distanceSq - 2.0f * fLength * projection + fLength * fLength)
        {
            return TEST_CONTAINS_CAMERA;
        }
    }
    else if (radiusSq > distanceSq - projection * projection)
    {
        return TEST_CONTAINS_CAMERA;
    }

    for (int i = 0; i < s_iNumTestPlanes; ++i)
    {
        const PblVector4& plane = s_aTestPlane[i];
        if (DotProduct(plane, vCenter) + plane.w > fRadius)
        {
            return TEST_NOT_VISIBLE;
        }
    }
    return TEST_VISIBLE;
}

RedStencilShadow::RedStencilShadow()
{
}

ShadowData::ShadowData()
    : _iNumVertices(0), _pVertices(0), _edgeCount(0), _edgeList(0), _puiSkinData(0),
      _uiSkinNumBones(0), _faceCount(0), _facePlanesEntry(0), _fSizeInvSqr(0),
      _facePlanes(0), _pSkinnedVertices(0), _silhouetteAllocated(0), _silhouette(0)
{

    _silhouetteCount = 0;
}

ShadowRenderable::ShadowRenderable(ShadowData* pShadowData)
{
    m_pShadowData = pShadowData;
    m_bSilhouetteChanged = true;
    m_bProjectionChanged = true;
    m_pSilhouetteVertices = 0;
    m_pIndices = (unsigned short*)RedAllocFromHeap(
        __RedCurrHeap, pShadowData->_triCount * 3 * sizeof(unsigned short), 0);
    m_vProjectionUnlitLocal = PblVector3(0.0f, -1.0f, 0.0f);
    m_vProjectionLitLocal = PblVector3(0.0f, 0.0f, 0.0f);
    m_iNumSilhouetteVerticesAllocated = 0;
    m_iNumSilhouetteVertices = 0;
    m_iNumIndicesCapUnlit = 0;
    m_iNumIndicesCapLit = 0;
}

RedStencilShadow::ShadowSegment::ShadowSegment()
{
    m_uiBoneIndex = 0;
    m_uiNumBones = 0;
    m_puiBoneIndexMap = 0;
    m_pPrimitive = 0;
    m_pShadowRenderable = 0;
    m_pCPUShadowShader = 0;
    m_pGPUShadowShader = 0;
}

RedStencilShadow::~RedStencilShadow()
{
    while (m_segmentList.GetCount() != 0)
    {
        PblList<ShadowSegment>::Node* pNode = m_segmentList.GetFirst();
        ShadowSegment* pSegment = pNode->_pObject;
        m_segmentList.Remove(pNode);
        delete pSegment;
    }
}

ShadowData::~ShadowData()
{
    if (_pVertices)
    {
        delete[] _pVertices;
    }
    if (_edgeList)
    {
        delete[] _edgeList;
    }
    if (_puiSkinData)
    {
        delete[] _puiSkinData;
    }
    if (_facePlanes)
    {
        delete[] _facePlanes;
    }
    if (_pSkinnedVertices)
    {
        delete[] _pSkinnedVertices;
    }
    if (_silhouette)
    {
        delete[] _silhouette;
        _iShadowMem -= _silhouetteAllocated * sizeof(SilhouetteVertex);
        _iShadowSilhouetteVertexCount -= _silhouetteAllocated;
    }
}

ShadowRenderable::~ShadowRenderable()
{
    if (m_pShadowData)
    {
        delete m_pShadowData;
    }
    if (m_pSilhouetteVertices)
    {
        RedFreeToHeap(__RedCurrHeap, m_pSilhouetteVertices, 0);
    }
    if (m_pIndices)
    {
        RedFreeToHeap(__RedCurrHeap, m_pIndices, 0);
    }
}

RedStencilShadow::ShadowSegment::~ShadowSegment()
{
    if (m_pShadowRenderable)
    {
        delete m_pShadowRenderable;
    }
    if (m_pPrimitive)
    {
        m_pPrimitive->Release();
    }
    if (m_pCPUShadowShader)
    {
        m_pCPUShadowShader->Release();
    }
    if (m_pGPUShadowShader)
    {
        m_pGPUShadowShader->Release();
    }
    delete[] m_puiBoneIndexMap;
}

void ShadowData::AddSilhouetteVertex(unsigned short uiVertex, bool bStartSilhouette)
{
    if (_silhouetteCount >= _silhouetteAllocated)
    {
        _iShadowMem += _silhouetteAllocated * sizeof(SilhouetteVertex);
        _iShadowSilhouetteVertexCount += _silhouetteAllocated;
        _silhouetteAllocated *= 2;
        PblTraceP("ShadowData: reallocating silhouette to %d bytes\n", _silhouetteAllocated);
        SilhouetteVertex* pNew = new SilhouetteVertex[_silhouetteAllocated];
        memcpy(pNew, _silhouette, _silhouetteCount * sizeof(SilhouetteVertex));
        delete[] _silhouette;
        _silhouette = pNew;
    }
    _silhouette[_silhouetteCount].vertex = uiVertex;
    _silhouette[_silhouetteCount].bStartSilhouette = bStartSilhouette;
    _silhouetteCount++;
}

void ShadowRenderable::CreateSilhouette()
{
    ShadowData* pShadowData = m_pShadowData;
    m_iNumSilhouetteVertices = 0;
    for (unsigned short i = 0; i < pShadowData->_silhouetteCount; ++i)
    {
        if (i && pShadowData->_silhouette[i].bStartSilhouette)
        {
            m_iNumSilhouetteVertices += 2;
        }
        m_iNumSilhouetteVertices += 2;
    }

    if (m_iNumSilhouetteVertices > m_iNumSilhouetteVerticesAllocated)
    {
        delete[] m_pSilhouetteVertices;
        m_iNumSilhouetteVerticesAllocated = m_iNumSilhouetteVertices * 5 / 4;
        m_pSilhouetteVertices = new PblVector3[m_iNumSilhouetteVerticesAllocated];
    }

    ProjectEdges();

    unsigned short* pLit = m_pIndices;
    m_iNumIndicesCapLit = 0;
    m_iNumIndicesCapUnlit = 0;
    unsigned short* pUnlit = m_pIndices + m_pShadowData->_triCount * 3;
    ShadowData::ShadowEdge* pEdges = m_pShadowData->_edgeList;
    for (unsigned short i = 0; i < m_pShadowData->_edgeCount; ++i)
    {
        ShadowData::ShadowEdge* pEdge = &pEdges[i];
        if (pEdge->mark & 0x40)
        {
            continue;
        }

        bool bVisible = pEdge->visible != 0;
        ShadowData::ShadowEdge* pNext = &pEdges[pEdge->next];
        ShadowData::ShadowEdge* pCur = &pEdges[pNext->next];
        unsigned short c = pCur->vertex;
        unsigned short a = pEdge->vertex;
        unsigned short b = pNext->vertex;
        pNext->mark = 0x40;
        pEdge->mark = 0x40;
        unsigned short uiNext;
        do
        {
            if (bVisible)
            {
                pLit[0] = a;
                pLit[1] = b;
                pLit[2] = c;
                pLit += 3;
                m_iNumIndicesCapLit += 3;
            }
            else
            {
                *--pUnlit = c;
                *--pUnlit = b;
                *--pUnlit = a;
                m_iNumIndicesCapUnlit += 3;
            }
            b = c;
            pCur->mark = 0x40;
            uiNext = pCur->next;
            pCur = &pEdges[uiNext];
            c = pCur->vertex;
        } while (uiNext != i);
    }
}

unsigned short ShadowData::GenerateSilhouette(const PblMatrix* pMatrix, const PblVector3& vLight)
{
    _silhouetteCount = 0;
    if (_iNumVertices <= 0 || _edgeCount <= 0 || !_pVertices || !_edgeList)
    {
        return 0;
    }

    const PblMatrix& m = *pMatrix;
    const float lx = m.m[0][0] * vLight.x + m.m[0][1] * vLight.y + m.m[0][2] * vLight.z;
    const float ly = m.m[1][0] * vLight.x + m.m[1][1] * vLight.y + m.m[1][2] * vLight.z;
    const float lz = m.m[2][0] * vLight.x + m.m[2][1] * vLight.y + m.m[2][2] * vLight.z;

    for (unsigned short i = 0; i < _faceCount; ++i)
    {
        const PblVector4& plane = _facePlanes[i];
        const bool bVisible = plane.x * lx + plane.y * ly + plane.z * lz < 0.0f;
        const unsigned short uiFirst = _facePlanesEntry[i];
        unsigned short e = uiFirst;
        do
        {
            ShadowEdge& edge = _edgeList[e];
            edge.visible = bVisible;
            edge.mark = 0;
            e = edge.next;
        } while (e != uiFirst);
    }

    for (unsigned short j = 0; j < _edgeCount; ++j)
    {
        ShadowEdge& edge = _edgeList[j];
        if (edge.mark)
        {
            continue;
        }
        ShadowEdge& twin = _edgeList[edge.twin];
        twin.mark = 1;
        const unsigned char bVisible = edge.visible;
        edge.mark = 1;
        if (bVisible == twin.visible)
        {
            continue;
        }

        unsigned short e = bVisible ? j : edge.twin;
        AddSilhouetteVertex(_edgeList[e].vertex, true);
        for (;;)
        {
            const unsigned short uiEnd = _edgeList[e].twin;
            unsigned short k = _edgeList[e].next;
            while (k != uiEnd)
            {
                ShadowEdge& edgeK = _edgeList[k];
                ShadowEdge& twinK = _edgeList[edgeK.twin];
                if (!edgeK.mark && edgeK.visible && !twinK.visible)
                {
                    AddSilhouetteVertex(edgeK.vertex, false);
                    twinK.mark = 1;
                    edgeK.mark = 1;
                    break;
                }
                if (twinK.visible == edgeK.visible)
                {
                    twinK.mark = 1;
                    edgeK.mark = 1;
                }
                k = twinK.next;
            }
            if (k == uiEnd)
            {
                AddSilhouetteVertex(_edgeList[uiEnd].vertex, false);
                break;
            }
            e = k;
        }
    }
    return _silhouetteCount;
}

void ShadowData::GenerateSkin(const PblMatrix* pBoneMatrices, int iNumBoneMatrices,
                              unsigned int uiMaxBones)
{
    if (!_iNumVertices || _edgeCount <= 0 || !_pVertices || !_pSkinnedVertices || !_puiSkinData ||
        !_edgeList)
    {
        return;
    }

    if (uiMaxBones > _uiSkinNumBones)
    {
        uiMaxBones = _uiSkinNumBones;
    }
    const int iStride = 2 * _uiSkinNumBones - 1;
    const unsigned char* puiWeights = _puiSkinData;
    const unsigned char* puiIndices = _puiSkinData + _uiSkinNumBones - 1;
    for (int i = 0; i < _iNumVertices; ++i)
    {
        const PblMatrix& mSkin = _GetSkinMatrix(uiMaxBones, puiWeights, puiIndices, pBoneMatrices);
        _pSkinnedVertices[i] = mSkin.ApplyTransform(_pVertices[i]);
        puiWeights += iStride;
        puiIndices += iStride;
    }

    const PblVector3* pV = _pSkinnedVertices;
    int iPlane = 0;
    for (unsigned short i = 0; i < _edgeCount; ++i)
    {
        if (_edgeList[i].mark & 0x80)
        {
            continue;
        }
        unsigned short uiNext = _edgeList[i].next;
        unsigned short a = _edgeList[i].vertex;
        unsigned short e = _edgeList[uiNext].next;
        unsigned short b = _edgeList[uiNext].vertex;
        unsigned short c = _edgeList[e].vertex;
        _edgeList[uiNext].mark = 0x80;
        _edgeList[i].mark = 0x80;

        const PblVector3 d1 = pV[a] - pV[b];
        const PblVector3 d2 = pV[c] - pV[b];
        D3DXVECTOR3 n;
        D3DXVec3Cross(&n, (const D3DXVECTOR3*)&d2, (const D3DXVECTOR3*)&d1);
        do
        {
            _edgeList[e].mark = 0x80;
            e = _edgeList[e].next;
            a = b;
            b = c;
            c = _edgeList[e].vertex;
        } while (e != i);
        PblVector4 plane;
        plane.x = n.x;
        plane.y = n.y;
        plane.z = n.z;
        plane.w = -(pV[a].x * n.x + pV[a].y * n.y + pV[a].z * n.z);
        _facePlanes[iPlane++] = plane;
    }
}

bool RedStencilShadow::GetShadowEnable()
{
    if (RedStencilShadow::s_bShadowsEnabled &&
        RedRenderer::pcGetRenderOptions().shadowQuality == QUALITY2_HIGH &&
        RedRenderer::pcGetRenderCaps().pipeline)
    {
        return true;
    }
    return false;
}

void ShadowRenderable::ProjectEdges()
{
    const PblVector3* pVertices = m_pShadowData->_pSkinnedVertices;
    if (!pVertices)
    {
        pVertices = m_pShadowData->_pVertices;
    }
    const float px = m_vProjectionUnlitLocal.x - m_vProjectionLitLocal.x;
    const float py = m_vProjectionUnlitLocal.y - m_vProjectionLitLocal.y;
    const float pz = m_vProjectionUnlitLocal.z - m_vProjectionLitLocal.z;
    PblVector3* pOut = m_pSilhouetteVertices;
    const ShadowData::SilhouetteVertex* pSilhouette = m_pShadowData->_silhouette;
    for (unsigned short i = 0; i < m_pShadowData->_silhouetteCount; ++i)
    {
        const PblVector3& v = pVertices[pSilhouette[i].vertex];
        if (i && pSilhouette[i].bStartSilhouette)
        {
            *pOut = *(pOut - 1);
            ++pOut;
            *pOut++ = v;
        }
        *pOut++ = v;
        *pOut++ = PblVector3(v.x + px, v.y + py, v.z + pz);
    }
}

void RedStencilShadow::Read(PblFileChunk& chunk)
{
    unsigned int uiBoneIndex = 0;
    unsigned int uiNumBones = 0;
    unsigned char* puiBoneIndexMap = 0;
    ShadowSegment* pSegment = new ShadowSegment;
    const RenderCapsT& caps = RedRenderer::pcGetRenderCaps();
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('G', 'S', 'H', 'D'):
            if (caps.shadowVolume)
            {
                ReadGPUShadowData(child, pSegment);
            }
            break;
        case CHUNK_ID('C', 'S', 'H', 'D'):
            if (!caps.shadowVolume)
            {
                ReadCPUShadowData(child, pSegment);
            }
            break;
        case CHUNK_ID('B', 'N', 'A', 'M'):
        {
            char acName[256];
            child.ReadString(acName, 256);
            uiBoneIndex = m_pModel->GetBoneIndex(acName);
            break;
        }
        case CHUNK_ID('B', 'M', 'A', 'P'):
            uiNumBones = child._pFile->Read32();
            if (uiNumBones)
            {
                puiBoneIndexMap = new unsigned char[uiNumBones];
                child._pFile->ReadData(puiBoneIndexMap, uiNumBones);
            }
            break;
        }
    }
    pSegment->m_puiBoneIndexMap = puiBoneIndexMap;
    pSegment->m_uiNumBones = uiNumBones;
    pSegment->m_uiBoneIndex = uiBoneIndex;
    if (pSegment->m_pPrimitive || pSegment->m_pShadowRenderable)
    {
        m_segmentList.AddLast(pSegment, pSegment);
    }
    else
    {
        delete pSegment;
    }
}

void ShadowData::Read(PblFileChunk& chunk)
{
    PblVector3* pVertices = 0;
    ShadowEdge* pEdges = 0;
    unsigned char* puiSkinData = 0;
    unsigned int uiSkinNumBones = 0;
    PblVector3* pSkinnedVertices = 0;
    PblBox box(FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX);

    PblTraceP("Model has shadow data\n");
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('S', 'K', 'I', 'N'):
        {
            unsigned int uiNumVertices = child._pFile->Read32();
            uiSkinNumBones = child._pFile->Read32();
            int iSize = (2 * uiSkinNumBones - 1) * uiNumVertices;
            puiSkinData = new unsigned char[iSize];
            child._pFile->ReadData(puiSkinData, iSize);
            pSkinnedVertices = new PblVector3[uiNumVertices];
            break;
        }
        case CHUNK_ID('S', 'H', 'D', 'I'):
            for (unsigned short i = 0; i < _edgeCount; ++i)
            {
                pEdges[i].vertex = child._pFile->Read16();
                pEdges[i].next = child._pFile->Read16();
                pEdges[i].twin = child._pFile->Read16();
                pEdges[i].mark = 0;
                pEdges[i].visible = 0;
                child._pFile->Read16();
            }
            break;
        case CHUNK_ID('I', 'N', 'F', 'O'):
            _iNumVertices = (unsigned short)child._pFile->Read32();
            _edgeCount = (unsigned short)((unsigned short)child._pFile->Read32() >> 2);
            pVertices = new PblVector3[_iNumVertices];
            pEdges = new ShadowEdge[_edgeCount];
            break;
        case CHUNK_ID('S', 'H', 'D', 'V'):
            for (unsigned short i = 0; i < _iNumVertices; ++i)
            {
                pVertices[i].x = child._pFile->ReadFloat();
                pVertices[i].y = child._pFile->ReadFloat();
                pVertices[i].z = child._pFile->ReadFloat();
                box.AddPoint(pVertices[i]);
            }
            break;
        }
    }

    const float dx = box._vMax.x - box._vMin.x;
    const float dy = box._vMax.y - box._vMin.y;
    const float dz = box._vMax.z - box._vMin.z;
    _pSkinnedVertices = pSkinnedVertices;
    _puiSkinData = puiSkinData;
    _uiSkinNumBones = uiSkinNumBones;
    _pVertices = pVertices;
    _edgeList = pEdges;
    _faceCount = 0;
    _triCount = 0;
    _facePlanes = 0;
    _facePlanesEntry = 0;
    _fSizeInvSqr = 1.0f / (dx * dx + dy * dy + dz * dz);

    for (unsigned short i = 0; i < _edgeCount; ++i)
    {
        if (_edgeList[i].mark)
        {
            continue;
        }
        unsigned short e = i;
        int iCount = 0;
        do
        {
            ++iCount;
            _edgeList[e].mark = 1;
            e = _edgeList[e].next;
        } while (e != i);
        ++_faceCount;
        _triCount += iCount - 2;
    }

    _facePlanes = new PblVector4[_faceCount];
    _facePlanesEntry = new unsigned short[_faceCount];

    int iFace = 0;
    for (unsigned short i = 0; i < _edgeCount; ++i)
    {
        if (!_edgeList[i].mark)
        {
            continue;
        }
        unsigned short uiNext = _edgeList[i].next;
        float fBest = -1.0f;
        unsigned short a = _edgeList[i].vertex;
        unsigned short e = _edgeList[uiNext].next;
        unsigned short b = _edgeList[uiNext].vertex;
        unsigned short c = _edgeList[e].vertex;
        _edgeList[uiNext].mark = 0;
        _edgeList[i].mark = 0;
        PblVector3 vBest;
        do
        {
            const PblVector3 n =
                CrossProduct(pVertices[c] - pVertices[b], pVertices[a] - pVertices[b]);
            const float fLenSq = n.x * n.x + n.y * n.y + n.z * n.z;
            if (fLenSq > fBest)
            {
                fBest = fLenSq;
                vBest = n;
            }
            _edgeList[e].mark = 0;
            e = _edgeList[e].next;
            a = b;
            b = c;
            c = _edgeList[e].vertex;
        } while (e != i);

        vBest *= _fSizeInvSqr;
        const PblVector4 plane(vBest.x, vBest.y, vBest.z, -DotProduct(pVertices[a], vBest));
        _facePlanes[iFace] = plane;
        _facePlanesEntry[iFace] = i;
        ++iFace;
    }

    _silhouetteAllocated = (unsigned short)((_edgeCount + 3) / 4 + 1);
    _silhouette = new SilhouetteVertex[_silhouetteAllocated];
    _iShadowMem += _silhouetteAllocated * sizeof(SilhouetteVertex);
    _iShadowSilhouetteVertexCount += _silhouetteAllocated;
}

void RedStencilShadow::ReadCPUShadowData(PblFileChunk& chunk, ShadowSegment* pSegment)
{
    unsigned int uiFlags = 0;
    ShadowData* pShadowData = 0;
    int iSkinType = 0;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('D', 'A', 'T', 'A'):
            pShadowData = new ShadowData;
            pShadowData->Read(child);
            uiFlags = 2;
            break;
        case CHUNK_ID('I', 'N', 'F', 'O'):
            iSkinType = child._pFile->Read32();
            break;
        }
    }
    pSegment->m_pShadowRenderable = new ShadowRenderable(pShadowData);
    pSegment->m_hardSkin = iSkinType == 1;
    pSegment->m_pCPUShadowShader = pcRedShader::Create(
        PblHash("stencilshadow"), uiFlags, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
    ((pcStencilShadowShader*)pSegment->m_pCPUShadowShader)
        ->SetMode(pcStencilShadowShader::MODE_CPU_EXTRUSION);
}

void RedStencilShadow::ReadGPUShadowData(PblFileChunk& chunk, ShadowSegment* pSegment)
{
    unsigned int uiVertexFormat = 0;
    unsigned int uiPrimType = 0;
    unsigned int uiPrimCount = 0;
    unsigned int uiNumVertices = 0;
    unsigned int uiStartVertex = 0;
    unsigned int uiStartIndex = 0;
    pcRedVertexBuffer* pVertexBuffer = 0;
    pcRedIndexBuffer* pIndexBuffer = 0;
    int iSkinType = 0;
    int iNormalMode = 0;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('I', 'N', 'F', 'O'):
            iSkinType = child._pFile->Read32();
            iNormalMode = child._pFile->Read32();
            if (iSkinType && iNormalMode != 2)
            {
                return;
            }
            uiPrimType = child._pFile->Read32();
            uiNumVertices = child._pFile->Read32();
            uiPrimCount = child._pFile->Read32();
            break;
        case CHUNK_ID('V', 'B', 'U', 'F'):
        {
            unsigned int uiCount = child._pFile->Read32();
            unsigned int uiSize = child._pFile->Read32();
            uiVertexFormat = child._pFile->Read32();
            pVertexBuffer = pcRedVertexBuffer::Create(uiCount, uiSize, true, true);
            void* pData = pVertexBuffer->Lock(uiCount, uiStartVertex);
            child._pFile->ReadData(pData, uiSize * uiCount);
            pVertexBuffer->Unlock();
            break;
        }
        case CHUNK_ID('I', 'B', 'U', 'F'):
        {
            unsigned int uiNumIndices = child._pFile->Read32();
            pIndexBuffer = pcRedIndexBuffer::Create(uiNumIndices, true, true);
            void* pData = pIndexBuffer->Lock(uiNumIndices, uiStartIndex);
            child._pFile->ReadData(pData, uiNumIndices * 2);
            pIndexBuffer->Unlock();
            break;
        }
        }
    }

    pcRedPrimitive* pPrimitive = pcRedPrimitive::Create(
        (D3DPRIMITIVETYPE)uiPrimType, uiPrimCount, uiVertexFormat, uiNumVertices,
        uiStartVertex, pVertexBuffer, uiStartIndex, pIndexBuffer);
    pSegment->m_pPrimitive = pPrimitive;
    pPrimitive->m_bbox = m_pModel->_BoundingBox;
    pVertexBuffer->Release();
    if (pIndexBuffer)
    {
        pIndexBuffer->Release();
    }
    pSegment->m_hardSkin = iSkinType == 1;
    pSegment->m_pGPUShadowShader = pcRedShader::Create(
        PblHash("stencilshadow"), uiVertexFormat, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
    pcStencilShadowShader* pShader = (pcStencilShadowShader*)pSegment->m_pGPUShadowShader;
    if (iSkinType == 0)
    {
        pShader->SetMode(pcStencilShadowShader::MODE_GPU_EXTRUSION_VERTEXNORMAL_UNSKINNED);
    }
    else if (iSkinType == 1)
    {
        if (iNormalMode == 1)
        {
            pShader->SetMode(pcStencilShadowShader::MODE_GPU_EXTRUSION_FACENORMAL_SKINNEDHARD);
        }
        else if (iNormalMode == 2)
        {
            pShader->SetMode(pcStencilShadowShader::MODE_GPU_EXTRUSION_GENERATENORMAL_SKINNEDHARD);
        }
    }
    else if (iSkinType == 2)
    {
        if (iNormalMode == 1)
        {
            pShader->SetMode(pcStencilShadowShader::MODE_GPU_EXTRUSION_FACENORMAL_SKINNEDSOFT);
        }
        else if (iNormalMode == 2)
        {
            pShader->SetMode(pcStencilShadowShader::MODE_GPU_EXTRUSION_GENERATENORMAL_SKINNEDSOFT);
        }
    }
}

void RedStencilShadow::SetVisibilityTestCamera(const RedCamera* pCamera)
{
    s_vProjection = RedLight::GetGlobalDirectionalLight(0)->m_vDirection;

    float fNear, fFar, fWidth, fHeight;
    pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);
    s_fNearPlaneRadius = sqrtf(fWidth * fWidth + fHeight * fHeight);

    const PblMatrix& mCamera = pCamera->GetMatrix();
    const PblVector3& vRight = mCamera[0];
    const PblVector3& vUp = mCamera[1];
    const PblVector3& vFwd = mCamera[2];
    const PblVector3& vPos = mCamera[3];

    s_vNearPlaneCenter = vPos - vFwd * fNear;
    PblVector3 vProjectionLocal = pCamera->GetMatrixInverse().ApplyRotation(s_vProjection);

    const float fNearPlaneToTan = 0.5f / fNear;
    const float fTanHalfFOVx = fNearPlaneToTan * fWidth;
    const float fTanHalfFOVy = fNearPlaneToTan * fHeight;

    enum FRUSTUM_PLANES
    {
        PLANE_FAR = 0,
        PLANE_RIGHT = 1,
        PLANE_LEFT = 2,
        PLANE_TOP = 3,
        PLANE_BOTTOM = 4
    };
    bool abFacing[5];
    abFacing[PLANE_FAR] = vProjectionLocal.z > 0.0f;
    abFacing[PLANE_RIGHT] = vProjectionLocal.z * fTanHalfFOVx + vProjectionLocal.x < 0.0f;
    abFacing[PLANE_LEFT] = vProjectionLocal.z * fTanHalfFOVx - vProjectionLocal.x < 0.0f;
    abFacing[PLANE_TOP] = vProjectionLocal.y + vProjectionLocal.z * fTanHalfFOVy < 0.0f;
    abFacing[PLANE_BOTTOM] = vProjectionLocal.z * fTanHalfFOVy - vProjectionLocal.y < 0.0f;

    s_iNumTestPlanes = 0;

    if (abFacing[PLANE_TOP] != abFacing[PLANE_RIGHT])
    {
        PblVector3 vEdge = vRight * fTanHalfFOVx + vUp * fTanHalfFOVy - vFwd;
        PblVector3 vPlane = Normalize(abFacing[PLANE_TOP] ? CrossProduct(s_vProjection, vEdge) : CrossProduct(vEdge, s_vProjection));
        s_aTestPlane[s_iNumTestPlanes++] = PblVector4(vPlane.x, vPlane.y, vPlane.z, -DotProduct(vPos, vPlane));
    }
    if (abFacing[PLANE_RIGHT] != abFacing[PLANE_BOTTOM])
    {
        PblVector3 vEdge = vRight * fTanHalfFOVx - vUp * fTanHalfFOVy - vFwd;
        PblVector3 vPlane = Normalize(abFacing[PLANE_RIGHT] ? CrossProduct(s_vProjection, vEdge) : CrossProduct(vEdge, s_vProjection));
        s_aTestPlane[s_iNumTestPlanes++] = PblVector4(vPlane.x, vPlane.y, vPlane.z, -DotProduct(vPos, vPlane));
    }
    if (abFacing[PLANE_BOTTOM] != abFacing[PLANE_LEFT] && s_iNumTestPlanes < 2)
    {
        PblVector3 vEdge = -vRight * fTanHalfFOVx - vUp * fTanHalfFOVy - vFwd;
        PblVector3 vPlane = Normalize(abFacing[PLANE_BOTTOM] ? CrossProduct(s_vProjection, vEdge) : CrossProduct(vEdge, s_vProjection));
        s_aTestPlane[s_iNumTestPlanes++] = PblVector4(vPlane.x, vPlane.y, vPlane.z, -DotProduct(vPos, vPlane));
    }
    if (abFacing[PLANE_LEFT] != abFacing[PLANE_TOP] && s_iNumTestPlanes < 2)
    {
        PblVector3 vEdge = -vRight * fTanHalfFOVx + vUp * fTanHalfFOVy - vFwd;
        PblVector3 vPlane = Normalize(abFacing[PLANE_LEFT] ? CrossProduct(s_vProjection, vEdge) : CrossProduct(vEdge, s_vProjection));
        s_aTestPlane[s_iNumTestPlanes++] = PblVector4(vPlane.x, vPlane.y, vPlane.z, -DotProduct(vPos, vPlane));
    }

    if (abFacing[PLANE_TOP] != abFacing[PLANE_FAR])
    {
        PblVector3 vPlane = Normalize(abFacing[PLANE_TOP] ? CrossProduct(s_vProjection, -vRight) : CrossProduct(-vRight, s_vProjection));
        PblVector3 vPoint = vPos + vUp * (fTanHalfFOVy * fFar) - vFwd * fFar;
        s_aTestPlane[s_iNumTestPlanes++] = PblVector4(vPlane.x, vPlane.y, vPlane.z, -DotProduct(vPoint, vPlane));
    }
    if (abFacing[PLANE_RIGHT] != abFacing[PLANE_FAR])
    {
        PblVector3 vPlane = Normalize(abFacing[PLANE_RIGHT] ? CrossProduct(s_vProjection, vUp) : CrossProduct(vUp, s_vProjection));
        PblVector3 vPoint = vPos + vRight * (fTanHalfFOVx * fFar) - vFwd * fFar;
        s_aTestPlane[s_iNumTestPlanes++] = PblVector4(vPlane.x, vPlane.y, vPlane.z, -DotProduct(vPoint, vPlane));
    }
    if (abFacing[PLANE_BOTTOM] != abFacing[PLANE_FAR])
    {
        PblVector3 vPlane = Normalize(abFacing[PLANE_BOTTOM] ? CrossProduct(s_vProjection, vRight) : CrossProduct(vRight, s_vProjection));
        PblVector3 vPoint = vPos - vUp * (fTanHalfFOVy * fFar) - vFwd * fFar;
        s_aTestPlane[s_iNumTestPlanes++] = PblVector4(vPlane.x, vPlane.y, vPlane.z, -DotProduct(vPoint, vPlane));
    }
    if (abFacing[PLANE_LEFT] != abFacing[PLANE_FAR] && s_iNumTestPlanes < 5)
    {
        PblVector3 vPlane = Normalize(abFacing[PLANE_LEFT] ? CrossProduct(s_vProjection, -vUp) : CrossProduct(-vUp, s_vProjection));
        PblVector3 vPoint = vPos - vRight * (fTanHalfFOVx * fFar) - vFwd * fFar;
        s_aTestPlane[s_iNumTestPlanes++] = PblVector4(vPlane.x, vPlane.y, vPlane.z, -DotProduct(vPoint, vPlane));
    }
}

static const PblMatrix& _GetSkinMatrix(unsigned int uiNumBones, const unsigned char* puiWeights,
                                const unsigned char* puiIndices, const PblMatrix* pMatrices)
{

    static PblMatrix s_mSkin = gMatrixIdentity;

    if (uiNumBones == 1 || puiWeights[0] == 0xFF)
    {
        return pMatrices[puiIndices[0]];
    }

    unsigned int i = 1;
    float fWeight = puiWeights[0] * kInv255;
    const PblMatrix* pBone = &pMatrices[puiIndices[0]];
    s_mSkin[0] = (*pBone)[0] * fWeight;
    s_mSkin[1] = (*pBone)[1] * fWeight;
    s_mSkin[2] = (*pBone)[2] * fWeight;
    s_mSkin[3] = (*pBone)[3] * fWeight;

    for (unsigned int uiTotal = puiWeights[0]; uiTotal < 0xFF; uiTotal += puiWeights[i++])
    {
        pBone = &pMatrices[puiIndices[i]];
        fWeight = puiWeights[i] * kInv255;
        if (i >= uiNumBones - 1)
        {
            const float fScale = (1.0f - fWeight) / (uiTotal * kInv255);
            s_mSkin[0] = s_mSkin[0] * fScale + (*pBone)[0] * fWeight;
            s_mSkin[1] = s_mSkin[1] * fScale + (*pBone)[1] * fWeight;
            s_mSkin[2] = s_mSkin[2] * fScale + (*pBone)[2] * fWeight;
            s_mSkin[3] = s_mSkin[3] * fScale + (*pBone)[3] * fWeight;
            break;
        }
        s_mSkin[0] += (*pBone)[0] * fWeight;
        s_mSkin[1] += (*pBone)[1] * fWeight;
        s_mSkin[2] += (*pBone)[2] * fWeight;
        s_mSkin[3] += (*pBone)[3] * fWeight;
    }
    return s_mSkin;
}
