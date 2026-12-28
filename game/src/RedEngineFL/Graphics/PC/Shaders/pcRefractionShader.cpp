#include <d3dx9math.h>
#include "pcRefractionShader.h"

#include "PebbleFL/Common/PblChunk.h"
#include <string.h>
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/RedShadingState.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblVector.h"
#include <math.h>

void __cdecl PblTraceP(const char* Format, ...);

static D3DMATERIAL9 s_d3dMat;

bool s_bumpEnable;

bool s_projectedBump;

static unsigned int PIPELINE1_STATE_MAP[16];

static unsigned int PIPELINE1_INV_STATE_MAP[16];

PblMatrix s_bumpMat;

PblMatrix s_refractionTexMat;

static PblMatrix _IdentityMatrix(
    PblVector4{ 1.0f, 0.0f, 0.0f, 0.0f },
    PblVector4{ 0.0f, 1.0f, 0.0f, 0.0f },
    PblVector4{ 0.0f, 0.0f, 1.0f, 0.0f },
    PblVector4{ 0.0f, 0.0f, 0.0f, 1.0f });

static inline unsigned long FloatBits_(float f)
{
    return *(const unsigned long*)&f;
}

unsigned int pcRefractionShader::s_uiID;
pcRedShader::GetStateFuncT pcRefractionShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcRefractionShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcRefractionShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcRefractionShader::RenderFuncArray[MAX_PIPELINES];

pcRefractionShader::pcRefractionShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcRefractionShader::pcRefractionShader(unsigned int uiFlags,
                                       const unsigned int* pParams,
                                       unsigned int uiNumParams,
                                       unsigned int uiMaterialFlags,
                                       const RedColor& color0,
                                       const RedColor& color1,
                                       float fSpecularPower)
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
    _Init(uiFlags, pParams, uiNumParams, uiMaterialFlags,
          color0, color1, fSpecularPower);
}

void pcRefractionShader::Begin_Fixed(unsigned int uiState, unsigned int uiPass) const
{
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);

    switch (uiState)
    {
    case 0:
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        break;

    case 1:
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        if (uiPass == 0)
        {
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS,
                                                D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_BUMPENVMAP);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
        else
        {
            RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
        break;

    case 2:
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
        RedRenderer::pcFFSetTextureTransform(1, RedRenderer::pcGetNearSceneFadeTextureTransform());
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        break;

    case 3:
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS,
                                            D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_BUMPENVMAP);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        break;
    }

    if (s_bumpEnable)
    {
        const PblVector3 vZ = RedRenderer::GetCamera()->GetMatrix().GetZAxis();

        PblMatrix mTmp;
        PblMatrix mScale = gMatrixIdentity;
        PblMatrix mRot = gMatrixIdentity;
        const float fAngle = atan2f(vZ.z, vZ.x) - PblMath::fHalfPi;

        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mRot), reinterpret_cast<const D3DXMATRIX*>(&mRot), D3DXMatrixRotationZ(reinterpret_cast<D3DXMATRIX*>(&mTmp), fAngle));
        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mScale), reinterpret_cast<const D3DXMATRIX*>(&mScale),
                           D3DXMatrixScaling(reinterpret_cast<D3DXMATRIX*>(&mTmp), m_distortionScale, m_distortionScale,
                                             m_distortionScale));
        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mTmp), reinterpret_cast<const D3DXMATRIX*>(&mScale), reinterpret_cast<const D3DXMATRIX*>(&mRot));
        s_bumpMat = mTmp;

        const D3DXMATRIXA16 mBias(0.5f, 0.0f, 0.0f, 0.0f,
                                  0.0f, -0.5f, 0.0f, 0.0f,
                                  0.0f, 0.0f, 0.0f, 0.0f,
                                  0.5f, 0.5f, 1.0f, 1.0f);
        PblMatrix mProj;
        RedRenderer::pcGetDevice()->GetTransform(D3DTS_PROJECTION, (D3DMATRIX*)&mProj);
        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mTmp), reinterpret_cast<const D3DXMATRIX*>(&mProj), &mBias);
        s_refractionTexMat = mTmp;
    }
}

void pcRefractionShader::Begin_Prog1(unsigned int uiState, unsigned int) const
{
    const unsigned int uiFlags = PIPELINE1_INV_STATE_MAP[uiState];

    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);

    RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

    if (uiFlags & 8)
    {
        const PblVector3 vZ = RedRenderer::GetCamera()->GetMatrix().GetZAxis();

        PblMatrix mTmp;
        PblMatrix mRot = gMatrixIdentity;
        PblMatrix mScale = gMatrixIdentity;
        const float fAngle = (float)atan2((double)vZ.z, (double)vZ.x) - PblMath::fHalfPi;

        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mRot), reinterpret_cast<const D3DXMATRIX*>(&mRot), D3DXMatrixRotationZ(reinterpret_cast<D3DXMATRIX*>(&mTmp), fAngle));
        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mScale), reinterpret_cast<const D3DXMATRIX*>(&mScale),
                           D3DXMatrixScaling(reinterpret_cast<D3DXMATRIX*>(&mTmp), m_distortionScale, m_distortionScale,
                                             m_distortionScale));
        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mTmp), reinterpret_cast<const D3DXMATRIX*>(&mScale), reinterpret_cast<const D3DXMATRIX*>(&mRot));
        s_bumpMat = mTmp;

        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_BUMPENVMAT00, FloatBits_(s_bumpMat.m[0][0]));
        RedRenderer::pcSetTextureStageState(1, D3DTSS_BUMPENVMAT10, FloatBits_(s_bumpMat.m[1][0]));
        RedRenderer::pcSetTextureStageState(1, D3DTSS_BUMPENVMAT01, FloatBits_(s_bumpMat.m[0][1]));
        RedRenderer::pcSetTextureStageState(1, D3DTSS_BUMPENVMAT11, FloatBits_(s_bumpMat.m[1][1]));
    }

    if (uiFlags & 2)
    {

        static PblMatrix rescaleMat(
            PblVector4{ 0.5f, 0.0f, 0.0f, 0.0f },
            PblVector4{ 0.0f, 0.5f, 0.0f, 0.0f },
            PblVector4{ 0.0f, 0.0f, 0.5f, 0.0f },
            PblVector4{ 0.5f, 0.5f, 0.5f, 1.0f });

        const RedCamera* pCamera = RedRenderer::GetCamera();
        PblMatrix mViewProj = pCamera->GetMatrixInverse() * RedRenderer::GetProjectionMatrix();
        PblMatrix mTex = mViewProj * rescaleMat;
        s_refractionTexMat = mTex;
    }
}

void pcRefractionShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

RedShadingState* pcRefractionShader::CreateShadingState() const
{
    RedShadingState* pState = new RedShadingState(GetRenderTypeHash());
    pState->AddColorParam(0xbc6f8a5e  ) = m_colorRefraction;
    pState->AddIntParam(0x7802a19a  ) = m_material.materialFlags & 0x44;
    pState->AddIntParam(0x891891e9  ) = m_material.diffuseMapHash;
    RedTextureTransform& transform = pState->AddTextureTransformParam(0x3f0d728a);
    transform.m_bTransform = m_material.diffuseTexTransform.m_bTransform;
    if (transform.m_bTransform)
    {
        memcpy(transform.m_Transform, m_material.diffuseTexTransform.m_Transform,
               sizeof(transform.m_Transform));
    }
    return pState;
}

void pcRefractionShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcRefractionShader::End_Prog1(unsigned int, unsigned int) const
{
    RedRenderer::pcSetTexture(0, 0);
    RedRenderer::pcSetTexture(1, 0);
    RedRenderer::pcSetTexture(2, 0);
}

unsigned int pcRefractionShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcRefractionShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_TRANSPARENT;
}

unsigned int pcRefractionShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

unsigned short pcRefractionShader::GetShaderChain(pcRedShader** const ppOut,
                                                  unsigned short,
                                                  const RenderItem* pItem)
{
    bool bRefract = (m_material.materialFlags & 0x44) != 0;
    if (pItem->pShadingState)
    {
        bRefract = pItem->pShadingState->GetIntParam(0x7802a19a  ) != 0;
    }

    if (bRefract && !(pItem->flags & 0x10220000))
    {
        *ppOut = this;
        return 1;
    }
    *ppOut = RedRenderer::pcGetSystemShader(SYSTEM_SHADER_NORMAL);
    return 1;
}

pcRedShaderDef* pcRefractionShader::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcRefractionShader::GetState_Fixed(const RenderItem*) const
{
    if (s_bumpEnable && RedRenderer::pcGetRenderOptions().distortion)
    {
        if (!m_material.diffuseMapHash)
        {
            return 3;
        }
        return RedRenderer::pcIsNearScene() ? 1 : 0;
    }
    return RedRenderer::pcIsNearScene() ? 2 : 0;
}

unsigned int pcRefractionShader::GetState_Prog1(const RenderItem*) const
{
    if (!RedRenderer::pcIsNearScene())
    {
        return 0;
    }
    if (!RedRenderer::pcGetRenderOptions().distortion)
    {
        return 1;
    }

    unsigned int uiState = (s_projectedBump && s_bumpEnable && m_material.bumpMapHash) ? 11 : 3;
    if (m_material.diffuseMapHash)
    {
        uiState |= 4;
    }
    return PIPELINE1_STATE_MAP[uiState];
}

unsigned int pcRefractionShader::GetZPrepassState() const
{
    return ((unsigned char)m_material.materialFlags >> 1) & 1;
}

void pcRefractionShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[4] =
    {
        { 1, { 0x42, 0x00, 0x00, 0x00 } },
        { 2, { 0x21, 0x42, 0x00, 0x00 } },
        { 1, { 0x42, 0x00, 0x00, 0x00 } },
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0x18, 4, aFFStates);
}

bool pcRefractionShader::IsTransparent() const
{
    return true;
}

void pcRefractionShader::RenderZPrepass(const RenderItem* pItem) const
{
    const RedMaterial* pMaterial = pItem->pRootShader->m_material;
    const unsigned int uiMatFlags = pMaterial->materialFlags;
    RedRenderer::pcSetCullMode((uiMatFlags & 0x10000) ? PCREDCULL_NONE : PCREDCULL_BACK);

    const unsigned int uiAlphaTest = (uiMatFlags >> 1) & 1;
    switch (uiAlphaTest)
    {
    case 1:
    {
        RedColor color = pItem->tweakColor * pMaterial->diffuseColor;

        RedRenderer::pcSetCullMode((pMaterial->materialFlags & 0x10000) ? PCREDCULL_NONE : PCREDCULL_BACK);

        unsigned int uiDiffuseMap;
        const RedTextureTransform* pTransform = 0;
        if (pItem->pShadingState)
        {
            uiDiffuseMap = pItem->pShadingState->GetIntParam(0x891891e9  );
            pTransform = &pItem->pShadingState->GetTextureTransformParam(0x3f0d728a);
            if (!pTransform->m_bTransform)
            {
                pTransform = 0;
            }
        }
        else
        {
            uiDiffuseMap = pMaterial->diffuseMapHash;
        }

        RedRenderer::pcSetTexture(0, uiDiffuseMap ? RedTexture::Find(uiDiffuseMap) : 0);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        RedRenderer::pcSetRenderState(D3DRS_ALPHAREF, color.a >> 1);

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(39, 3);
        pRegs[39].SetColor(RedColorValue(color));
        if (pTransform)
        {
            pRegs[40].SetFloats((*pTransform)(0, 0), (*pTransform)(1, 0), 0.0f, (*pTransform)(2, 0));
            pRegs[41].SetFloats((*pTransform)(0, 1), (*pTransform)(1, 1), 0.0f, (*pTransform)(2, 1));
        }
        else
        {
            pRegs[40].SetFloats(1.0f, 0.0f, 0.0f, 0.0f);
            pRegs[41].SetFloats(0.0f, 1.0f, 0.0f, 0.0f);
        }
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
    }
    break;
    }

    RedRenderer::pcLoadFormat(m_pZPrepassVertexInputFormat);
    pItem->pPrim->Draw();
}

static void FFSetTextureTransform_(unsigned int uiStage, const RedTextureTransform& transform)
{
    const PblMatrix mTransform(PblVector4{ transform(0, 0), transform(0, 1), 0.0f, 0.0f },
                               PblVector4{ transform(1, 0), transform(1, 1), 0.0f, 0.0f },
                               PblVector4{ transform(2, 0), transform(2, 1), 0.0f, 0.0f },
                               PblVector4{ 0.0f, 0.0f, 0.0f, 1.0f });
    RedRenderer::pcFFSetTextureTransform(uiStage, mTransform);
}

void pcRefractionShader::Render_Fixed(const RenderItem* pItem, unsigned int uiPass) const
{
    RedColor color = pItem->tweakColor * m_material.diffuseColor;

    s_d3dMat.Diffuse = RedColorValue(color);
    s_d3dMat.Ambient = s_d3dMat.Diffuse;
    RedRenderer::pcGetDevice()->SetMaterial(&s_d3dMat);

    const unsigned int uiRVF = pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF;
    if (uiRVF & 0x100)
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_COLOR1);
        RedRenderer::pcSetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL);
        RedRenderer::pcSetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);
    }
    else if (uiRVF & 0x80)
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);
        RedRenderer::pcSetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
        RedRenderer::pcSetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, FALSE);
    }

    RedRenderer::pcSetCullMode((m_material.materialFlags & 0x10000) ? PCREDCULL_NONE : PCREDCULL_BACK);

    const RedTextureTransform& diffuse = m_material.diffuseTexTransform;
    const D3DXMATRIXA16 mDiffuseTransform(diffuse(0, 0), diffuse(0, 1), 0.0f, 0.0f,
                                          diffuse(1, 0), diffuse(1, 1), 0.0f, 0.0f,
                                          diffuse(2, 0), diffuse(2, 1), 0.0f, 0.0f,
                                          0.0f, 0.0f, 0.0f, 1.0f);
    const RedTextureTransform& bump = m_bumpMapTransform;
    const D3DXMATRIXA16 mBumpTransform(bump(0, 0), bump(0, 1), 0.0f, 0.0f,
                                       bump(1, 0), bump(1, 1), 0.0f, 0.0f,
                                       bump(2, 0), bump(2, 1), 0.0f, 0.0f,
                                       0.0f, 0.0f, 0.0f, 1.0f);

    switch (pItem->uiShaderState)
    {
    case 0:
    case 2:
        RedRenderer::pcSetTexture(0, RedTexture::Find(m_material.diffuseMapHash));
        RedRenderer::pcFFSetTextureTransform(0, reinterpret_cast<const PblMatrix&>(mDiffuseTransform));
        break;

    case 1:
        if (uiPass != 0)
        {
            RedRenderer::pcSetTexture(0, RedTexture::Find(m_material.diffuseMapHash));
            RedRenderer::pcFFSetTextureTransform(0, reinterpret_cast<const PblMatrix&>(mDiffuseTransform));
            break;
        }

    case 3:
        RedRenderer::pcSetTexture(0, RedTexture::Find(m_material.bumpMapHash));
        RedRenderer::pcFFSetTextureTransform(0, reinterpret_cast<const PblMatrix&>(mBumpTransform));
        RedRenderer::pcSetTexture(1, m_refractionMap ? m_refractionMap
                                                     : RedRenderer::pcGetBuffer(PC_BUFFER_REFRACTION));
        RedRenderer::pcFFSetTextureTransform(1, s_refractionTexMat);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_BUMPENVMAT00, FloatBits_(s_bumpMat.m[0][0]));
        RedRenderer::pcSetTextureStageState(0, D3DTSS_BUMPENVMAT10, FloatBits_(s_bumpMat.m[1][0]));
        RedRenderer::pcSetTextureStageState(0, D3DTSS_BUMPENVMAT01, FloatBits_(s_bumpMat.m[0][1]));
        RedRenderer::pcSetTextureStageState(0, D3DTSS_BUMPENVMAT11, FloatBits_(s_bumpMat.m[1][1]));
        break;
    }

    RedRenderer::pcLoadFormat(m_pVertexInputFormat);
    pItem->pPrim->Draw();
}

void pcRefractionShader::Render_Prog1(const RenderItem* pItem, unsigned int) const
{
    const unsigned int uiFlags = PIPELINE1_INV_STATE_MAP[pItem->uiShaderState];

    RedColor color = m_material.diffuseColor;
    color = pItem->tweakColor * color;

    RedColor refraction = m_colorRefraction;
    if (pItem->pShadingState)
    {
        refraction = pItem->pShadingState->GetColorParam(0xbc6f8a5e  );
    }
    const float fAlpha = refraction.a * (1.0f / 255.0f);

    RedRenderer::pcSetCullMode((m_material.materialFlags & 0x10000) ? PCREDCULL_NONE
                                                                     : PCREDCULL_BACK);

    if (!(uiFlags & 2))
    {
        const unsigned char ucAlpha = (unsigned char)(int)(color.a * fAlpha);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, ucAlpha < 0xff);

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(39, 3);
        pRegs[39].SetColor(RedColorValue(RedColor(color, ucAlpha)));
        const RedTextureTransform& diffuse = m_material.diffuseTexTransform;
        pRegs[40].SetFloats(diffuse(0, 0), diffuse(1, 0), 0.0f, diffuse(2, 0));
        pRegs[41].SetFloats(diffuse(0, 1), diffuse(1, 1), 0.0f, diffuse(2, 1));
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        RedRenderer::pcSetTexture(0, RedTexture::Find(m_material.diffuseMapHash));
    }
    else
    {
        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(39, 10);
        pRegs[39].SetColor(RedColorValue(color));
        pRegs[40].SetFloats(1.0f, 0.0f, m_distortionScale * 8.0f, 0.0f);

        PblMatrix mTex = *pItem->pmObjWorld * s_refractionTexMat;
        pRegs[41].SetMatrix4x4(mTex);

        const RedTextureTransform& diffuse = m_material.diffuseTexTransform;
        pRegs[45].SetFloats(diffuse(0, 0), diffuse(1, 0), 0.0f, diffuse(2, 0));
        pRegs[46].SetFloats(diffuse(0, 1), diffuse(1, 1), 0.0f, diffuse(2, 1));
        const RedTextureTransform& bump = m_bumpMapTransform;
        pRegs[47].SetFloats(bump(0, 0), bump(1, 0), 0.0f, bump(2, 0));
        pRegs[48].SetFloats(bump(0, 1), bump(1, 1), 0.0f, bump(2, 1));
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        if (color.a < 0xff)
        {
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        }
        else
        {
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        }

        if (uiFlags & 8)
        {
            RedRenderer::pcSetTexture(0, RedTexture::Find(m_material.bumpMapHash));
        }
        else
        {
            RedRenderer::pcSetTexture(0, 0);
        }

        if (m_refractionMap)
        {
            RedRenderer::pcSetTexture(1, m_refractionMap);
        }
        else
        {
            RedRenderer::pcSetTexture(1, RedRenderer::pcGetBuffer(PC_BUFFER_REFRACTION));
        }

        if (uiFlags & 4)
        {
            RedRenderer::pcSetTexture(2, RedTexture::Find(m_material.diffuseMapHash));
        }
        else
        {
            RedRenderer::pcSetTexture(2, 0);
        }

        RedColorValue psConst[2];
        psConst[0] = RedColorValue(1.0f, 1.0f, 1.0f, fAlpha);
        if (pItem->pLightingState->pProjectedLight)
        {
            RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSU, pItem->pLightingState->pProjectedLight->GetProjectionTextureWrapMode());
            RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSV, pItem->pLightingState->pProjectedLight->GetProjectionTextureWrapMode());
            RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSW, pItem->pLightingState->pProjectedLight->GetProjectionTextureWrapMode());
            RedRenderer::pcSetTexture(3, RedTexture::Find(pItem->pLightingState->pProjectedLight->m_uiProjTexHash));
            psConst[1] = pItem->pLightingState->pProjectedLight->m_color;
        }
        else
        {
            RedRenderer::pcSetTexture(3, 0);
            psConst[1] = RedColorValue::BLACK;
        }
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &psConst[0].r, 2);
    }

    RedRenderer::pcLoadFormat(m_pVertexInputFormat);
    pItem->pPrim->Draw();
}

#pragma warning(push)
#pragma warning(disable : 4716)

int pcRefractionShader::SetBumpMap(unsigned int uiHash, RedTextureTransform* pTransform)
{
    m_material.bumpMapHash = uiHash;
    m_bumpMapTransform.m_bTransform = pTransform->m_bTransform;
    if (m_bumpMapTransform.m_bTransform)
    {
        memcpy(m_bumpMapTransform.m_Transform, pTransform->m_Transform,
               sizeof(m_bumpMapTransform.m_Transform));
    }
}

int pcRefractionShader::SetDiffuseMap(unsigned int uiHash, RedTextureTransform* pTransform)
{
    m_material.diffuseMapHash = uiHash;
    m_material.detailTexTransform.m_bTransform = pTransform->m_bTransform;
    if (m_material.detailTexTransform.m_bTransform)
    {
        memcpy(m_material.detailTexTransform.m_Transform, pTransform->m_Transform,
               sizeof(m_material.detailTexTransform.m_Transform));
    }
}

int pcRefractionShader::SetDistortionScale(float fScale)
{
    m_distortionScale = fScale;
}

int pcRefractionShader::SetRefractionMap(RedTexture* pTexture)
{
    m_refractionMap = pTexture;
}

#pragma warning(pop)

bool pcRefractionShader::SortAsZWritingTransparent() const
{
    return false;
}

pcRedShader* pcRefractionShader::_Create(unsigned int uiFlags,
                                         const unsigned int* pParams,
                                         unsigned int uiNumParams,
                                         unsigned int uiMaterialFlags,
                                         const RedColor& color0,
                                         const RedColor& color1,
                                         float fSpecularPower) const
{
    return new pcRefractionShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                  color0, color1, fSpecularPower);
}

void pcRefractionShader::_Init(unsigned int uiFlags,
                               const unsigned int* pParams,
                               unsigned int uiNumParams,
                               unsigned int uiMaterialFlags,
                               const RedColor& color0,
                               const RedColor& color1,
                               float fSpecularPower)
{
    unsigned int uiState = 2;
    if (uiFlags & 0x20)
    {
        uiState = 0x22;
    }
    if (uiFlags & 0x1c)
    {
        uiState |= (uiFlags & 0x1c);
    }
    if (uiFlags & 0x200)
    {
        uiState |= 0x200;
    }

    memset(&m_material, 0, sizeof(m_material));

    const float kInv255 = 1.0f / 255.0f;
    RedColorValue diffuse;
    diffuse.r = color0.r * kInv255;
    diffuse.g = color0.g * kInv255;
    diffuse.b = color0.b * kInv255;
    diffuse.a = color0.a * kInv255;
    m_material.diffuseColor = diffuse;

    RedColorValue specular;
    specular.r = color1.r * kInv255;
    specular.g = color1.g * kInv255;
    specular.b = color1.b * kInv255;
    specular.a = color1.a * kInv255;
    m_material.specularColor = specular;

    m_material.materialFlags = uiMaterialFlags;
    m_material.specularPower = fSpecularPower;

    if (uiNumParams > 0)
    {
        m_material.diffuseMapHash = pParams[0];
    }
    if (uiNumParams > 1)
    {
        m_material.bumpMapHash = pParams[1];
    }
    if (uiNumParams > 2)
    {
        m_material.detailMapHash = pParams[2];
    }
    if (uiNumParams > 3)
    {
        m_material.envMapHash = pParams[3];
    }

    if (uiFlags & 0x100)
    {
        uiState |= 0x100;
    }
    else if (uiFlags & 0x80)
    {
        uiState |= 0x80;
    }

    if (uiFlags != 0)
    {
        m_pVertexInputFormat = pcRedVertexFormat::Create(uiFlags, uiState);
        if (m_material.materialFlags & 0x44)
        {
            m_pZPrepassVertexInputFormat = 0;
        }
        else if (m_material.materialFlags & 2)
        {
            m_pZPrepassVertexInputFormat = pcRedVertexFormat::Create(uiFlags, uiState & 0x39e);
        }
        else
        {
            m_pZPrepassVertexInputFormat = pcRedVertexFormat::Create(uiFlags, uiState & 0x1e);
        }
    }
    else
    {
        m_pVertexInputFormat = 0;
        m_pZPrepassVertexInputFormat = 0;
    }

    pcRedShader::m_material = &m_material;
    m_material.diffuseTexTransform.m_bTransform = 0;
    m_material.detailTexTransform.m_bTransform = 0;
    m_material.animationData = 0;
    m_colorRefraction = RedColor(0xff, 0xff, 0xff, 0);
    m_bumpMapTransform.m_bTransform = 0;
    m_refractionMap = 0;
    m_distortionScale = 0.015f;
}

void pcRefractionShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcRefractionShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcRefractionShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcRefractionShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcRefractionShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcRefractionShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcRefractionShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcRefractionShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcRefractionShader::Render_Prog1);
}

void pcRefractionShader::_Read(PblFileChunk& chunk) const
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != CHUNK_ID('N', 'A', 'M', 'E'))
        {
            continue;
        }

        char acName[256];
        child.ReadString(acName, 256);
        const unsigned int uiHash = PblHash(acName);
        PblTraceP("pcRedShaderDef [%s]\tHash 0x%08x\n", acName, uiHash);

        pcRedShaderDef* pDef = GetShaderDef();
        if (pDef)
        {
            pDef->Read(chunk);
        }
        else
        {
            PblTraceP("Error: pcRedShaderDef 0x%08x not found\n", uiHash);
        }
    }
}

void pcRefractionShader::_StaticInit() const
{
    memset(&s_d3dMat, 0, sizeof(s_d3dMat));

    memset(PIPELINE1_STATE_MAP, 0, sizeof(PIPELINE1_STATE_MAP));
    PIPELINE1_STATE_MAP[0] = 0;
    PIPELINE1_STATE_MAP[1] = 1;
    PIPELINE1_STATE_MAP[3] = 2;
    PIPELINE1_STATE_MAP[11] = 3;
    PIPELINE1_STATE_MAP[7] = 4;
    PIPELINE1_STATE_MAP[15] = 5;

    memset(PIPELINE1_INV_STATE_MAP, 0, sizeof(PIPELINE1_INV_STATE_MAP));
    PIPELINE1_INV_STATE_MAP[0] = 0;
    PIPELINE1_INV_STATE_MAP[1] = 1;
    PIPELINE1_INV_STATE_MAP[2] = 3;
    PIPELINE1_INV_STATE_MAP[3] = 11;
    PIPELINE1_INV_STATE_MAP[4] = 7;
    PIPELINE1_INV_STATE_MAP[5] = 15;

    s_projectedBump =
        (RedRenderer::pcGetDeviceCaps().TextureCaps & D3DPTEXTURECAPS_NOPROJECTEDBUMPENV) == 0;

    s_bumpEnable =
        RedRenderer::pcGetRenderCaps().pipeline != PIPELINE_FIXED ||
        ((RedRenderer::pcGetDeviceCaps().TextureOpCaps & D3DTEXOPCAPS_BUMPENVMAP) &&
         s_projectedBump);
}

unsigned int pcRefractionShader::s_uiRenderTypeHash = PblHash("Refraction");

pcRefractionShader pcRefractionShader::s_Factory;

pcRedShaderDef pcRefractionShader::s_shaderDef("refration_shader.xml");

static unsigned int kuiLinearRamp = PblHash("linear_ramp");

unsigned int g_pcRefractionShader;
