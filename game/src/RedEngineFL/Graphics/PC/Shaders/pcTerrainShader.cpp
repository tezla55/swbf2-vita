#include <d3dx9math.h>
#include "pcTerrainShader.h"

#include <string.h>

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Graphics/RedAmbientLight.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Graphics/RedMaterial.h"
#include "RedEngineFL/Graphics/RedOmniLight.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/RedCamera.h"

void __cdecl PblTraceP(const char* Format, ...);

unsigned int pcTerrainShader::s_uiID;
pcRedShader::GetStateFuncT pcTerrainShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcTerrainShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcTerrainShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcTerrainShader::RenderFuncArray[MAX_PIPELINES];
pcRedVertexFormat* pcTerrainShader::s_pVertexInputFormat;
pcRedVertexFormat* pcTerrainShader::s_pPosVertexInputFormat;
pcRedVertexFormat* pcTerrainShader::s_pPosNormalVertexInputFormat;
pcRedVertexFormat* pcTerrainShader::s_pFarVertexInputFormat;
pcRedVertexFormat* pcTerrainShader::s_pFFLayer0VertexInputFormat;
pcRedVertexFormat* pcTerrainShader::s_pFFLayerNVertexInputFormat;
RedTexture* pcTerrainShader::s_apTextures[16];
RedTexture* pcTerrainShader::s_pDetailTexture;
RedTexture* pcTerrainShader::s_pBumpSpecularTexture;
RedTexture* pcTerrainShader::s_pShadowMapTexture;
RedTexture* pcTerrainShader::s_pNormalizationCubeMap;
RedTexture* pcTerrainShader::s_pLightVolumeMap;
RedTexture* pcTerrainShader::s_pBumpLuminosityTexture;
RedTexture* pcTerrainShader::s_pFarTexture;
RedTexture* pcTerrainShader::s_pFarDetailTexture;
float pcTerrainShader::s_fDetailFadeDistance;
float pcTerrainShader::s_fStaticBumpFactor;
unsigned int pcTerrainShader::s_uiOptions;
float pcTerrainShader::s_fLightningValue;

PblVector4 pcTerrainShader::s_BumpSpecularTextureTransform[2];

PblVector4 pcTerrainShader::s_BumpLuminosityTextureTransform[2];

PblVector4 pcTerrainShader::s_FarTextureTransform;

PblVector4 pcTerrainShader::s_TextureTransform[16][2];

PblVector4 pcTerrainShader::s_FarDetailTextureTransform;

PblMatrix pcTerrainShader::s_mProjectionRestore;

unsigned int pcTerrainShader::s_uiRenderTypeHash = PblHash("Terrain");

PblVector4 pcTerrainShader::s_DetailTextureTransform[2];
unsigned int pcTerrainShader::s_uiShadowMapWrapMode = 1;

static float kfMainTextureMipBias = -0.9f;

static float kfDetailTextureMipBias = -0.9f;

static D3DMATERIAL9 s_d3dMat;

static const float kInv255 = 1.0f / 255.0f;

static inline RedColorValue ToColorValue(const RedColor& c)
{
    RedColorValue v;
    v.r = c.r * kInv255;
    v.g = c.g * kInv255;
    v.b = c.b * kInv255;
    v.a = c.a * kInv255;
    return v;
}

static inline void SetColor(pcRedVertexShaderConstantRegister& reg, const RedColorValue& c)
{
    reg.component[0] = c.r;
    reg.component[1] = c.g;
    reg.component[2] = c.b;
    reg.component[3] = c.a;
}

static inline void SetVector(pcRedVertexShaderConstantRegister& reg, const PblVector4& v)
{
    reg.component[0] = v.x;
    reg.component[1] = v.y;
    reg.component[2] = v.z;
    reg.component[3] = v.w;
}

static inline void Set(pcRedVertexShaderConstantRegister& reg, float x, float y, float z, float w)
{
    reg.component[0] = x;
    reg.component[1] = y;
    reg.component[2] = z;
    reg.component[3] = w;
}

static inline void SetWrapLinear(unsigned int uiStage)
{
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
}

static inline void SetMipBias(unsigned int uiStage, const float& fBias)
{
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_MIPMAPLODBIAS, *(const unsigned int*)&fBias);
}

static inline void SetShadowMapStage(unsigned int uiStage)
{
    RedRenderer::pcSetTexture(uiStage, pcTerrainShader::s_pShadowMapTexture);
    RedRenderer::pcSetTextureStageState(uiStage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_ADDRESSU, pcTerrainShader::s_uiShadowMapWrapMode);
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_ADDRESSV, pcTerrainShader::s_uiShadowMapWrapMode);
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    RedRenderer::pcSetSamplerState(uiStage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
}

static inline void SetModulate2XBlend()
{
    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
    RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_MODULATE2X);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
}

pcTerrainShader::pcTerrainShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcTerrainShader::pcTerrainShader(unsigned int uiFlags,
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

static unsigned int kuiLinearRamp = PblHash("linear_ramp");

static PblMatrix CameraToWorld()
{
    PblMatrix m = RedRenderer::GetCamera()->GetMatrix();
    m.m[2][0] = -m.m[2][0];
    m.m[2][1] = -m.m[2][1];
    m.m[2][2] = -m.m[2][2];
    m.m[2][3] = 0.0f;
    return m;
}

static PblMatrix XZTextureMatrix(const PblVector4& v)
{
    return PblMatrix(PblVector3(v.x, 0.0f, 0.0f), PblVector3(0.0f, 0.0f, 0.0f), PblVector3(0.0f, v.y, 0.0f), PblVector3(v.z, v.w, 0.0f));
}

static void SetCameraSpaceTransform(unsigned int uiStage, const PblMatrix& mWorldToTexture)
{
    const PblMatrix mCamera = CameraToWorld();
    PblMatrix mTexture;
    D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(&mTexture), reinterpret_cast<const D3DXMATRIX*>(&mCamera), reinterpret_cast<const D3DXMATRIX*>(&mWorldToTexture));
    RedRenderer::pcFFSetTextureTransform(uiStage, mTexture);
}

static void SetVertexColorWhiteMaterial()
{
    RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
    RedRenderer::pcSetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
    RedRenderer::pcSetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);
    s_d3dMat.Diffuse = *(const D3DCOLORVALUE*)&RedColorValue::WHITE;
    s_d3dMat.Ambient = *(const D3DCOLORVALUE*)&RedColorValue::WHITE;
    s_d3dMat.Emissive.r = 0.0f;
    s_d3dMat.Emissive.g = 0.0f;
    s_d3dMat.Emissive.b = 0.0f;
    s_d3dMat.Emissive.a = 0.0f;
    RedRenderer::pcGetDevice()->SetMaterial(&s_d3dMat);
}

void pcTerrainShader::Begin_Fixed(unsigned int uiState, unsigned int uiPass) const
{
    s_pShadowMapTexture = RedShadowMap::GetShadowMapTexture();
    s_uiShadowMapWrapMode = RedShadowMap::GetShadowMapWrapMode();

    if (uiState <= 1)
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        RedRenderer::pcSetTexture(0, s_pFarTexture);
        SetWrapLinear(0);
        PblMatrix mCamera;
        mCamera = RedRenderer::GetCamera()->GetMatrix();
        mCamera.SetZAxis(-mCamera[2]);
        PblMatrix mWorldToTexture;
        mWorldToTexture.SetXAxis(s_FarTextureTransform.x, 0.0f, 0.0f, 0.0f);
        mWorldToTexture.SetYAxis(0.0f, 0.0f, 0.0f, 0.0f);
        mWorldToTexture.SetZAxis(0.0f, s_FarTextureTransform.y, 0.0f, 0.0f);
        mWorldToTexture.SetTranslation(s_FarTextureTransform.z, s_FarTextureTransform.w, 0.0f, 1.0f);
        PblMatrix mTexture;
        mTexture = mCamera * mWorldToTexture;
        RedRenderer::pcFFSetTextureTransform(0, mTexture);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);

        if (uiState == 1)
        {
            RedRenderer::pcSetTexture(1, s_pFarDetailTexture);
            SetWrapLinear(1);
            mWorldToTexture = PblMatrix(PblVector3(s_FarDetailTextureTransform.x, 0.0f, 0.0f), PblVector3(0.0f, 0.0f, 0.0f), PblVector3(0.0f, s_FarDetailTextureTransform.y, 0.0f), PblVector3(s_FarDetailTextureTransform.z, s_FarDetailTextureTransform.w, 0.0f));
            mTexture = mCamera * mWorldToTexture;
            RedRenderer::pcFFSetTextureTransform(1, mTexture);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
        else
        {
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
        RedRenderer::pcLoadFormat(s_pFarVertexInputFormat);
    }
    else if (uiState >= 6)
    {
        RedRenderer::pcGetDevice()->GetTransform(D3DTS_PROJECTION, (D3DMATRIX*)&s_mProjectionRestore);
        PblMatrix mProjection = s_mProjectionRestore;
        mProjection.m[2][2] = s_mProjectionRestore.m[2][2] - 6.1035164e-05f;
        RedRenderer::pcGetDevice()->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&mProjection);

        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
        RedRenderer::pcSetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
        RedRenderer::pcSetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);
        memcpy(&s_d3dMat.Diffuse, &RedColorValue::WHITE, sizeof(s_d3dMat.Diffuse));
        memcpy(&s_d3dMat.Ambient, &RedColorValue::WHITE, sizeof(s_d3dMat.Ambient));
        memset(&s_d3dMat.Emissive, 0, sizeof(s_d3dMat.Emissive));
        RedRenderer::pcGetDevice()->SetMaterial(&s_d3dMat);

        SetWrapLinear(0);
        SetMipBias(0, kfMainTextureMipBias);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        RedRenderer::pcLoadFormat(s_pFFLayerNVertexInputFormat);
    }
    else if (uiPass == 0)
    {
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0xf);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
        RedRenderer::pcSetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
        RedRenderer::pcSetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);
        memcpy(&s_d3dMat.Diffuse, &RedColorValue::WHITE, sizeof(s_d3dMat.Diffuse));
        memcpy(&s_d3dMat.Ambient, &RedColorValue::WHITE, sizeof(s_d3dMat.Ambient));
        memset(&s_d3dMat.Emissive, 0, sizeof(s_d3dMat.Emissive));
        RedRenderer::pcGetDevice()->SetMaterial(&s_d3dMat);
        for (int i = 0; i < 2; i++)
        {
            SetWrapLinear(i);
            SetMipBias(i, kfMainTextureMipBias);
            RedRenderer::pcSetTextureStageState(i, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
            RedRenderer::pcSetTextureStageState(i, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        }
        RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, 0xffffffff);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        RedRenderer::pcLoadFormat(s_pVertexInputFormat);
    }
    else if (uiPass == 1)
    {
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0xf);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
        RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_MODULATE2X);
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORVERTEX, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL);
        RedRenderer::pcSetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);
        RedRenderer::pcSetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_COLOR1);

        RedRenderer::pcSetTexture(0, RedTexture::Find(kuiLinearRamp));
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
        RedRenderer::pcFFSetTextureTransform(0, RedRenderer::pcGetNearSceneFadeTextureTransform());
        RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, 0x80ffffff);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);

        if (uiState == 4 || uiState == 5)
        {
            RedRenderer::pcSetTexture(1, s_pShadowMapTexture);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, s_uiShadowMapWrapMode);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, s_uiShadowMapWrapMode);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
            SetMipBias(1, kfMainTextureMipBias);
            const PblVector4& vU = RedShadowMap::_vShadowMapTransformU;
            const PblVector4& vV = RedShadowMap::_vShadowMapTransformV;
            const PblVector4& vW = RedShadowMap::_vShadowMapTransformW;
            PblMatrix mCamera(RedRenderer::GetCamera()->GetMatrix());
            mCamera.SetZAxis(-mCamera[2]);
            PblMatrix mTexture;
            const PblMatrix mShadow(PblVector3(vU.x, vV.x, vW.x), PblVector3(vU.y, vV.y, vW.y), PblVector3(vU.z, vV.z, vW.z), PblVector3(vU.w, vV.w, vW.w));
            mTexture = mCamera * mShadow;
            RedRenderer::pcFFSetTextureTransform(1, mTexture);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS,
                                                D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);

            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
        else
        {
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
        RedRenderer::pcLoadFormat(s_pVertexInputFormat);
    }
    else
    {
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
        RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_MODULATE2X);
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        RedRenderer::pcSetTexture(0, s_pDetailTexture);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        SetMipBias(0, kfDetailTextureMipBias);
        const PblVector4& vT0 = s_DetailTextureTransform[0];
        const PblVector4& vT1 = s_DetailTextureTransform[1];
        PblMatrix mCamera;
        mCamera = RedRenderer::GetCamera()->GetMatrix();
        mCamera.SetZAxis(-mCamera[2]);
        PblMatrix mTexture;
        const PblMatrix mDetail(PblVector3(vT0.x, vT1.x, 0.0f), PblVector3(vT0.y, vT1.y, 0.0f), PblVector3(vT0.z, vT1.z, 0.0f), PblVector3(vT0.w, vT1.w, 0.0f));
        mTexture = mCamera * mDetail;
        RedRenderer::pcFFSetTextureTransform(0, mTexture);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);

        RedRenderer::pcSetTexture(1, RedTexture::Find(kuiLinearRamp));
        RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

        const float fHalf = s_fDetailFadeDistance * 0.5f;
        const float fScale = 1.0f / (s_fDetailFadeDistance - fHalf);
        const PblMatrix mFade = PblMatrix(PblVector3(0.0f, 0.0f, 0.0f), PblVector3(0.0f, 0.0f, 0.0f), PblVector3(fScale, 0.0f, 0.0f), PblVector3(-(fScale * fHalf), 0.0f, 0.0f));
        RedRenderer::pcFFSetTextureTransform(1, mFade);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        RedRenderer::pcSetRenderState(D3DRS_TEXTUREFACTOR, 0x808080);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_BLENDTEXTUREALPHA);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RedRenderer::pcSetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        RedRenderer::pcLoadFormat(s_pVertexInputFormat);
    }
}

void pcTerrainShader::Begin_Prog1(unsigned int uiState, unsigned int uiPass) const
{
    s_pShadowMapTexture = RedShadowMap::GetShadowMapTexture();
    s_uiShadowMapWrapMode = RedShadowMap::GetShadowMapWrapMode();

    if (uiState <= 1)
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
        RedRenderer::pcSetTexture(0, s_pFarTexture);
        SetWrapLinear(0);

        pcRedVertexShaderConstantRegister* pRegs;
        if (uiState == 1)
        {
            RedRenderer::pcSetTexture(1, s_pFarDetailTexture);
            SetWrapLinear(1);
            pRegs = RedRenderer::pcLockVertexShaderConstants(39, 3);
            SetColor(pRegs[39], RedColorValue::WHITE);
            SetVector(pRegs[40], s_FarTextureTransform);
            SetVector(pRegs[41], s_FarDetailTextureTransform);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        }
        else
        {
            pRegs = RedRenderer::pcLockVertexShaderConstants(39, 2);
            SetColor(pRegs[39], RedColorValue::WHITE);
            SetVector(pRegs[40], s_FarTextureTransform);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        }
        RedRenderer::pcLoadFormat(s_pFarVertexInputFormat);
        return;
    }

    if (uiState <= 9)
    {
        if (uiPass == 0)
        {
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0xf);

            const bool bShadow = uiState >= 6;
            const bool bDetail = uiState == 5 || uiState == 9;
            const unsigned int uiNumLayers = (uiState & 1) ? 2 : (bShadow ? 3 : 4);
            for (unsigned int i = 0; i < uiNumLayers; i++)
            {
                SetWrapLinear(i);
                SetMipBias(i, kfMainTextureMipBias);
            }
            if (bDetail)
            {
                RedRenderer::pcSetTexture(2, s_pDetailTexture);
                SetWrapLinear(2);
            }
            if (bShadow)
            {
                RedRenderer::pcSetTexture(3, s_pShadowMapTexture);
                RedRenderer::pcSetTextureStageState(3, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
                RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSU, s_uiShadowMapWrapMode);
                RedRenderer::pcSetSamplerState(3, D3DSAMP_ADDRESSV, s_uiShadowMapWrapMode);
                RedRenderer::pcSetSamplerState(3, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
                RedRenderer::pcSetSamplerState(3, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
                RedRenderer::pcSetSamplerState(3, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
                pcRedVertexShaderConstantRegister* pRegs;
                if (bDetail)
                {
                    pRegs = RedRenderer::pcLockVertexShaderConstants(39, 8);
                    SetColor(pRegs[39], RedColorValue(RedColor::WHITE));
                    Set(pRegs[40], -2.0f / s_fDetailFadeDistance, 2.0f, s_fLightningValue, kInv255);
                    SetVector(pRegs[45], s_DetailTextureTransform[0]);
                    SetVector(pRegs[46], s_DetailTextureTransform[1]);
                    RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                }
                else
                {
                    pRegs = RedRenderer::pcLockVertexShaderConstants(39, 2);
                    SetColor(pRegs[39], RedColorValue(RedColor::WHITE));
                    Set(pRegs[40], 0.0f, 0.0f, s_fLightningValue, kInv255);
                    RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                }

                RedColorValue ambient = RedLight::GetGlobalAmbientLight()->m_color;
                RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &ambient.r, 1);
                RedRenderer::pcLoadFormat(s_pVertexInputFormat);
            }
            else
            {
                pcRedVertexShaderConstantRegister* pRegs;
                if (bDetail)
                {
                    pRegs = RedRenderer::pcLockVertexShaderConstants(39, 8);
                    SetColor(pRegs[39], RedColorValue(RedColor::WHITE));
                    Set(pRegs[40], -2.0f / s_fDetailFadeDistance, 2.0f, s_fLightningValue, kInv255);
                    SetVector(pRegs[45], s_DetailTextureTransform[0]);
                    SetVector(pRegs[46], s_DetailTextureTransform[1]);
                    RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                }
                else
                {
                    pRegs = RedRenderer::pcLockVertexShaderConstants(39, 2);
                    SetColor(pRegs[39], RedColorValue(RedColor::WHITE));
                    Set(pRegs[40], 0.0f, 0.0f, s_fLightningValue, kInv255);
                    RedRenderer::pcUnlockVertexShaderConstants(pRegs);
                }

                RedRenderer::pcLoadFormat(s_pVertexInputFormat);
            }
        }
        else
        {
            RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
            RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
            RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_MODULATE2X);
            RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
            RedRenderer::pcSetTexture(0, s_pDetailTexture);
            SetWrapLinear(0);
            SetMipBias(0, kfDetailTextureMipBias);

            pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(39, 4);
            SetColor(pRegs[39], RedColorValue::WHITE);
            Set(pRegs[40], -2.0f / s_fDetailFadeDistance, 2.0f, 0.0f, 0.0f);
            SetVector(pRegs[41], s_DetailTextureTransform[0]);
            SetVector(pRegs[42], s_DetailTextureTransform[1]);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
            RedRenderer::pcLoadFormat(s_pPosVertexInputFormat);
        }
        return;
    }

    if (uiState <= 15)
    {
        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0xf);
        if (uiState >= 13)
        {
            RedRenderer::pcSetTexture(2, s_pShadowMapTexture);
            RedRenderer::pcSetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSU, s_uiShadowMapWrapMode);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_ADDRESSV, s_uiShadowMapWrapMode);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            RedRenderer::pcSetSamplerState(2, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        }

        pcRedVertexShaderConstantRegister* pRegs;
        if (uiState == 10 || uiState == 13)
        {
            pRegs = RedRenderer::pcLockVertexShaderConstants(39, 2);
            SetColor(pRegs[39], RedColorValue::WHITE);
            Set(pRegs[40], 0.0f, 0.0f, s_fLightningValue, 0.0f);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
            RedRenderer::pcLoadFormat(s_pVertexInputFormat);
            return;
        }

        if (uiState == 11 || uiState == 14)
        {
            RedRenderer::pcSetTexture(0, s_pDetailTexture);
            pRegs = RedRenderer::pcLockVertexShaderConstants(39, 4);
            SetColor(pRegs[39], RedColorValue::WHITE);
            Set(pRegs[40], -2.0f / s_fDetailFadeDistance, 2.0f, s_fLightningValue, 0.0f);
            SetVector(pRegs[41], s_DetailTextureTransform[0]);
            SetVector(pRegs[42], s_DetailTextureTransform[1]);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        }
        else
        {
            RedRenderer::pcSetTexture(0, s_pBumpLuminosityTexture);
            pRegs = RedRenderer::pcLockVertexShaderConstants(39, 4);
            SetColor(pRegs[39], RedColorValue::WHITE);
            Set(pRegs[40], -2.0f / s_fDetailFadeDistance, 2.0f, s_fLightningValue, 0.0f);
            SetVector(pRegs[41], s_BumpLuminosityTextureTransform[0]);
            SetVector(pRegs[42], s_BumpLuminosityTextureTransform[1]);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);

            RedColorValue ambient[2] = {RedLight::GetGlobalAmbientLight()->m_color,
                                        RedLight::GetGlobalAmbientLight()->m_color};
            RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &ambient[0].r, 2);
        }
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        SetMipBias(0, kfDetailTextureMipBias);
        RedRenderer::pcLoadFormat(s_pVertexInputFormat);
        return;
    }

    if (uiState >= 18 && uiPass < GetShaderDef()->m_states[uiState].uiNumPasses - 1)
    {

        unsigned int uiNumLights = ((uiState - 18) >> 2) + 1;
        if (uiNumLights == 4)
        {
            uiNumLights = (uiPass == 0) * 2 + 1;
        }

        RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_ADD);
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);

        pcRedVertexShaderConstantRegister* pRegs;
        if (((uiState - 2) & 2) == 0)
        {
            RedRenderer::pcSetTexture(0, s_pNormalizationCubeMap);
            pRegs = RedRenderer::pcLockVertexShaderConstants(39, 2);
            const RedColorValue white(RedColor::WHITE);
            memcpy(&pRegs[39], &white, sizeof(white));
            Set(pRegs[40], -2.0f / s_fDetailFadeDistance, 2.0f, 0.0f, 0.0f);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
        }
        else
        {
            RedRenderer::pcSetTexture(0, s_pBumpLuminosityTexture);
            pRegs = RedRenderer::pcLockVertexShaderConstants(39, 4);
            const RedColorValue white(RedColor::WHITE);
            memcpy(&pRegs[39], &white, sizeof(white));
            Set(pRegs[40], -2.0f / s_fDetailFadeDistance, 2.0f, 0.0f, 0.0f);
            SetVector(pRegs[41], s_BumpLuminosityTextureTransform[0]);
            SetVector(pRegs[42], s_BumpLuminosityTextureTransform[1]);
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            RedRenderer::pcSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        }
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        RedRenderer::pcSetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

        for (unsigned int i = 1; i <= uiNumLights; i++)
        {
            RedRenderer::pcSetTexture(i, s_pLightVolumeMap);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            RedRenderer::pcSetSamplerState(i, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        }
        RedRenderer::pcLoadFormat(s_pPosNormalVertexInputFormat);
        return;
    }

    RedRenderer::pcSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
    RedRenderer::pcSetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
    RedRenderer::pcSetFogForBlendMode(RedRenderer::FOGFORBLEND_MODULATE2X);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 7);
    const unsigned int uiNumLayers = (uiState & 1) ? 2 : 4;
    for (unsigned int i = 0; i < uiNumLayers; i++)
    {
        SetWrapLinear(i);
        SetMipBias(i, kfMainTextureMipBias);
    }
    pcRedVertexShaderConstantRegister* pRegs = RedRenderer::pcLockVertexShaderConstants(39, 2);
    SetColor(pRegs[39], RedColorValue(RedColor::WHITE));
    Set(pRegs[40], 0.0f, 0.0f, 0.0f, kInv255);
    RedRenderer::pcUnlockVertexShaderConstants(pRegs);
    RedRenderer::pcLoadFormat(s_pVertexInputFormat);
}

void pcTerrainShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

RedShadingState* pcTerrainShader::CreateShadingState() const
{
    return 0;
}

void pcTerrainShader::End_Fixed(unsigned int uiState, unsigned int) const
{
    if (uiState >= 6)
    {
        RedRenderer::pcGetDevice()->SetTransform(D3DTS_PROJECTION,
                                                 (const D3DMATRIX*)&s_mProjectionRestore);
    }
}

void pcTerrainShader::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcTerrainShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcTerrainShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    if ((s_uiOptions & 0x20000) && (m_uiOptions & 0xd) == 1)
    {
        return RENDERPHASE_POSTSHADOW;
    }
    return RENDERPHASE_OPAQUE;
}

unsigned int pcTerrainShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

unsigned short pcTerrainShader::GetShaderChain(pcRedShader** const ppOut,
                                               unsigned short,
                                               const RenderItem*)
{
    ppOut[0] = this;
    m_lightingInSeparatePass = false;
    return 1;
}

pcRedShaderDef* pcTerrainShader::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcTerrainShader::GetState_Fixed(const RenderItem* pItem) const
{
    if (!RedRenderer::pcIsNearScene() || (pItem->flags & 0x20000))
    {
        return m_uiOptions & 1;
    }
    if (m_uiOptions & 0x30)
    {
        return ((m_uiOptions >> 4) & 3) + 5;
    }
    if (m_uiOptions & 1)
    {
        return (s_uiOptions & 0x10000) ? 5 : 3;
    }
    return (s_uiOptions & 0x10000) ? 4 : 2;
}

unsigned int pcTerrainShader::GetState_Prog1(const RenderItem* pItem) const
{
    const unsigned int uiEnvState = pItem->uiEnvState;
    if (!RedRenderer::pcIsNearScene())
    {
        return m_uiOptions & 1;
    }

    if ((s_uiOptions & 0x20000) && (m_uiOptions & 1))
    {
        if (m_uiOptions & 4)
        {
            if (s_uiOptions & 0x40000)
            {
                return (s_uiOptions & 0x10000) ? 15 : 12;
            }
            return (s_uiOptions & 0x10000) ? 14 : 11;
        }

        unsigned int uiNumLights = uiEnvState & 3;
        if (uiNumLights != 0)
        {
            if (uiNumLights == 3 && pItem->pLightingState->pOmniLights[3])
            {
                uiNumLights = 4;
            }
            if (s_uiOptions & 0x40000)
            {
                return (m_uiLayerIndex[2] >= 16) + 4 * uiNumLights + 16;
            }
            return (m_uiLayerIndex[2] >= 16) + 4 * uiNumLights + 14;
        }
        return (m_uiLayerIndex[2] >= 16) + 16;
    }

    if (m_uiOptions & 1)
    {
        return ((s_uiOptions & 0x10000) ? 4 : 0) + 4 + (m_uiLayerIndex[2] >= 16);
    }
    return ((s_uiOptions & 0x10000) ? 4 : 0) + 2 + (m_uiLayerIndex[2] >= 16);
}

unsigned int pcTerrainShader::GetZPrepassState() const
{
    return 0;
}

void pcTerrainShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[8] =
    {
        { 1, { 0x021, 0x000, 0x000, 0x000 } },
        { 1, { 0x021, 0x000, 0x000, 0x000 } },
        { 2, { 0x121, 0x142, 0x000, 0x000 } },
        { 3, { 0x121, 0x142, 0x021, 0x000 } },
        { 2, { 0x121, 0x142, 0x000, 0x000 } },
        { 3, { 0x121, 0x142, 0x021, 0x000 } },
        { 1, { 0x121, 0x000, 0x000, 0x000 } },
        { 1, { 0x121, 0x000, 0x000, 0x000 } },
    };

    GetShaderDef()->InitFixedFunction(8, 8, aFFStates);
}

void pcTerrainShader::RenderZPrepass(const RenderItem* pItem) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_BACK);
    RedRenderer::pcLoadFormat(s_pPosVertexInputFormat);
    pItem->pPrim->Draw();
}

static PblMatrix LayerTextureMatrix(unsigned int uiLayer)
{
    const PblVector4& v0 = pcTerrainShader::s_TextureTransform[uiLayer][0];
    const PblVector4& v1 = pcTerrainShader::s_TextureTransform[uiLayer][1];
    return PblMatrix(PblVector3(v0.x, v1.x, 0.0f), PblVector3(v0.y, v1.y, 0.0f), PblVector3(v0.z, v1.z, 0.0f), PblVector3(v0.w, v1.w, 0.0f));
}

void pcTerrainShader::Render_Fixed(const RenderItem* pItem, unsigned int uiPass) const
{
    const unsigned int uiState = pItem->uiShaderState;
    if (uiState <= 1)
    {
        const RedColorValue color = ToColorValue(pItem->tweakColor);
        s_d3dMat.Diffuse.r = color.r;
        s_d3dMat.Diffuse.g = color.g;
        s_d3dMat.Diffuse.b = color.b;
        s_d3dMat.Diffuse.a = color.a;
        s_d3dMat.Ambient = s_d3dMat.Diffuse;
        s_d3dMat.Emissive.r = 0.0f;
        s_d3dMat.Emissive.g = 0.0f;
        s_d3dMat.Emissive.b = 0.0f;
        s_d3dMat.Emissive.a = 0.0f;
        RedRenderer::pcGetDevice()->SetMaterial(&s_d3dMat);
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, !((pItem->flags >> 5) & 1));
    }
    else if (uiState >= 6)
    {
        const unsigned int uiLayer = m_uiLayerIndex[0];
        PblMatrix mCamera;
        mCamera = RedRenderer::GetCamera()->GetMatrix();
        mCamera.SetZAxis(-mCamera[2]);
        RedRenderer::pcSetTexture(0, s_apTextures[uiLayer]);
        const PblVector4& v0 = s_TextureTransform[uiLayer][0];
        const PblVector4& v1 = s_TextureTransform[uiLayer][1];
        const PblMatrix mLayer(PblVector3(v0.x, v1.x, 0.0f), PblVector3(v0.y, v1.y, 0.0f), PblVector3(v0.z, v1.z, 0.0f), PblVector3(v0.w, v1.w, 0.0f));
        PblMatrix mTexture;
        mTexture = mCamera * mLayer;
        RedRenderer::pcFFSetTextureTransform(0, mTexture);
    }
    else if (uiPass == 0)
    {
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, !((pItem->flags >> 5) & 1));
        PblMatrix mCamera;
        mCamera = RedRenderer::GetCamera()->GetMatrix();
        mCamera.SetZAxis(-mCamera[2]);
        const unsigned int uiNumLayers = m_uiLayerIndex[1] < 16 ? 2 : 1;
        for (unsigned int i = 0; i < uiNumLayers; i++)
        {
            const unsigned int uiLayer = m_uiLayerIndex[i];
            RedRenderer::pcSetTexture(i, s_apTextures[uiLayer]);
            const PblVector4& v0 = s_TextureTransform[uiLayer][0];
            const PblVector4& v1 = s_TextureTransform[uiLayer][1];
            const PblMatrix mLayer(PblVector3(v0.x, v1.x, 0.0f), PblVector3(v0.y, v1.y, 0.0f), PblVector3(v0.z, v1.z, 0.0f), PblVector3(v0.w, v1.w, 0.0f));
            PblMatrix mTexture;
            mTexture = mCamera * mLayer;
            RedRenderer::pcFFSetTextureTransform(i, mTexture);
        }
        if (uiNumLayers == 2)
        {
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_BLENDCURRENTALPHA);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        }
        else
        {
            RedRenderer::pcSetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RedRenderer::pcSetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
    }
    else if (uiPass == 1)
    {
        s_d3dMat.Diffuse.r = pItem->tweakColor.r * kInv255;
        s_d3dMat.Diffuse.g = pItem->tweakColor.g * kInv255;
        s_d3dMat.Diffuse.b = pItem->tweakColor.b * kInv255;
        s_d3dMat.Diffuse.a = 1.0f;
        s_d3dMat.Ambient = s_d3dMat.Diffuse;
        s_d3dMat.Emissive.r = 0.0f;
        s_d3dMat.Emissive.g = 0.0f;
        s_d3dMat.Emissive.b = 0.0f;
        s_d3dMat.Emissive.a = 0.0f;
        RedRenderer::pcGetDevice()->SetMaterial(&s_d3dMat);
    }

    pItem->pPrim->Draw();
}

void pcTerrainShader::Render_Prog1(const RenderItem* pItem, unsigned int uiPass) const
{
    const unsigned int uiState = pItem->uiShaderState;

    if (uiState <= 1)
    {
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, (pItem->flags & 0x20) == 0);
    }
    else if (uiState <= 9)
    {
        if (uiPass == 0)
        {
            RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, (pItem->flags & 0x20) == 0);
            unsigned int uiNumLayers;
            if (uiState & 1)
            {
                uiNumLayers = m_uiLayerIndex[1] < 16 ? 2 : 1;
            }
            else if (uiState < 6 && m_uiLayerIndex[3] < 16)
            {
                uiNumLayers = 4;
            }
            else
            {
                uiNumLayers = 3;
            }

            pcRedVertexShaderConstantRegister* pRegs =
                RedRenderer::pcLockVertexShaderConstants(41, uiNumLayers * 2);
            for (unsigned int i = 0; i < uiNumLayers; i++)
            {
                const int iLayer = m_uiLayerIndex[i];
                if (iLayer < 16)
                {
                    RedRenderer::pcSetTexture(i, s_apTextures[iLayer]);
                    SetVector(pRegs[41 + 2 * i], s_TextureTransform[iLayer][0]);
                    SetVector(pRegs[42 + 2 * i], s_TextureTransform[iLayer][1]);
                }
                else
                {
                    RedRenderer::pcSetTexture(i, 0);
                }
            }
            RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        }
    }
    else if (uiState <= 15)
    {
        RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, (pItem->flags & 0x20) == 0);
    }
    else if (uiState >= 18 && uiPass < GetShaderDef()->m_states[uiState].uiNumPasses - 1)
    {
        const RedLightingState* pLightingState = pItem->pLightingState;
        unsigned int uiNumLights = ((uiState - 18) >> 2) + 1;
        if (uiNumLights == 4)
        {
            uiNumLights = uiPass == 0 ? 3 : 1;
        }
        const unsigned int uiFirst = uiPass * 3;

        pcRedVertexShaderConstantRegister* pRegs =
            RedRenderer::pcLockVertexShaderConstants(43, uiNumLights);
        RedColorValue colors[3];
        RedOmniLight* const* ppLights = &pLightingState->pOmniLights[uiFirst];
        switch (uiNumLights)
        {
        default:
            pRegs[45].SetVectorW(ppLights[2]->m_pos, ppLights[2]->m_fRadiusInv);
            colors[2] = ppLights[2]->m_color;
        case 2:
            pRegs[44].SetVectorW(ppLights[1]->m_pos, ppLights[1]->m_fRadiusInv);
            colors[1] = ppLights[1]->m_color;
        case 1:
            pRegs[43].SetVectorW(ppLights[0]->m_pos, ppLights[0]->m_fRadiusInv);
            colors[0] = ppLights[0]->m_color;
        }
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
        RedRenderer::pcGetDevice()->SetPixelShaderConstantF(0, &colors[0].r, uiNumLights);
    }
    else
    {
        unsigned int uiNumLayers;
        if (uiState & 1)
        {
            uiNumLayers = m_uiLayerIndex[1] < 16 ? 2 : 1;
        }
        else
        {
            uiNumLayers = m_uiLayerIndex[3] < 16 ? 4 : 3;
        }

        pcRedVertexShaderConstantRegister* pRegs =
            RedRenderer::pcLockVertexShaderConstants(41, uiNumLayers * 2);
        for (unsigned int i = 0; i < uiNumLayers; i++)
        {
            const int iLayer = m_uiLayerIndex[i];
            if (iLayer < 16)
            {
                RedRenderer::pcSetTexture(i, s_apTextures[iLayer]);
                SetVector(pRegs[41 + 2 * i], s_TextureTransform[iLayer][0]);
                SetVector(pRegs[42 + 2 * i], s_TextureTransform[iLayer][1]);
            }
            else
            {
                RedRenderer::pcSetTexture(i, 0);
            }
        }
        RedRenderer::pcUnlockVertexShaderConstants(pRegs);
    }

    pItem->pPrim->Draw();
}

pcRedShader* pcTerrainShader::_Create(unsigned int uiFlags,
                                      const unsigned int* pParams,
                                      unsigned int uiNumParams,
                                      unsigned int uiMaterialFlags,
                                      const RedColor& color0,
                                      const RedColor& color1,
                                      float fSpecularPower) const
{
    return new pcTerrainShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                               color0, color1, fSpecularPower);
}

void pcTerrainShader::_Init(unsigned int uiFlags,
                            const unsigned int* pParams,
                            unsigned int uiNumParams,
                            unsigned int,
                            const RedColor&,
                            const RedColor&,
                            float)
{
    m_uiOptions = 0;
    switch (uiFlags & 0xffff0fff)
    {
    case 2:
        if (s_pFarVertexInputFormat == 0)
        {
            s_pFarVertexInputFormat = pcRedVertexFormat::Create(uiFlags, 2);
        }
        break;
    case 0x82:
        if (!(uiFlags & 0xf000))
        {
            m_uiOptions = 0x10;
            if (s_pFFLayerNVertexInputFormat == 0)
            {
                s_pFFLayerNVertexInputFormat = pcRedVertexFormat::Create(0x82, 0x82);
            }
        }
        break;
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
    }

    for (unsigned int i = 0; i < 4; i++)
    {
        m_uiLayerIndex[i] = 0xff;
        if (pParams && i < uiNumParams)
        {
            m_uiLayerIndex[i] = (unsigned char)pParams[i];
        }
    }
}

void pcTerrainShader::_InitBumpLuminosityPixelLighting(unsigned int uiHash,
                                                       unsigned int uiBumpLuminosityHash,
                                                       const PblVector4& vScale0,
                                                       const PblVector4& vScale1,
                                                       float fStaticBumpFactor)
{
    if (RedRenderer::pcGetRenderCaps().volumemaps)
    {
        s_pLightVolumeMap = RedTexture::s_textureHashTable.Find(uiHash);
        s_pBumpLuminosityTexture = RedTexture::s_textureHashTable.Find(uiBumpLuminosityHash);
        s_BumpLuminosityTextureTransform[0] = vScale0;
        s_BumpLuminosityTextureTransform[1] = vScale1;
        s_uiOptions |= 0x40000;
        s_fStaticBumpFactor = fStaticBumpFactor;
    }
}

void pcTerrainShader::_InitDetail(unsigned int uiHash,
                                  const PblVector4& vScale0,
                                  const PblVector4& vScale1,
                                  float fFadeDistance)
{
    s_pDetailTexture = uiHash ? RedTexture::s_textureHashTable.Find(uiHash) : 0;
    s_DetailTextureTransform[0] = vScale0;
    s_DetailTextureTransform[1] = vScale1;
    s_fDetailFadeDistance = fFadeDistance;
}

void pcTerrainShader::_InitFarDetail(unsigned int uiHash, float fX, float fY, float fZ, float fW)
{
    s_pFarDetailTexture = RedTexture::s_textureHashTable.Find(uiHash);
    s_FarDetailTextureTransform.x = fX;
    s_FarDetailTextureTransform.y = fY;
    s_FarDetailTextureTransform.z = fZ;
    s_FarDetailTextureTransform.w = fW;
}

void pcTerrainShader::_InitFarRendering(unsigned int uiHash, float fX, float fY, float fZ, float fW)
{
    s_pFarTexture = RedTexture::s_textureHashTable.Find(uiHash);
    s_FarTextureTransform.x = fX;
    s_FarTextureTransform.y = fY;
    s_FarTextureTransform.z = fZ;
    s_FarTextureTransform.w = fW;
}

void pcTerrainShader::_InitLayer(int iIndex, unsigned int uiHash,
                                 const PblVector4& vScale0, const PblVector4& vScale1)
{
    s_apTextures[iIndex] = uiHash ? RedTexture::s_textureHashTable.Find(uiHash) : 0;
    s_TextureTransform[iIndex][0] = vScale0;
    s_TextureTransform[iIndex][1] = vScale1;
}

void pcTerrainShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcTerrainShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcTerrainShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcTerrainShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcTerrainShader::Render_Fixed);
    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcTerrainShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcTerrainShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcTerrainShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcTerrainShader::Render_Prog1);
}

void pcTerrainShader::_InitPixelLighting(unsigned int uiLightVolumeHash,
                                         unsigned int uiNormalizationCubeHash)
{
    if (RedRenderer::pcGetRenderCaps().cubemaps && RedRenderer::pcGetRenderCaps().volumemaps)
    {
        s_pLightVolumeMap = RedTexture::s_textureHashTable.Find(uiLightVolumeHash);
        s_pNormalizationCubeMap = RedTexture::s_textureHashTable.Find(uiNormalizationCubeHash);
        s_uiOptions &= ~0x40000;
    }
}

void pcTerrainShader::_InitShadowMap(RedTexture* pTexture, unsigned int uiWrapMode,
                                     const PblVector4&, const PblVector4&, const PblVector4&)
{
    s_pShadowMapTexture = pTexture;
    s_uiShadowMapWrapMode = uiWrapMode;
}

void pcTerrainShader::_Read(PblFileChunk& chunk) const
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

void pcTerrainShader::_StaticInit() const
{
    s_pVertexInputFormat = 0;
    s_pPosVertexInputFormat = 0;
    s_pPosNormalVertexInputFormat = 0;
    s_pFarVertexInputFormat = 0;
    s_pFFLayer0VertexInputFormat = 0;
    s_pFFLayerNVertexInputFormat = 0;
    memset(s_apTextures, 0, sizeof(s_apTextures));
    s_pDetailTexture = 0;
    s_pBumpSpecularTexture = 0;
    s_pShadowMapTexture = 0;
    s_pNormalizationCubeMap = 0;
    s_pLightVolumeMap = 0;
    s_pFarTexture = 0;
    s_pFarDetailTexture = 0;
    memset(s_TextureTransform, 0, sizeof(s_TextureTransform));
    s_fDetailFadeDistance = 32.0f;
    const PblVector4 vZero = { 0.0f, 0.0f, 0.0f, 0.0f };
    s_DetailTextureTransform[0] = vZero;
    s_fStaticBumpFactor = 0.5f;
    s_DetailTextureTransform[1] = vZero;
    s_uiOptions = 0;
    s_BumpSpecularTextureTransform[0] = vZero;
    s_fLightningValue = 0.0f;
    s_BumpSpecularTextureTransform[1] = vZero;
    s_FarTextureTransform = vZero;
    s_FarDetailTextureTransform = vZero;
    memset(&s_d3dMat, 0, sizeof(s_d3dMat));
}

pcTerrainShader pcTerrainShader::s_Factory;

pcRedShaderDef pcTerrainShader::s_shaderDef("terrain_shader.xml");

unsigned int g_pcTerrainShader;
