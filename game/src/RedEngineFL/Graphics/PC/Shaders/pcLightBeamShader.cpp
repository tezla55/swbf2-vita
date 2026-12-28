#include "pcLightBeamShader.h"

#include "PebbleFL/Common/PblChunk.h"
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "PebbleFL/Common/PblMatrix.h"
#include <string.h>

void __cdecl PblTraceP(const char* Format, ...);

unsigned int pcLightBeamShader::s_uiID;
pcRedShader::GetStateFuncT pcLightBeamShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcLightBeamShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcLightBeamShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcLightBeamShader::RenderFuncArray[MAX_PIPELINES];

pcLightBeamShader::pcLightBeamShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcLightBeamShader::pcLightBeamShader(unsigned int uiFlags,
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

void pcLightBeamShader::Begin_Prog1(unsigned int, unsigned int) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetTexture(0, 0);
}

void pcLightBeamShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

void pcLightBeamShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcLightBeamShader::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcLightBeamShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcLightBeamShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_TRANSPARENT;
}

unsigned int pcLightBeamShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

pcRedShaderDef* pcLightBeamShader::GetShaderDef() const
{
    return &s_shaderDef;
}

void pcLightBeamShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[1] =
    {
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(4, 1, aFFStates);
}

unsigned int pcLightBeamShader::GetState_Fixed(const RenderItem*) const
{
    return 0;
}

unsigned int pcLightBeamShader::GetState_Prog1(const RenderItem*) const
{
    return 0;
}

void pcLightBeamShader::Render_Fixed(const RenderItem* pItem, unsigned int) const
{
    if (m_uiMaterialFlags & 0x40)
    {
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_ADD);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_NORMAL);
    }
    const RedColor& c = pItem->tweakColor;
    RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(c.a, c.r, c.g, c.b));
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();
}

void pcLightBeamShader::Render_Prog1(const RenderItem* pItem, unsigned int) const
{
    if (m_uiMaterialFlags & 0x40)
    {
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_ADD);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_NORMAL);
    }
    pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(39, 1);
    pRegs[39].SetColor(RedColorValue(pItem->tweakColor));
    RedRenderer::pcUnlockVertexShaderConstants(pRegs);
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();
}

pcRedShader* pcLightBeamShader::_Create(unsigned int uiFlags,
                                        const unsigned int* pParams,
                                        unsigned int uiNumParams,
                                        unsigned int uiMaterialFlags,
                                        const RedColor& color0,
                                        const RedColor& color1,
                                        float fArg7) const
{
    return new pcLightBeamShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                 color0, color1, fArg7);
}

void pcLightBeamShader::_Init(unsigned int uiFlags,
                              const unsigned int*,
                              unsigned int,
                              unsigned int uiMaterialFlags,
                              const RedColor&,
                              const RedColor&,
                              float)
{
    m_pVertexFormat = pcRedVertexFormat::Create(uiFlags, (uiFlags & 0x180) | 2);
    m_uiMaterialFlags = uiMaterialFlags;
}

void pcLightBeamShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcLightBeamShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcLightBeamShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcLightBeamShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcLightBeamShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcLightBeamShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcLightBeamShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcLightBeamShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcLightBeamShader::Render_Prog1);
}

void pcLightBeamShader::_Read(PblFileChunk& chunk) const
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

void pcLightBeamShader::_StaticInit() const
{
}

unsigned int pcLightBeamShader::s_uiRenderTypeHash = PblHash("LightBeam");

pcLightBeamShader pcLightBeamShader::s_Factory;

pcRedShaderDef pcLightBeamShader::s_shaderDef("lightbeam_shader.xml");

static unsigned int kuiLinearRamp = PblHash("linear_ramp");

void pcLightBeamShader::Begin_Fixed(unsigned int, unsigned int) const
{
    RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
    RedRenderer::pcSetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetTexture(0, RedTexture::Find(kuiLinearRamp));
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
    RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
    RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

    const float fStart = RedRenderer::pcGetNearSceneStart();
    const float fScale = 1.0f / (RedRenderer::pcGetNearSceneEnd() - fStart);
    PblMatrix mTransform;
    mTransform.m[0][0] = 0.0f;
    mTransform.m[0][1] = 0.0f;
    mTransform.m[0][2] = 0.0f;
    mTransform.m[0][3] = 0.0f;
    mTransform.m[1][0] = 0.0f;
    mTransform.m[1][1] = 0.0f;
    mTransform.m[1][2] = 0.0f;
    mTransform.m[1][3] = 0.0f;
    mTransform.m[2][1] = 0.0f;
    mTransform.m[2][2] = 0.0f;
    mTransform.m[2][3] = 0.0f;
    mTransform.m[3][0] = -(fScale * fStart);
    mTransform.m[3][1] = 0.0f;
    mTransform.m[3][2] = 0.0f;
    mTransform.m[3][3] = 1.0f;
    mTransform.m[2][0] = fScale;
    RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
    RedRenderer::pcFFSetTextureTransform(0, mTransform);
}

unsigned int g_pcLightBeamShader;
