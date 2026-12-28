extern "C" { void Stage2Log(const char* fmt, ...); extern int g_r0Shaders; void R0Pipeline(unsigned); void R0VShader(const void*, unsigned); void R0PShader(const void*, unsigned); }

extern "C" {
void Stage2Log(const char* fmt, ...);
double Stage2NowMs();
void Stage2AddSimMs(double ms);
void Stage2AddHarnMs(double ms);
void Stage2Frame(float deltaTime, float missionTime);
void Stage2CountSoldierSpawn();
void Stage2CountSoldierDeath();
void Stage2CountDamage();
void Stage2FreeFallback(void* block, void* ra0, void* ra1);
void Stage4StatusSetMission(const char* mission);
void Stage4StatusEvent(const char* what);
}
extern bool g_bNoRender;
#include "pcRedShader.h"

#include "RedEngineFL/Memory/engineAlloc.h"

#include "pcRedRenderer.h"

#include <stdlib.h>
#include <string.h>

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "pcRedPixelShader.h"
#include "pcRedVertexShader.h"

void __cdecl PblTraceP(const char* Format, ...);

PblHashTable<const pcRedShader, pcRedShader::FACTORY_SLOTS>&
    pcRedShader::_GetFactoryTable()
{
    static PblHashTable<const pcRedShader, FACTORY_SLOTS> s4_Table;
    return s4_Table;
}

unsigned int pcRedShaderDef::s_IDCount;

pcRedShader::pcRedShader()
{
    m_material = 0;
}

pcRedShaderDef::pcRedShaderDef(const char* pcName)
    : m_uiNameHash(PblHash(pcName))
    , m_uiNumStates(0)
    , m_uiVertexFormatSupport(0)
    , m_supportedPipeline(PIPELINE_FIXED)
{
    m_states = 0;
    m_pixelShaderPool = 0;
    m_vertexShaderPool = 0;
    m_uiNumShadersToBind = 0;
    m_apShadersToBind = 0;
}

pcRedShaderDef::pcRedShaderDef()
    : m_uiNameHash(0)
    , m_uiNumStates(0)
    , m_uiVertexFormatSupport(0)
    , m_supportedPipeline(PIPELINE_FIXED)
{
    m_states = 0;
    m_pixelShaderPool = 0;
    m_vertexShaderPool = 0;
    m_uiNumShadersToBind = 0;
    m_apShadersToBind = 0;
}

pcRedShaderDef::~pcRedShaderDef()
{
    Reset();
}

void pcRedShaderDef::BindOnRead(pcRedShader* pShader)
{
    if ((m_uiNumShadersToBind & 63) == 0)
    {
        pcRedShader** apShaders =
            (pcRedShader**)malloc((m_uiNumShadersToBind + 64) * sizeof(pcRedShader*));
        if (m_uiNumShadersToBind)
        {
            memcpy(apShaders, m_apShadersToBind, m_uiNumShadersToBind * sizeof(pcRedShader*));
            free(m_apShadersToBind);
        }
        m_apShadersToBind = apShaders;
    }
    m_apShadersToBind[m_uiNumShadersToBind++] = pShader;
}

void __cdecl pcRedShader::Cleanup()
{
    for (PblHashTable<const pcRedShader, FACTORY_SLOTS>::Itor it = _GetFactoryTable().Begin();
         it != _GetFactoryTable().End(); ++it)
    {
        const pcRedShader* pShader = it;
        pShader->GetShaderDef()->Reset();
    }

    pcRedShaderDef::Cleanup();
}

void __cdecl pcRedShaderDef::Cleanup()
{
    s_IDCount = 0;
}

pcRedShader* __cdecl pcRedShader::Create(unsigned int uiNameHash,
                                         unsigned int uiFlags,
                                         const unsigned int* pParams,
                                         unsigned int uiArg3,
                                         unsigned int uiArg4,
                                         const RedColor& color0,
                                         const RedColor& color1,
                                         float fArg7)
{
    const pcRedShader* pFactory = _GetFactoryTable().Find(uiNameHash);
    static int s4n = 0;
    const bool s4log = (s4n++ < 24);
    if (pFactory)
    {
        pcRedShader* const pNew = pFactory->_Create(uiFlags, pParams, uiArg3, uiArg4, color0, color1, fArg7);
        if (s4log)
        {
            Stage2Log("SHADER create %08x factory=%p entries=%u -> %p", uiNameHash,
                      (const void*)pFactory,
                      (unsigned)_GetFactoryTable().GetNumEntries(), (void*)pNew);
        }
        return pNew;
    }
    if (s4log)
    {
        Stage2Log("SHADER create %08x NO FACTORY entries=%u", uiNameHash,
                  (unsigned)_GetFactoryTable().GetNumEntries());
    }
    return 0;
}

RedShadingState* pcRedShader::CreateShadingState() const
{
    return 0;
}

unsigned short pcRedShader::GetShaderChain(pcRedShader** const ppOut,
                                           unsigned short,
                                           const RenderItem*)
{
    *ppOut = this;
    return 1;
}

int pcRedShader::GetDiffuseMapHash(int, int)
{
    return *(const int*)m_material;
}

unsigned int pcRedShader::GetZPrepassState() const
{
    return 0xffffffffu;
}

void __cdecl pcRedShader::Init()
{
    const unsigned int uiPipeline = RedRenderer::pcGetRenderCaps().pipeline;
    Stage2Log("SHADER Init pipeline=%u factories=%u", uiPipeline,
              (unsigned)_GetFactoryTable().GetNumEntries());

    pcRedShaderDef::Init();

    for (PblHashTable<const pcRedShader, FACTORY_SLOTS>::Itor it = _GetFactoryTable().Begin();
         it != _GetFactoryTable().End(); ++it)
    {
        (*it)._StaticInit();
        if (uiPipeline == 0 || (*it).GetShaderDef()->m_uiNameHash == 0)
        {
            (*it).InitFixedFunctionShaderDef();
        }
    }
}

void __cdecl pcRedShaderDef::Init()
{
    s_IDCount = 0;
}

void pcRedShaderDef::InitFixedFunction(unsigned int uiVertexFormatSupport,
                                       unsigned int uiNumStates,
                                       const FixedFunctionStateT* const pStates)
{
    m_uiVertexFormatSupport = uiVertexFormatSupport;
    m_supportedPipeline = PIPELINE_FIXED;
    m_uiNumStates = uiNumStates;
    m_states = new StateT[uiNumStates];

    for (unsigned int i = 0; i < uiNumStates; ++i)
    {
        m_states[i].uiID = ++s_IDCount;
        const unsigned int uiNumPasses = pStates[i].uiNumPasses;
        m_states[i].uiNumPasses = uiNumPasses;

        for (unsigned int p = 0; p < uiNumPasses; ++p)
        {
            m_states[i].pass[p].uiPassCaps = pStates[i].uiPassCaps[p];
            m_states[i].pass[p].apVertexShaders = 0;
            m_states[i].pass[p].pPixelShader = 0;
        }
    }
}

bool pcRedShader::IsTransparent() const
{
    return false;
}

void pcRedShaderDef::LoadVertexAndPixelShader(unsigned int uiState, unsigned int uiPass,
                                              unsigned int uiVertexShader) const
{
    if (m_supportedPipeline == PIPELINE_FIXED)
    {
        RedRenderer::pcLoadVertexShader(0);
        RedRenderer::pcLoadPixelShader(0);
    }
    else
    {
        RedRenderer::pcLoadVertexShader(m_states[uiState].pass[uiPass].apVertexShaders[uiVertexShader]);
        RedRenderer::pcLoadPixelShader(m_states[uiState].pass[uiPass].pPixelShader);
    }
}

void __cdecl pcRedShader::Read(PblFileChunk& chunk)
{
    Stage2Log("R0NOTE pcRedShader::Read");
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != CHUNK_ID('R', 'T', 'Y', 'P'))
        {
            continue;
        }

        char acName[256];
        child.ReadString(acName, 256);
        const unsigned int uiHash = PblHash(acName);
        PblTraceP("pcRedShader [%s]\tHash 0x%08x\n", acName, uiHash);

        const pcRedShader* pFactory = _GetFactoryTable().Find(uiHash);
        if (pFactory)
        {
            if (g_r0Shaders || RedRenderer::pcGetRenderCaps().pipeline != PIPELINE_FIXED)
            {
                pFactory->_Read(chunk);
            }
        }
        else
        {
            PblTraceP("Error: pcRedShader 0x%08x not found\n", uiHash);
        }
    }
}

void pcRedShaderDef::Read(PblFileChunk& chunk)
{
    unsigned int uiNumPipelines = 0;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('P', 'I', 'P', 'E'):
            ReadPipeline(child, uiNumPipelines);
            break;
        case CHUNK_ID('I', 'N', 'F', 'O'):
            uiNumPipelines = (unsigned int)child._pFile->Read32();
            m_uiVertexFormatSupport = child._pFile->Read8();
            break;
        }
    }

    if (m_uiNumShadersToBind)
    {
        for (unsigned int i = 0; i < m_uiNumShadersToBind; ++i)
        {
            m_apShadersToBind[i]->Bind();
        }

        free(m_apShadersToBind);
        m_apShadersToBind = 0;
        m_uiNumShadersToBind = 0;
    }
}

void pcRedShaderDef::ReadPipeline(PblFileChunk& chunk, unsigned int)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('I', 'N', 'F', 'O'):
        {
            const unsigned int uiPipeline = (unsigned int)child._pFile->Read32();
            R0Pipeline(uiPipeline);
            const PipelineT eCaps = RedRenderer::pcGetRenderCaps().pipeline;
            if (!g_r0Shaders && (eCaps == PIPELINE_FIXED ||
                                 (eCaps == PIPELINE_PROG1 && uiPipeline >= PIPELINE_PROG2)))
            {
                return;
            }

            m_supportedPipeline = (PipelineT)uiPipeline;
            m_uiNumStates = (unsigned int)child._pFile->Read32();
            m_uiVertexShaderPoolSize = (unsigned int)child._pFile->Read32();
            m_uiPixelShaderPoolSize = (unsigned int)child._pFile->Read32();
            m_states = new StateT[m_uiNumStates];
            m_pixelShaderPool = new pcRedPixelShader*[m_uiPixelShaderPoolSize];
            m_vertexShaderPool = new pcRedVertexShader*[m_uiVertexShaderPoolSize];
            break;
        }
        case CHUNK_ID('S', 'T', 'A', 'T'):
            ReadState(child);
            break;
        case CHUNK_ID('P', 'S', 'P', '_'):
        {
            int i = 0;
            while (!child.IsDone())
            {
                PblFileChunk program = child.ReadNextChild();
                if (program._iId == CHUNK_ID('P', 'S', '_', '_'))
                {
                    m_pixelShaderPool[i] = new pcRedPixelShader;
                    m_pixelShaderPool[i]->Read(program);
                    ++i;
                }
            }
            break;
        }
        case CHUNK_ID('V', 'S', 'P', '_'):
        {
            int i = 0;
            while (!child.IsDone())
            {
                PblFileChunk program = child.ReadNextChild();
                if (program._iId == CHUNK_ID('V', 'S', '_', '_'))
                {
                    m_vertexShaderPool[i] = new pcRedVertexShader;
                    m_vertexShaderPool[i]->Read(program);
                    ++i;
                }
            }
            break;
        }
        }
    }
}

void pcRedShaderDef::ReadState(PblFileChunk& chunk)
{
    unsigned int iState = -1;
    unsigned int iPass = -1;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('P', 'A', 'S', 'S'):
            while (!child.IsDone())
            {
                PblFileChunk item = child.ReadNextChild();
                switch (item._iId)
                {
                case CHUNK_ID('P', 'V', 'S', '_'):
                {
                    const unsigned int iSlot = item._pFile->Read32();
                    const unsigned int iProgram = item._pFile->Read32();
                    m_states[iState].pass[iPass].apVertexShaders[iSlot] = m_vertexShaderPool[iProgram];
                    break;
                }

                case CHUNK_ID('P', 'P', 'S', '_'):
                    m_states[iState].pass[iPass].pPixelShader =
                        m_pixelShaderPool[item._pFile->Read32()];
                    break;

                case CHUNK_ID('I', 'N', 'F', 'O'):
                {
                    ++iPass;
                    m_states[iState].pass[iPass] = PassT();
                    m_states[iState].pass[iPass].uiPassCaps = (unsigned int)item._pFile->Read32();
                    m_states[iState].pass[iPass].apVertexShaders = new pcRedVertexShader*[255];
                    memset(m_states[iState].pass[iPass].apVertexShaders, 0, 255 * sizeof(pcRedVertexShader*));
                    break;
                }
                }
            }
            break;

        case CHUNK_ID('I', 'N', 'F', 'O'):
        {
            iState = child._pFile->Read32();
            const unsigned int uiNumPasses = (unsigned int)child._pFile->Read32();
            m_states[iState].uiNumPasses = uiNumPasses;
            m_states[iState].uiID = ++s_IDCount;
            break;
        }
        }
    }
}

void pcRedShader::RenderZPrepass(const RenderItem*) const
{
}

void pcRedShaderDef::Reset()
{
    for (unsigned int i = 0; i < m_uiNumStates; ++i)
    {
        for (unsigned int j = 0; j < m_states[i].uiNumPasses; ++j)
        {
            delete[] m_states[i].pass[j].apVertexShaders;
        }
    }

    for (unsigned int i = 0; i < m_uiPixelShaderPoolSize; ++i)
    {
        delete m_pixelShaderPool[i];
    }

    for (unsigned int i = 0; i < m_uiVertexShaderPoolSize; ++i)
    {
        delete m_vertexShaderPool[i];
    }

    delete[] m_states;
    m_states = 0;
    delete[] m_pixelShaderPool;
    m_pixelShaderPool = 0;
    delete[] m_vertexShaderPool;
    m_vertexShaderPool = 0;
    m_uiNumStates = 0;
    m_uiVertexFormatSupport = 0;
    m_supportedPipeline = PIPELINE_FIXED;
    m_uiNumShadersToBind = 0;
    m_apShadersToBind = 0;
}

void pcRedShader::SetData(const RedShaderData&)
{
}

bool pcRedShader::SortAsZWritingTransparent() const
{
    return false;
}

void pcRedShader::_BindPipeline(const GetStateFuncT* pGetState,
                                const BeginFuncT* pBegin,
                                const EndFuncT* pEnd,
                                const RenderFuncT* pRender)
{
    const int iPipeline = (int)RedRenderer::pcGetRenderCaps().pipeline;

    if (iPipeline != 0)
    {
        const pcRedShaderDef* pDef = GetShaderDef();
        if (pDef->m_uiNameHash != 0 && pDef->m_uiNumStates == 0)
        {
            GetStateFunc = 0;
            BeginFunc = 0;
            EndFunc = 0;
            RenderFunc = 0;
            GetShaderDef()->BindOnRead(this);
            return;
        }
    }

    for (int i = PIPELINE_PROG2; i >= PIPELINE_FIXED; --i)
    {
        if (iPipeline < i || pRender[i] == 0)
        {
            continue;
        }
        if ((int)GetShaderDef()->m_supportedPipeline < i)
        {
            continue;
        }

        GetStateFunc = pGetState[i];
        BeginFunc = pBegin[i];
        EndFunc = pEnd[i];
        RenderFunc = pRender[i];
        return;
    }
}

unsigned int __cdecl pcRedShader::_Register(unsigned int uiHash, const pcRedShader* pFactory)
{
    _GetFactoryTable().Store(uiHash, pFactory);
    static int s4n = 0;
    if (s4n++ < 40)
    {
        Stage2Log("SHADER register %08x factory=%p entries=%u table=%p", uiHash,
                  (const void*)pFactory,
                  (unsigned)_GetFactoryTable().GetNumEntries(),
                  (const void*)&_GetFactoryTable());
    }

    return (unsigned int)_GetFactoryTable().GetNumEntries();
}

void pcRedShader::_StaticInit() const
{
}

extern unsigned int g_pcNormalShader;
extern unsigned int g_pcInterfaceShader;
extern unsigned int g_pcZPrepassShader;
extern unsigned int g_pcParticleShader;
extern unsigned int g_pcTerrainShader2;
extern unsigned int g_pcSkyFogShader;
extern unsigned int g_pcLightBeamShader;
extern unsigned int g_pcRainShader;
extern unsigned int g_pcSampleShader;
extern unsigned int g_pcFlareShader;
extern unsigned int g_pcClearShader;
extern unsigned int g_pcStencilShadowShader;
extern unsigned int g_pcShadowQuadShader;
extern unsigned int g_pcWaterShader;
extern unsigned int g_pcPreReflectionShader;
extern unsigned int g_pcNormalMapAdderShader;
extern unsigned int g_pcOceanShader;
extern unsigned int g_pcRefractionShader;
extern unsigned int g_pcDecalShader;
extern unsigned int g_pcFilterCopyShader;
extern unsigned int g_pcShieldShader;
extern unsigned int g_pcPerVertexDiffuseLightingShader;
extern unsigned int g_pcPerPixelDiffuseLightingShader;
extern unsigned int g_pcSpecularLightingShader;
extern unsigned int g_pcHDRShader;
extern unsigned int g_pcTerrainShader;

static int _link_pcNormalShader() { return ++g_pcNormalShader; }

static unsigned int s_pcNormalShaderLinked = _link_pcNormalShader();

static int _link_pcInterfaceShader() { return ++g_pcInterfaceShader; }

static unsigned int s_pcInterfaceShaderLinked = _link_pcInterfaceShader();

static int _link_pcZPrepassShader() { return ++g_pcZPrepassShader; }

static unsigned int s_pcZPrepassShaderLinked = _link_pcZPrepassShader();

static int _link_pcParticleShader() { return ++g_pcParticleShader; }

static unsigned int s_pcParticleShaderLinked = _link_pcParticleShader();

static int _link_pcTerrainShader2() { return ++g_pcTerrainShader2; }

static unsigned int s_pcTerrainShader2Linked = _link_pcTerrainShader2();

static int _link_pcSkyFogShader() { return ++g_pcSkyFogShader; }

static unsigned int s_pcSkyFogShaderLinked = _link_pcSkyFogShader();

static int _link_pcLightBeamShader() { return ++g_pcLightBeamShader; }

static unsigned int s_pcLightBeamShaderLinked = _link_pcLightBeamShader();

static int _link_pcRainShader() { return ++g_pcRainShader; }

static unsigned int s_pcRainShaderLinked = _link_pcRainShader();

static int _link_pcSampleShader() { return ++g_pcSampleShader; }

static unsigned int s_pcSampleShaderLinked = _link_pcSampleShader();

static int _link_pcFlareShader() { return ++g_pcFlareShader; }

static unsigned int s_pcFlareShaderLinked = _link_pcFlareShader();

static int _link_pcClearShader() { return ++g_pcClearShader; }

static unsigned int s_pcClearShaderLinked = _link_pcClearShader();

static int _link_pcStencilShadowShader() { return ++g_pcStencilShadowShader; }

static unsigned int s_pcStencilShadowShaderLinked = _link_pcStencilShadowShader();

static int _link_pcShadowQuadShader() { return ++g_pcShadowQuadShader; }

static unsigned int s_pcShadowQuadShaderLinked = _link_pcShadowQuadShader();

static int _link_pcWaterShader() { return ++g_pcWaterShader; }

static unsigned int s_pcWaterShaderLinked = _link_pcWaterShader();

static int _link_pcPreReflectionShader() { return ++g_pcPreReflectionShader; }

static unsigned int s_pcPreReflectionShaderLinked = _link_pcPreReflectionShader();

static int _link_pcNormalMapAdderShader() { return ++g_pcNormalMapAdderShader; }

static unsigned int s_pcNormalMapAdderShaderLinked = _link_pcNormalMapAdderShader();

static int _link_pcOceanShader() { return ++g_pcOceanShader; }

static unsigned int s_pcOceanShaderLinked = _link_pcOceanShader();

static int _link_pcRefractionShader() { return ++g_pcRefractionShader; }

static unsigned int s_pcRefractionShaderLinked = _link_pcRefractionShader();

static int _link_pcDecalShader() { return ++g_pcDecalShader; }

static unsigned int s_pcDecalShaderLinked = _link_pcDecalShader();

static int _link_pcFilterCopyShader() { return ++g_pcFilterCopyShader; }

static unsigned int s_pcFilterCopyShaderLinked = _link_pcFilterCopyShader();

static int _link_pcShieldShader() { return ++g_pcShieldShader; }

static unsigned int s_pcShieldShaderLinked = _link_pcShieldShader();

static int _link_pcPerVertexDiffuseLightingShader() { return ++g_pcPerVertexDiffuseLightingShader; }

static unsigned int s_pcPerVertexDiffuseLightingShaderLinked = _link_pcPerVertexDiffuseLightingShader();

static int _link_pcPerPixelDiffuseLightingShader() { return ++g_pcPerPixelDiffuseLightingShader; }

static unsigned int s_pcPerPixelDiffuseLightingShaderLinked = _link_pcPerPixelDiffuseLightingShader();

static int _link_pcSpecularLightingShader() { return ++g_pcSpecularLightingShader; }

static unsigned int s_pcSpecularLightingShaderLinked = _link_pcSpecularLightingShader();

static int _link_pcHDRShader() { return ++g_pcHDRShader; }

static unsigned int s_pcHDRShaderLinked = _link_pcHDRShader();

static int _link_pcTerrainShader() { return ++g_pcTerrainShader; }

static unsigned int s_pcTerrainShaderLinked = _link_pcTerrainShader();
