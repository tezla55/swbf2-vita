#include <string.h>
#include "pcStencilShadowShader.h"

#include <d3d9.h>

#include "PebbleFL/Common/PblChunk.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"
#include "RedEngineFL/Graphics/RedOmniLight.h"
#include "RedEngineFL/Graphics/RedSpotLight.h"

void __cdecl PblTraceP(const char* Format, ...);

unsigned int pcStencilShadowShader::s_uiID;
pcRedShader::GetStateFuncT pcStencilShadowShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcStencilShadowShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcStencilShadowShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcStencilShadowShader::RenderFuncArray[MAX_PIPELINES];
pcRedVertexFormat* pcStencilShadowShader::s_pSkinnedInputFormat[4];
unsigned int pcStencilShadowShader::s_uiStencilMask = 0xff;

static bool s_bDebugShadowVolumes;

static unsigned long s_bTwoSidedStencilTest;

static unsigned int STATES_ARRAY[3][pcStencilShadowShader::NUM_MODES] =
{
    { 0, 1, 2, 3, 4, 5 },
    { 0, 6, 7, 8, 9, 10 },
    { 0, 11, 12, 13, 14, 15 },
};

static bool s_DrawFlaggedDebugVolumes = true;

static bool s_DrawUnflaggedDebugVolumes = true;

static float s_DebugFrontFaceColor[4] = { 0.2f, 0.2f, 1.0f, 0.3f };

static float s_DebugBackFaceColor[4] = { 1.0f, 0.0f, 0.0f, 0.3f };

static float s_DebugNearWireColor[4] = { 1.0f, 0.0f, 1.0f, 0.3f };

static float s_DebugFarWireColor[4] = { 0.8f, 0.2f, 0.8f, 0.1f };

const unsigned int pcStencilShadowShader::s_stencilRef = 0;

static const D3DVERTEXELEMENT9 s_softskinned_facenormal_ShadowFormat[7] =
{
    { 0, 0, D3DDECLTYPE_SHORT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
    { 0, 8, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0 },
    { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0 },
    { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
    { 0, 20, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 1 },
    { 0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 1 },
    D3DDECL_END()
};

static const D3DVERTEXELEMENT9 s_hardskinned_facenormal_ShadowFormat[4] =
{
    { 0, 0, D3DDECLTYPE_SHORT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
    { 0, 8, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0 },
    { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
    D3DDECL_END()
};

static const D3DVERTEXELEMENT9 s_hardskinned_generatenormal_ShadowFormat[5] =
{
    { 0, 0, D3DDECLTYPE_SHORT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
    { 0, 8, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0 },
    { 0, 12, D3DDECLTYPE_SHORT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 1 },
    { 0, 20, D3DDECLTYPE_SHORT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 2 },
    D3DDECL_END()
};

static const D3DVERTEXELEMENT9 s_softskinned_generatenormal_ShadowFormat[10] =
{
    { 0, 0, D3DDECLTYPE_SHORT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
    { 0, 8, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0 },
    { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0 },
    { 0, 16, D3DDECLTYPE_SHORT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 1 },
    { 0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 1 },
    { 0, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 1 },
    { 0, 32, D3DDECLTYPE_SHORT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 2 },
    { 0, 40, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 2 },
    { 0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 2 },
    D3DDECL_END()
};

pcStencilShadowShader::pcStencilShadowShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcStencilShadowShader::pcStencilShadowShader(unsigned int uiFlags,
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

void pcStencilShadowShader::Begin_Fixed(unsigned int, unsigned int uiPass) const
{
    if (s_bDebugShadowVolumes)
    {
        RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                      D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                          D3DCOLORWRITEENABLE_BLUE);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetCullMode(uiPass ? PCREDCULL_BACK : PCREDCULL_FRONT);
        return;
    }

    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0);
    RedRenderer::pcSetRenderState(D3DRS_ZFUNC, D3DCMP_GREATEREQUAL);
    RedRenderer::pcSetRenderState(D3DRS_STENCILENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
    RedRenderer::pcSetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
    RedRenderer::pcSetRenderState(D3DRS_STENCILREF, s_uiStencilMask);
    RedRenderer::pcSetRenderState(D3DRS_STENCILMASK, s_uiStencilMask);
    RedRenderer::pcSetRenderState(D3DRS_STENCILWRITEMASK, s_uiStencilMask);
    if (!uiPass)
    {
        RedRenderer::pcSetCullMode(PCREDCULL_FRONT);
        RedRenderer::pcSetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
    }
    else
    {
        RedRenderer::pcSetCullMode(PCREDCULL_BACK);
        RedRenderer::pcSetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_DECR);
    }
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

void pcStencilShadowShader::Begin_Prog1(unsigned int, unsigned int uiPass) const
{
    if (s_bDebugShadowVolumes)
    {
        RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                      D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                          D3DCOLORWRITEENABLE_BLUE);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetCullMode(uiPass ? PCREDCULL_BACK : PCREDCULL_FRONT);
        return;
    }

    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_STENCILENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_TWOSIDEDSTENCILMODE, s_bTwoSidedStencilTest);
    RedRenderer::pcSetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
    RedRenderer::pcSetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
    if (s_bTwoSidedStencilTest)
    {
        RedRenderer::pcSetRenderState(D3DRS_CCW_STENCILZFAIL, D3DSTENCILOP_KEEP);
        RedRenderer::pcSetRenderState(D3DRS_CCW_STENCILFUNC, D3DCMP_ALWAYS);
    }
    RedRenderer::pcSetRenderState(D3DRS_STENCILREF, 1);
    RedRenderer::pcSetRenderState(D3DRS_STENCILMASK, 0xffffffff);
    RedRenderer::pcSetRenderState(D3DRS_STENCILWRITEMASK, 0xffffffff);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0);
}

void pcStencilShadowShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

void pcStencilShadowShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcStencilShadowShader::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcStencilShadowShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcStencilShadowShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return s_bDebugShadowVolumes ? RENDERPHASE_TRANSPARENT : RENDERPHASE_SHADOW;
}

unsigned int pcStencilShadowShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

pcRedShaderDef* pcStencilShadowShader::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcStencilShadowShader::GetState_Fixed(const RenderItem*) const
{
    return 0;
}

unsigned int pcStencilShadowShader::GetState_Prog1(const RenderItem* pItem) const
{
    const RedLightingState* pLights = pItem->pLightingState;
    if (!pLights->pOmniLights[0] && !pLights->pSpotLights[0])
    {
        return STATES_ARRAY[0][m_mode];
    }
    if (pLights->pDirectionalLights[0])
    {
        return STATES_ARRAY[2][m_mode];
    }
    return STATES_ARRAY[1][m_mode];
}

void pcStencilShadowShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[1] =
    {
        { 2, { 0x21, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0, 1, aFFStates);
}

void pcStencilShadowShader::RenderVolume(const RenderItem* pItem, unsigned int) const
{
    if (s_bDebugShadowVolumes)
    {
        if (pItem->flags & 0x400)
        {
            if (!s_DrawFlaggedDebugVolumes)
            {
                return;
            }
        }
        else if (!s_DrawUnflaggedDebugVolumes)
        {
            return;
        }
        RedRenderer::pcSetCullMode(PCREDCULL_BACK);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, s_DebugBackFaceColor, 1);
        pItem->pPrim->Draw();
        RedRenderer::pcSetCullMode(PCREDCULL_FRONT);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, s_DebugFrontFaceColor, 1);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_ZFUNC, D3DCMP_GREATEREQUAL);
        if (s_bTwoSidedStencilTest)
        {
            RedRenderer::pcSetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
            RedRenderer::pcSetRenderState(D3DRS_CCW_STENCILPASS, D3DSTENCILOP_DECR);
            RedRenderer::pcSetCullMode(PCREDCULL_NONE);
        }
        else
        {
            RedRenderer::pcSetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
            RedRenderer::pcSetCullMode(PCREDCULL_BACK);
            pItem->pPrim->Draw();
            RedRenderer::pcSetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_DECR);
            RedRenderer::pcSetCullMode(PCREDCULL_FRONT);
        }
    }

    pItem->pPrim->Draw();

    if (s_bDebugShadowVolumes)
    {
        RedRenderer::pcSetCullMode(PCREDCULL_NONE);
        RedRenderer::pcSetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
        RedRenderer::pcSetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, s_DebugNearWireColor, 1);
        pItem->pPrim->Draw();
        RedRenderer::pcSetRenderState(D3DRS_ZFUNC, D3DCMP_GREATEREQUAL);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, s_DebugFarWireColor, 1);
        pItem->pPrim->Draw();
        RedRenderer::pcSetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    }
}

static inline unsigned long ColorValueToARGB(const RedColorValue& c)
{
    return D3DCOLOR_ARGB((int)(c.a * 255.0f), (int)(c.r * 255.0f), (int)(c.g * 255.0f),
                         (int)(c.b * 255.0f));
}

void pcStencilShadowShader::Render_Fixed(const RenderItem* pItem, unsigned int uiPass) const
{
    if (s_bDebugShadowVolumes)
    {

        static RedColorValue s_colorBack(0.2f, 0.2f, 1.0f, 0.3f);

        static RedColorValue s_colorFront(1.0f, 0.0f, 0.0f, 0.3f);
        RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR,
                                     uiPass ? RedColor(s_colorBack) : RedColor(s_colorFront));
    }

    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();

    if (s_bDebugShadowVolumes)
    {

        static RedColorValue s_colorZPass(1.0f, 0.0f, 1.0f, 0.3f);

        static RedColorValue s_colorZFail(0.8f, 0.2f, 0.8f, 0.1f);
        RedRenderer::pcSetCullMode(PCREDCULL_NONE);
        RedRenderer::pcSetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
        RedRenderer::pcSetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
        RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, RedColor(s_colorZPass));
        pItem->pPrim->Draw();
        RedRenderer::pcSetRenderState(D3DRS_ZFUNC, D3DCMP_GREATEREQUAL);
        RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, RedColor(s_colorZFail));
        pItem->pPrim->Draw();
        RedRenderer::pcSetCullMode(uiPass ? PCREDCULL_BACK : PCREDCULL_FRONT);
        RedRenderer::pcSetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
        RedRenderer::pcSetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    }
}

void pcStencilShadowShader::Render_Prog1(const RenderItem* pItem, unsigned int uiPass) const
{
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    const float fLength = pItem->fStencilShadowLength;

    if (pItem->uiShaderState >= 11)
    {
        if (uiPass == 0)
        {
            for (int i = 0; pItem->pLightingState->pDirectionalLights[i] && i < RedLight::kMaxDirectionalLights;)
            {
                const RedDirectionalLight* pLight = pItem->pLightingState->pDirectionalLights[i++];
                if (!pLight->IsShadowCaster())
                {
                    continue;
                }
                pcRedVertexShaderConstantRegister* pRegs =
                    RedRenderer::pcLockVertexShaderConstants(40, 2);
                pRegs[40].SetVectorXYZ(pLight->m_vDirection);
                pRegs[41].SetFloats(fLength, 0.0f, 0.0f);
                RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                RenderVolume(pItem, uiPass);
            }
        }
        else
        {
            for (int i = 0; pItem->pLightingState->pOmniLights[i] && i < 4;)
            {
                const RedOmniLight* pLight = pItem->pLightingState->pOmniLights[i++];
                if (!pLight->IsShadowCaster())
                {
                    continue;
                }
                pcRedVertexShaderConstantRegister* pRegs =
                    RedRenderer::pcLockVertexShaderConstants(40, 2);
                pRegs[40].SetVectorW(pLight->m_pos, pLight->m_radius);
                pRegs[41].SetFloats(0.0f, 0.0f, 0.0f);
                RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                RenderVolume(pItem, uiPass);
            }

            for (int i = 0; pItem->pLightingState->pSpotLights[i] && i < 1;)
            {
                const RedSpotLight* pLight = pItem->pLightingState->pSpotLights[i++];
                if (!pLight->IsShadowCaster())
                {
                    continue;
                }
                pcRedVertexShaderConstantRegister* pRegs =
                    RedRenderer::pcLockVertexShaderConstants(40, 2);
                pRegs[40].SetVectorW(pLight->m_vPos, pLight->GetShadowRadius());
                pRegs[41].SetFloats(0.0f, 0.0f, 0.0f);
                RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                RenderVolume(pItem, uiPass);
            }
        }
    }
    else if (pItem->uiShaderState > 5)
    {
        for (int i = 0; pItem->pLightingState->pOmniLights[i] && i < 4;)
        {
            const RedOmniLight* pLight = pItem->pLightingState->pOmniLights[i++];
            if (!pLight->IsShadowCaster())
            {
                continue;
            }
            pcRedVertexShaderConstantRegister* pRegs =
                RedRenderer::pcLockVertexShaderConstants(40, 2);
            pRegs[40].SetVectorW(pLight->m_pos, pLight->m_radius);
            pRegs[41].SetFloats(0.0f, 0.0f, 0.0f);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
            RenderVolume(pItem, uiPass);
        }

        for (int i = 0; pItem->pLightingState->pSpotLights[i] && i < 1;)
        {
            const RedSpotLight* pLight = pItem->pLightingState->pSpotLights[i++];
            if (!pLight->IsShadowCaster())
            {
                continue;
            }
            pcRedVertexShaderConstantRegister* pRegs =
                RedRenderer::pcLockVertexShaderConstants(40, 2);
            pRegs[40].SetVectorW(pLight->m_vPos, pLight->GetShadowRadius());
            pRegs[41].SetFloats(0.0f, 0.0f, 0.0f);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
            RenderVolume(pItem, uiPass);
        }
    }
    else
    {
        for (int i = 0; pItem->pLightingState->pDirectionalLights[i] && i < RedLight::kMaxDirectionalLights;)
        {
            const RedDirectionalLight* pLight = pItem->pLightingState->pDirectionalLights[i++];
            if (!pLight->IsShadowCaster())
            {
                continue;
            }
            pcRedVertexShaderConstantRegister* pRegs =
                RedRenderer::pcLockVertexShaderConstants(40, 2);
            pRegs[40].SetVectorXYZ(pLight->m_vDirection);
            pRegs[41].SetFloats(fLength, 0.0f, 0.0f);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
            RenderVolume(pItem, uiPass);
        }
    }
}

void pcStencilShadowShader::SetMode(MODE eMode)
{
    m_mode = eMode;
    if ((unsigned int)(eMode - MODE_GPU_EXTRUSION_FACENORMAL_SKINNEDHARD) <= 3)
    {
        m_pVertexFormat = s_pSkinnedInputFormat[eMode - MODE_GPU_EXTRUSION_FACENORMAL_SKINNEDHARD];
    }
}

pcRedShader* pcStencilShadowShader::_Create(unsigned int uiFlags,
                                            const unsigned int* pParams,
                                            unsigned int uiNumParams,
                                            unsigned int uiMaterialFlags,
                                            const RedColor& color0,
                                            const RedColor& color1,
                                            float fArg7) const
{
    return new pcStencilShadowShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                     color0, color1, fArg7);
}

void pcStencilShadowShader::_Init(unsigned int uiFlags,
                                  const unsigned int*,
                                  unsigned int,
                                  unsigned int,
                                  const RedColor&,
                                  const RedColor&,
                                  float)
{
    if (uiFlags & 0x800)
    {
        m_pVertexFormat = s_pSkinnedInputFormat[0];
        m_mode = MODE_GPU_EXTRUSION_FACENORMAL_SKINNEDHARD;
    }
    else
    {
        m_pVertexFormat = pcRedVertexFormat::Create(uiFlags);
        m_mode = MODE_GPU_EXTRUSION_VERTEXNORMAL_UNSKINNED;
    }
}

void pcStencilShadowShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcStencilShadowShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcStencilShadowShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcStencilShadowShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcStencilShadowShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcStencilShadowShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcStencilShadowShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcStencilShadowShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcStencilShadowShader::Render_Prog1);
}

void pcStencilShadowShader::_Read(PblFileChunk& chunk) const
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

void pcStencilShadowShader::_StaticInit() const
{
    s_pSkinnedInputFormat[0] =
        pcRedVertexFormat::Create(0x5800, s_hardskinned_facenormal_ShadowFormat);
    s_pSkinnedInputFormat[1] =
        pcRedVertexFormat::Create(0x5800, s_hardskinned_generatenormal_ShadowFormat);
    s_pSkinnedInputFormat[2] =
        pcRedVertexFormat::Create(0x5800, s_softskinned_facenormal_ShadowFormat);
    s_pSkinnedInputFormat[3] =
        pcRedVertexFormat::Create(0x5800, s_softskinned_generatenormal_ShadowFormat);
    s_bTwoSidedStencilTest =
        (RedRenderer::pcGetDeviceCaps().StencilCaps & D3DSTENCILCAPS_TWOSIDED) != 0;
}

unsigned int pcStencilShadowShader::s_uiRenderTypeHash = PblHash("StencilShadow");

pcStencilShadowShader pcStencilShadowShader::s_Factory;

pcRedShaderDef pcStencilShadowShader::s_shaderDef("stencilshadow_shader.xml");

unsigned int g_pcStencilShadowShader;
