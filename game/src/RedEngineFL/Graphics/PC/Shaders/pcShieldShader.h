#pragma once

#include <stddef.h>
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "PebbleFL/Common/PblVector.h"

class pcRedVertexFormat;

class pcShieldShader : public pcRedShader
{
public:

    pcShieldShader(unsigned int uiFlags,
                   const unsigned int* pParams,
                   unsigned int uiNumParams,
                   unsigned int uiMaterialFlags,
                   const RedColor& color0,
                   const RedColor& color1,
                   float fArg7);

    virtual ~pcShieldShader()
    {
    }

    virtual RenderPhaseT GetRenderPhase(const RenderItem*, unsigned int) const;
    virtual unsigned int GetID(unsigned int uiPass) const;
    virtual unsigned int GetRenderTypeHash() const;
    virtual RedShadingState* CreateShadingState() const;
    virtual void Bind();

    void SetSpecularPower(float fPower);

    void SetTexOffset(float fOffsetU, float fOffsetV)
    {
        m_fOffsetU = fOffsetU;
        m_fOffsetV = fOffsetV;
    }

    void SetViewAngleFactor(float fFactor, float fMinDistSqr)
    {
        m_fViewAngleFactor = fFactor;
        m_fVertexMinDistSqr = fMinDistSqr;
    }

    static void SetNearSceneFade(float fFadeStart, float fFadeEnd)
    {
        s_fFadeStart = fFadeStart;
        s_fFadeEnd = fFadeEnd;
    }

private:

    static PblMatrix _GetNearSceneFadeTextureTransform();
    virtual void _Read(PblFileChunk& chunk) const;
    virtual void InitFixedFunctionShaderDef() const;
    virtual pcRedShader* _Create(unsigned int uiFlags,
                                 const unsigned int* pParams,
                                 unsigned int uiNumParams,
                                 unsigned int uiMaterialFlags,
                                 const RedColor& color0,
                                 const RedColor& color1,
                                 float fArg7) const;
    virtual pcRedShaderDef* GetShaderDef() const;

public:
    unsigned int GetState_Fixed(const RenderItem* pItem) const;
    unsigned int GetState_Prog1(const RenderItem*) const;
    void Begin_Fixed(unsigned int, unsigned int) const;
    void Begin_Prog1(unsigned int, unsigned int) const;
    void End_Fixed(unsigned int, unsigned int) const;
    void End_Prog1(unsigned int, unsigned int) const;
    void Render_Fixed(const RenderItem* pItem, unsigned int) const;
    void Render_Prog1(const RenderItem* pItem, unsigned int) const;

    pcRedVertexFormat* m_pVertexInputFormat;
    unsigned int m_uiTextureHash;
    unsigned int m_uiMaterialFlags;
    RedColor m_colorDiffuse;
    RedColor m_colorSpecular;
    float m_specPower;
    float m_specSizeInv;
    float m_fOffsetU;
    float m_fOffsetV;
    float m_fViewAngleFactor;
    float m_fVertexMinDistSqr;

    static unsigned int s_uiID;

    static GetStateFuncT GetStateFuncArray[MAX_PIPELINES];

    static BeginFuncT BeginFuncArray[MAX_PIPELINES];

    static EndFuncT EndFuncArray[MAX_PIPELINES];

    static RenderFuncT RenderFuncArray[MAX_PIPELINES];

    static float s_fFadeStart;

    static float s_fFadeEnd;

    static unsigned int s_uiRenderTypeHash;

    static pcRedShaderDef s_shaderDef;

    static PblVector3 s_vLightDir;

    static PblVector3 s_vLightX;

    static PblVector3 s_vLightY;

    static pcShieldShader s_Factory;

private:

    pcShieldShader();

    void _InitPipelineFuncArray();

    void _Init(unsigned int uiFlags,
               const unsigned int* pParams,
               unsigned int uiNumParams,
               unsigned int uiMaterialFlags,
               const RedColor& color0,
               const RedColor& color1,
               float fArg7);
};
