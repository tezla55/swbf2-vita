#include <string.h>
#include "pcSpecularLightingShader.h"

#include "PebbleFL/Common/PblChunk.h"

#include <math.h>
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/RedMaterial.h"
#include "RedEngineFL/Graphics/RedShadingState.h"
#include "RedEngineFL/Graphics/RedTextureTransform.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"
#include "RedEngineFL/Graphics/RedOmniLight.h"
#include "RedEngineFL/Graphics/RedSpotLight.h"
#include "r0_lightclip.h"

void __cdecl PblTraceP(const char* Format, ...);

static unsigned int s_uiSpecularCubeMapHash = PblHash("specularcubemap");

static unsigned int s_uiSpecularSpotMapHash = PblHash("specularspot");

static const float kInv255 = 1.0f / 255.0f;
static const float kfSpecularSizeInv = 0.3f;

static const float kfMinSpecularPower = 10.0f;
static const float kfMaxSpecularPower = 100.0f;

static const unsigned int MAX_LIGHTS_PER_STATE[10] = { 0, 3, 2, 1, 1, 0, 1, 1, 0, 1 };

unsigned int pcSpecularLightingShader::s_uiID;
pcRedShader::GetStateFuncT pcSpecularLightingShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcSpecularLightingShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcSpecularLightingShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcSpecularLightingShader::RenderFuncArray[MAX_PIPELINES];

pcSpecularLightingShader::pcSpecularLightingShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcSpecularLightingShader::pcSpecularLightingShader(unsigned int uiFlags,
                                                   const unsigned int* pParams,
                                                   unsigned int uiNumParams,
                                                   unsigned int uiMaterialFlags,
                                                   const RedColor& color0,
                                                   const RedColor& color1,
                                                   float fSpecularPower)
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

pcRedShaderDef* pcSpecularLightingShader::GetShaderDef() const
{
    return &s_shaderDef;
}

void pcSpecularLightingShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[2] =
    {
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0x28, 2, aFFStates);
}

pcRedShader* pcSpecularLightingShader::_Create(unsigned int uiFlags,
                                               const unsigned int* pParams,
                                               unsigned int uiNumParams,
                                               unsigned int uiMaterialFlags,
                                               const RedColor& color0,
                                               const RedColor& color1,
                                               float fSpecularPower) const
{
    return new pcSpecularLightingShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                        color0, color1, fSpecularPower);
}

void pcSpecularLightingShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcSpecularLightingShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcSpecularLightingShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcSpecularLightingShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcSpecularLightingShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcSpecularLightingShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcSpecularLightingShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcSpecularLightingShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcSpecularLightingShader::Render_Prog1);
}

void pcSpecularLightingShader::_Read(PblFileChunk& chunk) const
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

void pcSpecularLightingShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

unsigned int pcSpecularLightingShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcSpecularLightingShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_OPAQUE;
}

unsigned int pcSpecularLightingShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

unsigned int pcSpecularLightingShader::GetState_Fixed(const RenderItem*) const
{
    return 0;
}

void pcSpecularLightingShader::Begin_Fixed(unsigned int, unsigned int) const
{
}

void pcSpecularLightingShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcSpecularLightingShader::End_Prog1(unsigned int, unsigned int) const
{
}

void pcSpecularLightingShader::Render_Fixed(const RenderItem*, unsigned int) const
{
}

RedColorValue GetSpecularWeights(float fSpecularPower)
{
    const float fT = (fSpecularPower - kfMinSpecularPower) /
                     (kfMaxSpecularPower - kfMinSpecularPower);
    RedColorValue weights;
    weights.r = 0.0f;
    weights.g = 0.0f;
    weights.b = 0.0f;
    weights.a = 0.0f;
    if (fT < 0.333333f)
    {
        weights.g = fT / 0.33333f;
        weights.r = 1.0f - weights.g;
    }
    else if (fT < 0.666666f)
    {
        weights.b = (fT - 0.33333f) / 0.33333f;
        weights.g = 1.0f - weights.b;
    }
    else
    {
        weights.a = (fT - 0.66666f) / 0.33333f;
        weights.b = 1.0f - weights.a;
    }
    return weights;
}

unsigned int pcSpecularLightingShader::GetState_Prog1(const RenderItem* pItem) const
{
    const RedLightingState* pLighting = pItem->pLightingState;
    const RedMaterial* pMaterial = pItem->pRootShader->m_material;

    const bool bEnvMap = (pMaterial->materialFlags & 0x100) &&
                         (pMaterial->envMapHash || pLighting->pEnvMap);
    int iNumLights = pLighting->numSpecularLights;
    if (!(pMaterial->materialFlags & 0x80))
    {
        iNumLights = 0;
    }

    if (pMaterial->bumpMapHash && RedRenderer::pcGetRenderOptions().bumpMapping)
    {
        if (pMaterial->materialFlags & 0x10000000)
        {
            if (iNumLights)
            {
                if (bEnvMap)
                {
                    return 9;
                }
            }
            else if (bEnvMap)
            {
                return 8;
            }
            return 7;
        }
        if (iNumLights)
        {
            if (bEnvMap)
            {
                return 6;
            }
        }
        else if (bEnvMap)
        {
            return 5;
        }
        return 4;
    }

    if (bEnvMap)
    {
        iNumLights++;
    }
    if (iNumLights < 1)
    {
        iNumLights = 1;
    }
    else if (iNumLights > 3)
    {
        iNumLights = 3;
    }
    return 4 - iNumLights;
}

void pcSpecularLightingShader::Begin_Prog1(unsigned int uiState, unsigned int) const
{
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                  D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                      D3DCOLORWRITEENABLE_BLUE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHAREF, 0x7f);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
    RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_ADD);

    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

    if (uiState <= 3)
    {
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
        RedRenderer::pcSetTexture(1, RedTexture::Find(s_uiSpecularSpotMapHash));
        RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
        RedRenderer::pcSetTexture(2, RedTexture::Find(s_uiSpecularSpotMapHash));
        RedRenderer::pcSetTextureStageState(3, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
        RedRenderer::pcSetTexture(3, RedTexture::Find(s_uiSpecularSpotMapHash));
    }
    else
    {
        RedRenderer::pcSetTexture(3, RedTexture::Find(s_uiSpecularCubeMapHash));
    }
}

void pcSpecularLightingShader::PerPixelLighting(const RenderItem* pItem, unsigned int uiPass) const
{
    const RedLightingState* pLighting = pItem->pLightingState;
    const RedMaterial* pMaterial = pItem->pRootShader->m_material;

    RedColorValue lightConstants[6];
    const float fScale = RedRenderer::GetLightingScale() * (pItem->tweakColor.a * kInv255);
    const RedColorValue& specular = pMaterial->specularColor;
    lightConstants[0] = RedColorValue(specular.r * fScale, specular.g * fScale, specular.b * fScale,
                              specular.a * fScale);
    lightConstants[0].a = (pMaterial->materialFlags & 8) ? 1.0f : 0.0f;

    if (uiPass || pItem->uiShaderState == 5 || pItem->uiShaderState == 8)
    {
        if (pMaterial->envMapHash)
        {
            RedRenderer::pcSetTexture(3, RedTexture::Find(pMaterial->envMapHash));
        }
        else if (pLighting->pEnvMap)
        {
            RedRenderer::pcSetTexture(3, pLighting->pEnvMap);
        }

        const RedColorValue& white = RedColorValue::WHITE;
        lightConstants[2] = RedColorValue(lightConstants[0].r * white.r, lightConstants[0].g * white.g,
                                  lightConstants[0].b * white.b, lightConstants[0].a * white.a);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &lightConstants[0].r, 3);
        pItem->pPrim->Draw();
        return;
    }

    lightConstants[1] = GetSpecularWeights(pMaterial->specularPower);

    for (int i = 0; i < pLighting->numDirectionalLights; i++)
    {
        const RedDirectionalLight* pLight = pLighting->pDirectionalLights[i];
        if (!pLight->IsSpecularCaster())
        {
            continue;
        }

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(42, 1);
        pRegs[42].SetVectorW(-pLight->m_vDirection, 0.0f);
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        const float fFactor = pLighting->pDirectionalFactor[i];
        lightConstants[2] = RedColorValue(pLight->m_color.r * fFactor, pLight->m_color.g * fFactor,
                                  pLight->m_color.b * fFactor, pLight->m_color.a * fFactor);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &lightConstants[0].r, 3);
        pItem->pPrim->Draw();
    }

    for (int i = 0; i < pLighting->numOmniLights; i++)
    {
        const RedOmniLight* pLight = pLighting->pOmniLights[i];
        if (!pLight->IsSpecularCaster())
        {
            continue;
        }

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(42, 1);
        pRegs[42].SetVectorW(pLight->m_pos, pLight->m_fRadiusInvSq);
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        lightConstants[2] = pLight->m_color;
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &lightConstants[0].r, 3);
        R0LightClip clip;
        clip.Sphere(pLight->m_pos, 1.0f / sqrtf(pLight->m_fRadiusInvSq));
        clip.Begin();
        const bool bR0F = R0IsFlash(pLight);
        if (!bR0F || !R0FlashSkip()) pItem->pPrim->Draw();
        if (bR0F) R0FlashEnd();
        clip.End();
    }

    for (int i = 0; i < pLighting->numSpotLights; i++)
    {
        const RedSpotLight* pLight = pLighting->pSpotLights[i];
        if (!pLight->IsSpecularCaster())
        {
            continue;
        }

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(42, 1);
        pRegs[42].SetVectorW(pLight->m_vPos, pLight->m_fRadiusInvSq);
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        lightConstants[2] = pLight->m_color;
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &lightConstants[0].r, 3);
        R0LightClip clip;
        clip.Sphere(pLight->m_vPos, 1.0f / sqrtf(pLight->m_fRadiusInvSq));
        clip.Begin();
        pItem->pPrim->Draw();
        clip.End();
    }
}

void pcSpecularLightingShader::PerVertexLighting(const RenderItem* pItem, unsigned int) const
{
    int iLight = 0;
    int iNumPasses = 0;
    const RedMaterial* pMaterial = pItem->pRootShader->m_material;
    const RedLightingState* pLighting = pItem->pLightingState;
    const int iMaxLights = MAX_LIGHTS_PER_STATE[pItem->uiShaderState];

    RedColorValue lightConstants[6];
    const float fScale = RedRenderer::GetLightingScale() * (pItem->tweakColor.a * kInv255);
    lightConstants[0] = pMaterial->specularColor * fScale;
    lightConstants[0].a = (pMaterial->materialFlags & 8) ? 1.0f : 0.0f;

    pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(42, 4);
    pRegs[42].SetFloats(0.0f, 0.0f, 0.0f, sqrtf(pMaterial->specularPower) * kfSpecularSizeInv);

    if (pMaterial->materialFlags & 0x80)
    {
        for (int i = 0; i < pLighting->numDirectionalLights; i++)
        {
            const RedDirectionalLight* pLight = pLighting->pDirectionalLights[i];
            if (!pLight->IsSpecularCaster())
            {
                continue;
            }

            const float fFactor = pLighting->pDirectionalFactor[i];
            ++iLight;
            lightConstants[1 + iLight] = pLight->m_color * fFactor;
            pRegs[42].component[iLight - 1] = 0.0f;
            pRegs[42 + iLight].SetVectorW(-pLight->m_vDirection, 0.0f);

            if (iLight >= iMaxLights)
            {
                RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &lightConstants[0].r, iMaxLights + 2);
                pItem->pPrim->Draw();
                pRegs = RedRenderer::pcLockVertexShaderConstants(42, 4);
                iLight = 0;
                iNumPasses++;
            }
        }

        for (int i = 0; i < pLighting->numOmniLights; i++)
        {
            const RedOmniLight* pLight = pLighting->pOmniLights[i];
            if (!pLight->IsSpecularCaster())
            {
                continue;
            }

            ++iLight;
            lightConstants[1 + iLight] = pLight->m_color;
            pRegs[42].component[iLight - 1] = 0.0f;
            pRegs[42 + iLight].SetVectorW(pLight->m_pos, pLight->m_fRadiusInvSq);

            if (iLight >= iMaxLights)
            {
                RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &lightConstants[0].r, iMaxLights + 2);
                pItem->pPrim->Draw();
                pRegs = RedRenderer::pcLockVertexShaderConstants(42, 4);
                iLight = 0;
                iNumPasses++;
            }
        }

        for (int i = 0; i < pLighting->numSpotLights; i++)
        {
            const RedSpotLight* pLight = pLighting->pSpotLights[i];
            if (!pLight->IsSpecularCaster())
            {
                continue;
            }

            ++iLight;
            lightConstants[1 + iLight] = pLight->m_color;
            pRegs[42].component[iLight - 1] = 0.0f;
            pRegs[42 + iLight].SetVectorW(pLight->m_vPos, pLight->m_fRadiusInvSq);

            if (iLight >= iMaxLights)
            {
                RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &lightConstants[0].r, iMaxLights + 2);
                pItem->pPrim->Draw();
                pRegs = RedRenderer::pcLockVertexShaderConstants(42, 4);
                iLight = 0;
                iNumPasses++;
            }
        }
    }

    unsigned int uiSpotStage = 0;
    if (pMaterial->materialFlags & 0x100)
    {
        if (pMaterial->envMapHash)
        {
            ++iLight;
            lightConstants[1 + iLight] = RedColorValue::WHITE;
            pRegs[42].component[iLight - 1] = 1.0f;
            uiSpotStage = iLight;
            RedRenderer::pcSetTexture(iLight, RedTexture::Find(pMaterial->envMapHash));
            RedRenderer::pcSetTextureStageState(iLight, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        }
        else if (pLighting->pEnvMap)
        {
            ++iLight;
            lightConstants[1 + iLight] = RedColorValue::WHITE;
            pRegs[42].component[iLight - 1] = 1.0f;
            uiSpotStage = iLight;
            RedRenderer::pcSetTexture(iLight, pLighting->pEnvMap);
            RedRenderer::pcSetTextureStageState(iLight, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        }
    }

    RedRenderer::pcUnlockVertexShaderConstants(pRegs);
    if (iLight > 0 || iNumPasses == 0)
    {
        for (int i = iLight; i < iMaxLights; i++)
        {
            lightConstants[2 + i] = RedColorValue::BLACK;
        }
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &lightConstants[0].r, iMaxLights + 2);
        pItem->pPrim->Draw();
    }

    RedRenderer::pcSetTexture(uiSpotStage, RedTexture::Find(s_uiSpecularSpotMapHash));
    RedRenderer::pcSetTextureStageState(uiSpotStage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
}

void pcSpecularLightingShader::Render_Prog1(const RenderItem* pItem, unsigned int uiPass) const
{
    RedRenderer::pcLoadFormat(pItem->pPrim->m_vertexFormat);

    const RedMaterial* pMaterial = pItem->pRootShader->m_material;
    RedRenderer::pcSetCullMode((pMaterial->materialFlags & 0x10000) ? PCREDCULL_NONE : PCREDCULL_BACK);

    if (pMaterial->bumpMapHash && RedRenderer::pcGetRenderOptions().bumpMapping)
    {
        RedRenderer::pcSetTexture(0, RedTexture::Find(pMaterial->bumpMapHash));
        const RedTextureTransform& transform = (pMaterial->materialFlags & 0x800)
                                                   ? pMaterial->detailTexTransform
                                                   : pMaterial->diffuseTexTransform;
        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(40, 2);
        const float f20 = transform(2, 0);
        const float f10 = transform(1, 0);
        const float f00 = transform(0, 0);
        pRegs[40].component[0] = f00;
        pRegs[40].component[1] = f10;
        pRegs[40].component[2] = 0.0f;
        pRegs[40].component[3] = f20;
        const float f21 = transform(2, 1);
        const float f11 = transform(1, 1);
        const float f01 = transform(0, 1);
        pRegs[41].component[0] = f01;
        pRegs[41].component[1] = f11;
        pRegs[41].component[2] = 0.0f;
        pRegs[41].component[3] = f21;
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        PerPixelLighting(pItem, uiPass);
    }
    else
    {
        const unsigned int uiDiffuseMap = pItem->pShadingState
                                              ? pItem->pShadingState->GetIntParam(0x891891e9  )
                                              : pMaterial->diffuseMapHash;
        RedRenderer::pcSetTexture(0, RedTexture::Find(uiDiffuseMap));
        const RedTextureTransform& transform = pMaterial->diffuseTexTransform;
        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(40, 2);
        const float f20 = transform(2, 0);
        const float f10 = transform(1, 0);
        const float f00 = transform(0, 0);
        pRegs[40].component[0] = f00;
        pRegs[40].component[1] = f10;
        pRegs[40].component[2] = 0.0f;
        pRegs[40].component[3] = f20;
        const float f21 = transform(2, 1);
        const float f11 = transform(1, 1);
        const float f01 = transform(0, 1);
        pRegs[41].component[0] = f01;
        pRegs[41].component[1] = f11;
        pRegs[41].component[2] = 0.0f;
        pRegs[41].component[3] = f21;
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        PerVertexLighting(pItem, uiPass);
    }
}

unsigned int pcSpecularLightingShader::s_uiRenderTypeHash = PblHash("specularlighting");

pcSpecularLightingShader pcSpecularLightingShader::s_Factory;

pcRedShaderDef pcSpecularLightingShader::s_shaderDef("specularlighting_shader.xml");

unsigned int g_pcSpecularLightingShader;

static unsigned int s_uiLightVolumeMapHash = PblHash("attenuation_volume");

static unsigned int s_uiNormalizationCubeMapHash = PblHash("cube_normalizationmap");

static const float kfSpecPowerDefault = 32.0f;

static float kfSpecSizeInvDefault = sqrtf(kfSpecPowerDefault) * kfSpecularSizeInv;
