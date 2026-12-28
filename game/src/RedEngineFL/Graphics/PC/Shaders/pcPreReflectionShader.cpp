#include <string.h>
#include "pcPreReflectionShader.h"

#include "PebbleFL/Common/PblChunk.h"
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexFormat.h"

void __cdecl PblTraceP(const char* Format, ...);

unsigned int pcPreReflectionShader::s_uiID;
pcRedShader::GetStateFuncT pcPreReflectionShader::GetStateFuncArray[MAX_PIPELINES];
pcRedShader::BeginFuncT pcPreReflectionShader::BeginFuncArray[MAX_PIPELINES];
pcRedShader::EndFuncT pcPreReflectionShader::EndFuncArray[MAX_PIPELINES];
pcRedShader::RenderFuncT pcPreReflectionShader::RenderFuncArray[MAX_PIPELINES];

pcRedShaderDef pcPreReflectionShader::s_shaderDef("prereflection_shader.xml");

pcPreReflectionShader::pcPreReflectionShader()
{
    memset(GetStateFuncArray, 0, sizeof(GetStateFuncArray));
    memset(BeginFuncArray, 0, sizeof(BeginFuncArray));
    memset(EndFuncArray, 0, sizeof(EndFuncArray));
    memset(RenderFuncArray, 0, sizeof(RenderFuncArray));

    s_uiID = _Register(s_uiRenderTypeHash, this);

    _InitPipelineFuncArray();
}

pcPreReflectionShader::pcPreReflectionShader(unsigned int uiFlags,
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

void pcPreReflectionShader::Begin_Fixed(unsigned int, unsigned int) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0);
}

void pcPreReflectionShader::Begin_Prog1(unsigned int, unsigned int) const
{
    RedRenderer::pcSetCullMode(PCREDCULL_NONE);
    RedRenderer::pcSetRenderState(D3DRS_FOGENABLE, FALSE);
    RedRenderer::pcSetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
    RedRenderer::pcSetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    RedRenderer::pcSetRenderState(D3DRS_COLORWRITEENABLE, 0);
}

void pcPreReflectionShader::Bind()
{
    _BindPipeline(GetStateFuncArray, BeginFuncArray, EndFuncArray, RenderFuncArray);
}

void pcPreReflectionShader::End_Fixed(unsigned int, unsigned int) const
{
}

void pcPreReflectionShader::End_Prog1(unsigned int, unsigned int) const
{
}

unsigned int pcPreReflectionShader::GetID(unsigned int uiPass) const
{
    return s_shaderDef.m_states[uiPass].uiID;
}

RenderPhaseT pcPreReflectionShader::GetRenderPhase(const RenderItem*, unsigned int) const
{
    return RENDERPHASE_OPAQUE;
}

unsigned int pcPreReflectionShader::GetRenderTypeHash() const
{
    return s_uiRenderTypeHash;
}

pcRedShaderDef* pcPreReflectionShader::GetShaderDef() const
{
    return &s_shaderDef;
}

unsigned int pcPreReflectionShader::GetState_Fixed(const RenderItem*) const
{
    return 1;
}

unsigned int pcPreReflectionShader::GetState_Prog1(const RenderItem*) const
{
    return 1;
}

void pcPreReflectionShader::InitFixedFunctionShaderDef() const
{

    static const pcRedShaderDef::FixedFunctionStateT aFFStates[1] =
    {
        { 1, { 0x11, 0x00, 0x00, 0x00 } },
    };

    GetShaderDef()->InitFixedFunction(0, 1, aFFStates);
}

void pcPreReflectionShader::Render_Fixed(const RenderItem* pItem, unsigned int) const
{
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();
}

void pcPreReflectionShader::Render_Prog1(const RenderItem* pItem, unsigned int) const
{
    RedRenderer::pcLoadFormat(m_pVertexFormat);
    pItem->pPrim->Draw();
}

pcRedShader* pcPreReflectionShader::_Create(unsigned int uiFlags,
                                            const unsigned int* pParams,
                                            unsigned int uiNumParams,
                                            unsigned int uiMaterialFlags,
                                            const RedColor& color0,
                                            const RedColor& color1,
                                            float fArg7) const
{
    return new pcPreReflectionShader(uiFlags, pParams, uiNumParams, uiMaterialFlags,
                                     color0, color1, fArg7);
}

void pcPreReflectionShader::_Init(unsigned int uiFlags,
                                  const unsigned int*,
                                  unsigned int,
                                  unsigned int uiMaterialFlags,
                                  const RedColor&,
                                  const RedColor&,
                                  float)
{
    m_uiMaterialFlags = uiMaterialFlags;
    m_pVertexFormat = pcRedVertexFormat::Create(uiFlags, 2);
}

void pcPreReflectionShader::_InitPipelineFuncArray()
{
    GetStateFuncArray[PIPELINE_FIXED] =
        (GetStateFuncT)(&pcPreReflectionShader::GetState_Fixed);
    BeginFuncArray[PIPELINE_FIXED] =
        (BeginFuncT)(&pcPreReflectionShader::Begin_Fixed);
    EndFuncArray[PIPELINE_FIXED] =
        (EndFuncT)(&pcPreReflectionShader::End_Fixed);
    RenderFuncArray[PIPELINE_FIXED] =
        (RenderFuncT)(&pcPreReflectionShader::Render_Fixed);

    GetStateFuncArray[PIPELINE_PROG1] =
        (GetStateFuncT)(&pcPreReflectionShader::GetState_Prog1);
    BeginFuncArray[PIPELINE_PROG1] =
        (BeginFuncT)(&pcPreReflectionShader::Begin_Prog1);
    EndFuncArray[PIPELINE_PROG1] =
        (EndFuncT)(&pcPreReflectionShader::End_Prog1);
    RenderFuncArray[PIPELINE_PROG1] =
        (RenderFuncT)(&pcPreReflectionShader::Render_Prog1);
}

void pcPreReflectionShader::_Read(PblFileChunk& chunk) const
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

void pcPreReflectionShader::_StaticInit() const
{
}

unsigned int pcPreReflectionShader::s_uiRenderTypeHash = PblHash("PreReflection");

pcPreReflectionShader pcPreReflectionShader::s_Factory;

unsigned int g_pcPreReflectionShader;
