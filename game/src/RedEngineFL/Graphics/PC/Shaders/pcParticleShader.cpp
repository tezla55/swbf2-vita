#include <string.h>
#include <d3dx9math.h>
#include "pcParticleShader.h"

#include "PebbleFL/Common/PblChunk.h"
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"

#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "PebbleFL/Common/PblVector.h"
extern int g_r0PartAb; unsigned R0PartAbHas(const pcRedPrimitive* pPrim);
extern int g_r0HazeFresh; extern unsigned g_r0HazeStale;

void __cdecl PblTraceP(const char* Format, ...);

static PblMatrix s_blurTexMatrix;

static float s_FadeNearDistance = 4.0f;

static float s_FadeFarDistance = 14.0f;

unsigned int pcParticleShader::s_uiID;
pcRedShader::GetStateFuncT pcParticleShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcParticleShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcParticleShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcParticleShader::RenderFuncArray[MAX_PIPELINES];

pcParticleShader::pcParticleShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcParticleShader::pcParticleShader(unsigned int uiFlags,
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

void pcParticleShader::Begin_Prog1(unsigned int, unsigned int) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
    RedRenderer::pcSetRenderState(D3DRS_ALPHAREF, 1);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

    if (m_blurEnable)
    {

        static PblMatrix scaleTexMatrix(
            PblVector4{ 0.5f, 0.0f, 0.0f, 0.0f },
            PblVector4{ 0.0f, 0.5f, 0.0f, 0.0f },
            PblVector4{ 0.0f, 0.0f, 0.5f, 0.0f },
            PblVector4{ 0.5f, 0.5f, 0.0f, 1.0f });

        const RedCamera* pCamera = RedRenderer::GetCamera();
        PblMatrix mViewProj = pCamera->GetMatrixInverse() * RedRenderer::GetProjectionMatrix();
        PblMatrix mTex = mViewProj * scaleTexMatrix;
        s_blurTexMatrix = mTex;

        RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
    }
}

void pcParticleShader::Begin_Fixed(unsigned int uiState, unsigned int) const
{
    RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
    RedRenderer::pcSetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED |
                                                          D3DCOLORWRITEENABLE_GREEN |
                                                          D3DCOLORWRITEENABLE_BLUE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    RedRenderer::pcSetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

    if (uiState == 1)
    {

        static PblMatrix scaleTexMatrix(PblVector4{ 0.5f, 0.0f, 0.0f, 0.0f },
                                     PblVector4{ 0.0f, -0.5f, 0.0f, 0.0f },
                                     PblVector4{ 0.0f, 0.0f, 0.0f, 0.0f },
                                     PblVector4{ 0.5f, 0.5f, 1.0f, 1.0f });

        static PblMatrix mProjection;

        static PblMatrix mView;
        RedRenderer::pcGetDevice()->GetTransform(D3DTS_PROJECTION, (D3DMATRIX*)&mProjection);
        RedRenderer::pcGetDevice()->GetTransform(D3DTS_VIEW, (D3DMATRIX*)&mView);
        PblMatrix mViewProj = mView * mProjection;
        PblMatrix mTex = mViewProj * scaleTexMatrix;
        s_blurTexMatrix = mTex;

        RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL);
        RedRenderer::pcSetRenderState(D3DRS_NORMALIZENORMALS, FALSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        return;
    }
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TEXTURE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
    RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

void pcParticleShader::Render_Fixed(const RenderItem* pItem, unsigned int) const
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
    if (m_uiMaterialFlags & 2)
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHAREF, 0x7f);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHAREF, 1);
    }
    if (m_uiMaterialFlags & 0x40000)
    {
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    }

    const RedColor color = pItem->tweakColor;
    if (pItem->uiShaderState == 1)
    {
        PblMatrix mView;
        RedRenderer::pcGetDevice()->GetTransform(D3DTS_VIEW, (D3DMATRIX*)&mView);
        PblMatrix mInvView = mView.GetInverseFast();
        mInvView.m[3][0] = 0.0f; mInvView.m[3][1] = 0.0f; mInvView.m[3][2] = 0.0f; mInvView.m[3][3] = 1.0f;
        PblMatrix mInvWorld = pItem->pmObjWorld->GetInverseFast();
        mInvWorld.m[3][0] = 0.0f; mInvWorld.m[3][1] = 0.0f; mInvWorld.m[3][2] = 0.0f; mInvWorld.m[3][3] = 1.0f;
        PblMatrix texMatrix = mInvView * mInvWorld * *pItem->pmObjWorld * s_blurTexMatrix;
        RedRenderer::pcFFSetTextureTransform(1, texMatrix);
        RedRenderer::pcSetTexture(0, RedTexture::Find(m_uiTextureHash));
        RedRenderer::pcSetTexture(1, m_blurBuffer); if (!g_r0HazeFresh) ++g_r0HazeStale;
    }
    else
    {
        RedRenderer::pcSetTexture(0, RedTexture::Find(m_uiTextureHash));
    }
    RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(color.a, color.r, color.g, color.b));
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();
}

void pcParticleShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

void pcParticleShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcParticleShader::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcParticleShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcParticleShader::GetRenderPhase(const RenderItem* pItem, unsigned int) const
{
    RenderPhaseT phase;
    if ((m_uiMaterialFlags & 0x44) || pItem->tweakColor.a < 0xff)
    {
        phase = RENDERPHASE_TRANSPARENT;
    }
    else
    {
        phase = RENDERPHASE_OPAQUE;
    }
    return phase;
}

unsigned int pcParticleShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

pcRedShaderDef* pcParticleShader::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcParticleShader::GetState_Fixed(const RenderItem*) const
{
    return m_blurEnable != 0;
}

unsigned int pcParticleShader::GetState_Prog1(const RenderItem*) const
{
    return m_blurEnable != 0;
}

void pcParticleShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[2] =
    {
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
        { 1, { 0x41, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0x14, 2, aFFStates);
}

void pcParticleShader::Render_Prog1(const RenderItem* pItem, unsigned int) const
{
    if (m_shadowEnable)
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED |
                                                              D3DCOLORWRITEENABLE_GREEN |
                                                              D3DCOLORWRITEENABLE_BLUE);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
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
    }
    if (m_uiMaterialFlags & 2)
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    }
    if (m_uiMaterialFlags & 0x40000)
    {
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    }

    const float fFadeScale = m_nearFadeEnable ? 1.0f / (s_FadeFarDistance - s_FadeNearDistance) : 0.0f;
    const float fFadeOffset = m_nearFadeEnable ? -(s_FadeNearDistance * fFadeScale) : 1.0f;

    const RedColor& color = pItem->tweakColor;
    if (m_blurEnable)
    {
        RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
        pcRedVertexShaderConstantRegister* pRegs =
            RedRenderer::pcLockVertexShaderConstants(39, 7);
        pRegs[39].SetColor(RedColorValue(color));
        pRegs[40].SetFloats(fFadeScale, fFadeOffset, 0.0f, 0.0f);
        pRegs[41].SetFloats(m_fTextureScale, m_fTextureScale, 0.0f, 0.0f);
        PblMatrix mTex = *pItem->pmObjWorld * s_blurTexMatrix;
        pRegs[42].SetMatrix4x4(mTex);
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        RedRenderer::pcSetTexture(0, RedTexture::s_textureHashTable.Find(m_uiTextureHash));
        RedRenderer::pcSetTexture(1, m_blurBuffer); if (!g_r0HazeFresh) ++g_r0HazeStale;
    }
    else
    {
        pcRedVertexShaderConstantRegister* pRegs =
            RedRenderer::pcLockVertexShaderConstants(39, 3);
        pRegs[39].SetColor(RedColorValue(color));
        pRegs[40].SetFloats(fFadeScale, fFadeOffset, 0.0f, 0.0f);
        pRegs[41].SetFloats(m_fTextureScale, m_fTextureScale, 0.0f, 0.0f);
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        RedRenderer::pcSetTexture(0, RedTexture::s_textureHashTable.Find(m_uiTextureHash));
    }

    RedRenderer::pcLoadFormat(m_pVertexFormat);
    const unsigned bR0Ab = g_r0PartAb ? R0PartAbHas(pItem->pPrim) : 0;
    if (bR0Ab) RedRenderer::pcGetDevice()->SetRenderState((D3DRENDERSTATETYPE)249, bR0Ab);
    pItem->pPrim->Draw();
    if (bR0Ab) RedRenderer::pcGetDevice()->SetRenderState((D3DRENDERSTATETYPE)249, 0);
}

pcRedShader* pcParticleShader::_Create(unsigned int uiFlags,
                                       const unsigned int* pParams,
                                       unsigned int uiNumParams,
                                       unsigned int uiMaterialFlags,
                                       const RedColor& color0,
                                       const RedColor& color1,
                                       float fArg7) const
{
    return new pcParticleShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                color0, color1, fArg7);
}

void pcParticleShader::_Init(unsigned int uiFlags,
                             const unsigned int* pParams,
                             unsigned int uiNumParams,
                             unsigned int uiMaterialFlags,
                             const RedColor&,
                             const RedColor&,
                             float)
{
    m_uiTextureHash = uiNumParams ? pParams[0] : 0;
    m_uiMaterialFlags = uiMaterialFlags;
    m_pVertexFormat = pcRedVertexFormat::Create(uiFlags, uiFlags);
    m_nearFadeEnable = false;
    m_fTextureScale = 1.0f;
    m_blurEnable = false;
    m_blurAmount = 0;
    m_blurScale = 1.0f;
    m_shadowEnable = false;
}

void pcParticleShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcParticleShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcParticleShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcParticleShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcParticleShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcParticleShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcParticleShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcParticleShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcParticleShader::Render_Prog1);
}

void pcParticleShader::_Read(PblFileChunk& chunk) const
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

void pcParticleShader::_StaticInit() const
{
}

unsigned int pcParticleShader::s_uiRenderTypeHash = PblHash("Particle");

pcParticleShader pcParticleShader::s_Factory;

pcRedShaderDef pcParticleShader::s_shaderDef("particle_shader.xml");

static unsigned int kuiLinearRamp = PblHash("linear_ramp");

unsigned int g_pcParticleShader;
