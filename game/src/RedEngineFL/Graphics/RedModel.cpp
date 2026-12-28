extern "C" void R0RigidSegCheck(unsigned bone, unsigned numBones, const void* cached, const void* model, int seg);

extern "C" { int R0UbOn(void); void R0UbNote(int kind, unsigned a, unsigned b); void R0UbCensus(unsigned bones, unsigned segs); }
#include "RedModel.h"
#include "r0_jobs.h"

#include <d3dx9math.h>

#include "RedCamera.h"
#include "RedColor.h"
#include "RedDirectionalLight.h"
#include "RedLight.h"
#include "RedPose.h"
#include "RedSegment.h"
#include "RedShadowRegion.h"
#include "RedAmbientLight.h"
#include "RedShadingState.h"
#include "RedSkeleton.h"
#include "PC/pcRedRenderer.h"
#include "PC/pcRedSegment.h"
#include "PC/pcRedShader.h"
#include "PC/pcRedStencilShadow.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "PebbleFL/Common/PblMath.h"
#include "RedOmniLight.h"
#include "RedSpotLight.h"

namespace FLRenderer
{
float GetFarSceneRange();
}

void __cdecl PblTraceP(const char* Format, ...);
extern bool sLoadNestedLevels;

PblHashTable<RedModel, 1024> RedModel::_HashTable;

bool RedModel::pc_shareBuffers = true;

static float sfShadowDistance = 30.0f;

RedModel::RedModel()
{
    _bHasTransform = false;
    _uiDrawListBytes = 0;
    _apSegments = 0;
    _iNumSegments = 0;
    _uiNumStripVtx = 0;
    _bHardSkin = false;
    _bNoProjTexture = false;
    _pSkeleton = 0;
    _iNumBones = 0;
    _pStencilShadow = 0;
    _iRefCount = 0;
}

RedModel::~RedModel()
{
    if (_pSkeleton)
    {
        delete _pSkeleton;
    }
    if (_pStencilShadow)
    {
        delete _pStencilShadow;
    }
    for (int i = 0; i < _iNumSegments; ++i)
    {
        if (_apSegments[i])
        {
            delete _apSegments[i];
        }
    }
    if (_apSegments)
    {
        delete[] _apSegments;
    }
}

RedSkeleton::~RedSkeleton()
{
    if (m_uiNameHash)
    {
        _HashTable.Remove(m_uiNameHash);
    }
    delete[] m_amDefaultPose;
    delete[] m_amDefaultPoseInv;
    delete[] m_aConnections;
    delete[] m_auiNameHash;
}

RedShadingState* RedModel::CreateDefaultShadingState(unsigned int uiRenderTypeHash) const
{
    for (int i = 0; i < _iNumSegments; ++i)
    {
        if (_apSegments[i]->GetRenderTypeHash() == uiRenderTypeHash)
        {
            return (RedShadingState*)_apSegments[i]->CreateShadingState();
        }
    }
    return 0;
}

RedShadingState* RedModel::CreateShadingState(unsigned int uiMaterialNameHash) const
{
    for (int i = 0; i < _iNumSegments; ++i)
    {
        if (_apSegments[i]->m_uiMaterialNameHash == uiMaterialNameHash)
        {
            return (RedShadingState*)_apSegments[i]->CreateShadingState();
        }
    }
    return 0;
}

unsigned int RedModel::GetBoneIndex(unsigned int uiName) const
{
    const RedSkeleton* pSkeleton = _pSkeleton;
    if (pSkeleton)
    {
        for (unsigned int i = 0; i < pSkeleton->m_uiNumBones; ++i)
        {
            if (uiName == pSkeleton->m_auiNameHash[i])
            {
                return i;
            }
        }
    }
    return 0;
}

unsigned int RedModel::GetBoneIndex(const char* pcName) const
{
    const unsigned int uiName = PblTEMPHash(pcName);
    const RedSkeleton* pSkeleton = _pSkeleton;
    if (pSkeleton)
    {
        for (unsigned int i = 0; i < pSkeleton->m_uiNumBones; ++i)
        {
            if (uiName == pSkeleton->m_auiNameHash[i])
            {
                return i;
            }
        }
    }
    return 0;
}

bool RedModel::GetBoneMatrix(unsigned int uiBone, PblMatrix& mat) const
{
    const RedSkeleton* pSkeleton = _pSkeleton;
    if (pSkeleton)
    {
        for (unsigned int i = 0; i < pSkeleton->m_uiNumBones; ++i)
        {
            if (pSkeleton->m_auiNameHash[i] == uiBone)
            {
                mat = pSkeleton->m_amDefaultPose[i];
                return true;
            }
        }
    }
    return false;
}

bool RedModel::GetHierarchicalBoneMatrix(unsigned int uiBone, PblMatrix& mat) const
{
    const RedSkeleton* pSkeleton = _pSkeleton;
    if (pSkeleton)
    {
        for (unsigned int i = 0; i < pSkeleton->m_uiNumBones; ++i)
        {
            if (pSkeleton->GetBoneNameHash(i) == uiBone)
            {
                int iParent = pSkeleton->GetParentBone(i);
                const PblMatrix& bone = pSkeleton->GetDefaultPoseMatrix(i);
                if (iParent >= 0)
                {
                    const PblMatrix& parent = pSkeleton->GetDefaultPoseMatrix(iParent);
                    mat = bone * parent.GetInverseFast();
                }
                else
                {
                    mat = bone;
                }
                return true;
            }
        }
    }
    return false;
}

unsigned int RedModel::GetParentBone(unsigned int uiBone) const
{
    const RedSkeleton* pSkeleton = _pSkeleton;
    if (pSkeleton)
    {
        for (unsigned int i = 0; i < pSkeleton->m_uiNumBones; ++i)
        {
            if (pSkeleton->m_auiNameHash[i] == uiBone)
            {
                int iParent = pSkeleton->GetParentBone(i);
                return iParent >= 0 ? pSkeleton->m_auiNameHash[iParent] : 0;
            }
        }
    }
    return 0;
}

unsigned int RedModel::GetParentBoneAndOffset(unsigned int uiBone, PblVector3& vOffset) const
{
    const RedSkeleton* pSkeleton = _pSkeleton;
    if (pSkeleton)
    {
        for (unsigned int i = 0; i < pSkeleton->m_uiNumBones; ++i)
        {
            if (pSkeleton->m_auiNameHash[i] == uiBone)
            {
                int iParent = pSkeleton->GetParentBone(i);
                if (iParent < 0)
                {
                    return 0;
                }
                const PblMatrix& bone = pSkeleton->m_amDefaultPose[i];
                const PblMatrix& parent = pSkeleton->m_amDefaultPose[iParent];
                PblVector3 v = parent.GetInverseFast().ApplyTransform(bone.GetTranslation());
                vOffset = v;
                return _pSkeleton->m_auiNameHash[iParent];
            }
        }
    }
    return 0;
}

unsigned int RedModel::GetParentBoneAndOffsetMatrix(unsigned int uiBone, PblMatrix& mat) const
{
    const RedSkeleton* pSkeleton = _pSkeleton;
    if (pSkeleton)
    {
        for (unsigned int i = 0; i < pSkeleton->m_uiNumBones; ++i)
        {
            if (pSkeleton->m_auiNameHash[i] == uiBone)
            {
                int iParent = pSkeleton->GetParentBone(i);
                if (iParent < 0)
                {
                    return 0;
                }
                const PblMatrix& bone = pSkeleton->m_amDefaultPose[i];
                const PblMatrix& parent = pSkeleton->m_amDefaultPose[iParent];
                PblMatrix result = bone * parent.GetInverseFast();
                mat = result;
                return _pSkeleton->m_auiNameHash[iParent];
            }
        }
    }
    return 0;
}

bool RedModel::HasTransparentSegment() const
{
    for (int i = 0; i < _iNumSegments; ++i)
    {
        if (_apSegments[i]->IsTransparent())
        {
            return true;
        }
    }
    return false;
}

int g_r0LightSegOld = 1;
unsigned g_r0LightSegParts = 0, g_r0LightSegCut = 0;
extern int g_r0PartAb; extern float g_r0LightReach;
unsigned char g_r0TwinMark[2051];
struct R0SegLights
{
    const RedLightingState* full; RedLightingState* cut[32]; int n; bool on;
    PblVector3 pos[5]; float r2[5]; float len2[3];
    R0SegLights() : full(0), n(0), on(false) {}
    void Init(const PblMatrix& m, const RedLightingState* s)
    {
        n = s->numOmniLights + s->numSpotLights;
        if (g_r0LightSegOld || !(g_r0LightReach > 0.0f) || !n || n > 5 || s->numOmniLights > 4 || s->numSpotLights > 1) return;
        for (int a = 0; a < 3; ++a) len2[a] = m.m[a][0] * m.m[a][0] + m.m[a][1] * m.m[a][1] + m.m[a][2] * m.m[a][2];
        if (!(len2[0] > 1e-6f) || !(len2[1] > 1e-6f) || !(len2[2] > 1e-6f)) return;
        for (int a = 0; a < 3; ++a)
        {
            const int b = (a + 1) % 3; const float d = m.m[a][0] * m.m[b][0] + m.m[a][1] * m.m[b][1] + m.m[a][2] * m.m[b][2];
            if (d * d > 1e-4f * len2[a] * len2[b]) return;
        }
        for (int i = 0; i < n; ++i)
        {
            const bool spot = i >= s->numOmniLights;
            const PblVector3& p = spot ? s->pSpotLights[0]->m_vPos : s->pOmniLights[i]->m_pos;
            const float r = (spot ? s->pSpotLights[0]->m_fRadius : s->pOmniLights[i]->m_radius) * g_r0LightReach + 0.05f;
            const float x = p.x - m.m[3][0], y = p.y - m.m[3][1], z = p.z - m.m[3][2];
            pos[i].x = (x * m.m[0][0] + y * m.m[0][1] + z * m.m[0][2]) / len2[0];
            pos[i].y = (x * m.m[1][0] + y * m.m[1][1] + z * m.m[1][2]) / len2[1];
            pos[i].z = (x * m.m[2][0] + y * m.m[2][1] + z * m.m[2][2]) / len2[2];
            r2[i] = r * r;
        }
        memset(cut, 0, sizeof(cut));
        full = s; on = true;
    }
    const RedLightingState* For(const PblBox& b)
    {
        unsigned keep = 0;
        ++g_r0LightSegParts;
        for (int i = 0; i < n; ++i)
        {
            const RedLight* l = i >= full->numOmniLights ? (const RedLight*)full->pSpotLights[0] : (const RedLight*)full->pOmniLights[i];
            const float x = pos[i].x < b._vMin.x ? b._vMin.x - pos[i].x : pos[i].x > b._vMax.x ? pos[i].x - b._vMax.x : 0.0f;
            const float y = pos[i].y < b._vMin.y ? b._vMin.y - pos[i].y : pos[i].y > b._vMax.y ? pos[i].y - b._vMax.y : 0.0f;
            const float z = pos[i].z < b._vMin.z ? b._vMin.z - pos[i].z : pos[i].z > b._vMax.z ? pos[i].z - b._vMax.z : 0.0f;
            if (l == full->pProjectedLight || l->m_uiProjTexHash || x * x * len2[0] + y * y * len2[1] + z * z * len2[2] <= r2[i]) keep |= 1u << i;
            else ++g_r0LightSegCut;
        }
        if (keep == (1u << n) - 1u) return full;
        if (cut[keep]) return cut[keep];
        RedLightingState* c = RedRenderer::AllocLightingStateInCache();
        *c = *full;
        int k = 0;
        for (int i = 0; i < full->numOmniLights; ++i)
        {
            if (keep >> i & 1u) c->pOmniLights[k++] = full->pOmniLights[i];
            else if (full->pOmniLights[i]->IsSpecularCaster() && c->numSpecularLights) --c->numSpecularLights;
        }
        c->numOmniLights = (unsigned char)k;
        for (; k < 4; ++k) c->pOmniLights[k] = 0;
        if (full->numSpotLights && !(keep >> full->numOmniLights & 1u))
        {
            if (full->pSpotLights[0]->IsSpecularCaster() && c->numSpecularLights) --c->numSpecularLights;
            c->pSpotLights[0] = 0; c->numSpotLights = 0;
        }
        return cut[keep] = c;
    }
};

extern "C" { extern float g_r0FadeLight; unsigned R0FrameNo(void); void Stage4Log(const char* fmt, ...); }
static void R0FadeLightDraw(const RedSegment* pSegment, const PblMatrix* pWorld, unsigned int uiFlags, const RedColor& color, RedShadingState* pState)
{
    if (color.a < 0xff || (uiFlags & 0x30020010)) return;
    const pcShaderSegment* p = dynamic_cast<const pcShaderSegment*>(pSegment);
    if (!p || !p->m_pShader || !p->m_pShader->m_material || (p->m_pShader->m_material->materialFlags & 0x64) != 0x20) return;
    RedColor over = color;
    over.a = (unsigned char)(254.0f * g_r0FadeLight);
    if (!over.a) return;
    static unsigned s_n = 0; if (++s_n % 2000 == 1) Stage4Log("R0FADELIGHT frame=%u draws so far %u", R0FrameNo(), s_n);
    pSegment->Render(pWorld, 0, 0, uiFlags, over, pState);
}

extern "C" { int g_r0UnbakedOld = 0; }
static const RedLightingState* R0UnbakedLights(const RedSegment* pSegment, const PblMatrix& m, const RedLightingState* pFull)
{
    const RedColorValue& top = pFull->ambientLight.m_topColor; const RedColorValue& bot = pFull->ambientLight.m_bottomColor;
    if (top.r + top.g + top.b + bot.r + bot.g + bot.b > 0.0f || pSegment->IsVertexLit() || !pSegment->IsLit()) return 0;
    const pcShaderSegment* p = dynamic_cast<const pcShaderSegment*>(pSegment);
    if (!p || !p->m_pShader || !p->m_pShader->m_material || (p->m_pShader->m_material->materialFlags & 0x10)) return 0;
    const PblBox& b = pSegment->mBox;
    PblVector3 c((b._vMin.x + b._vMax.x) * 0.5f, (b._vMin.y + b._vMax.y) * 0.5f, (b._vMin.z + b._vMax.z) * 0.5f);
    const PblVector3 h(b._vMax.x - c.x, b._vMax.y - c.y, b._vMax.z - c.z);
    RedAmbientLight ambient; float afDir[2]; unsigned int uiEnv; float fEnv;
    if (!RedShadowRegion::GetShadowValues(m.ApplyTransform(c), sqrtf(h.x * h.x + h.y * h.y + h.z * h.z), afDir, ambient, uiEnv, fEnv)) return 0;
    RedLightingState* s = RedRenderer::AllocLightingStateInCache();
    *s = *pFull; s->ambientLight.m_topColor = ambient.m_topColor; s->ambientLight.m_bottomColor = ambient.m_bottomColor;
    static unsigned s_n = 0; if (++s_n % 5000 == 1) Stage4Log("R0UNBAKED n=%u ambient top %.2f,%.2f,%.2f bottom %.2f,%.2f,%.2f", s_n,
        ambient.m_topColor.r, ambient.m_topColor.g, ambient.m_topColor.b, ambient.m_bottomColor.r, ambient.m_bottomColor.g, ambient.m_bottomColor.b);
    return s;
}

extern "C" int g_r0ScenePld;

void RedModel::Render(const PblMatrix* pMatrix, const RedPose* pPose, const RedColor& color,
                      unsigned int uiFlags, RedShadingPose* pShadingPose) const
{
    const PblMatrix* apBoneMatrices[128];
    bool abCulled[512];
    int iNumVisible = 0;
    R0WarmPut(this, 4);

    const RedCamera* pCamera = RedRenderer::GetCamera();
    float fFarSceneRange = FLRenderer::GetFarSceneRange();

    if (R0UbOn())
    {
        R0UbCensus(_pSkeleton ? _pSkeleton->m_uiNumBones : 0u, (unsigned)(_iNumSegments < 0 ? 0 : _iNumSegments));
        if (_iNumSegments > 512)
        {
            R0UbNote(3, (unsigned)_iNumSegments, 512u);
        }
    }
    for (int i = 0; i < _iNumSegments; ++i)
    {
        if (i < 512)
        {
            abCulled[i] = false;
        }
        if (g_r0ScenePld && i + 1 < _iNumSegments)
        {
            const char* const pcNext = (const char*)_apSegments[i + 1];
            __builtin_prefetch(pcNext); __builtin_prefetch(pcNext + 32); __builtin_prefetch(pcNext + 64);
        }
        const RedSegment* pSegment = _apSegments[i];
        R0WarmPut(pSegment, 5);
        if (!pPose && pSegment->m_uiNumBones <= 0 && !(uiFlags & 0x4000000))
        {
            const PblBox& box = pSegment->mBox;
            PblVector3 vHalf;
            vHalf.x = (box._vMax.x - box._vMin.x) * 0.5f;
            vHalf.y = (box._vMax.y - box._vMin.y) * 0.5f;
            vHalf.z = (box._vMax.z - box._vMin.z) * 0.5f;
            float fRadius = sqrtf(vHalf.x * vHalf.x + vHalf.y * vHalf.y + vHalf.z * vHalf.z);
            PblVector3 vCenter;
            vCenter.x = box._vMin.x + vHalf.x;
            vCenter.y = box._vMin.y + vHalf.y;
            vCenter.z = box._vMin.z + vHalf.z;
            vCenter = pMatrix->ApplyTransform(vCenter);
            float fFar = -1.0f;
            if (fFarSceneRange != 0.0f && (uiFlags & 0x20000))
            {
                fFar = fFarSceneRange;
            }
            if (pCamera->ClassifySphere(vCenter, fRadius, fFar) == -1)
            {
                abCulled[i] = true;
                continue;
            }
        }
        ++iNumVisible;
    }
    if (!iNumVisible)
    {
        return;
    }

    R0SegLights segLights;
    if (!RedRenderer::GetLightingEnable())
    {
        uiFlags |= 0x10;
    }
    if (!(uiFlags & 0x80000010))
    {
        if (uiFlags & 0x4000000)
        {
            RedRenderer::SetLightingState(RedInterfaceScreen::s_lightingState);
            uiFlags |= 0x200;
        }
        else
        {
            float fSphereRadius = _BoundingSphere.w;
            PblSphere sphere;
            sphere.SetCenter(pMatrix->ApplyTransform(_BoundingSphere.GetCenter()));
            sphere.SetRadius(fSphereRadius);
            RedRenderer::SetLightingState(*RedLight::GetLightingState(
                sphere, 4, (uiFlags & 0x80) != 0, (_uiFlags & 1) != 0, _bNoProjTexture));
            if (!pPose) segLights.Init(*pMatrix, RedRenderer::m_pLightingState);
        }
    }

    RedColor colorCopy = color;

    const PblMatrix& camMatrix = RedRenderer::GetCamera()->GetMatrix();
    const PblVector3 vDelta(pMatrix->m[3][0] - camMatrix.m[3][0], pMatrix->m[3][1] - camMatrix.m[3][1],
                            pMatrix->m[3][2] - camMatrix.m[3][2]);
    float fDistance = -(camMatrix.m[2][1] * vDelta.y + camMatrix.m[2][0] * vDelta.x +
                        camMatrix.m[2][2] * vDelta.z);
    fDistance = Max(fDistance, 0.0f);
    fDistance -= RedRenderer::GetCamera()->GetNearPlane();
    float fRadius = _BoundingSphere.w;

    const PblMatrix* pWorld;
    if (uiFlags & 0x1000000)
    {
        pWorld = pMatrix;
    }
    else
    {
        pWorld = RedRenderer::AllocMatrixInCache(*pMatrix);
    }

    if (pPose)
    {
        pPose->BindToSkeleton(_pSkeleton);
        unsigned int uiUbClearBones = _pSkeleton->m_uiNumBones;
        if (R0UbOn() && uiUbClearBones > 128)
        {
            R0UbNote(1, uiUbClearBones, 128u);
            uiUbClearBones = 128;
        }
        memset(apBoneMatrices, 0, uiUbClearBones * sizeof(apBoneMatrices[0]));
    }

    if (color.a > 0)
    {
        for (int i = 0; i < _iNumSegments; ++i)
        {
            if (i < 512 && abCulled[i])
            {
                continue;
            }

            RedShadingState* pState = 0;
            if (pShadingPose)
            {
                if (_apSegments[i]->m_uiMaterialNameHash)
                {
                    pState = pShadingPose->Find(_apSegments[i]->m_uiMaterialNameHash);
                }
                if (!pState)
                {
                    pState = pShadingPose->FindDefault(_apSegments[i]->GetRenderTypeHash());
                }
            }

            RedSegment* pSegment = _apSegments[i];
            unsigned int uiNumBones = pSegment->m_uiNumBones;
            if (uiNumBones)
            {
                PblMatrix* pBoneMatrices = RedRenderer::AllocBoneMatricesInCache(uiNumBones);
                if (pPose)
                {
                    if (_bHardSkin)
                    {
                        pPose->GetHardSkinMatrices(pBoneMatrices, _apSegments[i]->m_puiBoneIndexMap,
                                                   uiNumBones);
                    }
                    else
                    {
                        pPose->GetSkinMatrices(pBoneMatrices, _apSegments[i]->m_puiBoneIndexMap,
                                               uiNumBones);
                    }
                }
                else
                {
                    _pSkeleton->GetSkinMatrices(pBoneMatrices, _apSegments[i]->m_puiBoneIndexMap,
                                                uiNumBones);
                }
                const RedColor* pColor =
                    (_apSegments[i]->IsTransparent() || color.a < 0xff) ? &colorCopy : &color;
                _apSegments[i]->Render(pWorld, pBoneMatrices, uiNumBones, uiFlags, *pColor, pState);
            }
            else if (pPose)
            {
                unsigned int uiBone = pSegment->m_uiBoneIndex;
                if (R0UbOn() && uiBone >= 128)
                {

                    R0UbNote(2, uiBone, _pSkeleton ? _pSkeleton->m_uiNumBones : 0u);
                    PblMatrix mUb = pPose->_GetBoneMatrix(uiBone) * *pMatrix;
                    const RedColor* pUbColor =
                        (_apSegments[i]->IsTransparent() || color.a < 0xff) ? &colorCopy : &color;
                    _apSegments[i]->Render(RedRenderer::AllocMatrixInCache(mUb), 0, 0,
                                           uiFlags & ~0x1000000, *pUbColor, pState);
                    continue;
                }
                R0RigidSegCheck(uiBone, _pSkeleton ? _pSkeleton->m_uiNumBones : 0u, apBoneMatrices[uiBone < 128 ? uiBone : 0], (const void*)this, i);
                if (!apBoneMatrices[uiBone])
                {
                    PblMatrix mBone = pPose->_GetBoneMatrix(uiBone) * *pMatrix;
                    apBoneMatrices[uiBone] = RedRenderer::AllocMatrixInCache(mBone);
                }
                const RedColor* pColor =
                    (_apSegments[i]->IsTransparent() || color.a < 0xff) ? &colorCopy : &color;
                _apSegments[i]->Render(apBoneMatrices[uiBone], 0, 0, uiFlags & ~0x1000000, *pColor,
                                       pState);
            }
            else
            {
                const RedColor* pColor =
                    (_apSegments[i]->IsTransparent() || color.a < 0xff) ? &colorCopy : &color;
                if ((_uiFlags & 1) && !g_r0UnbakedOld && !(uiFlags & 0x84000010))
                {
                    const RedLightingState* pFull = RedRenderer::m_pLightingState;
                    if (const RedLightingState* pLights = R0UnbakedLights(_apSegments[i], *pMatrix, pFull))
                    {
                        RedRenderer::m_pLightingState = const_cast<RedLightingState*>(pLights);
                        _apSegments[i]->Render(pWorld, 0, 0, uiFlags, *pColor, pState);
                        RedRenderer::m_pLightingState = const_cast<RedLightingState*>(pFull);
                        continue;
                    }
                }
                if (segLights.on)
                {
                    const RedLightingState* pLights = segLights.For(_apSegments[i]->mBox);
                    if (pLights != segLights.full)
                    {
                        RedRenderer::m_pLightingState = const_cast<RedLightingState*>(pLights);
                        if (g_r0PartAb) g_r0TwinMark[pLights - RedRenderer::m_aLightingStatePool] = 1;
                        _apSegments[i]->Render(pWorld, 0, 0, uiFlags, *pColor, pState);
                        if (g_r0PartAb)
                        {
                            RedLightingState* pTwin = RedRenderer::AllocLightingStateInCache();
                            *pTwin = *segLights.full; g_r0TwinMark[pTwin - RedRenderer::m_aLightingStatePool] = 2;
                            RedRenderer::m_pLightingState = pTwin;
                            _apSegments[i]->Render(pWorld, 0, 0, uiFlags, *pColor, pState);
                        }
                        if (g_r0FadeLight > 0.0f) R0FadeLightDraw(_apSegments[i], pWorld, uiFlags, *pColor, pState);
                        RedRenderer::m_pLightingState = const_cast<RedLightingState*>(segLights.full);
                        continue;
                    }
                }
                _apSegments[i]->Render(pWorld, 0, 0, uiFlags, *pColor, pState);
                if (g_r0FadeLight > 0.0f) R0FadeLightDraw(_apSegments[i], pWorld, uiFlags, *pColor, pState);
            }
        }
    }

    if (_pStencilShadow && (uiFlags & 0x10000) && !(uiFlags & 0x220000))
    {
        float fShadowRadius = fRadius + 0.5f;
        bool bZFail;
        if (fShadowRadius > fDistance)
        {
            bZFail = true;
        }
        else
        {
            const PblVector3& vLightDir = RedLight::m_sGlobalDirectionals[0]->m_vDirection;
            float fDot = -(camMatrix.m[2][1] * vLightDir.y + camMatrix.m[2][0] * vLightDir.x +
                           camMatrix.m[2][2] * vLightDir.z);
            bZFail = fShadowRadius - RedRenderer::GetStencilShadowLength() * fDot > fDistance;
        }
        RedRenderer::SetStencilShadowZFail(bZFail);
        _pStencilShadow->Render(pWorld, pPose ? apBoneMatrices : 0, pPose,
                                fRadius + sfShadowDistance > fDistance);
    }
}

void RedModel::Init()
{
}

RedModel* RedModel::Read(PblFileChunk& chunk)
{
    RedModel* pModel = new RedModel;
    pModel->_Read(chunk);
    if (!_HashTable.Find(pModel->_uiNameHash))
    {
        _HashTable.Store(pModel->_uiNameHash, pModel);
        return pModel;
    }
    if (sLoadNestedLevels)
    {
        PblTraceP("FIXME: Duplicate RedModel name exists in another level file: %08x\n",
                  pModel->_uiNameHash);
    }
    return _HashTable.Find(pModel->_uiNameHash);
}

void RedModel::SetupPose(RedPose& pose) const
{
    if (_pSkeleton)
    {
        _pSkeleton->SetupPose(pose);
    }
}

void RedModel::_Read(PblFileChunk& chunk)
{
    char acNodeName[256];
    char acName[256];
    int iSegment = 0;

    _uiFlags = 0;
    _iNumSegments = 0;
    _pSkeleton = RedSkeleton::s_pCurrentSkeleton;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('X', 'F', 'R', 'M'):
        {
            PblVector3 vRight, vUp, vFront, vOrigin;
            vRight.x = child._pFile->ReadFloat();
            vRight.y = child._pFile->ReadFloat();
            vRight.z = child._pFile->ReadFloat();
            vUp.x = child._pFile->ReadFloat();
            vUp.y = child._pFile->ReadFloat();
            vUp.z = child._pFile->ReadFloat();
            vFront.x = child._pFile->ReadFloat();
            vFront.y = child._pFile->ReadFloat();
            vFront.z = child._pFile->ReadFloat();
            vOrigin.x = child._pFile->ReadFloat();
            vOrigin.y = child._pFile->ReadFloat();
            vOrigin.z = child._pFile->ReadFloat();

            _Matrix = PblMatrix(vRight, vUp, vFront, vOrigin);
            _bHasTransform = true;
            break;
        }
        case CHUNK_ID('N', 'A', 'M', 'E'):
            child.ReadString(acName, 256);
            _uiNameHash = PblHash(acName);
            if (_HashTable.Find(_uiNameHash))
            {
                return;
            }
            break;
        case CHUNK_ID('N', 'O', 'D', 'E'):
            child.ReadString(acNodeName, 256);
            if (acNodeName[0] == 'h' && acNodeName[1] == 'p' && acNodeName[2] == '_')
            {
                char* pc = acNodeName;
                while (pc[1])
                {
                    ++pc;
                }
                while (*pc == '_' || (*pc >= '0' && *pc <= '9'))
                {
                    *pc-- = 0;
                }
            }
            PblTEMPHash(acNodeName);
            break;
        case CHUNK_ID('I', 'N', 'F', 'O'):
        {
            int iSkin = child._pFile->Read32();
            if (iSkin == 2)
            {
                _bHardSkin = RedRenderer::pcGetRenderCaps().skinning == SKINNING_SOFTWARE;
            }
            else
            {
                _bHardSkin = iSkin == 1;
            }
            _bNoProjTexture = child._pFile->Read32() != 0;
            _iNumSegments = child._pFile->Read32();
            _apSegments = _iNumSegments ? new RedSegment*[(unsigned int)_iNumSegments] : 0;
            if (_iNumSegments > 2)
            {
                PblTraceP("Model with %d segments [%s]\n", _iNumSegments, acName);
            }
            child._pFile->Read32();
            float fMinX = child._pFile->ReadFloat();
            float fMinY = child._pFile->ReadFloat();
            float fMinZ = child._pFile->ReadFloat();
            float fMaxX = child._pFile->ReadFloat();
            float fMaxY = child._pFile->ReadFloat();
            float fMaxZ = child._pFile->ReadFloat();
            float fTotalMinX = child._pFile->ReadFloat();
            float fTotalMinY = child._pFile->ReadFloat();
            float fTotalMinZ = child._pFile->ReadFloat();
            float fTotalMaxX = child._pFile->ReadFloat();
            float fTotalMaxY = child._pFile->ReadFloat();
            float fTotalMaxZ = child._pFile->ReadFloat();
            _iNumBones = child._pFile->Read32();
            _uiNumStripVtx = child._pFile->Read32();
            _BoundingBox = PblBox(fMinX, fMinY, fMinZ, fMaxX, fMaxY, fMaxZ);
            _TotalBoundingBox = PblBox(fTotalMinX, fTotalMinY, fTotalMinZ,
                                       fTotalMaxX, fTotalMaxY, fTotalMaxZ);
            float dx = _TotalBoundingBox._vMax.x - _TotalBoundingBox._vMin.x;
            float dy = _TotalBoundingBox._vMax.y - _TotalBoundingBox._vMin.y;
            float dz = _TotalBoundingBox._vMax.z - _TotalBoundingBox._vMin.z;
            PblSphere sphere;
            sphere.x = (_TotalBoundingBox._vMax.x + _TotalBoundingBox._vMin.x) * 0.5f;
            sphere.y = (_TotalBoundingBox._vMax.y + _TotalBoundingBox._vMin.y) * 0.5f;
            sphere.z = (_TotalBoundingBox._vMax.z + _TotalBoundingBox._vMin.z) * 0.5f;
            sphere.w = (float)sqrt((double)(dx * dx + dy * dy + dz * dz)) * 0.5f;
            _BoundingSphere = sphere;
            break;
        }
        case CHUNK_ID('S', 'P', 'H', 'R'):
        {
            float x = child._pFile->ReadFloat();
            float y = child._pFile->ReadFloat();
            float z = child._pFile->ReadFloat();
            float r = child._pFile->ReadFloat();
            _BoundingSphere.x = x;
            _BoundingSphere.y = y;
            _BoundingSphere.z = z;
            _BoundingSphere.w = r;
            break;
        }
        case CHUNK_ID('s', 'e', 'g', 'm'):
            if (R0UbOn() && iSegment >= _iNumSegments)
            {

                R0UbNote(4, (unsigned)iSegment, (unsigned)_iNumSegments);
                RedSegment* pUbExtra = RedSegment::Read(child, this);
                delete pUbExtra;
                break;
            }
            _apSegments[iSegment] = RedSegment::Read(child, this);
            if (_apSegments[iSegment]->IsVertexLit())
            {
                _uiFlags |= 1;
            }
            else if (_apSegments[iSegment]->IsLit())
            {
                _uiFlags |= 2;
            }
            ++iSegment;
            break;
        case CHUNK_ID('s', 'h', 'd', 'w'):
            if (!_pStencilShadow)
            {
                _pStencilShadow = new RedStencilShadow;
                _pStencilShadow->m_pModel = this;
            }
            _pStencilShadow->Read(child);
            break;
        }
    }

    int iNumTransparent = 0;
    int i = 0;
    while (i < _iNumSegments - iNumTransparent)
    {
        if (_apSegments[i]->IsTransparent())
        {
            int iLast = _iNumSegments - iNumTransparent++ - 1;
            RedSegment* pSegment = _apSegments[i];
            _apSegments[i] = _apSegments[iLast];
            _apSegments[iLast] = pSegment;
        }
        else
        {
            ++i;
        }
    }
}
