#pragma once

#include <stddef.h>
#include "RedEngineFL/Graphics/PC/pcRedShader.h"

class pcInterfaceShader : public pcRedShader
{
public:

    enum ModeT
    {
        INTERFACE_MODE_MASKEDBITMAP = 0,
        INTERFACE_MODE_VECTOR = 1,
        INTERFACE_MODE_BITMAP = 2
    };

    pcInterfaceShader(unsigned int uiFlags,
                      const unsigned int* pParams,
                      unsigned int uiNumParams,
                      unsigned int uiMaterialFlags,
                      const RedColor& color0,
                      const RedColor& color1,
                      float fArg7);

    virtual ~pcInterfaceShader()
    {
    }

    virtual RenderPhaseT GetRenderPhase(const RenderItem*, unsigned int) const;
    virtual unsigned int GetID(unsigned int uiPass) const;
    virtual unsigned int GetRenderTypeHash() const;
    virtual void Bind();

private:
    virtual void _Read(PblFileChunk& chunk) const;

    virtual void _StaticInit() const;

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

    unsigned int GetState_Fixed(const RenderItem*) const;
    unsigned int GetState_Prog1(const RenderItem*) const;
    void Begin_Fixed(unsigned int, unsigned int) const;
    void Begin_Prog1(unsigned int, unsigned int) const;
    void End_Fixed(unsigned int, unsigned int) const;
    void End_Prog1(unsigned int, unsigned int) const;
    void Render_Fixed(const RenderItem*, unsigned int) const;
    void Render_Prog1(const RenderItem*, unsigned int) const;

    unsigned int GetTexture() const { return m_textureHash; }

    void SetTexture(unsigned int uiTextureHash) { m_textureHash = uiTextureHash; }

    void SetBitmapMask(unsigned int uiMaskHash) { m_bitmapMaskHash = uiMaskHash; }

    unsigned int m_textureHash;
    unsigned int m_bitmapMaskHash;

    bool m_shadowEnable;
    ModeT m_mode;
    unsigned int m_materialFlags;

    static unsigned int s_uiID;

    static pcRedVertexFormat* s_pBitmapTexVertexFormat;

    static pcRedVertexFormat* s_pBitmapPosVertexFormat;

    static pcRedVertexFormat* s_pMaskedVertexFormat;

    static pcRedVertexFormat* s_pVectorVertexFormat;

    static GetStateFuncT GetStateFuncArray[MAX_PIPELINES];

    static BeginFuncT BeginFuncArray[MAX_PIPELINES];

    static EndFuncT EndFuncArray[MAX_PIPELINES];

    static RenderFuncT RenderFuncArray[MAX_PIPELINES];

    static pcRedShaderDef s_shaderDef;

    static unsigned int s_uiRenderTypeHash;

    static pcInterfaceShader s_Factory;

private:

    pcInterfaceShader();

    void _Init(unsigned int uiFlags,
               const unsigned int* pParams,
               unsigned int uiNumParams,
               unsigned int uiMaterialFlags,
               const RedColor& color0,
               const RedColor& color1,
               float fArg7);

    void _InitPipelineFuncArray();
};
