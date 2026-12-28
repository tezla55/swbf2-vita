#include <string.h>
#include "pcSkyFogShader.h"

#include "PebbleFL/Common/PblChunk.h"

#include "RedEngineFL/Memory/engineAlloc.h"

#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"

#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"

#include "PebbleFL/Common/PblMatrix.h"

void __cdecl PblTraceP(const char* Format, ...);

class PblMatrix;
extern PblMatrix gMatrixIdentity;

unsigned int pcSkyFogShader::s_uiID;
pcRedShader::GetStateFuncT pcSkyFogShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcSkyFogShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcSkyFogShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcSkyFogShader::RenderFuncArray[MAX_PIPELINES];

pcRedShaderDef pcSkyFogShader::s_shaderDef("skyfog_shader.xml");

pcSkyFogShader::pcSkyFogShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcSkyFogShader::pcSkyFogShader(unsigned int uiFlags,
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

pcRedShaderDef* pcSkyFogShader::GetShaderDef() const
{
    return &s_shaderDef;
}

void pcSkyFogShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[1] =
    {
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0x10, 1, aFFStates);
}

pcRedShader* pcSkyFogShader::_Create(unsigned int uiFlags,
                                     const unsigned int* pParams,
                                     unsigned int uiNumParams,
                                     unsigned int uiMaterialFlags,
                                     const RedColor& color0,
                                     const RedColor& color1,
                                     float fArg7) const
{
    return new pcSkyFogShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                              color0, color1, fArg7);
}

void pcSkyFogShader::_Init(unsigned int uiFlags,
                           const unsigned int*,
                           unsigned int,
                           unsigned int,
                           const RedColor&,
                           const RedColor&,
                           float)
{
    m_pVertexInputFormat = pcRedVertexFormat::Create(uiFlags, 0x202);
    m_pSkyTexture = 0;
}

void pcSkyFogShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcSkyFogShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcSkyFogShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcSkyFogShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcSkyFogShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcSkyFogShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcSkyFogShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcSkyFogShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcSkyFogShader::Render_Prog1);
}

void pcSkyFogShader::_Read(PblFileChunk& chunk) const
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

RenderPhaseT pcSkyFogShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_TRANSPARENT;
}

unsigned int pcSkyFogShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

unsigned int pcSkyFogShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

RedShadingState* pcSkyFogShader::CreateShadingState() const
{
    return 0;
}

void pcSkyFogShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

unsigned int pcSkyFogShader::GetState_Fixed(const RenderItem*) const
{
    return 0;
}

unsigned int pcSkyFogShader::GetState_Prog1(const RenderItem*) const
{
    return 0;
}

void pcSkyFogShader::Begin_Prog1(unsigned int, unsigned int) const
{
    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_INVDESTALPHA);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_DESTALPHA);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetTexture(0, m_pSkyTexture);
}

void pcSkyFogShader::Begin_Fixed(unsigned int, unsigned int) const
{
    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_INVDESTALPHA);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_DESTALPHA);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                  D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                      D3DCOLORWRITEENABLE_BLUE);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetTexture(0, m_pSkyTexture);

    PblMatrix mProjection;
    mProjection.m[0][0] = 1.0f; mProjection.m[0][1] = 0.0f; mProjection.m[0][2] = 0.0f; mProjection.m[0][3] = 0.0f;
    mProjection.m[1][0] = 0.0f; mProjection.m[1][1] = 1.0f; mProjection.m[1][2] = 0.0f; mProjection.m[1][3] = 0.0f;
    mProjection.m[2][0] = 0.0f; mProjection.m[2][1] = 0.0f; mProjection.m[2][2] = 1.0f; mProjection.m[2][3] = 0.0f;
    mProjection.m[3][0] = 0.0f; mProjection.m[3][1] = 0.0f; mProjection.m[3][2] = -1.0f; mProjection.m[3][3] = 1.0f;
    RedRenderer::pcSetTransform(D3DTS_VIEW, gMatrixIdentity);
    RedRenderer::pcSetTransform(D3DTS_PROJECTION, mProjection);

    RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, 0xff000000);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

void pcSkyFogShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcSkyFogShader::End_Prog1(unsigned int, unsigned int) const
{
    RedRenderer::pcSetTexture(0, 0);
}

void pcSkyFogShader::Render_Fixed(const RenderItem* pItem, unsigned int) const
{
    RedRenderer::pcLoadFormat(m_pVertexInputFormat);
    pItem->pPrim->Draw();
}

extern "C" { extern int g_r0World; int R0SkyDbg(void); }

void pcSkyFogShader::Render_Prog1(const RenderItem* pItem, unsigned int) const
{
    RedViewport viewport;
    RedRenderer::pcGetViewport(viewport);
    const PblMatrix proj = RedRenderer::GetProjectionMatrix();
    const float fNear = RedRenderer::pcGetNearSceneStart();

    pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(40, 3);
    pRegs[40].SetFloats(fNear, fNear, fNear, 1.0f);
    pRegs[41].SetFloats(proj.m[0][2], proj.m[1][2], -proj.m[2][2], proj.m[3][2]);
    pRegs[42].SetFloats(viewport.fWidth, viewport.fHeight, viewport.fOffsetX, viewport.fOffsetY);
    RedRenderer::pcUnlockVertexShaderConstants(pRegs);

    RedRenderer::pcLoadFormat(m_pVertexInputFormat);

    if (g_r0World && !(R0SkyDbg() & 2048))
    {
        if (R0SkyDbg() & 4096) return;
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
    }
    pItem->pPrim->Draw();
}

void pcSkyFogShader::_StaticInit() const
{
}

unsigned int pcSkyFogShader::s_uiRenderTypeHash = PblHash("SkyFog");

pcSkyFogShader pcSkyFogShader::s_Factory;

unsigned int g_pcSkyFogShader;
