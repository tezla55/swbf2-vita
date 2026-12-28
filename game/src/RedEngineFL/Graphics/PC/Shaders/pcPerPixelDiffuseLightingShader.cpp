#include <string.h>
#include "pcPerPixelDiffuseLightingShader.h"
extern "C" int g_r0FogTwice;

#include "PebbleFL/Common/PblChunk.h"

#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/RedMaterial.h"
#include "RedEngineFL/Graphics/RedTextureTransform.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Graphics/RedAmbientLight.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"
#include "RedEngineFL/Graphics/RedOmniLight.h"
#include "RedEngineFL/Graphics/RedSpotLight.h"
#include "r0_lightclip.h"

void __cdecl PblTraceP(const char* Format, ...);

static unsigned int s_uiDefaultSpotLightMapHash = PblHash("default_spotlight");

static unsigned int s_uiLightVolumeMapHash = PblHash("attenuation_volume");

static unsigned int s_uiNormalizationCubeMapHash = PblHash("cube_normalizationmap");

static const unsigned int MAX_LIGHTS_PER_STATE[24] =
{
    3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1,
};

unsigned int pcPerPixelDiffuseLightingShader::s_uiID;
pcRedShader::GetStateFuncT pcPerPixelDiffuseLightingShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcPerPixelDiffuseLightingShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcPerPixelDiffuseLightingShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcPerPixelDiffuseLightingShader::RenderFuncArray[MAX_PIPELINES];

pcPerPixelDiffuseLightingShader::pcPerPixelDiffuseLightingShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcPerPixelDiffuseLightingShader::pcPerPixelDiffuseLightingShader(unsigned int uiFlags,
                                                                 const unsigned int* pParams,
                                                                 unsigned int uiNumParams,
                                                                 unsigned int uiMaterialFlags,
                                                                 const RedColor& color0,
                                                                 const RedColor& color1,
                                                                 float fSpecularPower)
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

void pcPerPixelDiffuseLightingShader::Begin_Fixed(unsigned int, unsigned int) const
{
}

void pcPerPixelDiffuseLightingShader::Begin_Prog1(unsigned int uiState, unsigned int uiPass) const
{
    if (uiPass == 0)
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                      D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                          D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                      D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                          D3DCOLORWRITEENABLE_BLUE);
    }
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
    RedRenderer::pcSetRenderState(D3DRS_ALPHAREF, 0x7f);

    if (uiState >= 6)
    {
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    }
    else
    {
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
    }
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
}

void pcPerPixelDiffuseLightingShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

void pcPerPixelDiffuseLightingShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcPerPixelDiffuseLightingShader::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcPerPixelDiffuseLightingShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcPerPixelDiffuseLightingShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_OPAQUE;
}

unsigned int pcPerPixelDiffuseLightingShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

unsigned int pcPerPixelDiffuseLightingShader::GetState_Fixed(const RenderItem*) const
{
    return 0;
}

unsigned int pcPerPixelDiffuseLightingShader::GetState_Prog1(const RenderItem* pItem) const
{
    const RedLightingState* pLighting = pItem->pLightingState;
    const RedMaterial* pMaterial = pItem->pRootShader->m_material;

    int iNumLights = pLighting->numDirectionalLights + pLighting->numOmniLights;
    if (iNumLights == 0)
    {
        iNumLights = 1;
    }
    int iState = 3 - iNumLights;
    if (iState < 0)
    {
        iState = 0;
    }

    if (pMaterial->materialFlags & 0x10000000)
    {
        iState += 12;
    }
    if (pMaterial->bumpMapHash)
    {
        iState += 6;
    }
    if (pLighting->pProjectedLight || pLighting->numSpotLights)
    {
        iState += 3;
    }
    return iState;
}

pcRedShaderDef* pcPerPixelDiffuseLightingShader::GetShaderDef() const
{
    return &s_shaderDef;
}

void pcPerPixelDiffuseLightingShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[2] =
    {
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
        { 1, { 0x21, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0x28, 2, aFFStates);
}

void pcPerPixelDiffuseLightingShader::Render_Fixed(const RenderItem*, unsigned int) const
{
}

void pcPerPixelDiffuseLightingShader::Render_Prog1(const RenderItem* pItem, unsigned int uiPass) const
{
    RedRenderer::pcLoadFormat(pItem->pPrim->m_vertexFormat);

    const RedMaterial* pMaterial = pItem->pRootShader->m_material;
    if (pMaterial->bumpMapHash)
    {
        RedRenderer::pcSetTexture(0, RedTexture::Find(pMaterial->bumpMapHash));
        const RedTextureTransform& transform = (pMaterial->materialFlags & 0x800)
                                                   ? pMaterial->detailTexTransform
                                                   : pMaterial->diffuseTexTransform;
        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(40, 2);
        const float fTx = transform(2, 0);
        const float fYx = transform(1, 0);
        const float fXx = transform(0, 0);
        pRegs[40].component[0] = fXx;
        pRegs[40].component[1] = fYx;
        pRegs[40].component[2] = 0.0f;
        pRegs[40].component[3] = fTx;
        const float fTy = transform(2, 1);
        const float fYy = transform(1, 1);
        const float fXy = transform(0, 1);
        pRegs[41].component[0] = fXy;
        pRegs[41].component[1] = fYy;
        pRegs[41].component[2] = 0.0f;
        pRegs[41].component[3] = fTy;
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
    }
    else
    {
        RedRenderer::pcSetTexture(0, RedTexture::Find(s_uiNormalizationCubeMapHash));
    }

    if (pMaterial->materialFlags & 2)
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    }
    RedRenderer::pcSetCullMode((pMaterial->materialFlags & 0x10000) ? PCREDCULL_NONE : PCREDCULL_BACK);

    const RedLightingState* pLighting = pItem->pLightingState;
    int iLight = 0;
    int iNumPasses = 0;
    R0LightClip clip;
    bool bR0Flash = true;
    const bool bVertexLit = (pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF & 0x100) != 0;
    const int iMaxLights = MAX_LIGHTS_PER_STATE[pItem->uiShaderState];
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, (pItem->flags & 0x20) == 0);

    RedColorValue colors[3];
    const RedColorValue& black = RedColorValue::BLACK;

    if (uiPass == 0)
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        if (g_r0FogTwice) RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_NORMAL);
        else RedRenderer::SetMultiplicativeFog(2);

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(19, 8);
        if (!bVertexLit)
        {
            const RedAmbientLight* pAmbient =
                &pLighting->ambientLight;
            const RedColorValue& top = pAmbient->m_topColor;
            pRegs[19].component[0] = top.r;
            pRegs[19].component[1] = top.g;
            pRegs[19].component[2] = top.b;
            pRegs[19].component[3] = 1.0f;
            pRegs[20].component[0] = pAmbient->m_bottomColor.r;
            pRegs[20].component[1] = pAmbient->m_bottomColor.g;
            pRegs[20].component[2] = pAmbient->m_bottomColor.b;
            pRegs[20].component[3] = pAmbient->m_bottomColor.a;
        }
        else
        {
            pRegs[19].component[0] = black.r;
            pRegs[19].component[1] = black.g;
            pRegs[19].component[2] = black.b;
            pRegs[19].component[3] = 1.0f;
            pRegs[20].component[0] = black.r;
            pRegs[20].component[1] = black.g;
            pRegs[20].component[2] = black.b;
            pRegs[20].component[3] = black.a;
        }

        for (int i = 0; i < pLighting->numDirectionalLights; i++)
        {
            const RedDirectionalLight* pLight = pLighting->pDirectionalLights[i];
            if (pLight->m_uiProjTexHash)
            {
                continue;
            }
            if (pLight->IsStatic() && bVertexLit)
            {
                continue;
            }

            const float fFactor = pLighting->pDirectionalFactor[i];
            colors[iLight] = RedColorValue(pLight->m_color.r * fFactor, pLight->m_color.g * fFactor,
                                           pLight->m_color.b * fFactor, pLight->m_color.a * fFactor);
            pRegs[21 + 2 * iLight].component[0] = pLight->m_vDirection.x;
            pRegs[21 + 2 * iLight].component[1] = pLight->m_vDirection.y;
            pRegs[21 + 2 * iLight].component[2] = pLight->m_vDirection.z;
            pRegs[21 + 2 * iLight].component[3] = 0.0f;
            pRegs[22 + 2 * iLight].SetFloats(1.0f, 0.0f, 0.0f, 1.0f);
            iLight++;
            clip.Full(); bR0Flash = false;
            RedRenderer::pcSetTexture(iLight, RedTexture::Find(s_uiNormalizationCubeMapHash));

            if (iLight >= iMaxLights)
            {
                RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &colors[0].r, iMaxLights);
                if (iNumPasses == 0) clip.Full();
                clip.Begin();
                pItem->pPrim->Draw();
                clip.End();
                bR0Flash = true;
                RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
                RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_ADD);
                pRegs = RedRenderer::pcLockVertexShaderConstants(19, 8);
                pRegs[19].component[0] = black.r;
                pRegs[19].component[1] = black.g;
                pRegs[19].component[2] = black.b;
                pRegs[19].component[3] = 0.0f;
                iLight = 0;
                iNumPasses++;
            }
        }

        for (int i = 0; i < pLighting->numOmniLights; i++)
        {
            const RedOmniLight* pLight = pLighting->pOmniLights[i];
            if (pLight->m_uiProjTexHash)
            {
                continue;
            }
            if (pLight->IsStatic() && bVertexLit)
            {
                continue;
            }

            colors[iLight] = pLight->m_color;
            pRegs[21 + 2 * iLight].component[0] = pLight->m_pos.x;
            pRegs[21 + 2 * iLight].component[1] = pLight->m_pos.y;
            pRegs[21 + 2 * iLight].component[2] = pLight->m_pos.z;
            pRegs[21 + 2 * iLight].component[3] = 1.0f;
            pRegs[22 + 2 * iLight].SetFloats(pLight->m_fRadiusInv * 0.5f, 0.5f, 0.0f, 1.0f);
            iLight++;
            clip.Sphere(pLight->m_pos, 1.0f / pLight->m_fRadiusInv); if (!R0IsFlash(pLight)) bR0Flash = false;
            RedRenderer::pcSetTexture(iLight, RedTexture::Find(s_uiLightVolumeMapHash));

            if (iLight >= iMaxLights)
            {
                RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &colors[0].r, iMaxLights);
                if (iNumPasses == 0) clip.Full();
                const bool bR0F = iNumPasses && bR0Flash; bR0Flash = true;
                clip.Begin();
                if (!bR0F || !R0FlashSkip()) pItem->pPrim->Draw();
                if (bR0F) R0FlashEnd();
                clip.End();
                RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
                RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_ADD);
                pRegs = RedRenderer::pcLockVertexShaderConstants(19, 8);
                pRegs[19].component[0] = black.r;
                pRegs[19].component[1] = black.g;
                pRegs[19].component[2] = black.b;
                pRegs[19].component[3] = 0.0f;
                iLight = 0;
                iNumPasses++;
            }
        }

        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        if (iLight > 0 || iNumPasses == 0)
        {
            for (int i = iLight; i < iMaxLights; i++)
            {
                colors[i] = black;
            }
            RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &colors[0].r, iMaxLights);
            if (iNumPasses == 0) clip.Full();
            clip.Begin();
            R0FewLights few(GetShaderDef(), pItem->uiShaderState, iNumPasses ? iMaxLights - iLight : 0);
            const bool bR0F = iNumPasses && bR0Flash;
            if (!bR0F || !R0FlashSkip()) few.Draw(pItem->pPrim);
            if (bR0F) R0FlashEnd();
            clip.End();
        }
        return;
    }

    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_ADD);

    for (int i = 0; i < pLighting->numSpotLights; i++)
    {
        const RedSpotLight* pLight = pLighting->pSpotLights[i];
        if (pLight->IsStatic() && bVertexLit)
        {
            continue;
        }

        colors[0] = pLight->m_color;
        colors[0].a = (float)pLight->m_bBidirectional;

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(19, 9);
        pRegs[19].component[0] = black.r;
        pRegs[19].component[1] = black.g;
        pRegs[19].component[2] = black.b;
        pRegs[19].component[3] = 0.0f;
        pRegs[21].component[0] = pLight->m_vPos.x;
        pRegs[21].component[1] = pLight->m_vPos.y;
        pRegs[21].component[2] = pLight->m_vPos.z;
        pRegs[21].component[3] = 1.0f;
        pRegs[22].component[0] = pLight->m_fRadiusInv * 0.5f;
        pRegs[22].component[1] = 0.5f;
        pRegs[22].component[2] = 0.0f;
        pRegs[22].component[3] = 1.0f;
        pRegs[23].component[0] = pLight->m_vDirection.x;
        pRegs[23].component[1] = pLight->m_vDirection.y;
        pRegs[23].component[2] = pLight->m_vDirection.z;
        pRegs[23].component[3] = pLight->m_fRadiusInv * 0.5f;
        pRegs[24].SetMatrix4x4(pLight->GetProjectionMatrix());
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        RedRenderer::pcSetTexture(1, RedTexture::Find(s_uiLightVolumeMapHash));
        unsigned int uiSpotMapHash = pLight->m_uiProjTexHash;
        if (!uiSpotMapHash)
        {
            uiSpotMapHash = s_uiDefaultSpotLightMapHash;
        }
        RedRenderer::pcSetTexture(2, RedTexture::Find(uiSpotMapHash));
        RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &colors[0].r, 1);
        clip.Sphere(pLight->m_vPos, 1.0f / pLight->m_fRadiusInv);
        clip.Begin();
        pItem->pPrim->Draw();
        clip.End();
    }

    const RedLight* pProjected = pLighting->pProjectedLight;
    if (!pProjected)
    {
        return;
    }

    switch (pProjected->m_eType)
    {
    case RedLight::TYPE_DIRECTIONAL:
    {
        const RedDirectionalLight* pLight = (const RedDirectionalLight*)pProjected;
        colors[0] = pLight->m_color;
        colors[0].a = 1.0f;

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(19, 9);
        pRegs[19].component[0] = black.r;
        pRegs[19].component[1] = black.g;
        pRegs[19].component[2] = black.b;
        pRegs[19].component[3] = 0.0f;
        pRegs[21].component[0] = pLight->m_vDirection.x;
        pRegs[21].component[1] = pLight->m_vDirection.y;
        pRegs[21].component[2] = pLight->m_vDirection.z;
        pRegs[21].component[3] = 0.0f;
        pRegs[22].component[0] = 1.0f;
        pRegs[22].component[1] = 0.0f;
        pRegs[22].component[2] = 0.0f;
        pRegs[22].component[3] = 1.0f;
        pRegs[24].SetMatrix4x4(pLight->GetProjectionMatrix());
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        RedRenderer::pcSetTexture(1, RedTexture::Find(s_uiNormalizationCubeMapHash));
        RedRenderer::pcSetTexture(2, RedTexture::Find(pLight->m_uiProjTexHash));
        RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
        break;
    }

    case RedLight::TYPE_POINT:
    {
        const RedOmniLight* pLight = (const RedOmniLight*)pProjected;
        colors[0] = pLight->m_color;
        colors[0].a = 1.0f;

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(19, 9);
        pRegs[19].component[0] = black.r;
        pRegs[19].component[1] = black.g;
        pRegs[19].component[2] = black.b;
        pRegs[19].component[3] = 0.0f;
        pRegs[21].component[0] = pLight->m_pos.x;
        pRegs[21].component[1] = pLight->m_pos.y;
        pRegs[21].component[2] = pLight->m_pos.z;
        pRegs[21].component[3] = 1.0f;
        pRegs[22].component[0] = pLight->m_fRadiusInv * 0.5f;
        pRegs[22].component[1] = 0.5f;
        pRegs[22].component[2] = 0.0f;
        pRegs[22].component[3] = 1.0f;
        pRegs[24].SetMatrix4x4(pLight->GetProjectionMatrix());
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        RedRenderer::pcSetTexture(1, RedTexture::Find(s_uiLightVolumeMapHash));
        RedRenderer::pcSetTexture(2, RedTexture::Find(pLight->m_uiProjTexHash));
        RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        break;
    }

    default:
        return;
    }

    RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &colors[0].r, 1);
    if (pProjected->m_eType == RedLight::TYPE_POINT) clip.Sphere(((const RedOmniLight*)pProjected)->m_pos, 1.0f / ((const RedOmniLight*)pProjected)->m_fRadiusInv);
    else clip.Full();
    clip.Begin();
    pItem->pPrim->Draw();
    clip.End();
}

pcRedShader* pcPerPixelDiffuseLightingShader::_Create(unsigned int uiFlags,
                                                      const unsigned int* pParams,
                                                      unsigned int uiNumParams,
                                                      unsigned int uiMaterialFlags,
                                                      const RedColor& color0,
                                                      const RedColor& color1,
                                                      float fSpecularPower) const
{
    return new pcPerPixelDiffuseLightingShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                               color0, color1, fSpecularPower);
}

void pcPerPixelDiffuseLightingShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcPerPixelDiffuseLightingShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcPerPixelDiffuseLightingShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcPerPixelDiffuseLightingShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcPerPixelDiffuseLightingShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcPerPixelDiffuseLightingShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcPerPixelDiffuseLightingShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcPerPixelDiffuseLightingShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcPerPixelDiffuseLightingShader::Render_Prog1);
}

void pcPerPixelDiffuseLightingShader::_Read(PblFileChunk& chunk) const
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

unsigned int pcPerPixelDiffuseLightingShader::s_uiRenderTypeHash = PblHash("perpixeldiffuselighting");

pcPerPixelDiffuseLightingShader pcPerPixelDiffuseLightingShader::s_Factory;

pcRedShaderDef pcPerPixelDiffuseLightingShader::s_shaderDef("perpixeldiffuselighting_shader.xml");

unsigned int g_pcPerPixelDiffuseLightingShader;
