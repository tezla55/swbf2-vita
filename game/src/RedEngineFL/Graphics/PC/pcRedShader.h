#ifndef SWBF2_GRAPHICS_PC_PCREDSHADER_H
#define SWBF2_GRAPHICS_PC_PCREDSHADER_H

#include <stddef.h>

#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblRef.h"
#include "RedEngineFL/Graphics/RedColor.h"

#include "pcRedAutoSettings.h"

const unsigned int kuiNormalShader = 0xe68b9c52  ;
const unsigned int kuiFlareShader = 0x96834737  ;
const unsigned int kuiHDRShader = 0xfeb6dbe1  ;
const unsigned int kuiSampleShader = 0x96e382a7  ;
const unsigned int kuiShimmerShader = 0x4cc5882a  ;

class PblFileChunk;
class RedShadingState;
class pcRedPixelShader;
class pcRedShader;
class pcRedShaderDef;
class pcRedVertexFormat;
class pcRedVertexShader;
struct RedMaterial;
struct RedShaderData;
struct RenderItem;

class PblMatrix;
class pcRedPrimitive;
struct RedLightingState;
struct RenderItem
{
    pcRedPrimitive* pPrim;
    pcRedShader* pRootShader;
    pcRedShader* pShaderChain[3];
    unsigned short uiShaderChainSize;
    unsigned short uiCurrentShader;
    unsigned int uiShaderState;
    PblMatrix* pmObjWorld;
    PblMatrix* pBoneMatrices;
    unsigned short numBoneMatrices;
    RedColor tweakColor;
    RedShadingState* pShadingState;
    unsigned int flags;
    IDirect3DQuery9* pVisibilityQuery;
    RedLightingState* pLightingState;
    unsigned int uiEnvState;
    float fStencilShadowLength;
    unsigned int unknown44;

    RenderItem();

    void Free();

    ~RenderItem();
};

enum RenderPhaseT
{
    RENDERPHASE_OPAQUE = 1,
    RENDERPHASE_PRESHADOW_TRANSPARENT = 2,
    RENDERPHASE_SHADOW = 4,
    RENDERPHASE_POSTSHADOW = 8,
    RENDERPHASE_TRANSPARENT = 16,
    RENDERPHASE_POSTTRANSPARENT = 32,
    RENDERPHASE_ALL = 63,
    RENDERPHASE_FORCE_DWORD = 2147483647
};

class pcRedShaderDef
{
public:

    enum { MAX_PASSES = 4 };

    pcRedShaderDef();
    pcRedShaderDef(const char* pcName);
    ~pcRedShaderDef();

    struct PassT
    {
        unsigned int uiPassCaps;
        pcRedVertexShader** apVertexShaders;
        pcRedPixelShader* pPixelShader;
    };

    struct StateT
    {
        unsigned int uiID;
        unsigned int uiNumPasses;
        PassT pass[MAX_PASSES];
    };

    struct FixedFunctionStateT
    {
        unsigned int uiNumPasses;
        unsigned int uiPassCaps[MAX_PASSES];
    };

    void InitFixedFunction(unsigned int uiVertexFormatSupport,
                           unsigned int uiNumStates,
                           const FixedFunctionStateT* const pStates);

    void BindOnRead(pcRedShader* pShader);

    void LoadVertexAndPixelShader(unsigned int uiState, unsigned int uiPass,
                                  unsigned int uiVertexShader) const;

    unsigned int GetPassCaps(unsigned int uiState, unsigned int uiPass) const
    {
        return m_states[uiState].pass[uiPass].uiPassCaps;
    }

    void Reset();

    static void __cdecl Cleanup();

    void Read(PblFileChunk& chunk);

private:

    void ReadPipeline(PblFileChunk& chunk, unsigned int uiNumPipelines);

    void ReadState(PblFileChunk& chunk);

public:
    unsigned int m_uiNameHash;
    StateT* m_states;
    unsigned int m_uiNumStates;
    unsigned int m_uiVertexShaderPoolSize;
    unsigned int m_uiPixelShaderPoolSize;
    pcRedPixelShader** m_pixelShaderPool;
    pcRedVertexShader** m_vertexShaderPool;
    unsigned int m_uiVertexFormatSupport;
    PipelineT m_supportedPipeline;
    unsigned int m_uiNumShadersToBind;
    pcRedShader** m_apShadersToBind;

    static unsigned int s_IDCount;

    static void __cdecl Init();
};

class pcRedShader : public PblRef
{

    friend class RedRenderer;

public:

    typedef unsigned int (pcRedShader::*GetStateFuncT)(const RenderItem*) const;
    typedef void (pcRedShader::*BeginFuncT)(unsigned int, unsigned int) const;
    typedef void (pcRedShader::*EndFuncT)(unsigned int, unsigned int) const;
    typedef void (pcRedShader::*RenderFuncT)(const RenderItem*, unsigned int) const;

    pcRedShader();

    virtual ~pcRedShader()
    {
    }

    virtual RenderPhaseT GetRenderPhase(const RenderItem*, unsigned int) const = 0;
    virtual unsigned int GetID(unsigned int) const = 0;
    virtual unsigned int GetRenderTypeHash() const = 0;

    virtual RedShadingState* CreateShadingState() const;

    virtual void SetData(const RedShaderData&);

    virtual void Bind() = 0;

    virtual unsigned int GetZPrepassState() const;

    virtual void RenderZPrepass(const RenderItem*) const;

    virtual bool SortAsZWritingTransparent() const;
    virtual bool IsTransparent() const;

    virtual unsigned short GetShaderChain(pcRedShader** const ppOut,
                                          unsigned short usCount,
                                          const RenderItem*);

    virtual int GetDiffuseMapHash(int, int);

    unsigned int GetPassCaps(unsigned int uiState, unsigned int uiPass) const
    {
        return GetShaderDef()->GetPassCaps(uiState, uiPass);
    }

    void Render(const RenderItem* pItem, unsigned int uiPass) const
    {
        (this->*RenderFunc)(pItem, uiPass);
    }

    static void __cdecl Init();

protected:

    virtual pcRedShader* _Create(unsigned int uiFlags,
                                 const unsigned int* pParams,
                                 unsigned int uiArg3,
                                 unsigned int uiArg4,
                                 const RedColor& color0,
                                 const RedColor& color1,
                                 float fArg7) const = 0;

    virtual void _Read(PblFileChunk&) const = 0;

    virtual void _StaticInit() const;

    virtual pcRedShaderDef* GetShaderDef() const = 0;
    virtual void InitFixedFunctionShaderDef() const = 0;

public:

    static pcRedShader* __cdecl Create(unsigned int uiNameHash,
                                       unsigned int uiFlags,
                                       const unsigned int* pParams,
                                       unsigned int uiArg3,
                                       unsigned int uiArg4,
                                       const RedColor& color0,
                                       const RedColor& color1,
                                       float fArg7);

enum
{
FACTORY_SLOTS = 256
}
;

    static PblHashTable<const pcRedShader, FACTORY_SLOTS>& _GetFactoryTable();

protected:

    static unsigned int __cdecl _Register(unsigned int uiHash, const pcRedShader* pFactory);

    void _BindPipeline(const GetStateFuncT* pGetState,
                       const BeginFuncT* pBegin,
                       const EndFuncT* pEnd,
                       const RenderFuncT* pRender);

public:

    static void __cdecl Read(PblFileChunk& chunk);
    static void __cdecl Cleanup();

    GetStateFuncT GetStateFunc;
    BeginFuncT BeginFunc;
    EndFuncT EndFunc;
    RenderFuncT RenderFunc;

    RedMaterial* m_material;
};

#endif
