extern "C" void Stage2Log(const char*, ...);
#include <string.h>
#include <d3dx9math.h>

#include "pcWaterShader.h"

#include "PebbleFL/Common/PblChunk.h"
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/RedAmbientLight.h"
#include "PebbleFL/Common/PblMath.h"
#include <math.h>

void __cdecl PblTraceP(const char* Format, ...);

class PblMatrix;
extern PblMatrix gMatrixIdentity;

unsigned int pcWaterShader::s_uiID;
pcRedShader::GetStateFuncT pcWaterShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcWaterShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcWaterShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcWaterShader::RenderFuncArray[MAX_PIPELINES];

pcRedShaderDef pcWaterShader::s_shaderDef("water_shader.xml");

bool pcWaterShader::s_specularEnable = true;
PblVector3 pcWaterShader::s_vSpecularDirection(1.0f, 0.0f, 0.0f);
RedColorValue pcWaterShader::s_refractionColor(1.0f, 1.0f, 1.0f, 1.0f);
RedColorValue pcWaterShader::s_reflectionColor(1.0f, 1.0f, 1.0f, 1.0f);
RedColorValue pcWaterShader::s_fresnelMinMax(0.0f, 0.0f, 0.0f, 1.0f);

static unsigned int kuiCubeNormalizationMap = PblHash("cube_normalizationmap");

static unsigned int kuiLinearRamp = PblHash("linear_ramp");

static D3DXMATRIXA16 _IdentityMatrix;

static D3DMATERIAL9 s_d3dMat;

bool s_projectedBumpEnv;

pcWaterShader::pcWaterShader()
{

    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcWaterShader::pcWaterShader(unsigned int uiFlags,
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

void pcWaterShader::Begin_Fixed(unsigned int uiState, unsigned int uiPass) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

    switch (uiState)
    {
    case 0:
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                      D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                          D3DCOLORWRITEENABLE_BLUE);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        break;

    case 1:
    case 2:
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

        if (uiPass == 0)
        {
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            RedRenderer::pcSetTexture(1, RedTexture::Find(kuiLinearRamp));
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXCOORDINDEX,
                                                D3DTSS_TCI_CAMERASPACEPOSITION);
            RedRenderer::pcFFSetTextureTransform(
                1, RedRenderer::pcGetNearSceneFadeTextureTransform());
            RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                          D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                              D3DCOLORWRITEENABLE_BLUE);
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
        else if (uiPass == 1)
        {
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 0);
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
            RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
            RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);
            RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_SPECULAR);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_BLENDFACTORALPHA);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
        else
        {
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
            RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
            RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_ADD);
            RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                          D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                              D3DCOLORWRITEENABLE_BLUE);
            RedRenderer::pcSetRenderState(D3DRS_SPECULARENABLE, TRUE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_SPECULAR);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
        break;
    }
}

void pcWaterShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

void pcWaterShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcWaterShader::End_Prog1(unsigned int, unsigned int) const
{
    RedRenderer::pcSetTexture(0, 0);
    RedRenderer::pcSetTexture(1, 0);
    RedRenderer::pcSetTexture(2, 0);
    RedRenderer::pcSetTexture(3, 0);
}

void pcWaterShader::End_Prog2(unsigned int, unsigned int) const
{
}

unsigned int pcWaterShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcWaterShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_POSTSHADOW;
}

unsigned int pcWaterShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

pcRedShaderDef* pcWaterShader::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcWaterShader::GetState_Fixed(const RenderItem*) const
{
    if (RedRenderer::pcIsNearScene())
    {
        if (s_specularEnable && RedRenderer::pcGetRenderOptions().waterQuality == QUALITY_HIGH)
        {
            return 2;
        }
        return 1;
    }
    return 0;
}

unsigned int pcWaterShader::GetState_Prog1(const RenderItem*) const
{
    if (RedRenderer::pcGetRenderOptions().waterQuality == QUALITY_LOW)
    {
        return (s_specularEnable ? 0 : 1) + 8;
    }
    if (!m_projectedNormalMap || !RedRenderer::pcIsNearScene())
    {
        return (s_specularEnable ? 0 : 1) + 4;
    }
    if (!s_projectedBumpEnv ||
        RedRenderer::pcGetRenderOptions().waterQuality == QUALITY_MEDIUM)
    {
        return (s_specularEnable ? 0 : 1) + 2;
    }
    return s_specularEnable ? 0 : 1;
}

unsigned int pcWaterShader::GetState_Prog2(const RenderItem*) const
{
    return m_projectedNormalMap ? 3 : 5;
}

void pcWaterShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[3] =
    {
        { 1, { 0x42, 0x00, 0x00, 0x00 } },
        { 1, { 0x41, 0x41, 0x00, 0x00 } },
        { 3, { 0x41, 0x41, 0x41, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0x10, 3, aFFStates);
}

void pcWaterShader::Render_Prog1(const RenderItem* pItem, unsigned int uiPass) const
{
    { static unsigned s_wl = 0; if ((s_wl++ % 300) < 2) Stage2Log("R0WATER prog1 state=%u pass=%u refr=%.2f,%.2f,%.2f,%.2f refl=%.2f,%.2f,%.2f,%.2f fres=%.2f,%.2f projN=%p reflMap=%p bump1=%p n1=%p", pItem->uiShaderState, uiPass,
        s_refractionColor.r, s_refractionColor.g, s_refractionColor.b, s_refractionColor.a, s_reflectionColor.r, s_reflectionColor.g, s_reflectionColor.b, s_reflectionColor.a, s_fresnelMinMax.r, s_fresnelMinMax.g,
        (void*)m_projectedNormalMap, (void*)m_reflectionMap, (void*)m_bumpMap1, (void*)m_normalMap1); }
    { static unsigned s_bf = 0; if (m_bumpMap1 && (s_bf++ % 300) < 1) Stage2Log("R0WATERBUMP fmt=%08x tex=%p %ux%u", (unsigned)m_bumpMap1->m_format, (void*)m_bumpMap1->m_pTexture, m_bumpMap1->m_uiWidth, m_bumpMap1->m_uiHeight); }
    switch (pItem->uiShaderState)
    {
    case 0:
    case 1:
    case 2:
    case 3:
        if (uiPass == 1)
        {
            pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(43, 2);
            pRegs[43].SetFloats(m_bumpMapTransform1(0, 0), m_bumpMapTransform1(1, 0), 0.0f, m_bumpMapTransform1(2, 0));
            pRegs[44].SetFloats(m_bumpMapTransform1(0, 1), m_bumpMapTransform1(1, 1), 0.0f, m_bumpMapTransform1(2, 1));
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);

            RedRenderer::pcSetTexture(0, m_projectedNormalMap);
            RedRenderer::pcSetTexture(1, RedTexture::Find(kuiCubeNormalizationMap));
            RedRenderer::pcSetTexture(2, pItem->uiShaderState == 1 ? m_bumpMap1 : 0);
            RedRenderer::pcSetTexture(3, m_reflectionMap);
        }
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &s_refractionColor.r, 1);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(1, &s_reflectionColor.r, 1);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(2, &s_fresnelMinMax.r, 1);
        break;

    case 4:
    case 5:
    case 6:
    case 7:
        if (uiPass == 1)
        {
            pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(43, 4);
            pRegs[43].SetFloats(m_normalMapTransform1(0, 0), m_normalMapTransform1(1, 0), 0.0f, m_normalMapTransform1(2, 0));
            pRegs[44].SetFloats(m_normalMapTransform1(0, 1), m_normalMapTransform1(1, 1), 0.0f, m_normalMapTransform1(2, 1));
            pRegs[45].SetFloats(m_normalMapTransform2(0, 0), m_normalMapTransform2(1, 0), 0.0f, m_normalMapTransform2(2, 0));
            pRegs[46].SetFloats(m_normalMapTransform2(0, 1), m_normalMapTransform2(1, 1), 0.0f, m_normalMapTransform2(2, 1));
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);

            RedRenderer::pcSetTexture(0, m_normalMap1);
            RedRenderer::pcSetTexture(1, m_normalMap2);
            RedRenderer::pcSetTexture(2, RedTexture::Find(kuiCubeNormalizationMap));
            RedRenderer::pcSetTexture(3, m_reflectionMap);

            const float afBlend[4] = { m_normalMapBlend, m_normalMapBlend,
                                       m_normalMapBlend, m_normalMapBlend };
            RedRenderer::pcGetDevice()->SetPixelShaderConstantF(3, afBlend, 1);
        }
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &s_refractionColor.r, 1);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(1, &s_reflectionColor.r, 1);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(2, &s_fresnelMinMax.r, 1);
        break;

    case 8:
    case 9:
    {
        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(43, 8);
        pRegs[43].SetFloats(m_diffuseMapTransform1(0, 0), m_diffuseMapTransform1(1, 0), 0.0f, m_diffuseMapTransform1(2, 0));
        pRegs[44].SetFloats(m_diffuseMapTransform1(0, 1), m_diffuseMapTransform1(1, 1), 0.0f, m_diffuseMapTransform1(2, 1));
        pRegs[45].SetFloats(m_diffuseMapTransform2(0, 0), m_diffuseMapTransform2(1, 0), 0.0f, m_diffuseMapTransform2(2, 0));
        pRegs[46].SetFloats(m_diffuseMapTransform2(0, 1), m_diffuseMapTransform2(1, 1), 0.0f, m_diffuseMapTransform2(2, 1));
        pRegs[47].SetFloats(m_specularMaskTransform1(0, 0), m_specularMaskTransform1(1, 0), 0.0f, m_specularMaskTransform1(2, 0));
        pRegs[48].SetFloats(m_specularMaskTransform1(0, 1), m_specularMaskTransform1(1, 1), 0.0f, m_specularMaskTransform1(2, 1));
        pRegs[49].SetFloats(m_specularMaskTransform2(0, 0), m_specularMaskTransform2(1, 0), 0.0f, m_specularMaskTransform2(2, 0));
        pRegs[50].SetFloats(m_specularMaskTransform2(0, 1), m_specularMaskTransform2(1, 1), 0.0f, m_specularMaskTransform2(2, 1));
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        RedRenderer::pcSetTexture(0, 0);
        RedRenderer::pcSetTexture(1, m_diffuseMap2);
        RedRenderer::pcSetTexture(2, m_specularMask1);
        RedRenderer::pcSetTexture(3, m_specularMask2);

        const float afBlend[8] = { m_diffuseMapBlend, m_diffuseMapBlend,
                                   m_diffuseMapBlend, m_diffuseMapBlend,
                                   m_specularMaskBlend, m_specularMaskBlend,
                                   m_specularMaskBlend, m_specularMaskBlend };
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(3, afBlend, 2);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &s_refractionColor.r, 1);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(1, &s_reflectionColor.r, 1);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(2, &s_fresnelMinMax.r, 1);
        break;
    }
    }

    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();
}

void pcWaterShader::Render_Prog2(const RenderItem* pItem, unsigned int uiPass) const
{
    { static unsigned s_wl2 = 0; if ((s_wl2++ % 300) < 2) Stage2Log("R0WATER prog2 state=%u pass=%u", pItem->uiShaderState, uiPass); }
    if (pItem->uiShaderState == 3)
    {
        if (uiPass == 1)
        {
            pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(40, 4);
            const PblVector3 vLightDirection = -s_vSpecularDirection;
            pRegs[40].SetFloats(vLightDirection.x, vLightDirection.y, vLightDirection.z, 0.5f);
            pRegs[41].SetFloats(_IdentityMatrix._11, _IdentityMatrix._21, 0.0f, 1.0f);
            pRegs[42].SetFloats(_IdentityMatrix._12, _IdentityMatrix._22, 0.0f, 1.0f);
            pRegs[43].SetFloats(0.0f, 0.5f, -0.5f, 0.0f);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);

            RedRenderer::pcSetTexture(0, m_projectedNormalMap);
            RedRenderer::pcSetTexture(1, m_reflectionMap);

            const RedColorValue scale(0.03f, 0.03f, 0.03f, 0.03f);
            RedRenderer::pcGetDevice()->SetPixelShaderConstantF(7, &scale.r, 1);
        }
    }
    else if (pItem->uiShaderState == 5 && uiPass == 1)
    {
        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(40, 6);
        pRegs[40].SetVectorW(-s_vSpecularDirection, 32.0f);
        pRegs[41].SetFloats(0.0f, 0.5f, -0.5f, 0.0f);
        pRegs[42].SetFloats(m_normalMapTransform1(0, 0), m_normalMapTransform1(1, 0), 0.0f, m_normalMapTransform1(2, 0));
        pRegs[43].SetFloats(m_normalMapTransform1(0, 1), m_normalMapTransform1(1, 1), 0.0f, m_normalMapTransform1(2, 1));
        pRegs[44].SetFloats(m_normalMapTransform2(0, 0), m_normalMapTransform2(1, 0), 0.0f, m_normalMapTransform2(2, 0));
        pRegs[45].SetFloats(m_normalMapTransform2(0, 1), m_normalMapTransform2(1, 1), 0.0f, m_normalMapTransform2(2, 1));
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        RedRenderer::pcSetTexture(0, m_normalMap1);
        RedRenderer::pcSetTexture(1, m_normalMap2);
        RedRenderer::pcSetTexture(2, m_reflectionMap);
        RedRenderer::pcSetTexture(3, RedTexture::Find(kuiCubeNormalizationMap));

        const RedColorValue blend(m_normalMapBlend, m_normalMapBlend,
                                  m_normalMapBlend, m_normalMapBlend);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(7, &blend.r, 1);
    }

    RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &s_refractionColor.r, 1);
    RedRenderer::pcGetDevice()->SetPixelShaderConstantF(1, &s_fresnelMinMax.r, 1);
    RedRenderer::pcGetDevice()->SetPixelShaderConstantF(4, &s_reflectionColor.r, 1);
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();
}

void pcWaterShader::SetBumpMap(RedTexture* pTex1, RedTextureTransform* pTransform1,
                               RedTexture* pTex2, RedTextureTransform* pTransform2,
                               float fBlend)
{
    m_bumpMap1 = pTex1;
    if (pTransform1)
    {
        m_bumpMapTransform1.m_bTransform = pTransform1->m_bTransform;
        if (m_bumpMapTransform1.m_bTransform)
        {
            memcpy(m_bumpMapTransform1.m_Transform, pTransform1->m_Transform,
                   sizeof(m_bumpMapTransform1.m_Transform));
        }
    }
    else
    {
        m_bumpMapTransform1.m_bTransform = 0;
    }

    m_bumpMap2 = pTex2;
    if (pTransform2)
    {
        m_bumpMapTransform2.m_bTransform = pTransform2->m_bTransform;
        if (m_bumpMapTransform2.m_bTransform)
        {
            memcpy(m_bumpMapTransform2.m_Transform, pTransform2->m_Transform,
                   sizeof(m_bumpMapTransform2.m_Transform));
        }
    }
    else
    {
        m_bumpMapTransform2.m_bTransform = 0;
    }

    m_bumpMapBlend = fBlend;
}

void pcWaterShader::SetDiffuseMap(RedTexture* pTex1, RedTextureTransform* pTransform1,
                                  RedTexture* pTex2, RedTextureTransform* pTransform2,
                                  float fBlend)
{
    m_diffuseMap1 = pTex1;
    if (pTransform1)
    {
        m_diffuseMapTransform1.m_bTransform = pTransform1->m_bTransform;
        if (m_diffuseMapTransform1.m_bTransform)
        {
            memcpy(m_diffuseMapTransform1.m_Transform, pTransform1->m_Transform,
                   sizeof(m_diffuseMapTransform1.m_Transform));
        }
    }
    else
    {
        m_diffuseMapTransform1.m_bTransform = 0;
    }

    m_diffuseMap2 = pTex2;
    if (pTransform2)
    {
        m_diffuseMapTransform2.m_bTransform = pTransform2->m_bTransform;
        if (m_diffuseMapTransform2.m_bTransform)
        {
            memcpy(m_diffuseMapTransform2.m_Transform, pTransform2->m_Transform,
                   sizeof(m_diffuseMapTransform2.m_Transform));
        }
    }
    else
    {
        m_diffuseMapTransform2.m_bTransform = 0;
    }

    m_diffuseMapBlend = fBlend;
}

void pcWaterShader::SetNormalMap(RedTexture* pTex1, RedTextureTransform* pTransform1,
                                 RedTexture* pTex2, RedTextureTransform* pTransform2,
                                 float fBlend)
{
    m_normalMap1 = pTex1;
    if (pTransform1)
    {
        m_normalMapTransform1.m_bTransform = pTransform1->m_bTransform;
        if (m_normalMapTransform1.m_bTransform)
        {
            memcpy(m_normalMapTransform1.m_Transform, pTransform1->m_Transform,
                   sizeof(m_normalMapTransform1.m_Transform));
        }
    }
    else
    {
        m_normalMapTransform1.m_bTransform = 0;
    }

    m_normalMap2 = pTex2;
    if (pTransform2)
    {
        m_normalMapTransform2.m_bTransform = pTransform2->m_bTransform;
        if (m_normalMapTransform2.m_bTransform)
        {
            memcpy(m_normalMapTransform2.m_Transform, pTransform2->m_Transform,
                   sizeof(m_normalMapTransform2.m_Transform));
        }
    }
    else
    {
        m_normalMapTransform2.m_bTransform = 0;
    }

    m_normalMapBlend = fBlend;
}

void pcWaterShader::SetSpecularMask(RedTexture* pTex1, RedTextureTransform* pTransform1,
                                    RedTexture* pTex2, RedTextureTransform* pTransform2,
                                    float fBlend)
{
    m_specularMask1 = pTex1;
    if (pTransform1)
    {
        m_specularMaskTransform1.m_bTransform = pTransform1->m_bTransform;
        if (m_specularMaskTransform1.m_bTransform)
        {
            memcpy(m_specularMaskTransform1.m_Transform, pTransform1->m_Transform,
                   sizeof(m_specularMaskTransform1.m_Transform));
        }
    }
    else
    {
        m_specularMaskTransform1.m_bTransform = 0;
    }

    m_specularMask2 = pTex2;
    if (pTransform2)
    {
        m_specularMaskTransform2.m_bTransform = pTransform2->m_bTransform;
        if (m_specularMaskTransform2.m_bTransform)
        {
            memcpy(m_specularMaskTransform2.m_Transform, pTransform2->m_Transform,
                   sizeof(m_specularMaskTransform2.m_Transform));
        }
    }
    else
    {
        m_specularMaskTransform2.m_bTransform = 0;
    }

    m_specularMaskBlend = fBlend;
}

pcRedShader* pcWaterShader::_Create(unsigned int uiFlags,
                                    const unsigned int* pParams,
                                    unsigned int uiNumParams,
                                    unsigned int uiMaterialFlags,
                                    const RedColor& color0,
                                    const RedColor& color1,
                                    float fArg7) const
{
    return new pcWaterShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                             color0, color1, fArg7);
}

void pcWaterShader::_Init(unsigned int uiFlags,
                          const unsigned int*,
                          unsigned int,
                          unsigned int,
                          const RedColor&,
                          const RedColor&,
                          float)
{
    m_normalMap1 = 0;
    m_normalMap2 = 0;
    m_normalMapTransform1.m_bTransform = 0;
    m_normalMapTransform2.m_bTransform = 0;
    m_bumpMap1 = 0;
    m_bumpMap2 = 0;
    m_bumpMapTransform1.m_bTransform = 0;
    m_bumpMapTransform2.m_bTransform = 0;
    m_specularMask1 = 0;
    m_specularMask2 = 0;
    m_specularMaskTransform1.m_bTransform = 0;
    m_specularMaskTransform2.m_bTransform = 0;
    m_diffuseMap1 = 0;
    m_diffuseMap2 = 0;
    m_diffuseMapTransform1.m_bTransform = 0;
    m_diffuseMapTransform2.m_bTransform = 0;
    m_reflectionMap = 0;
    m_projectedNormalMap = 0;
    m_pVertexFormat = pcRedVertexFormat::Create(uiFlags, 0x222);
}

void pcWaterShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcWaterShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcWaterShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcWaterShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcWaterShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcWaterShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcWaterShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcWaterShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcWaterShader::Render_Prog1);

    GetStateFuncArray[PIPELINE_PROG2] =
        (GetStateFuncT)(&pcWaterShader::GetState_Prog2);
    BeginFuncArray[PIPELINE_PROG2] =
        (BeginFuncT)(&pcWaterShader::Begin_Prog2);
    EndFuncArray[PIPELINE_PROG2] =
        (EndFuncT)(&pcWaterShader::End_Prog2);
    RenderFuncArray[PIPELINE_PROG2] =
        (RenderFuncT)(&pcWaterShader::Render_Prog2);
}

void pcWaterShader::_Read(PblFileChunk& chunk) const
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

void pcWaterShader::_StaticInit() const
{
    s_vSpecularDirection = PblVector3(1.0f, 0.0f, 0.0f);
    s_refractionColor = RedColorValue(1.0f, 1.0f, 1.0f, 1.0f);
    s_reflectionColor = RedColorValue(1.0f, 1.0f, 1.0f, 1.0f);
    s_fresnelMinMax = RedColorValue(0.0f, 0.0f, 0.0f, 1.0f);
    s_specularEnable = true;

    memset(&s_d3dMat, 0, sizeof(s_d3dMat));
    s_d3dMat.Power = 32.0f;
    s_d3dMat.Specular = *reinterpret_cast<const D3DCOLORVALUE*>(&RedColorValue::WHITE);

    s_projectedBumpEnv =
        !(RedRenderer::pcGetDeviceCaps().TextureCaps & D3DPTEXTURECAPS_NOPROJECTEDBUMPENV);
}

unsigned int pcWaterShader::s_uiRenderTypeHash = PblHash("Water");

pcWaterShader pcWaterShader::s_Factory;

void pcWaterShader::Begin_Prog2(unsigned int uiState, unsigned int uiPass) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

    if (uiState == 3 && uiPass != 0)
    {
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        if (uiPass == 1)
        {
            const PblVector3 vForward = RedRenderer::GetCamera()->GetMatrix().GetZAxis();
            PblMatrix mFacing = gMatrixIdentity;
            PblMatrix mScaled = gMatrixIdentity;
            const float fAngle = (float)atan2((double)vForward.z, (double)vForward.x) - PblMath::fHalfPi;
            mFacing.RotateZ(fAngle);
            mScaled.Scale(0.03f, 0.03f, 0.03f);
            _IdentityMatrix = D3DXMATRIXA16(&(mScaled * mFacing).m[0][0]);
        }
        return;
    }

    if (uiPass == 0)
    {
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_MODULATE);
        return;
    }
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
}

void pcWaterShader::Begin_Prog1(unsigned int uiState, unsigned int uiPass) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, uiPass == 0);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE,
                                  D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                      D3DCOLORWRITEENABLE_BLUE);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(2, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(3, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

    switch (uiState)
    {
    case 2: case 3: case 6: case 7:
        if (uiPass == 0)
        {
            RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
            RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
            break;
        }
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
        RedRenderer::pcSetTextureStageState(3, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
        if (uiState == 3)
        {
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        }
        else
        {
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
        }
        break;

    case 0: case 1: case 4: case 5:
        if (uiPass == 0)
        {
            RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
            RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
            break;
        }
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
        RedRenderer::pcSetTextureStageState(3, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
        RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        if (uiState == 1)
        {
            const PblVector3 vFacing = RedRenderer::GetCamera()->GetMatrix().GetZAxis();
            PblMatrix mFacing(gMatrixIdentity);
            PblMatrix mScaled(gMatrixIdentity);
            const float fAngle = (float)atan2((double)vFacing.z, (double)vFacing.x) - PblMath::fHalfPi;
            D3DXMATRIXA16 mStep;
            D3DXMatrixMultiply((D3DXMATRIX*)&mFacing, (D3DXMATRIX*)&mFacing, D3DXMatrixRotationZ(&mStep, fAngle));
            D3DXMatrixMultiply((D3DXMATRIX*)&mScaled, (D3DXMATRIX*)&mScaled,
                               D3DXMatrixScaling(&mStep, 0.03f, 0.03f, 0.03f));
            PblMatrix mResult;
            D3DXMatrixMultiply((D3DXMATRIX*)&mResult, (D3DXMATRIX*)&mScaled, (D3DXMATRIX*)&mFacing);
            _IdentityMatrix = reinterpret_cast<const D3DXMATRIX&>(mResult);

            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);

            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            float fBump = _IdentityMatrix._11;
            RedRenderer::pcSetTextureStageState(3, D3DTSS_BUMPENVMAT00, *(DWORD*)&fBump);
            fBump = _IdentityMatrix._21;
            RedRenderer::pcSetTextureStageState(3, D3DTSS_BUMPENVMAT10, *(DWORD*)&fBump);
            fBump = _IdentityMatrix._12;
            RedRenderer::pcSetTextureStageState(3, D3DTSS_BUMPENVMAT01, *(DWORD*)&fBump);
            fBump = _IdentityMatrix._22;
            RedRenderer::pcSetTextureStageState(3, D3DTSS_BUMPENVMAT11, *(DWORD*)&fBump);
        }
        else
        {
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
        }
        break;

    case 8: case 9:
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        RedRenderer::pcSetTextureStageState(3, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        break;
    }

    pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(40, 3);
    pRegs[40].SetFloats(0.0f, 0.5f, -0.5f, 0.0f);
    const float fStart = RedRenderer::GetCamera()->GetZoom() * FLRenderer::GetNearSceneFadeStart();
    const float fEnd = RedRenderer::GetCamera()->GetZoom() * FLRenderer::GetNearSceneFadeEnd();
    bool bFade = false;
    if (fStart > 0.0f && fEnd > fStart)
    {
        const float fScale = 1.0f / (fEnd - fStart);
        if (RedRenderer::pcIsNearScene())
        {
            pRegs[41].component[2] = -fScale;
            pRegs[41].component[3] = fScale * fEnd;
            bFade = true;
        }
    }
    if (!bFade)
    {
        pRegs[41].component[3] = 1.0f;
        pRegs[41].component[2] = 0.0f;
    }
    pRegs[42].SetVectorW(-s_vSpecularDirection, 32.0f);
    RedRenderer::pcUnlockVertexShaderConstants(pRegs);
}

static PblMatrix WaterTextureMatrix(const RedTextureTransform& t)
{
    PblMatrix m;
    m.m[0][0] = t(0, 0); m.m[0][1] = t(0, 1); m.m[0][2] = 0.0f; m.m[0][3] = 0.0f;
    m.m[1][0] = t(1, 0); m.m[1][1] = t(1, 1); m.m[1][2] = 0.0f; m.m[1][3] = 0.0f;
    m.m[2][0] = t(2, 0); m.m[2][1] = t(2, 1); m.m[2][2] = 0.0f; m.m[2][3] = 0.0f;
    m.m[3][0] = 0.0f;    m.m[3][1] = 0.0f;    m.m[3][2] = 0.0f; m.m[3][3] = 1.0f;
    return m;
}

void pcWaterShader::Render_Fixed(const RenderItem* pItem, unsigned int uiPass) const
{
    const RedColor refraction((unsigned char)(int)(s_refractionColor.r * 255.0f),
                              (unsigned char)(int)(s_refractionColor.g * 255.0f),
                              (unsigned char)(int)(s_refractionColor.b * 255.0f),
                              (unsigned char)(int)(s_refractionColor.a * 255.0f));
    const RedColor color = pItem->tweakColor * refraction;

    const RedColorValue diffuse(color);
    s_d3dMat.Diffuse.r = diffuse.r;
    s_d3dMat.Diffuse.g = diffuse.g;
    s_d3dMat.Diffuse.b = diffuse.b;
    s_d3dMat.Diffuse.a = diffuse.a;
    s_d3dMat.Ambient = s_d3dMat.Diffuse;
    RedRenderer::pcGetDevice()->SetMaterial(&s_d3dMat);

    if (uiPass == 0)
    {
        const D3DXMATRIXA16 m(m_diffuseMapTransform2(0, 0), m_diffuseMapTransform2(0, 1), 0.0f, 0.0f,
                              m_diffuseMapTransform2(1, 0), m_diffuseMapTransform2(1, 1), 0.0f, 0.0f,
                              m_diffuseMapTransform2(2, 0), m_diffuseMapTransform2(2, 1), 0.0f, 0.0f,
                              0.0f, 0.0f, 0.0f, 1.0f);
        RedRenderer::pcSetTexture(0, m_diffuseMap2);
        RedRenderer::pcFFSetTextureTransform(0, reinterpret_cast<const PblMatrix&>(m));
        const RedColorValue blendValue(m_diffuseMapBlend, m_diffuseMapBlend, m_diffuseMapBlend, m_diffuseMapBlend);
        const RedColor blend((unsigned char)(int)(blendValue.r * 255.0f),
                             (unsigned char)(int)(blendValue.g * 255.0f),
                             (unsigned char)(int)(blendValue.b * 255.0f),
                             (unsigned char)(int)(blendValue.a * 255.0f));
        RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, blend.GetARGB());
    }

    if (uiPass == 1)
    {
        const PblVector4 vTranslation(0.0f, 0.0f, 0.0f, 1.0f);
        const PblMatrix m1(PblVector4(m_specularMaskTransform1(0, 0), m_specularMaskTransform1(0, 1), 0.0f, 0.0f),
                           PblVector4(m_specularMaskTransform1(1, 0), m_specularMaskTransform1(1, 1), 0.0f, 0.0f),
                           PblVector4(m_specularMaskTransform1(2, 0), m_specularMaskTransform1(2, 1), 0.0f, 0.0f),
                           vTranslation);
        const PblMatrix m2(PblVector4(m_specularMaskTransform2(0, 0), m_specularMaskTransform2(0, 1), 0.0f, 0.0f),
                           PblVector4(m_specularMaskTransform2(1, 0), m_specularMaskTransform2(1, 1), 0.0f, 0.0f),
                           PblVector4(m_specularMaskTransform2(2, 0), m_specularMaskTransform2(2, 1), 0.0f, 0.0f),
                           vTranslation);
        RedRenderer::pcSetTexture(0, m_specularMask1);
        RedRenderer::pcSetTexture(1, m_specularMask2);
        RedRenderer::pcFFSetTextureTransform(0, m1);
        RedRenderer::pcFFSetTextureTransform(1, m2);
        RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR,
            (unsigned int)(unsigned char)(int)(m_specularMaskBlend * 255.0f) << 24);
    }
    else
    {
        const RedColorValue& ambient = RedLight::GetGlobalAmbientLight()->m_color;
        const RedColor ambientColor((unsigned char)(int)(ambient.r * 255.0f),
                                    (unsigned char)(int)(ambient.g * 255.0f),
                                    (unsigned char)(int)(ambient.b * 255.0f),
                                    (unsigned char)(int)(ambient.a * 255.0f));
        RedRenderer::pcSetRenderState(D3DRS_AMBIENT, ambientColor.GetARGB());
        RedRenderer::pcGetDevice()->LightEnable(0, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_LIGHTING, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, FALSE);
    }

    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();
    RedRenderer::pcGetDevice()->LightEnable(0, FALSE);
}

unsigned int g_pcWaterShader;
