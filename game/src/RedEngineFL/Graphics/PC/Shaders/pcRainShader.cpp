#include <string.h>
#include "pcRainShader.h"

#include "PebbleFL/Common/PblChunk.h"
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"

void __cdecl PblTraceP(const char* Format, ...);

unsigned int pcRainShader::s_uiID;
pcRedShader::GetStateFuncT pcRainShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcRainShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcRainShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcRainShader::RenderFuncArray[MAX_PIPELINES];

pcRedShaderDef pcRainShader::s_shaderDef("rain_shader.xml");

pcRainShader::pcRainShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcRainShader::pcRainShader(unsigned int uiFlags,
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

void pcRainShader::Begin_Fixed(unsigned int, unsigned int) const
{
    RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
    RedRenderer::pcSetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetTexture(0, 0);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

void pcRainShader::Begin_Prog1(unsigned int, unsigned int) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetTexture(0, 0);
}

void pcRainShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

void pcRainShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcRainShader::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcRainShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcRainShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_TRANSPARENT;
}

unsigned int pcRainShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

pcRedShaderDef* pcRainShader::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcRainShader::GetState_Fixed(const RenderItem*) const
{
    return 0;
}

unsigned int pcRainShader::GetState_Prog1(const RenderItem*) const
{
    return 0;
}

void pcRainShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[1] =
    {
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(4, 1, aFFStates);
}

void pcRainShader::Render_Fixed(const RenderItem* pItem, unsigned int) const
{
    if (m_uiMaterialFlags & 0x40)
    {
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    }

    RedColor color = pItem->tweakColor;

    float fNear, fFar, fWidth, fHeight;
    RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
    float fMinX, fMinY, fMaxX, fMaxY;
    RedRenderer::pcGetViewportExtents(fMinX, fMinY, fMaxX, fMaxY);
    const float fPixelsPerUnit = (fMaxX - fMinX) * fNear / fWidth;

    const PblMatrix& camAxes = RedRenderer::GetCamera()->GetMatrix();
    const PblMatrix& obj = *pItem->pmObjWorld;
    const PblMatrix& camPos = RedRenderer::GetCamera()->GetMatrix();
    const float fDepth = DotProduct(camPos.GetTranslation() - obj.GetTranslation(),
                                    camAxes.GetZAxis());

    const float fLineWidth = m_fLineWidth * fPixelsPerUnit;
    float fScale = m_fMaxPixelWidth;
    if (!(fLineWidth > fScale * fDepth))
    {
        fScale = fLineWidth / fDepth;
    }

    const float fAlpha = color.a * fScale;
    color.a = fAlpha > 255.0f ? 0xff : (unsigned char)(int)fAlpha;

    RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR,
                                  D3DCOLOR_ARGB(color.a, color.r, color.g, color.b));
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();
}

void pcRainShader::Render_Prog1(const RenderItem* pItem, unsigned int) const
{
    if (m_uiMaterialFlags & 0x40)
    {
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    }

    RedColor color = pItem->tweakColor;

    float fNear, fFar, fWidth, fHeight;
    RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
    float fMinX, fMinY, fMaxX, fMaxY;
    RedRenderer::pcGetViewportExtents(fMinX, fMinY, fMaxX, fMaxY);
    const float fPixelsPerUnit = (fMaxX - fMinX) * fNear / fWidth;

    const PblMatrix& camAxes = RedRenderer::GetCamera()->GetMatrix();
    const PblMatrix& obj = *pItem->pmObjWorld;
    const PblMatrix& camPos = RedRenderer::GetCamera()->GetMatrix();
    const float fDepth = DotProduct(camAxes.GetZAxis(),
                                    camPos.GetTranslation() - obj.GetTranslation());

    const float fLineWidth = m_fLineWidth * fPixelsPerUnit;
    float fScale = m_fMaxPixelWidth;
    if (!(fLineWidth > fScale * fDepth))
    {
        fScale = fLineWidth / fDepth;
    }

    const float fAlpha = color.a * fScale;
    color.a = fAlpha > 255.0f ? 0xff : (unsigned char)(int)fAlpha;

    pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(39, 1);
    pRegs[39].SetColor(RedColorValue(color));
    RedRenderer::pcUnlockVertexShaderConstants(pRegs);
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();
}

pcRedShader* pcRainShader::_Create(unsigned int uiFlags,
                                   const unsigned int* pParams,
                                   unsigned int uiNumParams,
                                   unsigned int uiMaterialFlags,
                                   const RedColor& color0,
                                   const RedColor& color1,
                                   float fArg7) const
{
    return new pcRainShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                            color0, color1, fArg7);
}

void pcRainShader::_Init(unsigned int uiFlags,
                         const unsigned int*,
                         unsigned int,
                         unsigned int uiMaterialFlags,
                         const RedColor&,
                         const RedColor&,
                         float)
{
    m_pVertexFormat = pcRedVertexFormat::Create(uiFlags, (uiFlags & 0x180) | 2);
    m_uiMaterialFlags = uiMaterialFlags;
    m_fLineWidth = 0.02f;
    m_fMaxPixelWidth = 2.0f;
}

void pcRainShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcRainShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcRainShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcRainShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcRainShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcRainShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcRainShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcRainShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcRainShader::Render_Prog1);
}

void pcRainShader::_Read(PblFileChunk& chunk) const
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

void pcRainShader::_StaticInit() const
{
}

unsigned int pcRainShader::s_uiRenderTypeHash = PblHash("Rain");

pcRainShader pcRainShader::s_Factory;

unsigned int g_pcRainShader;
