#include <string.h>
#include "pcShadowQuadShader.h"

#include "PebbleFL/Common/PblChunk.h"
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"

void __cdecl PblTraceP(const char* Format, ...);

class PblMatrix;
extern PblMatrix gMatrixIdentity;

unsigned int pcShadowQuadShader::s_uiStencilMask = 0xff;

unsigned int pcShadowQuadShader::s_uiID;
pcRedShader::GetStateFuncT pcShadowQuadShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcShadowQuadShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcShadowQuadShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcShadowQuadShader::RenderFuncArray[MAX_PIPELINES];

pcRedShaderDef pcShadowQuadShader::s_shaderDef("shadowquad_shader.xml");

pcShadowQuadShader::pcShadowQuadShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcShadowQuadShader::pcShadowQuadShader(unsigned int uiFlags,
                                       const unsigned int* pParams,
                                       unsigned int uiNumParams,
                                       unsigned int uiMaterialFlags,
                                       const RedColor& color0,
                                       const RedColor& color1,
                                       float fArg7)
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
    _Init(uiFlags, pParams, uiNumParams, uiMaterialFlags, color0, color1, fArg7);
}

void pcShadowQuadShader::Begin_Fixed(unsigned int, unsigned int) const
{
    RedRenderer::pcSetRenderState(D3DRS_STENCILENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_STENCILREF, 0);
    RedRenderer::pcSetRenderState(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
    RedRenderer::pcSetRenderState(D3DRS_STENCILMASK, pcShadowQuadShader::s_uiStencilMask);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                  D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                      D3DCOLORWRITEENABLE_BLUE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetTransform(D3DTS_VIEW,
                                gMatrixIdentity);
    RedRenderer::pcSetTransform(D3DTS_PROJECTION,
                                gMatrixIdentity);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

void pcShadowQuadShader::Begin_Prog1(unsigned int, unsigned int) const
{
    RedRenderer::pcSetRenderState(D3DRS_STENCILENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_STENCILREF, 0);
    RedRenderer::pcSetRenderState(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
    RedRenderer::pcSetRenderState(D3DRS_STENCILMASK, pcShadowQuadShader::s_uiStencilMask);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
}

void pcShadowQuadShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

RedShadingState* pcShadowQuadShader::CreateShadingState() const
{
    return 0;
}

void pcShadowQuadShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcShadowQuadShader::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcShadowQuadShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcShadowQuadShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_TRANSPARENT;
}

unsigned int pcShadowQuadShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

pcRedShaderDef* pcShadowQuadShader::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcShadowQuadShader::GetState_Fixed(const RenderItem*) const
{
    return 0;
}

unsigned int pcShadowQuadShader::GetState_Prog1(const RenderItem*) const
{
    return 0;
}

void pcShadowQuadShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[1] =
    {
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0, 1, aFFStates);
}

void pcShadowQuadShader::Render_Fixed(const RenderItem* pItem, unsigned int) const
{
    const RedColor& c = pItem->tweakColor;
    RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(c.a, c.r, c.g, c.b));
    RedRenderer::pcLoadFormat(m_pVertexInputFormat);
    pItem->pPrim->Draw();
}

void pcShadowQuadShader::Render_Prog1(const RenderItem* pItem, unsigned int) const
{
    const RedColor& c = pItem->tweakColor;
    PblVector4 vColor(c.r * (1.0f / 255.0f), c.g * (1.0f / 255.0f), c.b * (1.0f / 255.0f),
                      c.a * (1.0f / 255.0f));
    RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &vColor.x, 1);
    RedRenderer::pcLoadFormat(m_pVertexInputFormat);
    pItem->pPrim->Draw();
}

pcRedShader* pcShadowQuadShader::_Create(unsigned int uiFlags,
                                         const unsigned int* pParams,
                                         unsigned int uiNumParams,
                                         unsigned int uiMaterialFlags,
                                         const RedColor& color0,
                                         const RedColor& color1,
                                         float fArg7) const
{
    return new pcShadowQuadShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                  color0, color1, fArg7);
}

void pcShadowQuadShader::_Init(unsigned int uiFlags,
                               const unsigned int*,
                               unsigned int,
                               unsigned int,
                               const RedColor&,
                               const RedColor&,
                               float)
{
    m_pVertexInputFormat = pcRedVertexFormat::Create(uiFlags, 2);
}

void pcShadowQuadShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcShadowQuadShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcShadowQuadShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcShadowQuadShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcShadowQuadShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcShadowQuadShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcShadowQuadShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcShadowQuadShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcShadowQuadShader::Render_Prog1);
}

void pcShadowQuadShader::_Read(PblFileChunk& chunk) const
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

void pcShadowQuadShader::_StaticInit() const
{
}

unsigned int pcShadowQuadShader::s_uiRenderTypeHash = PblHash("ShadowQuad");

pcShadowQuadShader pcShadowQuadShader::s_Factory;

unsigned int g_pcShadowQuadShader;
