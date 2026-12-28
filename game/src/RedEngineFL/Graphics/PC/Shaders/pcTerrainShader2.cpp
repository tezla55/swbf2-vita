extern "C" void Stage2Log(const char* fmt, ...);
extern "C" int R0TraceOn();
#include "pcTerrainShader2.h"

#include <string.h>

#include "pcTerrainShader.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblVector.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Graphics/RedMaterial.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"

void __cdecl PblTraceP(const char* Format, ...);

unsigned int pcTerrainShader2::s_uiID;
pcRedShader::GetStateFuncT pcTerrainShader2::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcTerrainShader2::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcTerrainShader2::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcTerrainShader2::RenderFuncArray[MAX_PIPELINES];

unsigned int pcTerrainShader2::s_uiRenderTypeHash = PblHash("Terrain2");

pcRedShaderDef pcTerrainShader2::s_shaderDef("normal_terrain_shader.xml");

static float s_PipelineVersion = 1.1f;

static bool s_Enabled = true;

static bool bLightingEnable = true;

static bool sUseHighTierLighting = true;

static int sDetailTextureStageLimit = 8;

static unsigned int uiBumpLuminosityTextureHash_;

static pcRedVertexFormat* s_pVertexInputFormat;

static pcRedVertexFormat* s_pPosVertexInputFormat;

static pcRedVertexFormat* s_pPosNormalVertexInputFormat;

static pcRedVertexFormat* s_pFarVertexInputFormat;

static pcRedVertexFormat* s_pFFLayer0VertexInputFormat;

static pcRedVertexFormat* s_pFFLayerNVertexInputFormat;

static RedTexture* s_noiseTextures[16];

static RedTexture* s_diffuseTextures[16];

static RedTexture* s_bumpTextures[16];

static bool sForceSimpleLighting;

static bool sDrawNormals;

static PblVector4 s_ShadowMapTextureTransform[3];

static PblVector4 s_DiffuseTexTransform[16];

static PblVector4 s_BumpTexTransform[16];

static PblVector4 s_BumpLuminosityTextureTransform[2];

PblVector4 s_BumpSpecularTextureTransform[2];

PblVector4 s_UnreferencedTextureTransformA;

PblVector4 s_UnreferencedTextureTransformB;

static PblVector4 s_DetailTextureTransform[4][2];

static PblVector4 s_TextureTransform[16][2];

static PblVector4 s_NoiseTexTransform[16];

static RedMaterial s_material;

static RedTexture* s_pDetailTexture;

static RedTexture* s_apTextures[16];

static RedTexture* s_pShadowMapTexture;

static RedTexture* s_pNormalizationCubeMap;

static RedTexture* s_pLightVolumeMap;

static RedTexture* s_pBumpLuminosityTexture;

static float s_fDetailFadeDistance;

static float s_fStaticBumpFactor;

static unsigned int s_uiOptions;

static unsigned int s_uiShadowMapWrapMode;

static unsigned int s_ShaderDefResetWord;

static RedTexture* s_pNullDetailMap;

static RedTexture* s_pWhiteTexture;

static inline PblVector4 Splat(float f)
{
    PblVector4 v = { f, f, f, f };
    return v;
}

static inline const PblVector4 operator*(const PblVector4& a, const PblVector4& b)
{
    PblVector4 v = { a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w };
    return v;
}

pcTerrainShader2::pcTerrainShader2()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcTerrainShader2::pcTerrainShader2(unsigned int uiFlags,
                                   const unsigned int* pParams,
                                   unsigned int uiNumParams,
                                   unsigned int uiMaterialFlags,
                                   const RedColor& color0,
                                   const RedColor& color1,
                                   float fSpecularPower)
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
    _Init(uiFlags, pParams, uiNumParams, uiMaterialFlags, color0, color1, fSpecularPower);
}

void pcTerrainShader2::Begin_Fixed(unsigned int, unsigned int) const
{
}

void pcTerrainShader2::Begin_Prog1(unsigned int, unsigned int uiPass) const
{
    if (uiPass == 0)
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0xf);
        for (int i = 0; i < 4; i++)
        {
            RedRenderer::pcSetSamplerState(i, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        }
    }
    else if (uiPass == 1)
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
        for (int i = 0; i < 2; i++)
        {
            RedRenderer::pcSetSamplerState(i, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        }

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(41, 4);
        pRegs[41].SetVector(s_DetailTextureTransform[0][0]);
        pRegs[42].SetVector(s_DetailTextureTransform[0][1]);
        pRegs[43].SetVector(s_DetailTextureTransform[1][0]);
        pRegs[44].SetVector(s_DetailTextureTransform[1][1]);
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);

        RedRenderer::pcSetSamplerState(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(2, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);

        if (RedShadowMap::IsShadowMapEnabled())
        {
            RedRenderer::pcSetTexture(3, RedShadowMap::GetShadowMapTexture());
            RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSU, RedShadowMap::GetShadowMapWrapMode());
            RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSV, RedShadowMap::GetShadowMapWrapMode());
            RedRenderer::pcSetTextureStageState(3, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
            RedRenderer::pcSetSamplerState(3, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            RedRenderer::pcSetSamplerState(3, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            RedRenderer::pcSetSamplerState(3, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        }
        else
        {
            RedRenderer::pcSetTexture(3, s_pWhiteTexture);
        }
    }

    pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(39, 1);
    pRegs[39].SetColor(RedColorValue(RedColor::WHITE));
    RedRenderer::pcUnlockVertexShaderConstants(pRegs);

    RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_NORMAL);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
}

void pcTerrainShader2::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

RedShadingState* pcTerrainShader2::CreateShadingState() const
{
    return 0;
}

void pcTerrainShader2::End_Fixed(unsigned int, unsigned int) const
{
}

void pcTerrainShader2::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcTerrainShader2::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcTerrainShader2::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_OPAQUE;
}

unsigned int pcTerrainShader2::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

unsigned short pcTerrainShader2::GetShaderChain(pcRedShader** const ppOut,
                                                unsigned short,
                                                const RenderItem* pItem)
{
    if (!bLightingEnable || s_PipelineVersion >= 2.0f)
    {
        ppOut[0] = this;
        m_lightingInSeparatePass = false;
        return 1;
    }

    m_lightingInSeparatePass = false;
    const bool bSpecial = (pItem->flags & 0x10220010) != 0;
    sForceSimpleLighting = RedRenderer::pcGetRenderOptions().mGraphicsTier < 1;
    sUseHighTierLighting = RedRenderer::pcGetRenderOptions().mGraphicsTier > 1;
    if (sUseHighTierLighting && !sForceSimpleLighting && !bSpecial)
    {
        ppOut[0] = RedRenderer::pcGetSystemShader(SYSTEM_SHADER_PERPIXELDIFFUSELIGHTING);
        m_lightingInSeparatePass = true;
        ppOut[1] = this;
        return 2;
    }
    ppOut[0] = this;
    return 1;
}

pcRedShaderDef* pcTerrainShader2::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcTerrainShader2::GetState_Fixed(const RenderItem*) const
{
    return 0;
}

unsigned int pcTerrainShader2::GetState_Prog1(const RenderItem* pItem) const
{
    if (R0TraceOn()) Stage2Log("R0GS enter item=%p", (void*)pItem);
    const bool bShadow = RedShadowMap::IsShadowMapEnabled() && !(pItem->flags & 0x18020018);
    if (R0TraceOn()) Stage2Log("R0GS shadow=%d", (int)bShadow);
    const bool bProjected = pItem->pLightingState->pProjectedLight != 0
                            && !m_lightingInSeparatePass
                            && !(pItem->flags & 0x18020010);
    if (sDrawNormals)
    {
        if (R0TraceOn()) Stage2Log("R0GS ret 2");
        return 2;
    }
    if (!sForceSimpleLighting && bLightingEnable)
    {
        if (m_lightingInSeparatePass)
        {
            return 1;
        }
        if (bShadow || bProjected || (~(pItem->flags >> 17) & 1))
        {
            return 1;
        }
    }
    if (R0TraceOn()) Stage2Log("R0GS ret 0");
    return 0;
}

unsigned int pcTerrainShader2::GetZPrepassState() const
{
    return 0;
}

void pcTerrainShader2::InitFixedFunctionShaderDef() const
{
}

bool pcTerrainShader2::IsEnabled()
{
    if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED)
    {
        s_Enabled = false;
    }
    return s_Enabled;
}

void pcTerrainShader2::RenderZPrepass(const RenderItem* pItem) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_BACK);
    RedRenderer::pcLoadFormat(s_pPosVertexInputFormat);
    pItem->pPrim->Draw();
}

void pcTerrainShader2::Render_Fixed(const RenderItem*, unsigned int) const
{
}

void pcTerrainShader2::Render_Prog1(const RenderItem* pItem, unsigned int uiPass) const
{
    const unsigned int uiState = pItem->uiShaderState;
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    int iFogMode = 1;
    if (uiState)
    {
        iFogMode = 2;
    }
    if (m_lightingInSeparatePass)
    {
        ++iFogMode;
    }
    RedRenderer::SetMultiplicativeFog(iFogMode);

    if (uiPass == 0)
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0xf);
        if (m_lightingInSeparatePass)
        {
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        }
        else
        {
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        }

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(40, 9);
        pRegs[40].component[2] = 0.0f;
        pRegs[40].component[3] = 1.0f / 255.0f;
        if (uiState)
        {
            pRegs[40].component[0] = 0.0f;
            pRegs[40].component[1] = 1.0f;
        }
        else
        {
            pRegs[40].component[0] = 1.0f;
            pRegs[40].component[1] = 0.0f;
        }

        for (int i = 0; i < 3; i++)
        {
            const int iLayer = m_uiLayerIndex[i];
            if (iLayer < 16)
            {
                RedRenderer::pcSetTexture(i, s_apTextures[iLayer]);
                pRegs[41 + 2 * i].SetVector(s_TextureTransform[iLayer][0]);
                pRegs[42 + 2 * i].SetVector(s_TextureTransform[iLayer][1]);
            }
            else
            {
                RedRenderer::pcSetTexture(i, 0);
            }
        }

        RedRenderer::pcSetTexture(3, sDetailTextureStageLimit >= 1 ? s_pDetailTexture : s_pNullDetailMap);
        pRegs[47].SetVector(s_DetailTextureTransform[2][0]);
        pRegs[48].SetVector(s_DetailTextureTransform[2][1]);
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
    }
    else if (uiPass == 1)
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetTexture(0, sDetailTextureStageLimit >= 2 ? s_pDetailTexture : s_pNullDetailMap);
        RedRenderer::pcSetTexture(1, sDetailTextureStageLimit >= 3 ? s_pDetailTexture : s_pNullDetailMap);

        pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(40, 1);
        if (m_lightingInSeparatePass)
        {
            const float fScale = RedRenderer::GetLightingScale();
            pRegs[40].component[0] = 0.0f;
            pRegs[40].component[1] = fScale;
        }
        else
        {
            pRegs[40].component[0] = 1.0f;
            pRegs[40].component[1] = 0.0f;
        }
        pRegs[40].component[3] = 0.0f;
        pRegs[40].component[2] = 0.0f;

        { static int s_r0c = 0; if ((s_r0c++ & 1023) == 0) Stage2Log("R0CANOPY terr sep=%d proj=%p tex=%p", (int)m_lightingInSeparatePass, pItem->pLightingState ? (void*)pItem->pLightingState->pProjectedLight : 0, (pItem->pLightingState && pItem->pLightingState->pProjectedLight) ? (void*)RedTexture::s_textureHashTable.Find(pItem->pLightingState->pProjectedLight->m_uiProjTexHash) : 0); }
        if (pItem->pLightingState && pItem->pLightingState->pProjectedLight)
        {
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU,
                pItem->pLightingState->pProjectedLight->GetProjectionTextureWrapMode());
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSV,
                pItem->pLightingState->pProjectedLight->GetProjectionTextureWrapMode());
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSW,
                pItem->pLightingState->pProjectedLight->GetProjectionTextureWrapMode());
            RedRenderer::pcSetTexture(2, RedTexture::s_textureHashTable.Find(
                pItem->pLightingState->pProjectedLight->m_uiProjTexHash));

            RedColorValue color = pItem->pLightingState->pProjectedLight->m_color;
            const bool bShadowCaster = (pItem->pLightingState->pProjectedLight->m_uiFlags >> 1) & 1;
            color.a = (float)bShadowCaster;
            RedRenderer::pcGetDevice()->SetPixelShaderConstantF(1, &color.r, 1);
        }
        else
        {
            RedRenderer::pcSetTexture(2, s_pWhiteTexture);
        }
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
    }

    RedRenderer::pcLoadFormat(s_pVertexInputFormat);
    pItem->pPrim->Draw();
}

void pcTerrainShader2::SetEnabled(bool bEnabled)
{
    s_Enabled = bEnabled;
    if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED)
    {
        s_Enabled = false;
    }
}

pcRedShader* pcTerrainShader2::_Create(unsigned int uiFlags,
                                       const unsigned int* pParams,
                                       unsigned int uiNumParams,
                                       unsigned int uiMaterialFlags,
                                       const RedColor& color0,
                                       const RedColor& color1,
                                       float fSpecularPower) const
{
    return new pcTerrainShader2(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                color0, color1, fSpecularPower);
}

void pcTerrainShader2::_Init(unsigned int uiFlags,
                             const unsigned int* pParams,
                             unsigned int uiNumParams,
                             unsigned int,
                             const RedColor& color0,
                             const RedColor& color1,
                             float fSpecularPower)
{
    m_uiOptions = 0;
    switch (uiFlags & 0xffff0fff)
    {
    case 0x122:
        if (s_pVertexInputFormat == 0)
        {
            s_pVertexInputFormat = pcRedVertexFormat::Create(uiFlags, 0x122);
            s_pPosVertexInputFormat = pcRedVertexFormat::Create(uiFlags, 2);
            s_pPosNormalVertexInputFormat = pcRedVertexFormat::Create(uiFlags, 0x22);
        }
        if (!(uiFlags & 0xf000) && s_pFFLayer0VertexInputFormat == 0)
        {
            s_pFFLayer0VertexInputFormat = pcRedVertexFormat::Create(0x122, 0x102);
        }
        break;
    case 0x82:
        if (!(uiFlags & 0xf000) && s_pFFLayerNVertexInputFormat == 0)
        {
            s_pFFLayerNVertexInputFormat = pcRedVertexFormat::Create(0x82, 0x82);
        }
        break;
    case 2:
        if (s_pFarVertexInputFormat == 0)
        {
            s_pFarVertexInputFormat = pcRedVertexFormat::Create(uiFlags, 2);
        }
        break;
    }

    m_lightingInSeparatePass = false;
    for (unsigned int i = 0; i < 4; i++)
    {
        m_uiLayerIndex[i] = 0xff;
        if (pParams && i < uiNumParams)
        {
            m_uiLayerIndex[i] = (unsigned char)pParams[i];
        }
    }
    m_uiOptions = 0;

    s_pNullDetailMap = RedTexture::s_textureHashTable.Find(PblHash("null_detailmap"));
    s_pWhiteTexture = RedTexture::s_textureHashTable.Find(PblHash("white"));
    if (s_pDetailTexture == 0)
    {
        s_pDetailTexture = s_pNullDetailMap;
    }

    s_material.diffuseColor = RedColorValue(color0);
    s_material.specularColor = RedColorValue(color1);
    s_material.specularPower = fSpecularPower;
    m_material = &s_material;
}

void pcTerrainShader2::_InitBumpLuminosityPixelLighting(unsigned int uiHash,
                                                        unsigned int uiBumpLuminosityHash,
                                                        const PblVector4& vScale0,
                                                        const PblVector4& vScale1,
                                                        float fStaticBumpFactor)
{
    if (!IsEnabled())
    {
        pcTerrainShader::_InitBumpLuminosityPixelLighting(uiHash, uiBumpLuminosityHash,
                                                          vScale0, vScale1, fStaticBumpFactor);
    }

    uiBumpLuminosityTextureHash_ = uiBumpLuminosityHash;
    s_pLightVolumeMap = RedTexture::s_textureHashTable.Find(uiHash);
    s_pNormalizationCubeMap = 0;
    s_pBumpLuminosityTexture = RedTexture::s_textureHashTable.Find(uiBumpLuminosityHash);
    s_uiOptions |= 0x40000;
    s_BumpLuminosityTextureTransform[0] = vScale0;
    s_BumpLuminosityTextureTransform[1] = vScale1;
    s_fStaticBumpFactor = fStaticBumpFactor;
    s_material.materialFlags |= 0x10000020;

    if (uiBumpLuminosityTextureHash_)
    {
        s_material.bumpMapHash = uiBumpLuminosityTextureHash_;
        s_material.materialFlags |= 0x10000020;
        s_material.detailTexTransform.SetScale(0.0f, 0.0f);
        s_material.diffuseTexTransform.SetScale(0.0f, 0.0f);
        s_material.detailTexTransform(0, 0) = s_DetailTextureTransform[0][0].x;
        s_material.detailTexTransform(1, 1) = s_DetailTextureTransform[0][1].z;
        s_material.diffuseTexTransform(0, 0) = s_DetailTextureTransform[0][0].x;
        s_material.diffuseTexTransform(1, 1) = s_DetailTextureTransform[0][1].z;
    }
}

void pcTerrainShader2::_InitDetail(unsigned int uiHash,
                                   const PblVector4& vScale0,
                                   const PblVector4& vScale1,
                                   float fFadeDistance)
{
    if (!IsEnabled())
    {
        pcTerrainShader::_InitDetail(uiHash, vScale0, vScale1, fFadeDistance);
    }

    s_pDetailTexture = uiHash ? RedTexture::s_textureHashTable.Find(uiHash) : s_pNullDetailMap;
    s_DetailTextureTransform[2][0] = vScale0 * Splat(0.91f);
    s_DetailTextureTransform[2][1] = vScale1 * Splat(0.91f);
    s_DetailTextureTransform[0][0] = vScale0 * Splat(1.72f);
    s_DetailTextureTransform[0][1] = vScale1 * Splat(1.72f);
    s_DetailTextureTransform[1][0] = vScale0 * Splat(3.2f);
    s_DetailTextureTransform[1][1] = vScale1 * Splat(3.2f);
    s_fDetailFadeDistance = fFadeDistance;
}

void pcTerrainShader2::_InitDiffuseMap(int iIndex, unsigned int uiHash, const PblVector4& vScale)
{
    s_diffuseTextures[iIndex] = uiHash ? RedTexture::Find(uiHash) : 0;
    const float fHalf = RedTerrain::_fMetersPerPoint * 0.5f;
    const float fOffsetX = fHalf - 0.5f;
    const float fOffsetY = -0.5f - fHalf;
    PblVector4 scaleoff(vScale.x, vScale.y, fOffsetX + 0.0f, fOffsetY + 0.0f);
    s_DiffuseTexTransform[iIndex] = scaleoff;
}

void pcTerrainShader2::_InitLayer(int iIndex, unsigned int uiHash,
                                  const PblVector4& vScale0, const PblVector4& vScale1)
{
    if (!IsEnabled())
    {
        pcTerrainShader::_InitLayer(iIndex, uiHash, vScale0, vScale1);
    }

    s_apTextures[iIndex] = uiHash ? RedTexture::s_textureHashTable.Find(uiHash) : 0;
    s_TextureTransform[iIndex][0] = vScale0;
    s_TextureTransform[iIndex][1] = vScale1;
}

void pcTerrainShader2::_InitMaps(float fScale)
{
    if (!RedTexture::s_textureHashTable.Find(PblHash("height0")))
    {
        s_PipelineVersion = 1.1f;
    }
    if (!RedTexture::s_textureHashTable.Find(PblHash("diffuse0")))
    {
        s_PipelineVersion = 1.1f;
    }
    if (!RedTexture::s_textureHashTable.Find(PblHash("fractal0")))
    {
        s_PipelineVersion = 1.1f;
        return;
    }
    if (s_PipelineVersion >= 2.0f)
    {
        _InitNoiseMap(0, PblHash("height0"),
                      PblVector4(1.0f / fScale, 1.0f / fScale, 0.0f, 0.0f), PblVector4(0.0f));
        _InitNoiseMap(1, PblHash("terrain_amb"),
                      PblVector4(1.0f / fScale, 1.0f / fScale, 0.0f, 0.0f), PblVector4(0.0f));
        _InitNoiseMap(3, PblHash("fractal0"),
                      PblVector4(1.0f / fScale, 1.0f / fScale, 0.0f, 0.0f), PblVector4(0.0f));
        _InitNoiseMap(4, PblHash("noise0"),
                      PblVector4(1.1f / fScale, 1.1f / fScale, 0.0f, 0.0f), PblVector4(0.0f));
        _InitNoiseMap(5, PblHash("noise0"),
                      PblVector4(2.0f / fScale, 2.0f / fScale, 0.0f, 0.0f), PblVector4(0.0f));
        _InitNoiseMap(6, PblHash("noise0"),
                      PblVector4(3.9f / fScale, 3.9f / fScale, 0.0f, 0.0f), PblVector4(0.0f));

        _InitDiffuseMap(0, PblHash("diffuse0"),
                        PblVector4(99.0f / fScale, 99.0f / fScale, 0.0f, 0.0f));
        _InitDiffuseMap(1, PblHash("diffuse1"),
                        PblVector4(99.0f / fScale, 99.0f / fScale, 0.0f, 0.0f));
        _InitDiffuseMap(2, PblHash("diffuse2"),
                        PblVector4(99.0f / fScale, 99.0f / fScale, 0.0f, 0.0f));
        _InitDiffuseMap(3, PblHash("diffuse3"),
                        PblVector4(99.0f / fScale, 99.0f / fScale, 0.0f, 0.0f));
    }
}

void pcTerrainShader2::_InitNoiseMap(int iIndex, unsigned int uiHash,
                                     const PblVector4& vScale, const PblVector4& vOffset)
{
    RedTexture* pTexture = uiHash ? RedTexture::Find(uiHash) : 0;
    s_noiseTextures[iIndex] = pTexture;

    float fWidth = 1.0f;
    float fHeight = 1.0f;
    if (pTexture)
    {
        fWidth = (float)pTexture->GetWidth();
        fHeight = (float)pTexture->GetHeight();
    }
    float fBaseWidth = fWidth;
    float fBaseHeight = fHeight;
    const RedTexture* basetex = s_noiseTextures[0];
    if (basetex)
    {
        fBaseWidth = (float)basetex->GetWidth();
        fBaseHeight = (float)basetex->GetHeight();
    }

    PblVector4 v;
    v.x = fBaseWidth / fWidth * vScale.x;
    v.y = fBaseHeight / fHeight * vScale.y;
    v.z = vOffset.x / fWidth + 0.5f + 0.0f;
    v.w = vOffset.y / fHeight - 0.5f + 0.0f;
    s_NoiseTexTransform[iIndex] = v;
}

void pcTerrainShader2::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcTerrainShader2::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcTerrainShader2::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcTerrainShader2::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcTerrainShader2::Render_Fixed);
    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcTerrainShader2::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcTerrainShader2::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcTerrainShader2::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcTerrainShader2::Render_Prog1);
}

void pcTerrainShader2::_InitPixelLighting(unsigned int uiHashA, unsigned int uiHashB)
{
    if (!IsEnabled())
    {
        pcTerrainShader::_InitPixelLighting(uiHashA, uiHashB);
        return;
    }
    if (RedRenderer::pcGetRenderCaps().cubemaps && RedRenderer::pcGetRenderCaps().volumemaps)
    {
        s_material.materialFlags |= 0x10000020;
        s_pLightVolumeMap = RedTexture::s_textureHashTable.Find(uiHashA);
        s_pNormalizationCubeMap = RedTexture::s_textureHashTable.Find(uiHashB);
    }
}

void pcTerrainShader2::_InitShadowMap(RedTexture* pTexture, unsigned int uiWrapMode,
                                      const PblVector4& vU, const PblVector4& vV,
                                      const PblVector4& vW)
{
    if (!IsEnabled())
    {
        pcTerrainShader::_InitShadowMap(pTexture, uiWrapMode, vU, vV, vW);
        return;
    }
    s_pShadowMapTexture = pTexture;
    s_uiShadowMapWrapMode = uiWrapMode;
}

void pcTerrainShader2::_Read(PblFileChunk& chunk) const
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

void pcTerrainShader2::_StaticInit() const
{
    s_pVertexInputFormat = 0;
    s_pPosVertexInputFormat = 0;
    s_pPosNormalVertexInputFormat = 0;
    s_pFarVertexInputFormat = 0;
    s_pFFLayer0VertexInputFormat = 0;
    s_pFFLayerNVertexInputFormat = 0;
    memset(s_noiseTextures, 0, sizeof(s_noiseTextures));
    memset(s_diffuseTextures, 0, sizeof(s_diffuseTextures));
    memset(s_bumpTextures, 0, sizeof(s_bumpTextures));
    memset(s_NoiseTexTransform, 0, sizeof(s_NoiseTexTransform));
    memset(s_DiffuseTexTransform, 0, sizeof(s_DiffuseTexTransform));
    memset(s_BumpTexTransform, 0, sizeof(s_BumpTexTransform));
    memset(s_DetailTextureTransform, 0, sizeof(s_DetailTextureTransform));
    memset(s_ShadowMapTextureTransform, 0, sizeof(s_ShadowMapTextureTransform));
    memset(s_TextureTransform, 0, sizeof(s_TextureTransform));
    memset(s_apTextures, 0, sizeof(s_apTextures));
    s_pDetailTexture = 0;
    s_pShadowMapTexture = 0;
    s_pNormalizationCubeMap = 0;
    s_pLightVolumeMap = 0;
    s_fDetailFadeDistance = 32.0f;
    s_fStaticBumpFactor = 0.5f;
    s_uiOptions = 0;
    s_uiShadowMapWrapMode = 1;
    s_ShaderDefResetWord = 0;
    memset(&s_material, 0, sizeof(s_material));
    s_material.materialFlags = 0;
    s_material.diffuseTexTransform.m_bTransform = 0;
    s_material.detailTexTransform.m_bTransform = 0;
    s_material.animationData = 0;
}

pcTerrainShader2 pcTerrainShader2::s_Factory;

unsigned int g_pcTerrainShader2;

static PblMatrix s_mProjectionRestore;
