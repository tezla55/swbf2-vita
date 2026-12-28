#include "pcFilterCopyShader.h"

#include "PebbleFL/Common/PblChunk.h"
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/RedMaterial.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include <string.h>
#include "PebbleFL/Common/PblMatrix.h"

void __cdecl PblTraceP(const char* Format, ...);

class PblMatrix;
extern PblMatrix gMatrixIdentity;

unsigned int s_numSimultaneousTextures = 1;

unsigned int pcFilterCopyShader::s_uiID;
pcRedShader::GetStateFuncT pcFilterCopyShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcFilterCopyShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcFilterCopyShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcFilterCopyShader::RenderFuncArray[MAX_PIPELINES];

pcRedShaderDef pcFilterCopyShader::s_shaderDef("filtercopy_shader.xml");

pcFilterCopyShader::pcFilterCopyShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcFilterCopyShader::pcFilterCopyShader(unsigned int uiFlags,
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

void pcFilterCopyShader::Begin_Fixed(unsigned int, unsigned int) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
    RedRenderer::pcSetTransform(D3DTS_VIEW,
                                gMatrixIdentity);
    RedRenderer::pcSetTransform(D3DTS_PROJECTION,
                                gMatrixIdentity);

    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAXMIPLEVEL, 0);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);

    if (s_numSimultaneousTextures == 1)
    {
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        return;
    }

    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CONSTANT);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_CONSTANT);

    unsigned int i;
    for (i = 1; i < s_numSimultaneousTextures; ++i)
    {
        RedRenderer::pcSetSamplerState(i, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(i, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(i, D3DSAMP_MAXMIPLEVEL, 0);
        RedRenderer::pcSetSamplerState(i, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(i, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(i, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
        RedRenderer::pcSetTextureStageState(i, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
        RedRenderer::pcSetTextureStageState(i, D3DTSS_ALPHAOP, D3DTOP_MULTIPLYADD);
        RedRenderer::pcSetTextureStageState(i, D3DTSS_COLORARG0, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(i, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(i, D3DTSS_COLORARG2, D3DTA_CONSTANT);
        RedRenderer::pcSetTextureStageState(i, D3DTSS_ALPHAARG0, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(i, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(i, D3DTSS_ALPHAARG2, D3DTA_CONSTANT);
    }
    if (i < RedRenderer::pcGetDeviceCaps().MaxTextureBlendStages)
    {
        RedRenderer::pcSetTextureStageState(i, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(i, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    }
}

void pcFilterCopyShader::Begin_Prog1(unsigned int, unsigned int) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);

    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAXMIPLEVEL, 0);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MAXMIPLEVEL, 0);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MAXMIPLEVEL, 0);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MAXMIPLEVEL, 0);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
}

void pcFilterCopyShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

void pcFilterCopyShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcFilterCopyShader::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcFilterCopyShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcFilterCopyShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_TRANSPARENT;
}

unsigned int pcFilterCopyShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

pcRedShaderDef* pcFilterCopyShader::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcFilterCopyShader::GetState_Fixed(const RenderItem*) const
{
    m_curSample = 0;
    return 0;
}

unsigned int pcFilterCopyShader::GetState_Prog1(const RenderItem*) const
{
    m_curSample = 0;
    if (m_numSamples <= 4)
    {
        return 0;
    }
    return m_numSamples % 4;
}

void pcFilterCopyShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[1] =
    {
        { 1, { 0x11, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0x10, 1, aFFStates);
}

void pcFilterCopyShader::Render_Fixed(const RenderItem* pItem, unsigned int) const
{
    RedViewport viewport;
    PblMatrix mTransform = gMatrixIdentity;
    RedTexture* pOldTarget = RedRenderer::pcGetRenderTarget();
    IDirect3DSurface9* pOldDepth = RedRenderer::pcGetDepthTarget();
    RedRenderer::pcGetViewport(viewport);

    RedRenderer::pcSetRenderTarget(m_destTex, 0);
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);

    while (m_curSample < m_numSamples)
    {
        for (unsigned int i = 0; i < s_numSimultaneousTextures; ++i)
        {
            if (m_curSample >= m_numSamples)
            {
                RedRenderer::pcSetTexture(i, 0);
                if (s_numSimultaneousTextures > 1)
                {
                    RedRenderer::pcSetTextureStageState(i, D3DTSS_CONSTANT, 0);
                }
                else
                {
                    RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, 0);
                }
            }
            else
            {
                RedRenderer::pcSetTexture(i, m_srcTex);
                const float fValue = m_samples[m_curSample].fValue;
                const RedColor weightColor((unsigned char)(int)(fValue * 255.0f),
                                           (unsigned char)(int)(fValue * 255.0f),
                                           (unsigned char)(int)(fValue * 255.0f),
                                           (unsigned char)(int)(fValue * 255.0f));
                const D3DCOLOR weight = weightColor.GetARGB();
                if (s_numSimultaneousTextures > 1)
                {
                    RedRenderer::pcSetTextureStageState(i, D3DTSS_CONSTANT, weight);
                }
                else
                {
                    RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, weight);
                }
            }
            mTransform.m[2][0] = m_samples[m_curSample].fOffsetX / (float)m_srcTex->m_uiWidth;
            mTransform.m[2][1] = m_samples[m_curSample].fOffsetY / (float)m_srcTex->m_uiHeight;
            mTransform.m[2][2] = 1.0f;
            RedRenderer::pcFFSetTextureTransform(i, mTransform);
            RedRenderer::pcSetTextureStageState(i, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            ++m_curSample;
        }
        pItem->pPrim->Draw();
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    }

    RedRenderer::pcSetRenderTarget(pOldTarget, pOldDepth);
    RedRenderer::pcSetViewport(viewport);
}

void pcFilterCopyShader::Render_Prog1(const RenderItem* pItem, unsigned int uiPass) const
{
    RedTexture* pOldTarget = RedRenderer::pcGetRenderTarget();
    IDirect3DSurface9* pOldDepth = RedRenderer::pcGetDepthTarget();
    RedViewport viewport;
    RedRenderer::pcGetViewport(viewport);

    RedRenderer::pcSetRenderTarget(m_destTex, 0);
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    if (uiPass == 0)
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    }

    while (m_curSample < m_numSamples)
    {
        pcRedVertexShaderConstantRegister* pRegs =
            RedRenderer::pcLockVertexShaderConstants(40, 4);
        for (unsigned int i = 0; i < 4; ++i, ++m_curSample)
        {
            if (m_curSample >= m_numSamples)
            {
                RedRenderer::pcSetTexture(i, 0);
                const RedColorValue coefficient(0.0f, 0.0f, 0.0f, 0.0f);
                RedRenderer::pcGetDevice()->SetPixelShaderConstantF(i, &coefficient.r, 1);
                pRegs[40 + i].component[0] = 0.0f;
                pRegs[40 + i].component[1] = 0.0f;
            }
            else
            {
                RedRenderer::pcSetTexture(i, m_srcTex);
                const float fValue = m_samples[m_curSample].fValue;
                const RedColorValue coefficient(fValue, fValue, fValue, fValue);
                RedRenderer::pcGetDevice()->SetPixelShaderConstantF(i, &coefficient.r, 1);
                const RedTexture* pSrc = m_srcTex;
                const float fOffsetU = m_samples[m_curSample].fOffsetX / (float)pSrc->m_uiWidth;
                const float fOffsetV = m_samples[m_curSample].fOffsetY / (float)pSrc->m_uiHeight;
                pRegs[40 + i].component[0] = fOffsetU;
                pRegs[40 + i].component[1] = fOffsetV;
            }
            pRegs[40 + i].component[3] = 0.0f;
            pRegs[40 + i].component[2] = 0.0f;
        }
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        pItem->pPrim->Draw();
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);

        if (m_numSamples - m_curSample < 4)
        {
            break;
        }
    }

    RedRenderer::pcSetRenderTarget(pOldTarget, pOldDepth);
    RedRenderer::pcSetViewport(viewport);
}

void pcFilterCopyShader::SetSamples(unsigned int uiNumSamples,
                                    FilterCopyShaderSample* const pSamples)
{
    memcpy(m_samples, pSamples, uiNumSamples * sizeof(FilterCopyShaderSample));
    m_numSamples = uiNumSamples;
}

void pcFilterCopyShader::SetTextures(RedTexture* pSrc, RedTexture* pDest)
{
    m_srcTex = pSrc;
    m_destTex = pDest;
}

pcRedShader* pcFilterCopyShader::_Create(unsigned int uiFlags,
                                         const unsigned int* pParams,
                                         unsigned int uiNumParams,
                                         unsigned int uiMaterialFlags,
                                         const RedColor& color0,
                                         const RedColor& color1,
                                         float fArg7) const
{
    return new pcFilterCopyShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                  color0, color1, fArg7);
}

void pcFilterCopyShader::_Init(unsigned int uiFlags,
                               const unsigned int*,
                               unsigned int,
                               unsigned int,
                               const RedColor&,
                               const RedColor&,
                               float)
{
    m_pVertexFormat = pcRedVertexFormat::Create(uiFlags, uiFlags);
    m_srcTex = 0;
    m_destTex = 0;
}

void pcFilterCopyShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcFilterCopyShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcFilterCopyShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcFilterCopyShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcFilterCopyShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcFilterCopyShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcFilterCopyShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcFilterCopyShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcFilterCopyShader::Render_Prog1);
}

void pcFilterCopyShader::_Read(PblFileChunk& chunk) const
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

void pcFilterCopyShader::_StaticInit() const
{
    s_numSimultaneousTextures = 1;
    if ((RedRenderer::pcGetDeviceCaps().PrimitiveMiscCaps & D3DPMISCCAPS_PERSTAGECONSTANT) &&
        (RedRenderer::pcGetDeviceCaps().TextureOpCaps & D3DTEXOPCAPS_MULTIPLYADD))
    {
        s_numSimultaneousTextures = RedRenderer::pcGetDeviceCaps().MaxSimultaneousTextures;
    }
    if (s_numSimultaneousTextures > 2)
    {
        s_numSimultaneousTextures = 2;
    }
}

unsigned int pcFilterCopyShader::s_uiRenderTypeHash = PblHash("FilterCopy");

pcFilterCopyShader pcFilterCopyShader::s_Factory;

unsigned int g_pcFilterCopyShader;
