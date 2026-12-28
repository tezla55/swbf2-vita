#include "pcZPrepassShader.h"

#include "PebbleFL/Common/PblChunk.h"

#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include <string.h>

#include "RedEngineFL/Memory/engineAlloc.h"

#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "PebbleFL/Common/PblMatrix.h"

void __cdecl PblTraceP(const char* Format, ...);

class PblMatrix;
extern PblMatrix gMatrixIdentity;

unsigned int pcZPrepassShader::s_uiID;
pcRedShader::GetStateFuncT pcZPrepassShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcZPrepassShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcZPrepassShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcZPrepassShader::RenderFuncArray[MAX_PIPELINES];

pcZPrepassShader::pcZPrepassShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcZPrepassShader::pcZPrepassShader(unsigned int uiFlags,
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

void pcZPrepassShader::Begin_Fixed(unsigned int uiState, unsigned int) const
{
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    if (uiState == 1)
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
        RedRenderer::pcSetRenderState(D3DRS_ALPHAREF, 0x7f);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    }
    else
    {
        RedRenderer::pcSetTexture(0, 0);
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    }
}

void pcZPrepassShader::Begin_Prog1(unsigned int uiState, unsigned int) const
{
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    if (uiState == 1)
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
        RedRenderer::pcSetRenderState(D3DRS_ALPHAREF, 0x7f);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    }
    else
    {
        RedRenderer::pcSetTexture(0, 0);
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    }
}

void pcZPrepassShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

void pcZPrepassShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcZPrepassShader::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcZPrepassShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcZPrepassShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_OPAQUE;
}

unsigned int pcZPrepassShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

pcRedShaderDef* pcZPrepassShader::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcZPrepassShader::GetState_Fixed(const RenderItem*) const
{
    return m_material.diffuseMapHash != 0;
}

unsigned int pcZPrepassShader::GetState_Prog1(const RenderItem*) const
{
    return m_material.diffuseMapHash != 0;
}

void pcZPrepassShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[2] =
    {
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0x28, 2, aFFStates);
}

void pcZPrepassShader::Render_Fixed(const RenderItem* pItem, unsigned int) const
{
    const unsigned int uiRVF = pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF;
    RedRenderer::pcSetCullMode((pcRedCullT)(~(m_material.materialFlags >> 15) & 2));
    if (pItem->uiShaderState == 1)
    {
        if (uiRVF & 0x80)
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
        RedTexture* pTexture = RedTexture::Find(m_material.diffuseMapHash);
        const RedTextureTransform& transform = m_material.diffuseTexTransform;
        PblMatrix mTransform = gMatrixIdentity;
        mTransform.SetXAxis(transform(0, 0), transform(0, 1), 0.0f, 0.0f);
        mTransform.SetYAxis(transform(1, 0), transform(1, 1), 0.0f, 0.0f);
        mTransform.SetZAxis(transform(3, 0), transform(3, 1), 1.0f, 0.0f);
        RedRenderer::pcSetTexture(0, pTexture);
        RedRenderer::pcFFSetTextureTransform(0, mTransform);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, FALSE);
    }
    RedRenderer::pcLoadFormat(m_pVertexInputFormat);
    pItem->pPrim->Draw();
}

void pcZPrepassShader::Render_Prog1(const RenderItem* pItem, unsigned int) const
{
    pItem->pRootShader->RenderZPrepass(pItem);
}

pcRedShader* pcZPrepassShader::_Create(unsigned int uiFlags,
                                       const unsigned int* pParams,
                                       unsigned int uiNumParams,
                                       unsigned int uiMaterialFlags,
                                       const RedColor& color0,
                                       const RedColor& color1,
                                       float fSpecularPower) const
{
    return new pcZPrepassShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                color0, color1, fSpecularPower);
}

void pcZPrepassShader::_Init(unsigned int uiFlags,
                             const unsigned int* pParams,
                             unsigned int uiNumParams,
                             unsigned int uiMaterialFlags,
                             const RedColor& color0,
                             const RedColor& color1,
                             float fSpecularPower)
{
    memset(&m_material, 0, sizeof(m_material));

    m_material.diffuseColor = RedColorValue(color0);
    m_material.specularColor = RedColorValue(color1);

    m_material.materialFlags = uiMaterialFlags;
    m_material.diffuseTexTransform.m_bTransform = 0;
    m_material.detailTexTransform.m_bTransform = 0;
    m_material.animationData = 0;
    m_material.specularPower = fSpecularPower;

    unsigned int uiState = 2;
    if (uiFlags & 0x1c)
    {
        uiState = (uiFlags & 0x1c) | 2;
    }

    if (uiNumParams > 0 && pParams[0] != 0 && (uiMaterialFlags & 2))
    {
        uiState |= 0x200;
        m_material.diffuseMapHash = pParams[0];

        if (!(uiMaterialFlags & 0x200) && (uiFlags & 0x80))
        {
            uiState |= 0x80;
        }
    }

    m_pVertexInputFormat = pcRedVertexFormat::Create(uiFlags, uiState);
    pcRedShader::m_material = &m_material;
}

void pcZPrepassShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcZPrepassShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcZPrepassShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcZPrepassShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcZPrepassShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcZPrepassShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcZPrepassShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcZPrepassShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcZPrepassShader::Render_Prog1);
}

void pcZPrepassShader::_Read(PblFileChunk& chunk) const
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

unsigned int pcZPrepassShader::s_uiRenderTypeHash = PblHash("zprepass");

pcZPrepassShader pcZPrepassShader::s_Factory;

pcRedShaderDef pcZPrepassShader::s_shaderDef("zprepass_shader.xml");

unsigned int g_pcZPrepassShader;
