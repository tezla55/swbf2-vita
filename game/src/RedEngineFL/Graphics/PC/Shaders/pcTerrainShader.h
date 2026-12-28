#pragma once

#include <stddef.h>
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"

class PblMatrix;
class RedTexture;

class pcTerrainShader : public pcRedShader
{
public:
    pcTerrainShader(unsigned int uiFlags,
                    const unsigned int* pParams,
                    unsigned int uiNumParams,
                    unsigned int uiMaterialFlags,
                    const RedColor& color0,
                    const RedColor& color1,
                    float fSpecularPower);

    virtual ~pcTerrainShader()
    {
    }

    virtual RenderPhaseT GetRenderPhase(const RenderItem*, unsigned int) const;
    virtual unsigned int GetID(unsigned int uiPass) const;
    virtual unsigned int GetRenderTypeHash() const;
    virtual RedShadingState* CreateShadingState() const;
    virtual void Bind();
    virtual unsigned int GetZPrepassState() const;
    virtual void RenderZPrepass(const RenderItem* pItem) const;
    virtual unsigned short GetShaderChain(pcRedShader** const ppOut,
                                          unsigned short uiMax,
                                          const RenderItem* pItem);

    unsigned int GetState_Fixed(const RenderItem* pItem) const;
    unsigned int GetState_Prog1(const RenderItem* pItem) const;
    void Begin_Fixed(unsigned int uiState, unsigned int uiPass) const;
    void Begin_Prog1(unsigned int uiState, unsigned int uiPass) const;
    void End_Fixed(unsigned int uiState, unsigned int uiPass) const;
    void End_Prog1(unsigned int uiState, unsigned int uiPass) const;
    void Render_Fixed(const RenderItem* pItem, unsigned int uiPass) const;
    void Render_Prog1(const RenderItem* pItem, unsigned int uiPass) const;

    static void __cdecl _InitBumpLuminosityPixelLighting(unsigned int uiHash,
                                                         unsigned int uiBumpLuminosityHash,
                                                         const PblVector4& vScale0,
                                                         const PblVector4& vScale1,
                                                         float fStaticBumpFactor);
    static void __cdecl _InitDetail(unsigned int uiHash, const PblVector4& vScale0,
                                    const PblVector4& vScale1, float fFadeDistance);
    static void __cdecl _InitFarDetail(unsigned int uiHash, float fX, float fY,
                                       float fZ, float fW);
    static void __cdecl _InitFarRendering(unsigned int uiHash, float fX, float fY,
                                          float fZ, float fW);
    static void __cdecl _InitLayer(int iIndex, unsigned int uiHash,
                                   const PblVector4& vScale0,
                                   const PblVector4& vScale1);
    static void __cdecl _InitPixelLighting(unsigned int uiLightVolumeHash,
                                           unsigned int uiNormalizationCubeHash);
    static void __cdecl _InitShadowMap(RedTexture* pTexture, unsigned int uiWrapMode,
                                       const PblVector4& vU, const PblVector4& vV,
                                       const PblVector4& vW);

    static void _SetLightningValue(float fValue) { s_fLightningValue = fValue; }

    unsigned char m_uiLayerIndex[4];
    unsigned char m_uiOptions;
    bool m_lightingInSeparatePass;

    static unsigned int s_uiID;

    static GetStateFuncT GetStateFuncArray[MAX_PIPELINES];

    static BeginFuncT BeginFuncArray[MAX_PIPELINES];

    static EndFuncT EndFuncArray[MAX_PIPELINES];

    static RenderFuncT RenderFuncArray[MAX_PIPELINES];

    static pcRedVertexFormat* s_pVertexInputFormat;

    static pcRedVertexFormat* s_pPosVertexInputFormat;

    static pcRedVertexFormat* s_pPosNormalVertexInputFormat;

    static pcRedVertexFormat* s_pFarVertexInputFormat;

    static pcRedVertexFormat* s_pFFLayer0VertexInputFormat;

    static pcRedVertexFormat* s_pFFLayerNVertexInputFormat;

    static RedTexture* s_apTextures[16];

    static RedTexture* s_pDetailTexture;

    static RedTexture* s_pBumpSpecularTexture;

    static RedTexture* s_pShadowMapTexture;

    static RedTexture* s_pNormalizationCubeMap;

    static RedTexture* s_pLightVolumeMap;

    static RedTexture* s_pBumpLuminosityTexture;

    static RedTexture* s_pFarTexture;

    static RedTexture* s_pFarDetailTexture;

    static float s_fDetailFadeDistance;

    static float s_fStaticBumpFactor;

    static unsigned int s_uiOptions;

    static float s_fLightningValue;

    static pcRedShaderDef s_shaderDef;

    static PblVector4 s_BumpSpecularTextureTransform[2];

    static pcTerrainShader s_Factory;

    static PblVector4 s_BumpLuminosityTextureTransform[2];

    static PblVector4 s_FarTextureTransform;

    static PblVector4 s_TextureTransform[16][2];

    static PblVector4 s_FarDetailTextureTransform;

    static PblMatrix s_mProjectionRestore;

    static unsigned int s_uiRenderTypeHash;

    static PblVector4 s_DetailTextureTransform[2];

    static unsigned int s_uiShadowMapWrapMode;

private:

    pcTerrainShader();

    virtual pcRedShader* _Create(unsigned int uiFlags,
                                 const unsigned int* pParams,
                                 unsigned int uiNumParams,
                                 unsigned int uiMaterialFlags,
                                 const RedColor& color0,
                                 const RedColor& color1,
                                 float fSpecularPower) const;
    virtual void _Read(PblFileChunk& chunk) const;
    virtual void _StaticInit() const;
    virtual pcRedShaderDef* GetShaderDef() const;
    virtual void InitFixedFunctionShaderDef() const;

    void _Init(unsigned int uiFlags,
               const unsigned int* pParams,
               unsigned int uiNumParams,
               unsigned int uiMaterialFlags,
               const RedColor& color0,
               const RedColor& color1,
               float fSpecularPower);
    void _InitPipelineFuncArray();
};
