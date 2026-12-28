#include "stage4_prof.h"
extern "C" int g_r0CpuOld;
static int g_r0NoPoolRewind = 0;
extern "C" void R0SetNoPoolRewind(int v) { g_r0NoPoolRewind = v; }

static void* s_r0PrimVt[8]; static int s_r0PrimVtN = 0;
static inline bool R0PrimVtOk(void* v) { for (int i = 0; i < s_r0PrimVtN; ++i) if (s_r0PrimVt[i] == v) return true; return s_r0PrimVtN == 8 || s_r0PrimVtN == 0; }
static inline void R0PrimVtSeen(void* v) { for (int i = 0; i < s_r0PrimVtN; ++i) if (s_r0PrimVt[i] == v) return; if (s_r0PrimVtN < 8) s_r0PrimVt[s_r0PrimVtN++] = v; }
static unsigned g_r0TranspPush = 0;
extern "C" unsigned R0TranspPushes(void) { return g_r0TranspPush; }

extern "C" { void R0FpQueue(int idx, const void* world, const void* bones, unsigned nb, unsigned flags);
              void R0FpDraw(int idx, const void* world, const void* bones, unsigned nb, int skipW, int skipB);
              void R0FpLightAlloc(void); int R0StaleOn(void); }
struct IDirect3DDevice9;
extern "C" { extern int g_r0World; IDirect3DDevice9* R0CreateDevice();
void Stage2Log(const char* fmt, ...); int R0TraceOn(); int R0TerrainOn(); }
#ifdef VITA
#include <arm_neon.h>
#endif
#include "pcRedRenderer.h"

#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblPlane.h"
#include <d3dx9math.h>
#include "pcRedDeviceEnumerator.h"
#include "pcRedShader.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "pcRedPrimitive.h"
#include "pcRedVertexFormat.h"
#include "RedEngineFL/Graphics/RedShadingState.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include <stdlib.h>
#include <string.h>
#include "RedEngineFL/Util/RedWarning.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "StateManager_DX.h"
#include "pcRedAutoSettings.h"
#include "pcRedIndexBuffer.h"
#include "pcRedTexture.h"
#include "pcRedVertexBuffer.h"

#include "RedEngineFL/Graphics/RedAmbientLight.h"

#include "RedEngineFL/Graphics/RedDirectionalLight.h"

#include "RedEngineFL/Graphics/RedOmniLight.h"
#include "PebbleFL/Common/PblChunk.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "PebbleFL/Common/PblMath.h"
#include <math.h>
#include "RedEngineFL/Util/ext/Globals.h"

#include "RedEngineFL/Graphics/RedSpotLight.h"
#include "pcRedPixelShader.h"
#include "pcRedVertexShader.h"
#include "r0_jobs.h"

#ifdef VITA
extern "C" int g_r0ItemFast;
extern "C" int g_r0ItemVerify;
#define R0_ITEMFAST() g_r0ItemFast
#define R0_ITEMVERIFY() g_r0ItemVerify
#else
#define R0_ITEMFAST() 0
#define R0_ITEMVERIFY() 0
#endif

static unsigned char s_vsShadowValid = 0;

static int s_r0LitKnown = 0;
extern "C" { int g_r0LitSame = 1; int g_r0Reg40Known = 0; int g_r0SortTag = 1; }
static unsigned s_r0PrimKnown = 0, s_r0PrimHit = 0;
static unsigned s_r0LitN = 0, s_r0LitHit = 0, s_r0TpN = 0, s_r0TpWalk = 0;
extern "C" { unsigned g_r0Reg40N = 0, g_r0Reg40Hit = 0; }
static inline void R0VscTouch(int iFirst, int iLast)
{
    if (iLast >= 19 && iFirst <= 38) s_r0LitKnown = 0;
    if (iLast >= 40 && iFirst <= 40) g_r0Reg40Known = 0;
    if (iLast >= 12 && iFirst <= 15) s_r0PrimKnown = 0;
}

extern "C" { int g_r0Pld2 = 1; void R0TexPld(unsigned uiHash); }
static const RenderItem* s_r0Next = 0;

static unsigned long long s_r0QUsed = 0;
static inline void R0VscForget() { s_r0Next = 0; s_r0PrimKnown = 0; s_r0LitKnown = 0; g_r0Reg40Known = 0; }

class pcRedVertexShaderConstants
{
public:

    void Reset()
    {
        memset(m_Registers, 0, sizeof(m_Registers));
        m_iMinConstantSet = 0x60;
        m_iMaxConstantSet = 0;
        s_vsShadowValid = 0;
        R0VscForget();
    }

    pcRedVertexShaderConstantRegister* GetRegisters(int creg0, int numregs)
    {
        int iLast = creg0 + numregs - 1;
        R0VscTouch(creg0, iLast);
        if (m_iMinConstantSet > creg0)
        {
            m_iMinConstantSet = creg0;
        }
        if (m_iMaxConstantSet < iLast)
        {
            m_iMaxConstantSet = iLast;
        }
        return m_Registers;
    }

    pcRedVertexShaderConstantRegister* GetRegisterArray(int iFirst, int iCount)
    {
        const int iLast = iFirst + iCount - 1;
        R0VscTouch(iFirst, iLast);
        if (m_iMinConstantSet > iFirst)
        {
            m_iMinConstantSet = iFirst;
        }
        if (m_iMaxConstantSet < iLast)
        {
            m_iMaxConstantSet = iLast;
        }
        return m_Registers;
    }

    void Update();

    pcRedVertexShaderConstantRegister m_Registers[96];
    int m_iMinConstantSet;
    int m_iMaxConstantSet;
};

static pcRedVertexShaderConstantRegister s_vsShadow[96];

static inline bool VsRegEqual(const pcRedVertexShaderConstantRegister& a,
                              const pcRedVertexShaderConstantRegister& b)
{
    const unsigned long long* pa = (const unsigned long long*)a.component;
    const unsigned long long* pb = (const unsigned long long*)b.component;
    return pa[0] == pb[0] && pa[1] == pb[1];
}
static bool VsAllEqual(const pcRedVertexShaderConstantRegister* a,
                       const pcRedVertexShaderConstantRegister* b, int n)
{
    for (int i = 0; i < n; ++i)
    {
        if (!VsRegEqual(a[i], b[i])) return false;
    }
    return true;
}

extern "C" unsigned g_r0VsMismatch = 0;
extern "C" unsigned g_r0VsUploads = 0;
extern "C" unsigned g_r0VsRegs = 0;
extern "C" unsigned g_r0VsSkips = 0;

extern int g_r0PartAb; extern unsigned char g_r0TwinMark[2051];

STDMETHODIMP_(ULONG) FakeD3D::AddRef()
{
    return 0;
}

STDMETHODIMP FakeD3D::CheckDepthStencilMatch(UINT, D3DDEVTYPE, D3DFORMAT,
                                             D3DFORMAT, D3DFORMAT)
{
    return 0;
}

STDMETHODIMP FakeD3D::CheckDeviceFormat(UINT, D3DDEVTYPE, D3DFORMAT, DWORD,
                                        D3DRESOURCETYPE, D3DFORMAT)
{
    return 0;
}

STDMETHODIMP FakeD3D::CheckDeviceFormatConversion(UINT, D3DDEVTYPE, D3DFORMAT,
                                                  D3DFORMAT)
{
    return 0;
}

STDMETHODIMP FakeD3D::CheckDeviceMultiSampleType(UINT, D3DDEVTYPE, D3DFORMAT,
                                                 BOOL, D3DMULTISAMPLE_TYPE,
                                                 DWORD*)
{
    return 0;
}

STDMETHODIMP FakeD3D::CheckDeviceType(UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT,
                                      BOOL)
{
    return 0;
}

STDMETHODIMP FakeD3D::CreateDevice(UINT, D3DDEVTYPE, HWND, DWORD,
                                   D3DPRESENT_PARAMETERS*, IDirect3DDevice9**)
{
    return 0;
}

STDMETHODIMP FakeD3D::EnumAdapterModes(UINT, D3DFORMAT, UINT,
                                       D3DDISPLAYMODE* pMode)
{
    pMode->Width = 640;
    pMode->Height = 512;
    pMode->Format = D3DFMT_A8R8G8B8;
    return 0;
}

STDMETHODIMP_(UINT) FakeD3D::GetAdapterCount()
{
    return 1;
}

STDMETHODIMP FakeD3D::GetAdapterDisplayMode(UINT, D3DDISPLAYMODE*)
{
    return 0;
}

STDMETHODIMP FakeD3D::GetAdapterIdentifier(UINT, DWORD,
                                           D3DADAPTER_IDENTIFIER9*)
{
    return 0;
}

STDMETHODIMP_(UINT) FakeD3D::GetAdapterModeCount(UINT, D3DFORMAT)
{
    return 1;
}

STDMETHODIMP_(HMONITOR) FakeD3D::GetAdapterMonitor(UINT)
{
    return 0;
}

STDMETHODIMP FakeD3D::GetDeviceCaps(UINT, D3DDEVTYPE, D3DCAPS9*)
{
    return 0;
}

STDMETHODIMP FakeD3D::QueryInterface(REFIID, void**)
{
    return 0;
}

STDMETHODIMP FakeD3D::RegisterSoftwareDevice(void*)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3D::Release()
{
    return 0;
}

STDMETHODIMP FakeD3DCubeTexture::AddDirtyRect(D3DCUBEMAP_FACES, CONST RECT*)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DCubeTexture::AddRef()
{
    ++refCount;
    return 0;
}

STDMETHODIMP FakeD3DCubeTexture::FreePrivateData(REFGUID)
{
    return 0;
}

STDMETHODIMP_(void) FakeD3DCubeTexture::GenerateMipSubLevels()
{
}

STDMETHODIMP_(D3DTEXTUREFILTERTYPE) FakeD3DCubeTexture::GetAutoGenFilterType()
{
    return D3DTEXF_LINEAR;
}

STDMETHODIMP FakeD3DCubeTexture::GetCubeMapSurface(D3DCUBEMAP_FACES, UINT,
                                                   IDirect3DSurface9**)
{
    return 0;
}

STDMETHODIMP FakeD3DCubeTexture::GetDevice(IDirect3DDevice9**)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DCubeTexture::GetLOD()
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DCubeTexture::GetLevelCount()
{
    return 0;
}

STDMETHODIMP FakeD3DCubeTexture::GetLevelDesc(UINT, D3DSURFACE_DESC*)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DCubeTexture::GetPriority()
{
    return 0;
}

STDMETHODIMP FakeD3DCubeTexture::GetPrivateData(REFGUID, void*, DWORD*)
{
    return 0;
}

PblTimeBase* RedRenderer::GetTimeBase()
{
    return m_pTimeBase;
}

STDMETHODIMP_(D3DRESOURCETYPE) FakeD3DCubeTexture::GetType()
{
    return D3DRTYPE_CUBETEXTURE;
}

STDMETHODIMP FakeD3DCubeTexture::LockRect(D3DCUBEMAP_FACES, UINT,
                                          D3DLOCKED_RECT* pLockedRect,
                                          CONST RECT*, DWORD)
{
    if (lockCount++ == 0)
    {
        bits = new unsigned char[levels
                                              * length
                                              * length * 4];
    }
    pLockedRect->pBits = bits;
    return 0;
}

STDMETHODIMP_(void) FakeD3DCubeTexture::PreLoad()
{
}

STDMETHODIMP FakeD3DCubeTexture::QueryInterface(REFIID, void**)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DCubeTexture::Release()
{
    if (--refCount == 0)
    {
        delete this;
    }
    return 0;
}

STDMETHODIMP FakeD3DCubeTexture::SetAutoGenFilterType(D3DTEXTUREFILTERTYPE)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DCubeTexture::SetLOD(DWORD)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DCubeTexture::SetPriority(DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DCubeTexture::SetPrivateData(REFGUID, CONST void*, DWORD,
                                                DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DCubeTexture::UnlockRect(D3DCUBEMAP_FACES, UINT)
{
    if (--lockCount == 0)
    {
        delete[] bits;
        bits = 0;
    }
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DDevice::AddRef()
{
    ++refCount;
    return 0;
}

STDMETHODIMP FakeD3DDevice::BeginScene()
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::BeginStateBlock()
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::Clear(DWORD, CONST D3DRECT*, DWORD, D3DCOLOR,
                                  float, DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::ColorFill(IDirect3DSurface9*, CONST RECT*,
                                      D3DCOLOR)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateAdditionalSwapChain(
    D3DPRESENT_PARAMETERS*, IDirect3DSwapChain9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateCubeTexture(
    UINT EdgeLength, UINT Levels, DWORD, D3DFORMAT, D3DPOOL,
    IDirect3DCubeTexture9** ppCubeTexture, HANDLE*)
{
    *ppCubeTexture = new FakeD3DCubeTexture(EdgeLength, Levels);
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateDepthStencilSurface(
    UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL,
    IDirect3DSurface9**, HANDLE*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateIndexBuffer(
    UINT Length, DWORD, D3DFORMAT, D3DPOOL,
    IDirect3DIndexBuffer9** ppIndexBuffer, HANDLE*)
{
    *ppIndexBuffer = new FakeD3DIndexBuffer(Length);
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateOffscreenPlainSurface(
    UINT, UINT, D3DFORMAT, D3DPOOL, IDirect3DSurface9**, HANDLE*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreatePixelShader(CONST DWORD*,
                                              IDirect3DPixelShader9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateQuery(D3DQUERYTYPE, IDirect3DQuery9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateRenderTarget(
    UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL,
    IDirect3DSurface9**, HANDLE*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateStateBlock(D3DSTATEBLOCKTYPE,
                                             IDirect3DStateBlock9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateTexture(UINT Width, UINT Height, UINT,
                                          DWORD, D3DFORMAT Format, D3DPOOL,
                                          IDirect3DTexture9** ppTexture,
                                          HANDLE*)
{
    *ppTexture = new FakeD3DTexture(Width, Height, Format);
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateVertexBuffer(
    UINT Length, DWORD, DWORD, D3DPOOL,
    IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE*)
{
    *ppVertexBuffer = new FakeD3DVertexBuffer(Length);
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateVertexDeclaration(
    CONST D3DVERTEXELEMENT9*, IDirect3DVertexDeclaration9** ppDecl)
{
    *ppDecl = new FakeD3DVertexDeclaration;
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateVertexShader(CONST DWORD*,
                                               IDirect3DVertexShader9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::CreateVolumeTexture(
    UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD, D3DFORMAT Format,
    D3DPOOL, IDirect3DVolumeTexture9** ppVolumeTexture, HANDLE*)
{
    *ppVolumeTexture =
        new FakeD3DVolumeTexture(Width, Height, Depth, Levels, Format);
    return 0;
}

STDMETHODIMP FakeD3DDevice::DeletePatch(UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::DrawIndexedPrimitive(D3DPRIMITIVETYPE, INT, UINT,
                                                 UINT, UINT, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::DrawIndexedPrimitiveUP(
    D3DPRIMITIVETYPE, UINT, UINT, UINT, CONST void*, D3DFORMAT, CONST void*,
    UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::DrawPrimitive(D3DPRIMITIVETYPE, UINT, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::DrawPrimitiveUP(D3DPRIMITIVETYPE, UINT,
                                            CONST void*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::DrawRectPatch(UINT, CONST float*,
                                          CONST D3DRECTPATCH_INFO*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::DrawTriPatch(UINT, CONST float*,
                                         CONST D3DTRIPATCH_INFO*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::EndScene()
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::EndStateBlock(IDirect3DStateBlock9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::EvictManagedResources()
{
    return 0;
}

STDMETHODIMP_(UINT) FakeD3DDevice::GetAvailableTextureMem()
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetBackBuffer(UINT, UINT, D3DBACKBUFFER_TYPE,
                                          IDirect3DSurface9** ppBackBuffer)
{
    *ppBackBuffer = new FakeD3DSurface;
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetClipPlane(DWORD, float*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetClipStatus(D3DCLIPSTATUS9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetCreationParameters(
    D3DDEVICE_CREATION_PARAMETERS*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetCurrentTexturePalette(UINT*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetDepthStencilSurface(
    IDirect3DSurface9** ppZStencilSurface)
{
    *ppZStencilSurface = new FakeD3DSurface;
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetDeviceCaps(D3DCAPS9* pCaps)
{
    pCaps->VertexShaderVersion = D3DVS_VERSION(1, 1);
    pCaps->PixelShaderVersion = D3DPS_VERSION(1, 1);
    pCaps->MaxVertexShaderConst = 96;
    pCaps->MaxTextureWidth = 2048;
    pCaps->MaxTextureHeight = 2048;
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetDirect3D(IDirect3D9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetDisplayMode(UINT, D3DDISPLAYMODE*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetFVF(DWORD*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetFrontBufferData(UINT, IDirect3DSurface9*)
{
    return 0;
}

STDMETHODIMP_(void) FakeD3DDevice::GetGammaRamp(UINT, D3DGAMMARAMP*)
{
}

STDMETHODIMP FakeD3DDevice::GetIndices(IDirect3DIndexBuffer9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetLight(DWORD, D3DLIGHT9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetLightEnable(DWORD, BOOL*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetMaterial(D3DMATERIAL9*)
{
    return 0;
}

STDMETHODIMP_(float) FakeD3DDevice::GetNPatchMode()
{
    return 0.0f;
}

STDMETHODIMP_(UINT) FakeD3DDevice::GetNumberOfSwapChains()
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetPaletteEntries(UINT, PALETTEENTRY*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetPixelShader(IDirect3DPixelShader9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetPixelShaderConstantB(UINT, BOOL*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetPixelShaderConstantF(UINT, float*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetPixelShaderConstantI(UINT, int*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetRasterStatus(UINT, D3DRASTER_STATUS*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetRenderState(D3DRENDERSTATETYPE, DWORD*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetRenderTarget(DWORD,
                                            IDirect3DSurface9** ppRenderTarget)
{
    *ppRenderTarget = new FakeD3DSurface;
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetRenderTargetData(IDirect3DSurface9*,
                                                IDirect3DSurface9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetSamplerState(DWORD, D3DSAMPLERSTATETYPE, DWORD*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetScissorRect(RECT*)
{
    return 0;
}

float RedRenderer::GetScreenAspectRatio()
{
    return m_screenAspectRatio;
}

STDMETHODIMP_(BOOL) FakeD3DDevice::GetSoftwareVertexProcessing()
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetStreamSource(UINT, IDirect3DVertexBuffer9**,
                                            UINT*, UINT*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetStreamSourceFreq(UINT, UINT*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetSwapChain(UINT, IDirect3DSwapChain9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetTexture(DWORD, IDirect3DBaseTexture9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetTextureStageState(DWORD,
                                                 D3DTEXTURESTAGESTATETYPE,
                                                 DWORD*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetTransform(D3DTRANSFORMSTATETYPE, D3DMATRIX*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetVertexDeclaration(
    IDirect3DVertexDeclaration9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetVertexShader(IDirect3DVertexShader9**)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetVertexShaderConstantB(UINT, BOOL*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetVertexShaderConstantF(UINT, float*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetVertexShaderConstantI(UINT, int*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::GetViewport(D3DVIEWPORT9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::LightEnable(DWORD, BOOL)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::MultiplyTransform(D3DTRANSFORMSTATETYPE,
                                              CONST D3DMATRIX*)
{
    return 0;
}

extern bool g_bNoWait;
extern float g_fFixedRate;

STDMETHODIMP FakeD3DDevice::Present(CONST RECT*, CONST RECT*, HWND,
                                    CONST RGNDATA*)
{
    if (!g_bNoWait)
    {
        if (g_fFixedRate > 0.0f)
        {
            Sleep((int)(1000.0f / g_fFixedRate));
        }
        else
        {
            Sleep(16);
        }
    }
    return 0;
}

STDMETHODIMP FakeD3DDevice::ProcessVertices(UINT, UINT, UINT,
                                            IDirect3DVertexBuffer9*,
                                            IDirect3DVertexDeclaration9*,
                                            DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::QueryInterface(REFIID, void**)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DDevice::Release()
{
    if (--refCount <= 0)
    {
        delete this;
    }
    return 0;
}

STDMETHODIMP FakeD3DDevice::Reset(D3DPRESENT_PARAMETERS*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetClipPlane(DWORD, CONST float*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetClipStatus(CONST D3DCLIPSTATUS9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetCurrentTexturePalette(UINT)
{
    return 0;
}

STDMETHODIMP_(void) FakeD3DDevice::SetCursorPosition(int, int, DWORD)
{
}

STDMETHODIMP FakeD3DDevice::SetCursorProperties(UINT, UINT, IDirect3DSurface9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetDepthStencilSurface(IDirect3DSurface9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetDialogBoxMode(BOOL)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetFVF(DWORD)
{
    return 0;
}

STDMETHODIMP_(void) FakeD3DDevice::SetGammaRamp(UINT, DWORD,
                                                CONST D3DGAMMARAMP*)
{
}

STDMETHODIMP FakeD3DDevice::SetIndices(IDirect3DIndexBuffer9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetLight(DWORD, CONST D3DLIGHT9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetMaterial(CONST D3DMATERIAL9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetNPatchMode(float)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetPaletteEntries(UINT, CONST PALETTEENTRY*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetPixelShader(IDirect3DPixelShader9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetPixelShaderConstantB(UINT, CONST BOOL*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetPixelShaderConstantF(UINT, CONST float*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetPixelShaderConstantI(UINT, CONST int*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetRenderState(D3DRENDERSTATETYPE, DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetRenderTarget(DWORD, IDirect3DSurface9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetSamplerState(DWORD, D3DSAMPLERSTATETYPE, DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetScissorRect(CONST RECT*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetSoftwareVertexProcessing(BOOL)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetStreamSource(UINT, IDirect3DVertexBuffer9*,
                                            UINT, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetStreamSourceFreq(UINT, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetTexture(DWORD, IDirect3DBaseTexture9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetTextureStageState(DWORD,
                                                 D3DTEXTURESTAGESTATETYPE,
                                                 DWORD)
{
    return 0;
}

void RedRenderer::SetTimeBase(PblTimeBase* pTimeBase)
{
    m_pTimeBase = pTimeBase;
}

STDMETHODIMP FakeD3DDevice::SetTransform(D3DTRANSFORMSTATETYPE,
                                         CONST D3DMATRIX*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetVertexDeclaration(IDirect3DVertexDeclaration9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetVertexShader(IDirect3DVertexShader9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetVertexShaderConstantB(UINT, CONST BOOL*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetVertexShaderConstantF(UINT, CONST float*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetVertexShaderConstantI(UINT, CONST int*, UINT)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::SetViewport(CONST D3DVIEWPORT9*)
{
    return 0;
}

STDMETHODIMP_(BOOL) FakeD3DDevice::ShowCursor(BOOL)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::StretchRect(IDirect3DSurface9*, CONST RECT*,
                                        IDirect3DSurface9*, CONST RECT*,
                                        D3DTEXTUREFILTERTYPE)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::TestCooperativeLevel()
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::UpdateSurface(IDirect3DSurface9*, CONST RECT*,
                                          IDirect3DSurface9*, CONST POINT*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::UpdateTexture(IDirect3DBaseTexture9*,
                                          IDirect3DBaseTexture9*)
{
    return 0;
}

STDMETHODIMP FakeD3DDevice::ValidateDevice(DWORD*)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DIndexBuffer::AddRef()
{
    ++refCount;
    return 0;
}

STDMETHODIMP FakeD3DIndexBuffer::FreePrivateData(REFGUID)
{
    return 0;
}

STDMETHODIMP FakeD3DIndexBuffer::GetDesc(D3DINDEXBUFFER_DESC*)
{
    return 0;
}

STDMETHODIMP FakeD3DIndexBuffer::GetDevice(IDirect3DDevice9**)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DIndexBuffer::GetPriority()
{
    return 0;
}

STDMETHODIMP FakeD3DIndexBuffer::GetPrivateData(REFGUID, void*, DWORD*)
{
    return 0;
}

STDMETHODIMP_(D3DRESOURCETYPE) FakeD3DIndexBuffer::GetType()
{
    return D3DRTYPE_INDEXBUFFER;
}

STDMETHODIMP FakeD3DIndexBuffer::Lock(UINT, UINT, void** ppbData, DWORD)
{
    if (lockCount++ == 0)
    {
        bits = new unsigned char[len];
    }
    *ppbData = bits;
    return 0;
}

STDMETHODIMP_(void) FakeD3DIndexBuffer::PreLoad()
{
}

STDMETHODIMP FakeD3DIndexBuffer::QueryInterface(REFIID, void**)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DIndexBuffer::Release()
{
    if (--refCount == 0)
    {
        delete this;
    }
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DIndexBuffer::SetPriority(DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DIndexBuffer::SetPrivateData(REFGUID, CONST void*, DWORD,
                                                DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DIndexBuffer::Unlock()
{
    if (--lockCount == 0)
    {
        delete[] bits;
        bits = 0;
    }
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DSurface::AddRef()
{
    ++refCount;
    return 0;
}

STDMETHODIMP FakeD3DSurface::FreePrivateData(REFGUID)
{
    return 0;
}

STDMETHODIMP FakeD3DSurface::GetContainer(REFIID, void**)
{
    return 0;
}

STDMETHODIMP FakeD3DSurface::GetDC(HDC*)
{
    return 0;
}

STDMETHODIMP FakeD3DSurface::GetDesc(D3DSURFACE_DESC* pDesc)
{
    pDesc->Width = 128;
    pDesc->Height = 128;
    pDesc->Format = D3DFMT_A8R8G8B8;
    return 0;
}

STDMETHODIMP FakeD3DSurface::GetDevice(IDirect3DDevice9**)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DSurface::GetPriority()
{
    return 0;
}

STDMETHODIMP FakeD3DSurface::GetPrivateData(REFGUID, void*, DWORD*)
{
    return 0;
}

STDMETHODIMP_(D3DRESOURCETYPE) FakeD3DSurface::GetType()
{
    return D3DRTYPE_SURFACE;
}

STDMETHODIMP FakeD3DSurface::LockRect(D3DLOCKED_RECT*, CONST RECT*, DWORD)
{
    return 0;
}

static IDirect3DSurface9* NewFakeD3DSurface()
{
    return new FakeD3DSurface;
}

STDMETHODIMP_(void) FakeD3DSurface::PreLoad()
{
}

STDMETHODIMP FakeD3DSurface::QueryInterface(REFIID, void**)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DSurface::Release()
{
    if (--refCount == 0)
    {
        delete this;
    }
    return 0;
}

STDMETHODIMP FakeD3DSurface::ReleaseDC(HDC)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DSurface::SetPriority(DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DSurface::SetPrivateData(REFGUID, CONST void*, DWORD, DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DSurface::UnlockRect()
{
    return 0;
}

STDMETHODIMP FakeD3DTexture::AddDirtyRect(CONST RECT*)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DTexture::AddRef()
{
    ++refCount;
    return 0;
}

STDMETHODIMP FakeD3DTexture::FreePrivateData(REFGUID)
{
    return 0;
}

STDMETHODIMP_(void) FakeD3DTexture::GenerateMipSubLevels()
{
}

STDMETHODIMP_(D3DTEXTUREFILTERTYPE) FakeD3DTexture::GetAutoGenFilterType()
{
    return D3DTEXF_NONE;
}

STDMETHODIMP FakeD3DTexture::GetDevice(IDirect3DDevice9**)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DTexture::GetLOD()
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DTexture::GetLevelCount()
{
    return 1;
}

STDMETHODIMP FakeD3DTexture::GetLevelDesc(UINT Level, D3DSURFACE_DESC* pDesc)
{
    pDesc->Width = w >> Level;
    pDesc->Height = h >> Level;
    pDesc->Format = (D3DFORMAT)fmt;
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DTexture::GetPriority()
{
    return 0;
}

STDMETHODIMP FakeD3DTexture::GetPrivateData(REFGUID, void*, DWORD*)
{
    return 0;
}

STDMETHODIMP FakeD3DTexture::GetSurfaceLevel(UINT,
                                             IDirect3DSurface9** ppSurfaceLevel)
{
    *ppSurfaceLevel = NewFakeD3DSurface();
    return 0;
}

STDMETHODIMP_(D3DRESOURCETYPE) FakeD3DTexture::GetType()
{
    return D3DRTYPE_TEXTURE;
}

STDMETHODIMP FakeD3DTexture::LockRect(UINT, D3DLOCKED_RECT* pLockedRect,
                                      CONST RECT*, DWORD)
{
    if (lockCount++ == 0)
    {
        bits =
            new unsigned char[h * w * 4];
    }
    pLockedRect->pBits = bits;
    pLockedRect->Pitch = w * 4;
    return 0;
}

STDMETHODIMP_(void) FakeD3DTexture::PreLoad()
{
}

STDMETHODIMP FakeD3DTexture::QueryInterface(REFIID, void**)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DTexture::Release()
{
    if (--refCount == 0)
    {
        delete this;
    }
    return 0;
}

STDMETHODIMP FakeD3DTexture::SetAutoGenFilterType(D3DTEXTUREFILTERTYPE)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DTexture::SetLOD(DWORD)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DTexture::SetPriority(DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DTexture::SetPrivateData(REFGUID, CONST void*, DWORD, DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DTexture::UnlockRect(UINT)
{
    if (--lockCount == 0)
    {
        delete[] bits;
        bits = 0;
    }
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DVertexBuffer::AddRef()
{
    ++refCount;
    return 0;
}

STDMETHODIMP FakeD3DVertexBuffer::FreePrivateData(REFGUID)
{
    return 0;
}

STDMETHODIMP FakeD3DVertexBuffer::GetDesc(D3DVERTEXBUFFER_DESC*)
{
    return 0;
}

STDMETHODIMP FakeD3DVertexBuffer::GetDevice(IDirect3DDevice9**)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DVertexBuffer::GetPriority()
{
    return 0;
}

STDMETHODIMP FakeD3DVertexBuffer::GetPrivateData(REFGUID, void*, DWORD*)
{
    return 0;
}

STDMETHODIMP_(D3DRESOURCETYPE) FakeD3DVertexBuffer::GetType()
{
    return D3DRTYPE_VERTEXBUFFER;
}

STDMETHODIMP FakeD3DVertexBuffer::Lock(UINT, UINT, void** ppbData, DWORD)
{
    if (lockCount++ == 0)
    {
        bits = new unsigned char[len];
    }
    *ppbData = bits;
    return 0;
}

STDMETHODIMP_(void) FakeD3DVertexBuffer::PreLoad()
{
}

STDMETHODIMP FakeD3DVertexBuffer::QueryInterface(REFIID, void**)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DVertexBuffer::Release()
{
    if (--refCount == 0)
    {
        delete this;
    }
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DVertexBuffer::SetPriority(DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DVertexBuffer::SetPrivateData(REFGUID, CONST void*, DWORD,
                                                 DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DVertexBuffer::Unlock()
{
    if (--lockCount == 0)
    {
        delete[] bits;
        bits = 0;
    }
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DVertexDeclaration::AddRef()
{
    ++refCount;
    return 0;
}

STDMETHODIMP FakeD3DVertexDeclaration::GetDeclaration(D3DVERTEXELEMENT9*,
                                                      UINT*)
{
    return 0;
}

STDMETHODIMP FakeD3DVertexDeclaration::GetDevice(IDirect3DDevice9**)
{
    return 0;
}

STDMETHODIMP FakeD3DVertexDeclaration::QueryInterface(REFIID, void**)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DVertexDeclaration::Release()
{
    if (--refCount <= 0)
    {
        delete this;
    }
    return 0;
}

STDMETHODIMP FakeD3DVolumeTexture::AddDirtyBox(CONST D3DBOX*)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DVolumeTexture::AddRef()
{
    ++refCount;
    return 0;
}

STDMETHODIMP FakeD3DVolumeTexture::FreePrivateData(REFGUID)
{
    return 0;
}

STDMETHODIMP_(void) FakeD3DVolumeTexture::GenerateMipSubLevels()
{
}

STDMETHODIMP_(D3DTEXTUREFILTERTYPE) FakeD3DVolumeTexture::GetAutoGenFilterType()
{
    return D3DTEXF_LINEAR;
}

STDMETHODIMP FakeD3DVolumeTexture::GetDevice(IDirect3DDevice9**)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DVolumeTexture::GetLOD()
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DVolumeTexture::GetLevelCount()
{
    return 0;
}

STDMETHODIMP FakeD3DVolumeTexture::GetLevelDesc(UINT, D3DVOLUME_DESC* pDesc)
{
    pDesc->Width = width;
    pDesc->Height = height;
    pDesc->Format = (D3DFORMAT)format;
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DVolumeTexture::GetPriority()
{
    return 0;
}

STDMETHODIMP FakeD3DVolumeTexture::GetPrivateData(REFGUID, void*, DWORD*)
{
    return 0;
}

STDMETHODIMP_(D3DRESOURCETYPE) FakeD3DVolumeTexture::GetType()
{
    return D3DRTYPE_VOLUMETEXTURE;
}

STDMETHODIMP FakeD3DVolumeTexture::GetVolumeLevel(UINT, IDirect3DVolume9**)
{
    return 0;
}

STDMETHODIMP FakeD3DVolumeTexture::LockBox(UINT, D3DLOCKED_BOX* pLockedVolume,
                                           CONST D3DBOX*, DWORD)
{
    if (lockCount++ == 0)
    {
        bits = new unsigned char[levels
                                              * depth
                                              * height
                                              * width * 4];
    }
    pLockedVolume->pBits = bits;
    pLockedVolume->RowPitch = width * 4;
    pLockedVolume->SlicePitch = height * width * 4;
    return 0;
}

STDMETHODIMP_(void) FakeD3DVolumeTexture::PreLoad()
{
}

STDMETHODIMP FakeD3DVolumeTexture::QueryInterface(REFIID, void**)
{
    return 0;
}

STDMETHODIMP_(ULONG) FakeD3DVolumeTexture::Release()
{
    if (--refCount == 0)
    {
        delete this;
    }
    return 0;
}

STDMETHODIMP FakeD3DVolumeTexture::SetAutoGenFilterType(D3DTEXTUREFILTERTYPE)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DVolumeTexture::SetLOD(DWORD)
{
    return 0;
}

STDMETHODIMP_(DWORD) FakeD3DVolumeTexture::SetPriority(DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DVolumeTexture::SetPrivateData(REFGUID, CONST void*, DWORD,
                                                  DWORD)
{
    return 0;
}

STDMETHODIMP FakeD3DVolumeTexture::UnlockBox(UINT)
{
    if (--lockCount == 0)
    {
        delete[] bits;
        bits = 0;
    }
    return 0;
}

RedViewport RedRenderer::m_normalizedViewport;

const D3DADAPTER_IDENTIFIER9& RedRenderer::pcGetAdaptorIdentifier()
{
    return m_adaptorIdentifier;
}

RedTexture* RedRenderer::pcGetBuffer(pcBufferT eBuffer)
{
    return m_buffers[eBuffer];
}

IDirect3DSurface9* RedRenderer::pcGetDepthTarget()
{
    return m_curDepthTarget;
}

IDirect3DDevice9* RedRenderer::pcGetDevice()
{
    return m_pd3dDevice;
}

const D3DCAPS9& RedRenderer::pcGetDeviceCaps()
{
    return m_deviceCaps;
}

GeometryModeT RedRenderer::pcGetGeometryMode()
{
    return m_renderCaps.geometry;
}

float RedRenderer::pcGetNearSceneEnd()
{
    return m_fNearSceneEnd;
}

float RedRenderer::pcGetNearSceneStart()
{
    return m_fNearSceneStart;
}

const RenderCapsT& RedRenderer::pcGetRenderCaps()
{
    return m_renderCaps;
}

const RenderOptionsT& RedRenderer::pcGetRenderOptions()
{
    return m_renderOptions;
}

RedTexture* RedRenderer::pcGetRenderTarget()
{
    return m_curRenderTarget;
}

unsigned int RedRenderer::pcGetValidDisplayModes(D3DDISPLAYMODE* pModes,
                                                 unsigned int uiMaxModes,
                                                 unsigned int uiMinWidth,
                                                 unsigned int uiMinHeight)
{
    unsigned int uiCount = 0;

    PblList<D3DAdapterInfo>& adaptors = pcRedDeviceEnumerator::GetDeviceList();

    for (PblList<D3DAdapterInfo>::Itor adaptorIt = adaptors.Begin();
         adaptorIt != adaptors.End(); ++adaptorIt)
    {
        for (PblList<D3DDisplayMode>::Itor displayModeIt = adaptorIt->DisplayModeList.Begin();
             displayModeIt != adaptorIt->DisplayModeList.End(); ++displayModeIt)
        {
            D3DDISPLAYMODE& mode = displayModeIt->displayMode;

            if (mode.Width < uiMinWidth || mode.Height < uiMinHeight)
            {
                continue;
            }

            bool bAlreadyListed = false;
            for (unsigned int i = 0; i < uiCount; ++i)
            {
                if (pModes[i].Width == mode.Width && pModes[i].Height == mode.Height)
                {
                    bAlreadyListed = true;
                    break;
                }
            }

            if (bAlreadyListed || uiCount >= uiMaxModes)
            {
                continue;
            }

            pModes[uiCount++] = mode;
        }
    }

    return uiCount;
}

void RedRenderer::pcGetViewport(RedViewport& rViewport)
{
    rViewport = RedRenderer::m_normalizedViewport;
}

void RedRenderer::pcRegisterResetFunction(void(__cdecl* pFunction)(ResetFlagsT))
{
    unsigned int uiCount = m_numResetFunctions;

    for (unsigned int i = 0; i < uiCount; ++i)
    {
        if (m_resetFunctions[i] == pFunction)
        {
            return;
        }
    }

    if (uiCount >= 100)
    {
        return;
    }

    m_resetFunctions[uiCount] = pFunction;
    ++m_numResetFunctions;
}

void RedRenderer::pcUnregisterResetFunction(void(__cdecl* pFunction)(ResetFlagsT))
{
    unsigned int uiCount = m_numResetFunctions;

    for (unsigned int i = 0; i < uiCount; ++i)
    {
        if (m_resetFunctions[i] == pFunction)
        {
            m_numResetFunctions = --uiCount;
            m_resetFunctions[i] = m_resetFunctions[uiCount];
            return;
        }
    }
}

bool RedRenderer::sLightingEnable = true;

bool RedRenderer::m_bStencilShadowZFail;

bool RedRenderer::m_bScreenSpaceShadows;

float RedRenderer::m_fStencilShadowLength;

int RedRenderer::m_iImmediateMode;

unsigned int RedRenderer::m_uiCurMatrixPoolOffset;

unsigned int RedRenderer::m_curRenderItemOffset;

RedCamera* RedRenderer::m_camera;

RedLightingState* RedRenderer::m_pLightingState;

const PblMatrix* RedRenderer::m_pmObjWorldPrev;

const PblMatrix* RedRenderer::m_pmBoneMatricesPrev;

const pcRedPrimitive* RedRenderer::m_pPrimPrev;

const RedLightingState* RedRenderer::m_pLightingStatePrev;

PblMatrix RedRenderer::m_amMatrixPool[3062];

__declspec(align(16)) PblMatrix RedRenderer::m_mView;

RenderItem RedRenderer::m_renderItemPool[4748];

int GetPhasePass_(RenderPhaseT ePhase);
unsigned int GetShaderID_(const pcRedShader* pShader, const RenderItem* pItem, unsigned int uiPass);

void RedRenderer::pcRenderPrimitive(pcRedPrimitive* pPrim, pcRedShader* pShader,
                                    const PblMatrix& mWorld, const RedColor& tweakColor,
                                    unsigned int uiFlags, const PblMatrix* pBoneMatrices,
                                    unsigned int uiNumBoneMatrices,
                                    RedShadingState* pShadingState)
{

    if (!sLightingEnable)
    {
        uiFlags |= 0x10;
    }

    if (m_curRenderItemOffset >= 0x128c)
    {
        return;
    }

    unsigned int uiRVF = pPrim->m_vertexFormat->m_uiVertexBufferRVF;
    RenderItem* pItem = &m_renderItemPool[m_curRenderItemOffset++];
    if (g_r0Pld2) { __builtin_prefetch((const char*)(pItem + 2)); __builtin_prefetch((const char*)(pItem + 2) + 32); __builtin_prefetch((const char*)(pItem + 2) + 64); }

    pItem->pVisibilityQuery = 0;
    pItem->pRootShader = pShader;
    pItem->pRootShader->AddRef();
    pItem->uiShaderState = 0;
    pItem->pPrim = pPrim;
    R0WarmPut(pPrim, 4); if (pShadingState) R0WarmPut(pShadingState, 4);
    pItem->pPrim->AddRef();
    R0PrimVtSeen(*(void* const*)pPrim);
    {
        static unsigned s_n = 0, s_max = 0; const unsigned rc = pPrim->mRefCount, rs = pShader->mRefCount;
        const unsigned m = rc > rs ? rc : rs;
        if (m >= s_max + 500 && s_n < 200) { s_max = m; ++s_n; Stage2Log("R0PRIMREF prim=%p rc=%u shader=%p rs=%u offs=%d flags=%08x", (void*)pPrim, rc, (void*)pShader, rs, (int)m_curRenderItemOffset, uiFlags); }
    }

    int iSavedMatrixOffset = m_uiCurMatrixPoolOffset;
    if (!(uiFlags & 0x1000000) &&
        (&mWorld < &m_amMatrixPool[0] || &mWorld >= &m_amMatrixPool[3062]))
    {

        pItem->pmObjWorld = (PblMatrix*)AllocMatrixInCache(mWorld);
    }
    else
    {
        pItem->pmObjWorld = (PblMatrix*)&mWorld;
    }

    pItem->tweakColor = tweakColor;
    pItem->pShadingState = pShadingState;
    if (pItem->pShadingState)
    {
        pItem->pShadingState->AddRef();
    }
    pItem->flags = uiFlags;
    if (m_bStencilShadowZFail)
    {
        pItem->flags = uiFlags | 0x400;
    }
    pItem->pBoneMatrices = (PblMatrix*)pBoneMatrices;
    pItem->numBoneMatrices = (unsigned short)uiNumBoneMatrices;
    if (R0StaleOn())
        R0FpQueue((int)(pItem - m_renderItemPool), pItem->pmObjWorld, pItem->pBoneMatrices,
                  pItem->numBoneMatrices, uiFlags);

    unsigned int uiEnvState = 0;
    if (uiFlags & 0x10)
    {
        pItem->pLightingState = (uiRVF & 0x100) ? &m_aLightingStatePool[2048]
                                                : &m_aLightingStatePool[2049];
    }
    else
    {
        RedLightingState* pLightingState = m_pLightingState;
        pItem->pLightingState = pLightingState;
        if (uiRVF & 0x20)
        {
            uiEnvState = 0x10;
            if (pLightingState->pSpotLights[0])
            {
                uiEnvState = 0x14;
                if (pLightingState->pOmniLights[1])
                {
                    uiEnvState = 0x16;
                }
                else if (pLightingState->pOmniLights[0])
                {
                    uiEnvState = 0x15;
                }
            }
            else if (pLightingState->pOmniLights[0])
            {
                if (pLightingState->pOmniLights[2])
                {
                    uiEnvState = 0x13;
                }
                else
                {
                    uiEnvState = pLightingState->pOmniLights[1] ? 0x12 : 0x11;
                }
            }
        }
    }
    pItem->uiEnvState = uiEnvState;
    pItem->fStencilShadowLength = m_fStencilShadowLength;
    pItem->uiCurrentShader = 0;
    static int s_qbc = 0;
    if (R0TraceOn() && s_qbc < 300) Stage2Log("R0PRIM chain enter n=%d", s_qbc);
    pItem->uiShaderChainSize = pItem->pRootShader->GetShaderChain(pItem->pShaderChain, 3, pItem);
    if (R0TraceOn() && s_qbc < 300) Stage2Log("R0PRIM chain size=%u", (unsigned)pItem->uiShaderChainSize);
    for (unsigned short i = 0; i < pItem->uiShaderChainSize; ++i)
    {
        pItem->pShaderChain[i]->AddRef();
    }

    pcRedShader* pCurShader = pItem->pShaderChain[pItem->uiCurrentShader];
    if (!pCurShader)
    {
        return;
    }

    if (R0TraceOn() && s_qbc < 300)
    {
        void* apfn[2] = { 0, 0 };
        memcpy(apfn, &pCurShader->GetStateFunc, sizeof(apfn));
        const pcRedShaderDef* pD = pCurShader->GetShaderDef();
        Stage2Log("R0PRIM state fn=%p/%p shader=%p pipe=%d states=%u",
                  apfn[0], apfn[1], (void*)pCurShader, (int)RedRenderer::pcGetRenderCaps().pipeline,
                  pD ? (unsigned)pD->m_uiNumStates : 0xFFFFFFFFu);
    }
    unsigned int uiState = (pCurShader->*(pCurShader->GetStateFunc))(pItem);
    if (R0TraceOn() && s_qbc < 300) Stage2Log("R0PRIM state=%u", uiState);
    ++s_qbc;
    pItem->uiShaderState = uiState;
    if (uiFlags & 0x200)
    {
        internalRenderImmediate(pItem);
        --m_curRenderItemOffset;
        m_uiCurMatrixPoolOffset = iSavedMatrixOffset;
        m_pmBoneMatricesPrev = 0;
        m_pmObjWorldPrev = 0;
        m_pPrimPrev = 0;
        m_pLightingStatePrev = 0;
        return;
    }

    if (R0TraceOn() && s_qbc < 300) Stage2Log("R0PRIM phase enter");
    int phase = pCurShader->GetRenderPhase(pItem, 0);
    if (R0TraceOn() && s_qbc < 300) Stage2Log("R0PRIM phase=%d", phase);
    unsigned int uiPassCaps = pCurShader->GetShaderDef()->m_states[uiState].pass[0].uiPassCaps;
    RenderSortKey key;
    key.id = 0;

    if (phase != 0x10 && phase != 0x20 && phase != 2)
    {
        if (phase == 1)
        {
            unsigned int uiItemFlags = pItem->flags;
            if (uiItemFlags & 0x10000000)
            {
                phase = 1;
            }
            else if (uiItemFlags & 8)
            {
                phase = 8;
            }
            else if (m_bScreenSpaceShadows)
            {
                unsigned int uiZState = pItem->pRootShader->GetZPrepassState();
                if (uiZState != (unsigned int)-1)
                {
                    unsigned int uiZPassCaps = m_systemShaders[SYSTEM_SHADER_ZPREPASS]->GetPassCaps(uiZState, 0);
                    unsigned char low = (unsigned char)internalGetTransformAndLightingID(
                        uiRVF, uiEnvState, uiZPassCaps);
                    key.opaque.material =
                        ((GetShaderID_(m_systemShaders[SYSTEM_SHADER_ZPREPASS], pItem, uiZState) & 0xff) << 8) | low;
                    if (m_iImmediateMode == 1)
                    {

                        IDirect3DQuery9* pQuery = internalGetD3DVisibilityQuery();
                        pItem->pVisibilityQuery = pQuery;
                        if (!pQuery)
                        {
                            internalRenderZPrepassProg1(
                                pItem, key.opaque.material);
                        }
                        else
                        {
                            pQuery->Issue(D3DISSUE_BEGIN);
                            internalRenderZPrepassProg1(
                                pItem, key.opaque.material);
                            pItem->pVisibilityQuery->Issue(D3DISSUE_END);
                        }
                    }
                    else
                    {
                        SortHeap* bucket =
                            &m_opaqueQueues._elements[GetPhasePass_(RENDERPHASE_OPAQUE)];
                        if (bucket->_numElements > 0x2000000)
                        {
                            return;
                        }
                        pItem->flags |= 0x1000;
                        if (R0TraceOn() && s_qbc < 300) { Stage2Log("R0PRIM push n=%u", (unsigned)bucket->_numElements); ++s_qbc; }
                        bucket->Push(pItem, ~key.id);
                        if (m_iImmediateMode && bucket->_numElements >= m_iImmediateMode)
                        {
                            pcFlush(0x80000001);
                        }
                    }
                    pItem->flags |= 0x20;
                    phase = 8;
                }
            }
            else if (m_iImmediateMode == 1)
            {
                internalRenderImmediate(pItem);
                --m_curRenderItemOffset;
                m_pmBoneMatricesPrev = 0;
                m_pmObjWorldPrev = 0;
                m_pPrimPrev = 0;
                m_pLightingStatePrev = 0;
                m_uiCurMatrixPoolOffset = iSavedMatrixOffset;
                return;
            }
        }

        key.opaque.material =
            ((GetShaderID_(pCurShader, pItem, uiState) & 0xff) << 8) |
            (unsigned char)internalGetTransformAndLightingID(uiRVF, uiEnvState, uiPassCaps);

        if (phase != 4 && m_iImmediateMode == 0 &&
            &mWorld != &gMatrixIdentity)
        {
            PblVector3 vCenter = (pPrim->m_bbox.GetMin() + pPrim->m_bbox.GetMax()) * 0.5f;
            PblVector3 vView = mWorld.ApplyTransform(vCenter);

            const PblMatrix& mView = m_mView;
            float fDistance = vView.x * mView.m[0][2] + vView.y * mView.m[1][2] +
                              vView.z * mView.m[2][2] + mView.m[3][2];
            RedCamera* pCamera = m_camera;
            float fNear = pCamera->_fNear;
            float fFar = pCamera->_fFar;
            unsigned int uiDepth;
            if (fNear >= fDistance)
            {
                uiDepth = 0;
            }
            else if (fDistance >= fFar)
            {
                uiDepth = 0x1fff;
            }
            else
            {
                uiDepth = (unsigned int)((fDistance - fNear) * 8191.0f / (fFar - fNear));
            }
            key.opaque.depth = uiDepth;
        }
    }
    else
    {
        key.translucent.material =
            ((pCurShader->GetID(uiState) & 0xff) << 8) |
            (unsigned char)internalGetTransformAndLightingID(uiRVF, uiEnvState, uiPassCaps);
        key.translucent.translucent = 1;

        unsigned int hidden = uiFlags & 0x10000000;
        if (hidden)
        {
            phase = 2;
        }

        if (uiFlags & 0x8000000)
        {
            key.translucent.depth = 0x7ff;
            key.translucent.pass = 2;

            unsigned int uiZState = pItem->pRootShader->GetZPrepassState();
            unsigned int uiZPassCaps =
                m_systemShaders[SYSTEM_SHADER_ZPREPASS]->GetShaderDef()->m_states[uiZState].pass[0].uiPassCaps;
            unsigned int copyCount = m_curRenderItemOffset;
            RenderItem* pCopy = &m_renderItemPool[copyCount];
            m_curRenderItemOffset = copyCount + 1;
            *pCopy = *pItem;
            pCopy->pPrim->AddRef();
            if (pCopy->pShadingState)
            {
                pCopy->pShadingState->AddRef();
            }
            pCopy->pRootShader = pItem->pRootShader;
            pCopy->pRootShader->AddRef();
            pCopy->pShaderChain[0] = m_systemShaders[SYSTEM_SHADER_ZPREPASS];
            pCopy->pShaderChain[0]->AddRef();
            pCopy->uiShaderChainSize = 1;
            pCopy->uiCurrentShader = 0;
            pCopy->uiShaderState = uiZState;
            pCopy->flags |= 0x10;
            pCopy->pLightingState = &m_aLightingStatePool[2049];

            unsigned char copyLow =
                (unsigned char)internalGetTransformAndLightingID(uiRVF, uiEnvState, uiZPassCaps);
            RenderSortKey copyKey;
            copyKey.id = 0;
            copyKey.translucent.material =
                ((GetShaderID_(pCopy->pShaderChain[pCopy->uiCurrentShader], pCopy,
                               pCopy->uiShaderState) &
                  0xff)
                 << 8) |
                copyLow;
            copyKey.translucent.depth = 0x7ff;
            copyKey.translucent.pass = 2;
            copyKey.translucent.translucent = 1;

            m_preShadowTransparentItems.Push(pCopy, ~copyKey.id);
        }
        else if ((uiFlags & 0x20000000) &&
                 pItem->pRootShader->SortAsZWritingTransparent())
        {
            if (hidden)
            {
                key.translucent.pass = 1;
            }
        }
        else if (hidden)
        {
            key.translucent.pass = 2;
        }
        else
        {
            key.translucent.pass = 3;
        }
    }

    int firstIndex = GetPhasePass_(RENDERPHASE_OPAQUE);
    SortHeap* buckets = m_opaqueQueues._elements;
    SortHeap* first = &buckets[firstIndex];
    SortHeap* fourth = &buckets[GetPhasePass_(RENDERPHASE_SHADOW)];
    SortHeap* eighth = &buckets[GetPhasePass_(RENDERPHASE_POSTSHADOW)];

    TransparentHeap<RenderItem*, unsigned int>* list;
    switch (phase)
    {
    case 1:
        if (first->_numElements > 0x2000000)
        {
            return;
        }
        first->Push(pItem, ~key.id);
        if (m_iImmediateMode && first->_numElements >= m_iImmediateMode)
        {
            pcFlush(0x80000001);
        }
        return;
    case 2:
        if (m_preShadowTransparentItems.m_iCount > m_preShadowTransparentItems.m_iMaxSize)
        {
            return;
        }
        list = &m_preShadowTransparentItems;
        break;
    case 4:
        if (fourth->_numElements > 0x2000000)
        {
            return;
        }
        fourth->Push(pItem, ~key.id);
        return;
    case 8:
        if (eighth->_numElements > 0x2000000)
        {
            return;
        }
        eighth->Push(pItem, ~key.id);
        return;
    case 32:
        if (m_posttransparentItems.m_iCount > m_posttransparentItems.m_iMaxSize)
        {
            return;
        }
        list = &m_posttransparentItems;
        break;
    default:
        if (m_transparentItems.m_iCount > m_transparentItems.m_iMaxSize)
        {
            return;
        }
        list = &m_transparentItems;
        break;
    }

    if (list != &m_preShadowTransparentItems) ++g_r0TranspPush;
    list->Push(pItem, ~key.id);
}

template <class ITEM, class KEY>
inline TransparentHeap<ITEM, KEY>::TransparentHeap(unsigned int uiMaxSize)
{
    InitNodePool(uiMaxSize);
    globalPass_ = 0;
}

template <class ITEM, class KEY>
inline TransparentHeap<ITEM, KEY>::~TransparentHeap()
{
    delete[] m_aNodePool;
}

template <class ITEM, class KEY>
void TransparentHeap<ITEM, KEY>::InitNodePool(unsigned int uiMaxSize)
{
    m_iMaxSize = uiMaxSize;
    delete[] m_aNodePool;
    m_aNodePool = new Node[m_iMaxSize];
    m_pFirstFreeNode = m_aNodePool;

    for (int i = 0; i < m_iMaxSize - 1; ++i)
    {
        m_aNodePool[i].pNext = &m_aNodePool[i + 1];
    }

    m_aNodePool[m_iMaxSize - 1].pNext = 0;
}

TransparentHeap<RenderItem*, unsigned int> RedRenderer::m_preShadowTransparentItems(100);

TransparentHeap<RenderItem*, unsigned int> RedRenderer::m_transparentItems(800);

TransparentHeap<RenderItem*, unsigned int> RedRenderer::m_posttransparentItems(512);

extern HWND hGlobalWnd;

extern bool g_bNoRender;

IDirect3D9* RedRenderer::m_pD3D;

IDirect3DDevice9* RedRenderer::m_pd3dDevice;

D3DPRESENT_PARAMETERS RedRenderer::m_d3dpp;

void(__cdecl* RedRenderer::m_resetFunctions[100])(ResetFlagsT);

unsigned int RedRenderer::m_numResetFunctions;

D3DADAPTER_IDENTIFIER9 RedRenderer::m_adaptorIdentifier;

D3DCAPS9 RedRenderer::m_deviceCaps;

RenderCapsT RedRenderer::m_renderCaps;

PblTimeBase* RedRenderer::m_pTimeBase;

RenderOptionsT RedRenderer::m_renderOptions;

RedTexture* RedRenderer::m_buffers[3];

pcRedShader* RedRenderer::m_systemShaders[6];

IDirect3DQuery9* RedRenderer::m_pd3dQuery;

float RedRenderer::m_lightingScale = 1.0f;

float RedRenderer::m_shadowIntensity = 1.0f;

int RedRenderer::m_frameNumber;

bool RedRenderer::m_bFogEnable;

unsigned int RedRenderer::m_uiCurLightingStatePoolOffset;

RedColor RedRenderer::m_colorFog = RedColor::BLACK;

RedColor RedRenderer::m_lightingScaleColor;

void RedRenderer::Init()
{
    WINDOWPLACEMENT wndpl;
    wndpl.length = sizeof(wndpl);
    GetWindowPlacement(hGlobalWnd, &wndpl);

    bool bMinimized;
    if (wndpl.showCmd == 6 || wndpl.showCmd == 2)
    {
        bMinimized = true;
    }
    else
    {
        bMinimized = false;
        if (wndpl.showCmd == 7)
        {
            bMinimized = true;
        }
    }

    dx::StateManager_DX::CreateInstance(m_pd3dDevice);

    RedShadingState::sMemoryPool.Setup(0x10, RedShadingState::sMemoryPool.mSize,
                                       RedShadingState::sMemoryPool.mGrow);
    RedShadingPose::Entry::sMemoryPool.Setup(0x100, RedShadingPose::Entry::sMemoryPool.mSize,
                                             RedShadingPose::Entry::sMemoryPool.mGrow);
    RedOmniLight::sMemoryPool.Setup(0x80, RedOmniLight::sMemoryPool.mSize,
                                    RedOmniLight::sMemoryPool.mGrow);

    const DWORD dwStyle = m_d3dpp.Windowed ? 0x00C40000 : 0x90000000;
    const UINT uFlags = (m_d3dpp.Windowed || bMinimized) ? SWP_NOZORDER
                                                         : SWP_NOMOVE;

    RECT rc;
    SetRect(&rc, 0, 0, m_d3dpp.BackBufferWidth, m_d3dpp.BackBufferHeight);
    AdjustWindowRect(&rc, dwStyle, FALSE);

    RECT desktop;
    GetClientRect(GetDesktopWindow(), &desktop);

    const int iWidth = rc.right - rc.left;
    const int iHeight = rc.bottom - rc.top;
    const int iX = (desktop.right - iWidth + desktop.left) / 2;
    const int iY = (desktop.bottom - iHeight + desktop.top) / 2;
    SetWindowPos(hGlobalWnd, 0, iX, iY, iWidth, iHeight, uFlags);

    HRESULT hr = m_pd3dDevice->Reset(&m_d3dpp);

    while (hr == D3DERR_DEVICELOST)
    {
        Sleep(0);
        hr = m_pd3dDevice->Reset(&m_d3dpp);
    }

    if (hr == D3DERR_DRIVERINTERNALERROR)
    {
        RedWarning::SetLogData(RedWarning::RED_SEVERITY_FATAL,
                               "Graphics\\PC\\pcRedRenderer.cpp", 1236,
                               "Mar 31 2017", "10:37:01");
        RedWarning::LogMessage("Internal driver error!");
        RedWarning::DialogBoxMessage("Internal driver error!");
        _exit(0);
    }

    if (!bMinimized)
    {
        ShowWindow(hGlobalWnd, SW_SHOWNORMAL);
    }

    if (!g_bNoRender)
    {
        m_pd3dDevice->CreateQuery(D3DQUERYTYPE_EVENT, &m_pd3dQuery);
    }
    else
    {
        m_pd3dQuery = 0;
    }

    internalSetupCaps();

    D3DCAPS9 caps;
    m_pd3dDevice->GetDeviceCaps(&caps);

    unsigned int uiPow2Width;
    int iShift = 31;
    for (;;)
    {
        uiPow2Width = 1u << iShift;
        if (uiPow2Width <= m_d3dpp.BackBufferWidth &&
            uiPow2Width <= caps.MaxTextureWidth)
        {
            break;
        }
        --iShift;
    }

    unsigned int uiPow2Height;
    iShift = 31;
    for (;;)
    {
        uiPow2Height = 1u << iShift;
        if (uiPow2Height <= m_d3dpp.BackBufferHeight &&
            uiPow2Height <= caps.MaxTextureHeight)
        {
            break;
        }
        --iShift;
    }

    if (m_renderCaps.nonpow2textures)
    {
        m_buffers[1] = new RedTexture(m_d3dpp.BackBufferWidth,
                                      m_d3dpp.BackBufferHeight,
                                      D3DFMT_A8R8G8B8, 1,
                                      D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, 0);
    }
    else
    {
        m_buffers[1] = new RedTexture(uiPow2Width, uiPow2Height,
                                      D3DFMT_A8R8G8B8, 1,
                                      D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, 0);
    }

    m_buffers[0] = new RedTexture(
        uiPow2Width > 0x200 ? 0x200 : uiPow2Width,
        uiPow2Height > 0x200 ? 0x200 : uiPow2Height,
        D3DFMT_A8R8G8B8, 1, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, 0);

    m_buffers[2] = new RedTexture(
        uiPow2Width > 0x100 ? 0x100 : uiPow2Width,
        uiPow2Height > 0x100 ? 0x100 : uiPow2Height,
        D3DFMT_A8R8G8B8, 1, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, 0);

    RedRenderer::m_camera = 0;
    RedRenderer::m_frameNumber = 0;
    RedRenderer::m_fStencilShadowLength = 500.0f;
    RedRenderer::m_bStencilShadowZFail = true;
    memset(m_systemShaders, 0, sizeof(m_systemShaders));
    RedRenderer::m_bScreenSpaceShadows = false;
    RedRenderer::m_iImmediateMode = 0;
    RedRenderer::m_bFogEnable = false;
    RedRenderer::m_colorFog = RedColor::BLACK;

    internalResetState();

    if (!g_bNoRender)
    {
        RedAutoSettings::DoAutoDetection();
    }

    pcRedVertexBuffer::Init();
    pcRedIndexBuffer::Init();
    pcRedShader::Init();

    RedRenderer::m_curRenderItemOffset = 0;
    RedRenderer::m_uiCurMatrixPoolOffset = 0;
    RedRenderer::m_uiCurLightingStatePoolOffset = 0;

    memset(&RedRenderer::m_aLightingStatePool[2048], 0, sizeof(RedLightingState));
    memset(&RedRenderer::m_aLightingStatePool[2049], 0, sizeof(RedLightingState));
    memset(&RedRenderer::m_aLightingStatePool[2050], 0, sizeof(RedLightingState));

    RedRenderer::m_aLightingStatePool[2048].ambientLight = RedAmbientLight::BLACK;
    RedRenderer::m_aLightingStatePool[2048].pDirectionalLights[0] = &RedDirectionalLight::BLACK;

    RedRenderer::m_aLightingStatePool[2049].ambientLight = RedAmbientLight::WHITE;
    RedRenderer::m_aLightingStatePool[2049].pDirectionalLights[0] = &RedDirectionalLight::BLACK;

    RedRenderer::m_pLightingState = &RedRenderer::m_aLightingStatePool[2048];

    m_lightingScale = 1.0f;
    m_lightingScaleColor = RedColor::WHITE;
    RedRenderer::m_shadowIntensity = 1.0f;

    m_systemShaders[0] = 0;

    m_systemShaders[SYSTEM_SHADER_ZPREPASS] = pcRedShader::Create(PblHash("zprepass"), 0x1002, 0, 0, 0,
                                             RedColor::WHITE, RedColor::BLACK,
                                             32.0f);
    m_systemShaders[2] = pcRedShader::Create(PblHash("pervertexdiffuselighting"),
                                             0, 0, 0, 0, RedColor::WHITE,
                                             RedColor::BLACK, 32.0f);
    m_systemShaders[3] = pcRedShader::Create(PblHash("perpixeldiffuselighting"),
                                             0, 0, 0, 0, RedColor::WHITE,
                                             RedColor::BLACK, 32.0f);
    m_systemShaders[4] = pcRedShader::Create(PblHash("specularlighting"),
                                             0, 0, 0, 0, RedColor::WHITE,
                                             RedColor::BLACK, 32.0f);
    m_systemShaders[5] = pcRedShader::Create(PblHash("normal"),
                                             0, 0, 0, 0, RedColor::WHITE,
                                             RedColor::BLACK, 32.0f);

    RedRenderer::internalInitOcclusionQuery();
}

void RedRenderer::InitStatic()
{

    if (!g_bNoRender)
    {
        m_pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    }
    else
    {
        m_pD3D = CreateFakeD3D();
    }

    if (!m_pD3D)
    {
        RedWarning::SetLogData(RedWarning::RED_SEVERITY_FATAL,
                               "Graphics\\PC\\pcRedRenderer.cpp", 1065,
                               "Mar 31 2017", "10:37:01");
        RedWarning::LogMessage("Cannot create Direct3D interface!");
        RedWarning::DialogBoxMessage("Cannot create Direct3D interface!");
        _exit(0);
    }

    pcRedDeviceEnumerator::Init(m_pD3D);
    pcRedDeviceEnumerator::Enumerate(8, 8, 24, 8);

    if (!g_bNoRender)
    {
        RedVideoConfig::VidMode_Init(m_pD3D);
    }

    m_renderOptions.textureQuality = TEXTURE_QUALITY_COMPRESSED;
    m_renderOptions.textureDetail = QUALITY_HIGH;
    m_renderOptions.terrainQuality = QUALITY_HIGH;
    m_renderOptions.waterQuality = QUALITY_HIGH;
    m_renderOptions.particleQuality = QUALITY_HIGH;
    m_renderOptions.shadowQuality = QUALITY2_HIGH;
    m_renderOptions.specularQuality = QUALITY2_HIGH;

    m_renderOptions.bumpMapping = true;
    m_renderOptions.motionBlur = true;
    m_renderOptions.distortion = true;
    m_renderOptions.mGammaBrightness = 0.5f;
    m_renderOptions.mGammaContrast = 0.5f;
    m_renderOptions.mNearSceneFadeFactor = 0.5f;
    m_renderOptions.mFarSceneRangeFactor = 0.5f;

    m_numResetFunctions = 0;
    memset(m_resetFunctions, 0, sizeof(m_resetFunctions));

    memset(&m_d3dpp, 0, sizeof(m_d3dpp));
    m_d3dpp.Windowed = TRUE;
    m_d3dpp.BackBufferCount = 1;
    m_d3dpp.BackBufferWidth = 800;
    m_d3dpp.BackBufferHeight = 600;
    m_d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;

    m_d3dpp.BackBufferFormat = D3DFMT_A8R8G8B8;
    m_d3dpp.EnableAutoDepthStencil = TRUE;
    m_d3dpp.AutoDepthStencilFormat = D3DFMT_D24S8;
    m_d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    m_d3dpp.FullScreen_RefreshRateInHz = 0;
    m_d3dpp.MultiSampleType = D3DMULTISAMPLE_NONE;
    m_d3dpp.MultiSampleQuality = 0;

    HRESULT hr = D3D_OK;
    if (!g_bNoRender)
    {

        if (m_pD3D->CheckDeviceMultiSampleType(0, D3DDEVTYPE_HAL, D3DFMT_A8R8G8B8,
                                               TRUE, D3DMULTISAMPLE_NONE, 0)
            != D3D_OK)
        {
            m_d3dpp.MultiSampleType = D3DMULTISAMPLE_NONE;
            m_d3dpp.MultiSampleQuality = 0;
        }

        D3DCAPS9 caps;
        m_pD3D->GetDeviceCaps(0, D3DDEVTYPE_HAL, &caps);

        hr = m_pD3D->CreateDevice(0, D3DDEVTYPE_HAL, hGlobalWnd,
                                  (caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
                                      ? D3DCREATE_HARDWARE_VERTEXPROCESSING
                                      : D3DCREATE_SOFTWARE_VERTEXPROCESSING,
                                  &m_d3dpp, &m_pd3dDevice);

        HRESULT hrIdentifier = m_pD3D->GetAdapterIdentifier(0, 0, &m_adaptorIdentifier);
        if (hrIdentifier != D3D_OK)
        {
            RedWarning::SetLogData(RedWarning::RED_SEVERITY_FATAL,
                                   "Graphics\\PC\\pcRedRenderer.cpp", 1156,
                                   "Mar 31 2017", "10:37:01");
            RedWarning::LogMessage("Get Adapter Identifier failed! Error: 0x%x",
                                   hrIdentifier);
            RedWarning::DialogBoxMessage("Get Adapter Identifier failed! Error: 0x%x",
                                         hrIdentifier);
            _exit(0);
        }
    }
    else
    {

        m_pd3dDevice = 0;
        m_pd3dDevice = CreateFakeDevice();
        memset(&m_adaptorIdentifier, 0, sizeof(m_adaptorIdentifier));
    }

    if (!m_pd3dDevice)
    {
        RedWarning::SetLogData(RedWarning::RED_SEVERITY_FATAL,
                               "Graphics\\PC\\pcRedRenderer.cpp", 1166,
                               "Mar 31 2017", "10:37:01");
        RedWarning::LogMessage("Cannot create Direct3D device! Error: 0x%x", hr);
        RedWarning::DialogBoxMessage("Cannot create Direct3D device! Error: 0x%x", hr);

        _exit(0);
    }
}

void RedRenderer::OpenDynamic()
{
    if (g_r0World)
    {

        m_renderCaps.pipeline = PIPELINE_PROG1;
        m_renderCaps.geometry = GEOMETRYMODE_COMPRESSED;
        m_renderCaps.skinning = SKINNING_HARDWARE;
        m_renderCaps.shadowVolume = SHADOWVOLUME_SOFTWARE_SKINNED;
        internalRenderFunc = internalRenderProg1;
        Stage2Log("R0WORLD caps pipeline=PROG1 geometry=COMPRESSED skinning=HW (internalSetupCaps PROG1 branch)");
    }
}

void RedRenderer::Read(PblFileChunk& chunk)
{
    if ((!g_bNoRender || g_r0World) && chunk._iId == CHUNK_ID('S', 'H', 'D', 'R'))
    {
        pcRedShader::Read(chunk);
    }
}

void RedRenderer::SetCursorImage(RedTexture const* pTexture, unsigned int uiX,
                                unsigned int uiY)
{

    pcSetCursorImage(pTexture, uiX, uiY);
}

extern bool pcForceFixedFunction;

void(__cdecl* RedRenderer::internalRenderFunc)(RenderItem*, unsigned int, unsigned int);

void RedRenderer::internalSetupCaps()
{
    m_pd3dDevice->GetDeviceCaps(&m_deviceCaps);

    if (!pcForceFixedFunction
        && m_deviceCaps.VertexShaderVersion >= 0xFFFE0101
        && m_deviceCaps.PixelShaderVersion >= 0xFFFF0101
        && m_deviceCaps.MaxVertexShaderConst >= 0x60)
    {
        internalRenderFunc = internalRenderProg1;
        m_renderCaps.pipeline = PIPELINE_PROG1;
        m_renderCaps.geometry = GEOMETRYMODE_COMPRESSED;
        m_renderCaps.skinning = SKINNING_HARDWARE;
        m_renderCaps.shadowVolume = SHADOWVOLUME_SOFTWARE_SKINNED;

        if (m_deviceCaps.PixelShaderVersion >= 0xFFFF0200)
        {
            m_renderCaps.pipeline = PIPELINE_PROG2;
        }
    }
    else
    {
        internalRenderFunc = internalRenderFixed;
        m_renderCaps.pipeline = PIPELINE_FIXED;
        m_renderCaps.geometry = GEOMETRYMODE_UNCOMPRESSED;
        m_renderCaps.skinning = SKINNING_SOFTWARE;
        m_renderCaps.shadowVolume = SHADOWVOLUME_SOFTWARE;
        RedRenderer::m_bScreenSpaceShadows = false;
    }

    m_renderCaps.textureCaps = TEXTURE_CAPS_COMPRESSED;
    m_renderCaps.cubemaps = ((m_deviceCaps.TextureCaps >> 11) & 1) != 0;
    m_renderCaps.volumemaps = ((m_deviceCaps.TextureCaps >> 13) & 1) != 0;

    if (!(m_deviceCaps.TextureCaps & D3DPTEXTURECAPS_POW2))
    {
        m_renderCaps.nonpow2textures = TEXTURE_NONPOW2_ALWAYS;
    }
    else
    {
        m_renderCaps.nonpow2textures =
            (TextureNonPow2SupportT)((m_deviceCaps.TextureCaps >> 8) & 1);
    }

    RedVideoConfig::VidMode_ApplyRenderCapOverrides(m_renderCaps);
}

void RedRenderer::pcSetCursorImage(RedTexture const* pTexture, unsigned int uiX,
                                  unsigned int uiY)
{
    if (!pTexture)
    {
        return;
    }

    const unsigned int uiHeight = pTexture->m_uiHeight;
    const unsigned int uiWidth = pTexture->m_uiWidth;
    IDirect3DSurface9* pSurface = 0;
    ((IDirect3DTexture9*)pTexture->m_pTexture)->GetSurfaceLevel(0, &pSurface);

    if (uiX >= uiWidth)
    {
        uiX = uiWidth;
    }
    if (uiY >= uiHeight)
    {
        uiY = uiHeight;
    }

    m_pd3dDevice->SetCursorProperties(uiX, uiY, pSurface);

    pTexture->m_pTexture->Release();
}

void __cdecl PblTraceP(const char* Format, ...);

void RedRenderer::pcSetDisplayMode(unsigned int uiWidth, unsigned int uiHeight,
                                   bool bWindowed, bool bVSync,
                                   D3DMULTISAMPLE_TYPE msType, unsigned long ulMSQuality)
{

    m_d3dpp.BackBufferWidth = g_r0World ? 960 : uiWidth;
    m_d3dpp.Windowed = bWindowed ? TRUE : FALSE;
    m_d3dpp.BackBufferHeight = g_r0World ? 544 : uiHeight;
    m_d3dpp.MultiSampleType = msType;
    m_d3dpp.MultiSampleQuality = ulMSQuality;
    m_d3dpp.PresentationInterval =
        bVSync ? D3DPRESENT_INTERVAL_DEFAULT : D3DPRESENT_INTERVAL_IMMEDIATE;

    PblTraceP("pcSetDisplayMode- width: %d hieght: %d windowed: %d mstype: %d "
              "msquality: %d vsync: %d \n",
              uiWidth, uiHeight, bWindowed, msType, ulMSQuality, bVSync);
}

void RedRenderer::pcSetRenderOptions(const RenderOptionsT& rOptions)
{
    m_renderOptions = rOptions;
}

extern const int IS_VALID_RENDERSTATE[210];
const int IS_VALID_RENDERSTATE[210] = {
    1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 1,
    1, 1, 0, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1,
    0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 0,
    0, 0, 1, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1,
    1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
};

extern const int IS_VALID_TEXTURESTAGESTATE[33];
const int IS_VALID_TEXTURESTAGESTATE[33] = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 1, 1, 1, 0,
    0, 0, 1
};

extern const int IS_VALID_SAMPLERSTATE[14];
const int IS_VALID_SAMPLERSTATE[14] = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
};

bool stateManagerEnabled_ = true;

int RedRenderer::m_PrevSortID;

pcRedShader* RedRenderer::m_pPrevShader;

int RedRenderer::m_uiPrevShaderState;

bool RedRenderer::m_bSetTransform_View;

bool RedRenderer::m_bSetTransform_Projection;

float RedRenderer::m_screenOffsetX;

float RedRenderer::m_screenOffsetY;

int RedRenderer::m_bIsSetTransformViewUndo;

int RedRenderer::m_bIsSetTransformProjectionUndo;

const pcRedVertexShader* RedRenderer::m_curVertexShader;

const pcRedPixelShader* RedRenderer::m_curPixelShader;

const pcRedVertexFormat* RedRenderer::m_curFormat;

util::Vector<RedRenderer::SortHeap> RedRenderer::m_opaqueQueues;

pcRedVertexShaderConstants RedRenderer::m_VSConstants = { { { { 0.0f, 0.0f, 0.0f, 0.0f } } }, 0x60, 0 };

D3DVIEWPORT9 RedRenderer::m_viewport;

float RedRenderer::m_fMaxZDepth;

float RedRenderer::m_screenAspectRatio;

IDirect3DSurface9* RedRenderer::m_pBackBufferSurface;

IDirect3DSurface9* RedRenderer::m_pDepthSurface;

RedTexture* RedRenderer::m_curRenderTarget;

IDirect3DSurface9* RedRenderer::m_curDepthTarget;

unsigned long RedRenderer::m_curRenderStateMode[210];

RedTexture* RedRenderer::m_curSetTextures[8];

unsigned long RedRenderer::m_curTextureStageState[8][33];

unsigned long RedRenderer::m_curSamplerState[16][14];

IDirect3DVertexBuffer9* RedRenderer::m_curStream[16];

int RedRenderer::m_iStateStackFrame;

unsigned int RedRenderer::m_uiNumRenderStateUndo;

RedRenderer::RenderStateUndo RedRenderer::m_RenderStateUndo[128];

bool RedRenderer::m_bIsRenderStateUndo[210];

unsigned int RedRenderer::m_uiNumTextureStageStateUndo;

RedRenderer::TextureStageStateUndo RedRenderer::m_TextureStageStateUndo[128];

bool RedRenderer::m_bIsTextureStageStateUndo[8][33];

RedRenderer::SamplerStateUndo RedRenderer::m_SamplerStateUndo[128];

unsigned int RedRenderer::m_uiNumSamplerStateUndo;

bool RedRenderer::m_bIsSamplerStateUndo[16][14];

pcRedFrontT RedRenderer::m_FrontFace;

D3DCULL RedRenderer::m_frontCull;

D3DCULL RedRenderer::m_backCull;

RedColor RedRenderer::m_clearColor;

template dx::NVStateID* util::TypedArrayAllocator<dx::NVStateID>::Allocate_(int&);

template bool util::BaseArray<dx::NVStateID>::Reserve_(int, bool);

template bool util::Vector<dx::NVStateID>::Add(dx::NVStateID const&);

template util::TKeyPair_<RenderItem*, unsigned int>* util::TypedArrayAllocator<util::TKeyPair_<RenderItem*, unsigned int> >::Allocate_(int&);

template RedRenderer::SortHeap* util::TypedArrayAllocator<RedRenderer::SortHeap>::Allocate_(int&);

template util::Vector<util::TKeyPair_<RenderItem*, unsigned int> >::Vector(util::Vector<util::TKeyPair_<RenderItem*, unsigned int> > const&);

template bool util::BaseArray<util::TKeyPair_<RenderItem*, unsigned int> >::Reserve_(int, bool);

template bool util::BaseArray<RedRenderer::SortHeap>::Reserve_(int, bool);

template util::BaseArray<RedRenderer::SortHeap>::~BaseArray();

unsigned int RedRenderer::m_curVisibilityIndex;

unsigned int sOcclusionQuerySubmitIndex;

unsigned int RedRenderer::m_occlusionQueryFlushOffset;

IDirect3DQuery9* RedRenderer::m_pVisibility[4048];

pcRedPrimitive* RedRenderer::m_occlusionQueryShapes[4];

IDirect3DQuery9* RedRenderer::internalGetD3DVisibilityQuery()
{
    const unsigned int i = RedRenderer::m_curVisibilityIndex;
    if (i >= 2024)
    {
        if (i - 2024 >= 2023)
        {
            return 0;
        }
    }
    else if (i == 2023)
    {
        return 0;
    }
    return m_pVisibility[RedRenderer::m_curVisibilityIndex++];
}

void RedRenderer::internalCleanupOcclusionQuery()
{
    RedRenderer::m_curVisibilityIndex = 0;
    for (int i = 0; i < 4048; ++i)
    {
        if (m_pVisibility[i])
        {
            m_pVisibility[i]->Release();
        }
        m_pVisibility[i] = 0;
    }

    sOcclusionQuerySubmitIndex = 0;
    RedRenderer::m_occlusionQueryFlushOffset = 0;
    for (int i = 0; i < 4; ++i)
    {
        if (m_occlusionQueryShapes[i])
        {
            m_occlusionQueryShapes[i]->Release();
        }
        m_occlusionQueryShapes[i] = 0;
    }
}

void RedRenderer::internalInitOcclusionQuery()
{
    memset(RedRenderer::m_pVisibility, 0, sizeof(RedRenderer::m_pVisibility));

    for (int iQuery = 0; iQuery < 4048; iQuery++)
    {
        RedRenderer::pcGetDevice()->CreateQuery(D3DQUERYTYPE_OCCLUSION,
                                                &RedRenderer::m_pVisibility[iQuery]);
    }

    PblBox bbox;
    bbox._vMin.x = -2.0f;
    bbox._vMin.y = -2.0f;
    bbox._vMin.z = -2.0f;
    bbox._vMax.x = 2.0f;
    bbox._vMax.y = 2.0f;
    bbox._vMax.z = 2.0f;

    RedRenderer::m_curVisibilityIndex = 0;
    sOcclusionQuerySubmitIndex = 0;
    RedRenderer::m_occlusionQueryFlushOffset = 0;

    float fSin = 0.0f;
    float fCos = 0.0f;
    float fSinTheta = 0.0f;
    float fCosTheta = 0.0f;
    unsigned int i;
    float* pVertex;

    RedRenderer::m_occlusionQueryShapes[3] =
        pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x1002, 8, 30, 0, true);
    RedRenderer::m_occlusionQueryShapes[3]->m_bbox = bbox;

    pVertex = (float*)RedRenderer::m_occlusionQueryShapes[3]->BeginVertexData();

    for (i = 0; i <= 6; i++)
    {
        PblMath::SinCos(&fSin, &fCos, (float)i * PblMath::fTwoPi / 6.0f);

        const float fZero = 0.0f;
        const float fZZero = fSin * fZero;
        const float fXZero = fCos * fZero;
        pVertex[0] = fXZero;
        pVertex[1] = 0.0f;
        pVertex[2] = fZZero;
        const float fZRim = fSin;
        const float fXRim = fCos;
        pVertex[3] = fXRim;
        pVertex[4] = 1.0f;
        pVertex[5] = fZRim;
        pVertex += 6;
    }

    const float fZ1 = fSin;
    const float fX1 = fCos;
    pVertex[0] = fX1;
    pVertex[1] = 1.0f;
    pVertex[2] = fZ1;
    const float fZ1b = fSin;
    const float fX1b = fCos;
    pVertex[3] = fX1b;
    pVertex[4] = 1.0f;
    pVertex[5] = fZ1b;
    pVertex += 6;

    for (i = 0; i <= 6; i++)
    {
        PblMath::SinCos(&fSin, &fCos, (float)i * PblMath::fTwoPi / 6.0f);
        const float fX2 = fCos;
        const float fZ2 = fSin;
        pVertex[0] = fX2;
        pVertex[1] = 1.0f;
        pVertex[2] = fZ2;
        pVertex[3] = 0.0f;
        pVertex[4] = 1.0f;
        pVertex[5] = 0.0f;
        pVertex += 6;
    }

    RedRenderer::m_occlusionQueryShapes[3]->EndVertexData();

    RedRenderer::m_occlusionQueryShapes[1] =
        pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x1002, 8, 46, 0, true);
    RedRenderer::m_occlusionQueryShapes[1]->m_bbox = bbox;

    pVertex = (float*)RedRenderer::m_occlusionQueryShapes[1]->BeginVertexData();

    for (i = 0; i <= 6; i++)
    {
        PblMath::SinCos(&fSin, &fCos, (float)i * PblMath::fTwoPi / 6.0f);
        pVertex[0] = 0.0f;
        pVertex[1] = -1.0f;
        pVertex[2] = 0.0f;
        const float fZRim = fSin;
        const float fXRim = fCos;
        pVertex[3] = fXRim;
        pVertex[4] = -1.0f;
        pVertex[5] = fZRim;
        pVertex += 6;
    }

    const float fZ3 = fSin;
    const float fX3 = fCos;
    pVertex[0] = fX3;
    pVertex[1] = -1.0f;
    pVertex[2] = fZ3;
    const float fZ3b = fSin;
    const float fX3b = fCos;
    pVertex[3] = fX3b;
    pVertex[4] = -1.0f;
    pVertex[5] = fZ3b;
    pVertex += 6;

    for (i = 0; i <= 6; i++)
    {
        PblMath::SinCos(&fSin, &fCos, (float)i * PblMath::fTwoPi / 6.0f);
        const float fZ4 = fSin;
        const float fX4 = fCos;
        pVertex[0] = fX4;
        pVertex[1] = -1.0f;
        pVertex[2] = fZ4;
        const float fZ4b = fSin;
        const float fX4b = fCos;
        pVertex[3] = fX4b;
        pVertex[4] = 1.0f;
        pVertex[5] = fZ4b;
        pVertex += 6;
    }

    const float fZ5 = fSin;
    const float fX5 = fCos;
    pVertex[0] = fX5;
    pVertex[1] = 1.0f;
    pVertex[2] = fZ5;
    const float fZ5b = fSin;
    const float fX5b = fCos;
    pVertex[3] = fX5b;
    pVertex[4] = 1.0f;
    pVertex[5] = fZ5b;
    pVertex += 6;

    for (i = 0; i <= 6; i++)
    {
        PblMath::SinCos(&fSin, &fCos, (float)i * PblMath::fTwoPi / 6.0f);
        const float fX6 = fCos;
        const float fZ6 = fSin;
        pVertex[0] = fX6;
        pVertex[1] = 1.0f;
        pVertex[2] = fZ6;
        pVertex[3] = 0.0f;
        pVertex[4] = 1.0f;
        pVertex[5] = 0.0f;
        pVertex += 6;
    }

    RedRenderer::m_occlusionQueryShapes[1]->EndVertexData();

    RedRenderer::m_occlusionQueryShapes[0] =
        pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x1002, 8, 160, 0, true);
    RedRenderer::m_occlusionQueryShapes[0]->m_bbox = bbox;

    pVertex = (float*)RedRenderer::m_occlusionQueryShapes[0]->BeginVertexData();

    for (unsigned int iStack = 0; iStack < 8; iStack++)
    {
        const float fTheta0 = (float)iStack * PblMath::fPi * 0.125f;
        const float fTheta1 = (float)(iStack + 1) * PblMath::fPi * 0.125f;

        float fSinTheta1 = 0.0f;
        float fCosTheta1 = 0.0f;

        for (i = 0; i <= 8; i++)
        {
            PblMath::SinCos(&fSin, &fCos,
                            -((float)i * PblMath::fTwoPi * 0.125f));

            PblMath::SinCos(&fSinTheta, &fCosTheta, fTheta0);
            const float fX0 = fCos * fSinTheta;
            const float fZ0 = fSin * fSinTheta;
            pVertex[0] = fX0;
            pVertex[1] = fCosTheta;
            pVertex[2] = fZ0;

            PblMath::SinCos(&fSinTheta, &fCosTheta, fTheta1);
            const float fX1 = fCos * fSinTheta;
            const float fZ1 = fSin * fSinTheta;
            pVertex[3] = fX1;
            pVertex[4] = fCosTheta;
            pVertex[5] = fZ1;
            pVertex += 6;

            fSinTheta1 = fSinTheta;
            fCosTheta1 = fCosTheta;
        }

        pVertex[0] = fCos * fSinTheta1;
        pVertex[1] = fCosTheta1;
        pVertex[2] = fSin * fSinTheta1;
        pVertex[3] = fCos * fSinTheta1;
        pVertex[4] = fCosTheta1;
        pVertex[5] = fSin * fSinTheta1;
        pVertex += 6;
    }

    RedRenderer::m_occlusionQueryShapes[0]->EndVertexData();

    unsigned int auiCorners[20] = {
        0, 1, 2, 3,
        6, 7, 7, 3,
        5, 1, 4, 0,
        6, 2, 2, 6,
        6, 7, 4, 5
    };

    RedRenderer::m_occlusionQueryShapes[2] =
        pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x1002, 8, 20, 0, true);
    RedRenderer::m_occlusionQueryShapes[2]->m_bbox = bbox;

    pVertex = (float*)RedRenderer::m_occlusionQueryShapes[2]->BeginVertexData();

    for (i = 0; i < 20; i++)
    {
        const unsigned int uiCorner = auiCorners[i];
        const float fZ = (uiCorner & 1) ? 1.0f : -1.0f;
        const float fY = (uiCorner & 2) ? 1.0f : -1.0f;
        const float fX = (uiCorner & 4) ? 1.0f : -1.0f;
        pVertex[0] = fX;
        pVertex[1] = fY;
        pVertex[2] = fZ;
        pVertex += 3;
    }

    RedRenderer::m_occlusionQueryShapes[2]->EndVertexData();
}

void RedRenderer::internalReset()
{
    m_pBackBufferSurface->Release();
    m_pDepthSurface->Release();
    if (m_pd3dQuery)
    {
        m_pd3dQuery->Release();
        m_pd3dQuery = 0;
    }
    internalCleanupOcclusionQuery();

    unsigned int i;
    for (i = 0; i < m_numResetFunctions; ++i)
    {
        m_resetFunctions[i](RESETFLAGS_FREE_RESOURCES);
    }

    if (m_pd3dDevice->Reset(&m_d3dpp) == D3DERR_DRIVERINTERNALERROR)
    {
        RedWarning::SetLogData(RedWarning::RED_SEVERITY_FATAL,
                               "Graphics\\PC\\pcRedRenderer.cpp", 1673,
                               "Mar 31 2017", "10:37:01");
        RedWarning::LogMessage("Internal driver error!");
        RedWarning::DialogBoxMessage("Internal driver error!");
        _exit(0);
    }

    if (!g_bNoRender)
    {
        m_pd3dDevice->CreateQuery(D3DQUERYTYPE_EVENT, &m_pd3dQuery);
    }
    else
    {
        m_pd3dQuery = 0;
    }

    internalResetState();
    RedRenderer::internalInitOcclusionQuery();

    for (i = 0; i < m_numResetFunctions; ++i)
    {
        m_resetFunctions[i](RESETFLAGS_CREATE_RESOURCES);
    }
}

void RedRenderer::internalResetState()
{
    dx::StateManager_DX::GetInstance().ResetAndCaptureStates();

    m_opaqueQueues.SetSize(64);

    for (int i = 0; i < 64; i++)
    {
        SortHeap& rQueue = m_opaqueQueues._elements[i];
        rQueue.SetSize(0);
        m_opaqueQueues._elements[i].globalPass_ = i;
    }

    m_transparentItems.Flush();
    m_preShadowTransparentItems.Flush();
    m_posttransparentItems.Flush();

    RedRenderer::m_PrevSortID = 0;
    RedRenderer::m_pPrevShader = 0;
    RedRenderer::m_uiPrevShaderState = 0;
    RedRenderer::m_bSetTransform_Projection = true;
    RedRenderer::m_bSetTransform_View = true;

    m_screenAspectRatio = (float)m_d3dpp.BackBufferHeight / (float)m_d3dpp.BackBufferWidth;
    RedInterfaceScreen::s_screenFull.SetDimensions(m_d3dpp.BackBufferWidth,
                                                   m_d3dpp.BackBufferHeight);
    RedInterfaceScreen::s_fScreenBottomV = 1.0f;

    RedInterfaceScreen::s_screenFull.SetSafeZone(0.9f);

    for (unsigned long i = 0; i < 0xD2; i++)
    {
        if (IS_VALID_RENDERSTATE[i])
        {
            m_pd3dDevice->GetRenderState((D3DRENDERSTATETYPE)i,
                                         &m_curRenderStateMode[i]);
        }
        else
        {
            m_curRenderStateMode[i] = 0;
        }
    }

    internalStateStackInit();

    if (m_renderCaps.pipeline == PIPELINE_FIXED)
    {
        pcSetRenderState(D3DRS_FOGVERTEXMODE, 3);
        pcSetRenderState(D3DRS_FOGTABLEMODE, 0);
        pcSetRenderState(D3DRS_RANGEFOGENABLE, 0);
        pcSetRenderState(D3DRS_SPECULARENABLE, 0);
    }
    else
    {
        pcSetRenderState(D3DRS_FOGVERTEXMODE, 0);
        pcSetRenderState(D3DRS_FOGTABLEMODE, 0);
        pcSetRenderState(D3DRS_RANGEFOGENABLE, 0);
        pcSetRenderState(D3DRS_SPECULARENABLE, 1);
    }

    pcSetRenderState(D3DRS_FOGENABLE, 0);
    pcSetRenderState(D3DRS_FOGSTART, 0);
    pcSetRenderState(D3DRS_FOGEND, 0);
    pcSetRenderState(D3DRS_LIGHTING, 1);
    pcSetRenderState(D3DRS_SPECULARMATERIALSOURCE, 0);

    m_FrontFace = PCREDFRONT_CW;
    pcSetFrontFace(PCREDFRONT_CCW);
    pcSetCullMode(PCREDCULL_BACK);

    for (int i = 0; i < 8; i++)
    {
        m_curSetTextures[i] = 0;
    }

    for (unsigned long uiStage = 0; uiStage < 8; uiStage++)
    {
        for (unsigned long uiType = 0; uiType < 0x21; uiType++)
        {
            if (IS_VALID_TEXTURESTAGESTATE[uiType])
            {
                m_pd3dDevice->GetTextureStageState(0, (D3DTEXTURESTAGESTATETYPE)uiType,
                                                   &m_curTextureStageState[uiStage][uiType]);
            }
            else
            {
                m_curTextureStageState[uiStage][uiType] = 0;
            }
        }
    }

    for (unsigned long uiSampler = 0; uiSampler < 0x10; uiSampler++)
    {
        for (unsigned long uiType = 0; uiType < 0x0E; uiType++)
        {
            if (IS_VALID_SAMPLERSTATE[uiType])
            {
                m_pd3dDevice->GetSamplerState(uiSampler, (D3DSAMPLERSTATETYPE)uiType,
                                              &m_curSamplerState[uiSampler][uiType]);
            }
            else
            {
                m_curSamplerState[uiSampler][uiType] = 0;
            }
        }
    }

    memset(m_curStream, 0, sizeof(m_curStream));
    m_VSConstants.Reset();

    m_clearColor = RedColor(0, 0, 0, 0);
    D3DCOLOR dwClear = m_clearColor.GetARGB();

    m_pd3dDevice->Clear(0, 0,
                        D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL,
                        dwClear, 1.0f, 0);

    m_pd3dDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &m_pBackBufferSurface);
    m_pd3dDevice->GetDepthStencilSurface(&m_pDepthSurface);
    m_curDepthTarget = m_pDepthSurface;

    m_viewport.Width = m_d3dpp.BackBufferWidth;
    m_curRenderTarget = 0;
    m_fMaxZDepth = 16777215.0f;
    RedRenderer::m_screenOffsetX = 0.0f;
    RedRenderer::m_screenOffsetY = 0.0f;
    m_viewport.Y = 0;
    m_viewport.X = 0;
    m_viewport.Height = m_d3dpp.BackBufferHeight;
    m_viewport.MinZ = 0.0f;
    m_viewport.MaxZ = 1.0f;

    RedViewport& rNormalized = RedRenderer::m_normalizedViewport;
    rNormalized.fOffsetY = 0.0f;
    rNormalized.fOffsetX = 0.0f;
    rNormalized.fHeight = 1.0f;
    rNormalized.fWidth = 1.0f;
    pcSetViewport(rNormalized);

    RedRenderer::m_pLightingState = &RedRenderer::m_aLightingStatePool[2048];
    RedRenderer::m_curVertexShader = 0;
    RedRenderer::m_curPixelShader = 0;
    RedRenderer::m_curFormat = 0;

    if (m_renderCaps.pipeline != PIPELINE_FIXED)
    {

        pcRedVertexShaderConstantRegister* pRegs = pcLockVertexShaderConstants(0, 2);
        pRegs[0].SetFloats(0.0f, 0.5f, 1.0f, -1.0f);
        pRegs[1].SetFloats(2.0f, 0.25f, 0.5f, 765.0009765625f);
        pcUnlockVertexShaderConstants(pRegs);
    }
}

void RedRenderer::internalStateStackInit()
{
    m_iStateStackFrame = 0;
    m_uiNumRenderStateUndo = 0;
    m_uiNumTextureStageStateUndo = 0;
    m_uiNumSamplerStateUndo = 0;

    memset(m_bIsRenderStateUndo, 0, sizeof(m_bIsRenderStateUndo));
    memset(m_bIsTextureStageStateUndo, 0, sizeof(m_bIsTextureStageStateUndo));
    memset(m_bIsSamplerStateUndo, 0, sizeof(m_bIsSamplerStateUndo));

    RedRenderer::m_bIsSetTransformProjectionUndo = 0;
    RedRenderer::m_bIsSetTransformViewUndo = 0;
}

pcRedVertexShaderConstantRegister* RedRenderer::pcLockVertexShaderConstants(int iFirst,
                                                                            int iCount)
{
    return m_VSConstants.GetRegisters(iFirst, iCount);
}

void RedRenderer::pcSetShadowMapTransform(const PblVector4& u, const PblVector4& v,
                                          const PblVector4& w)
{
    pcRedVertexShaderConstantRegister* regs = m_VSConstants.GetRegisterArray(9, 3);
    regs[9].component[0] = u.x;
    regs[9].component[1] = u.y;
    regs[9].component[2] = u.z;
    regs[9].component[3] = u.w;
    regs[10].component[0] = v.x;
    regs[10].component[1] = v.y;
    regs[10].component[2] = v.z;
    regs[10].component[3] = v.w;
    regs[11].component[0] = w.x;
    regs[11].component[1] = w.y;
    regs[11].component[2] = w.z;
    regs[11].component[3] = w.w;
    m_VSConstants.Update();
}

void RedRenderer::pcSetCullMode(pcRedCullT eCull)
{
    if (eCull == PCREDCULL_FRONT)
    {
        pcSetRenderState(D3DRS_CULLMODE, m_frontCull);
    }
    else if (eCull == PCREDCULL_BACK)
    {
        pcSetRenderState(D3DRS_CULLMODE, m_backCull);
    }
    else
    {
        pcSetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    }
}

void RedRenderer::pcSetFrontFace(pcRedFrontT eFront)
{
    if (m_FrontFace == eFront)
    {
        return;
    }

    if (eFront == PCREDFRONT_CW)
    {
        m_frontCull = D3DCULL_CW;
        m_backCull = D3DCULL_CCW;
    }
    else
    {
        m_frontCull = D3DCULL_CCW;
        m_backCull = D3DCULL_CW;
    }

    if (m_curRenderStateMode[D3DRS_CULLMODE] == D3DCULL_CW)
    {
        pcSetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
    }
    else if (m_curRenderStateMode[D3DRS_CULLMODE] == D3DCULL_CCW)
    {
        pcSetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    }

    m_FrontFace = eFront;
}

void RedRenderer::SetFogEnable(bool bEnable)
{
    RedRenderer::m_bFogEnable = bEnable;
    pcSetRenderState(D3DRS_FOGENABLE, bEnable);
}

void RedRenderer::SetLightingScale(float fScale)
{
    m_lightingScale = fScale;
    unsigned char uc = (unsigned char)(int)(fScale * 255.0f);
    m_lightingScaleColor = RedColor(uc, uc, uc, 0xFF);
}

void RedRenderer::pcSetRenderState(D3DRENDERSTATETYPE eState, unsigned long ulValue)
{
    unsigned long ulOld = m_curRenderStateMode[eState];
    if (ulValue == ulOld)
    {
        return;
    }

    if (m_iStateStackFrame != 0 && !m_bIsRenderStateUndo[eState])
    {
        unsigned int uiSlot = m_uiNumRenderStateUndo;
        m_bIsRenderStateUndo[eState] = true;
        m_RenderStateUndo[uiSlot].state = eState;
        m_RenderStateUndo[uiSlot].mode = ulOld;
        m_uiNumRenderStateUndo = uiSlot + 1;
    }

    m_curRenderStateMode[eState] = ulValue;

    if (stateManagerEnabled_)
    {
        dx::StateManager_DX& rSM = dx::StateManager_DX::GetInstance();
        if (rSM.m_bForce || rSM.m_CurrentState.m_RenderStates[eState] != ulValue)
        {

            rSM.renderStates_.Add(dx::NVStateID(1, eState, 0));
            rSM.m_CurrentState.m_RenderStates[eState] = ulValue;
        }
    }
    else
    {
        m_pd3dDevice->SetRenderState(eState, ulValue);
    }
}

void RedRenderer::pcSetViewport(const RedViewport& rViewport)
{
    IDirect3DSurface9* pTarget;
    m_pd3dDevice->GetRenderTarget(0, &pTarget);

    D3DSURFACE_DESC desc;
    pTarget->GetDesc(&desc);
    pTarget->Release();

    float fWidth = (float)(double)desc.Width;
    m_viewport.X = (unsigned int)(rViewport.fOffsetX * fWidth);
    float fHeight = (float)(double)desc.Height;
    m_viewport.Y = (unsigned int)(fHeight * rViewport.fOffsetY);
    m_viewport.Width = (unsigned int)(fWidth * rViewport.fWidth);
    m_viewport.Height = (unsigned int)(fHeight * rViewport.fHeight);

    *(RedViewport*)&RedRenderer::m_normalizedViewport = rViewport;

    m_pd3dDevice->SetViewport(&m_viewport);
}

void RedRenderer::pcUnlockVertexShaderConstants(pcRedVertexShaderConstantRegister* pRegs)
{
    (void)pRegs;
    m_VSConstants.Update();
}

inline void pcRedVertexShaderConstants::Update()
{
    if (m_iMaxConstantSet >= m_iMinConstantSet)
    {
        const int iFirst = m_iMinConstantSet;
        const int iLast = m_iMaxConstantSet;
        if (!R0_ITEMFAST())
        {
            RedRenderer::pcGetDevice()->SetVertexShaderConstantF(
                iFirst, m_Registers[iFirst].component, iLast - iFirst + 1);
        }
        else if (!s_vsShadowValid)
        {

            RedRenderer::pcGetDevice()->SetVertexShaderConstantF(
                iFirst, m_Registers[iFirst].component, iLast - iFirst + 1);
            memcpy(s_vsShadow, m_Registers, sizeof(s_vsShadow));
            s_vsShadowValid = 1;
            ++g_r0VsUploads;
            g_r0VsRegs += iLast - iFirst + 1;
        }
        else
        {
            unsigned uiChanged = 0;
            int i = iFirst;
            while (i <= iLast)
            {
                if (VsRegEqual(m_Registers[i], s_vsShadow[i]))
                {
                    ++i;
                    continue;
                }
                int j = i + 1;
                while (j <= iLast && !VsRegEqual(m_Registers[j], s_vsShadow[j]))
                {
                    ++j;
                }
                RedRenderer::pcGetDevice()->SetVertexShaderConstantF(
                    i, m_Registers[i].component, j - i);
                memcpy(&s_vsShadow[i], &m_Registers[i],
                       (size_t)(j - i) * sizeof(pcRedVertexShaderConstantRegister));
                ++g_r0VsUploads;
                g_r0VsRegs += j - i;
                uiChanged += (unsigned)(j - i);
                i = j;
            }
            g_r0VsSkips += (unsigned)(iLast - iFirst + 1) - uiChanged;
        }

        if (R0_ITEMVERIFY() && R0_ITEMFAST() && s_vsShadowValid &&
            !VsAllEqual(s_vsShadow, m_Registers, 96))
        {
            ++g_r0VsMismatch;
        }
    }

    m_iMinConstantSet = 0x60;
    m_iMaxConstantSet = 0;
}

void RedRenderer::pcClear(unsigned int uiFlags, RedColor color, float fZ, unsigned int uiStencil)
{
    m_pd3dDevice->Clear(0, 0, uiFlags, D3DCOLOR_ARGB(color.a, color.r, color.g, color.b), fZ,
                        uiStencil);
}

void RedRenderer::pcGetViewportExtents(float& fMinX, float& fMinY, float& fMaxX, float& fMaxY)
{
    fMinX = (float)m_viewport.X;
    fMinY = (float)m_viewport.Y;
    fMaxX = (float)(m_viewport.X + m_viewport.Width);
    fMaxY = (float)(m_viewport.Y + m_viewport.Height);
}

void RedRenderer::pcSetNearScene(bool bNearScene)
{
    m_bIsNearScene = bNearScene;
}

void RedRenderer::pcSetNearSceneEnd(float fEnd)
{
    m_fNearSceneEnd = fEnd;
}

void RedRenderer::pcSetNearSceneStart(float fStart)
{
    m_fNearSceneStart = fStart;
}

bool RedRenderer::pcCheckDepthStencilMatch(_D3DFORMAT renderTargetFormat,
                                           _D3DFORMAT depthStencilFormat)
{
    return m_pD3D->CheckDepthStencilMatch(0, D3DDEVTYPE_HAL, D3DFMT_A8R8G8B8,
                                          renderTargetFormat,
                                          depthStencilFormat) == D3D_OK;
}

void RedRenderer::pcSetClearColor(const RedColor& color)
{
    m_clearColor = color;
}

RedColor RedRenderer::pcGetClearColor()
{
    return m_clearColor;
}

PblMatrix RedRenderer::m_mProjection;

PblMatrix RedRenderer::m_mViewProjection;

PblMatrix RedRenderer::m_nearSceneFadeTexTransform;

PblPlane RedRenderer::m_userNearClipPlane;

void RedRenderer::pcFFSetTextureTransform(unsigned int uiStage, const PblMatrix& rMatrix)
{
    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetTransform((D3DTRANSFORMSTATETYPE)(D3DTS_TEXTURE0 + uiStage), (const D3DMATRIX*)&rMatrix);
    }
    else
    {
        m_pd3dDevice->SetTransform((D3DTRANSFORMSTATETYPE)(D3DTS_TEXTURE0 + uiStage), (const D3DMATRIX*)&rMatrix);
    }
}

const PblMatrix& RedRenderer::pcGetNearSceneFadeTextureTransform()
{
    return RedRenderer::m_nearSceneFadeTexTransform;
}

void RedRenderer::pcSetTransform(D3DTRANSFORMSTATETYPE eState, const PblMatrix& rMatrix)
{
    if (eState == D3DTS_VIEW)
    {
        PblMatrix& rView = *(PblMatrix*)&RedRenderer::m_mView;
        if (m_iStateStackFrame > 0)
        {
            if (!RedRenderer::m_bIsSetTransformViewUndo)
            {
                RedRenderer::m_mViewUndo = rView;
                RedRenderer::m_bIsSetTransformViewUndo = 1;
            }
        }
        else
        {
            RedRenderer::m_bSetTransform_View = true;
        }
        rView = rMatrix;
        for (int row = 0; row < 4; ++row)
        {
            rView.m[row][2] *= -1.0f;
        }
    }
    else if (eState == D3DTS_PROJECTION)
    {
        if (m_iStateStackFrame > 0)
        {
            if (!RedRenderer::m_bIsSetTransformProjectionUndo)
            {
                RedRenderer::m_mProjectionUndo = RedRenderer::m_mProjection;
                RedRenderer::m_bIsSetTransformProjectionUndo = 1;
            }
        }
        else
        {
            RedRenderer::m_bSetTransform_Projection = true;
        }
        RedRenderer::m_mProjection = rMatrix;
    }
    if (eState == D3DTS_VIEW || eState == D3DTS_PROJECTION)
    {
        PblMatrix product;
        D3DXMatrixMultiply((D3DXMATRIX*)&product,
                           (const D3DXMATRIX*)&RedRenderer::m_mView,
                           (const D3DXMATRIX*)&RedRenderer::m_mProjection);
        RedRenderer::m_mViewProjection = product;
    }
    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetTransform(eState, (const D3DMATRIX*)&rMatrix);
    }
    else
    {
        m_pd3dDevice->SetTransform(eState, (const D3DMATRIX*)&rMatrix);
    }
}

void RedRenderer::pcSetUserNearClipPlane(const PblPlane& plane)
{
    RedRenderer::m_userNearClipPlane = plane;
    if (RedRenderer::m_userNearClipPlaneEnable)
    {
        internalUpdateSceneConstants();
    }
}

bool RedRenderer::m_userNearClipPlaneEnable;

float RedRenderer::m_fNearSceneStart;

float RedRenderer::m_fNearSceneEnd;

bool RedRenderer::m_bIsNearScene;

float RedRenderer::m_fWorldFogStart;

float RedRenderer::m_fWorldFogEnd;

void RedRenderer::GetFogRange(float& fStart, float& fEnd)
{
    fStart = *(const float*)&m_curRenderStateMode[D3DRS_FOGSTART];
    fEnd = *(const float*)&m_curRenderStateMode[D3DRS_FOGEND];
}

void RedRenderer::SetCamera(const RedCamera* pCamera)
{
    RedRenderer::m_camera = (RedCamera*)pCamera;
    internalUpdateSceneConstants();
}

void pcRedVertexShaderConstantRegister::SetMatrix4x4(const PblMatrix& rMatrix)
{
    for (int i = 0; i < 4; i++)
    {
        this[0].component[i] = rMatrix.m[i][0];
        this[1].component[i] = rMatrix.m[i][1];
        this[2].component[i] = rMatrix.m[i][2];
        this[3].component[i] = rMatrix.m[i][3];
    }
}

void RedRenderer::internalBeginConstants()
{
    RedRenderer::m_pmBoneMatricesPrev = 0;
    RedRenderer::m_pmObjWorldPrev = 0;
    RedRenderer::m_pPrimPrev = 0;
    RedRenderer::m_pLightingStatePrev = 0;
}

void RedRenderer::internalEndConstants()
{
    R0VscForget();
    RedRenderer::m_pmBoneMatricesPrev = 0;
    RedRenderer::m_pmObjWorldPrev = 0;
    RedRenderer::m_pPrimPrev = 0;
    RedRenderer::m_pLightingStatePrev = 0;
}

void RedRenderer::internalShaderBeginEnd()
{
    if (RedRenderer::m_pPrevShader)
    {
        (RedRenderer::m_pPrevShader->*RedRenderer::m_pPrevShader->EndFunc)(RedRenderer::m_uiPrevShaderState, ((unsigned int)RedRenderer::m_PrevSortID >> 16) & 3);
        internalStateStackPop();
        RedRenderer::m_pPrevShader->Release();
    }
    RedRenderer::m_pPrevShader = 0;
    RedRenderer::m_uiPrevShaderState = 0;
    RedRenderer::m_PrevSortID = 0;
}

int GetPhasePass_(RenderPhaseT ePhase);

void RedRenderer::pcFlush(unsigned int uiPhases)
{
    S4P_RSCOPE(s4pFlush, PF_R_FLUSH);
    R0VscForget();
    if (s_r0LitN >= 30000)
    {
        Stage2Log("R0LITSAME lit items=%u same=%u, c40 writes=%u same=%u, transparent pushes=%u nodes walked=%u, c12 same=%u", s_r0LitN, s_r0LitHit, g_r0Reg40N, g_r0Reg40Hit, s_r0TpN, s_r0TpWalk, s_r0PrimHit); s_r0PrimHit = 0;
        s_r0TpN = s_r0TpWalk = 0;
        s_r0LitN = s_r0LitHit = g_r0Reg40N = g_r0Reg40Hit = 0;
    }
    internalShaderBeginEnd();
    if (uiPhases)
    {
        RedRenderer::internalBeginConstants();
    }

    if (!g_r0SortTag) for (int i = 0; i < m_opaqueQueues._numElements; ++i)
    {
        m_opaqueQueues._elements[i].lastkey_ = 0;
    }

    if (uiPhases & RENDERPHASE_OPAQUE)
    {
        int iFirst = GetPhasePass_(RENDERPHASE_OPAQUE);
        if (m_opaqueQueues._elements[iFirst]._numElements)
        {
            int iEnd = GetPhasePass_(RENDERPHASE_SHADOW);
            for (int i = iFirst; i != iEnd; ++i)
            {
                while (m_opaqueQueues._elements[i]._numElements)
                {
                    internalRenderFromHeap(m_opaqueQueues._elements[i]);
                }
            }
            internalShaderBeginEnd();
        }
    }
    if ((uiPhases & RENDERPHASE_PRESHADOW_TRANSPARENT) && !m_preShadowTransparentItems.IsEmpty())
    {
        do
            internalRenderFromHeap(m_preShadowTransparentItems);
        while (!m_preShadowTransparentItems.IsEmpty());
        internalShaderBeginEnd();
    }
    if (uiPhases & RENDERPHASE_SHADOW)
    {
        int iFirst = GetPhasePass_(RENDERPHASE_SHADOW);
        if (m_opaqueQueues._elements[iFirst]._numElements)
        {
            int iEnd = GetPhasePass_(RENDERPHASE_POSTSHADOW);
            for (int i = iFirst; i != iEnd; ++i)
            {
                while (m_opaqueQueues._elements[i]._numElements)
                {
                    internalRenderFromHeap(m_opaqueQueues._elements[i]);
                }
            }
            internalShaderBeginEnd();
        }
    }
    if (uiPhases & RENDERPHASE_POSTSHADOW)
    {
        int iFirst = GetPhasePass_(RENDERPHASE_POSTSHADOW);
        if (m_opaqueQueues._elements[iFirst]._numElements)
        {
            int iEnd = GetPhasePass_(RENDERPHASE_TRANSPARENT);
            for (int i = iFirst; i != iEnd; ++i)
            {
                while (m_opaqueQueues._elements[i]._numElements)
                {
                    internalRenderFromHeap(m_opaqueQueues._elements[i]);
                }
            }
            internalShaderBeginEnd();
        }
    }
    if ((uiPhases & RENDERPHASE_TRANSPARENT) && !m_transparentItems.IsEmpty())
    {
        do
            internalRenderFromHeap(m_transparentItems);
        while (!m_transparentItems.IsEmpty());
        internalShaderBeginEnd();
    }
    if ((uiPhases & RENDERPHASE_POSTTRANSPARENT) && !m_posttransparentItems.IsEmpty())
    {
        do
            internalRenderFromHeap(m_posttransparentItems);
        while (!m_posttransparentItems.IsEmpty());
        internalShaderBeginEnd();
    }

    RedRenderer::internalEndConstants();

    bool bEmpty = m_transparentItems.IsEmpty() && m_posttransparentItems.IsEmpty()
                  && m_preShadowTransparentItems.IsEmpty();
    if (g_r0SortTag && m_opaqueQueues._numElements <= 64)
    {
        for (unsigned long long m = s_r0QUsed; m; m &= m - 1)
        {
            const int i = __builtin_ctzll(m);
            if (i < m_opaqueQueues._numElements && m_opaqueQueues._elements[i]._numElements > 0) return;
        }
        s_r0QUsed = 0;
    }
    else for (int i = 0; i < m_opaqueQueues._numElements; ++i)
    {
        if (m_opaqueQueues._elements[i]._numElements > 0)
        {
            return;
        }
    }
    if (bEmpty && !g_r0NoPoolRewind)
    {
        RedRenderer::m_curRenderItemOffset = 0;
        if (!(uiPhases & 0x80000000))
        {
            RedRenderer::m_uiCurMatrixPoolOffset = 0;
            RedRenderer::m_uiCurLightingStatePoolOffset = 0;
        }
    }
}

void RedRenderer::internalUpdateSceneConstants()
{
    D3DXMATRIX mWorld;
    D3DXMatrixIdentity(&mWorld);
    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetTransform(D3DTS_WORLD, &mWorld);
    }
    else
    {
        m_pd3dDevice->SetTransform(D3DTS_WORLD, &mWorld);
    }

    const RedCamera* pCamera = (const RedCamera*)RedRenderer::m_camera;
    PblMatrix& rView = *(PblMatrix*)&RedRenderer::m_mView;
    PblMatrix& rProj = RedRenderer::m_mProjection;
    const PblMatrix& rIdentity = gMatrixIdentity;

    rView = pCamera->GetMatrixInverse();
    RedRenderer::m_bSetTransform_View = false;
    rView.m[0][2] *= -1.0f;
    rView.m[1][2] *= -1.0f;
    rView.m[2][2] *= -1.0f;
    rView.m[3][2] *= -1.0f;

    float fNear, fFar, fWidth, fHeight;
    pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);
    fFar = PROJECTION_FAR_PLANE;
    rProj = rIdentity;
    rProj.m[2][3] = 1.0f;
    rProj.m[3][3] = 0.0f;
    rProj.m[0][0] = fNear * 2.0f / fWidth;
    RedRenderer::m_bSetTransform_Projection = false;
    rProj.m[1][1] = fNear * 2.0f / fHeight;
    rProj.m[2][2] = fFar / (fFar - fNear);
    rProj.m[3][2] = fNear * -fFar / (fFar - fNear);

    if (RedRenderer::m_userNearClipPlaneEnable)
    {
        PblMatrix mClip;
        D3DXMatrixMultiply((D3DXMATRIX*)&mClip, (const D3DXMATRIX*)&rView,
                           (const D3DXMATRIX*)&rProj);
        mClip = mClip.GetInverse();
        mClip.Transpose4x4();

        PblVector4 vPlane(RedRenderer::m_userNearClipPlane.GetA(),
                         RedRenderer::m_userNearClipPlane.GetB(),
                         RedRenderer::m_userNearClipPlane.GetC(),
                         RedRenderer::m_userNearClipPlane.GetD());
        D3DXVECTOR4 vIn(vPlane.x, vPlane.y, vPlane.z, vPlane.w);
        D3DXVECTOR4 vClip;
        D3DXVec4Transform(&vClip, &vIn, (const D3DXMATRIX*)&mClip);
        if (vClip.w != 0.0f)
        {
            if (vClip.w > 0.0f)
            {
                vIn = D3DXVECTOR4(-vPlane.x, -vPlane.y, -vPlane.z, -vPlane.w);
                D3DXVECTOR4 vFlipped;
                D3DXVec4Transform(&vFlipped, &vIn, (const D3DXMATRIX*)&mClip);
                vClip = vFlipped;
            }
            PblMatrix mOblique = rIdentity;
            mOblique.m[0][2] = vClip.x;
            mOblique.m[1][2] = vClip.y;
            mOblique.m[2][2] = vClip.z;
            mOblique.m[3][2] = vClip.w;
            rProj *= mOblique;
        }
    }

    PblMatrix mOffset = rIdentity;
    mOffset.m[3][0] = 2.0f / (float)m_d3dpp.BackBufferWidth * RedRenderer::m_screenOffsetX;
    mOffset.m[3][1] = -(2.0f / (float)m_d3dpp.BackBufferHeight * RedRenderer::m_screenOffsetY);
    rProj *= mOffset;

    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetTransform(D3DTS_VIEW, (const D3DMATRIX*)&rView);
    }
    else
    {
        m_pd3dDevice->SetTransform(D3DTS_VIEW, (const D3DMATRIX*)&rView);
    }
    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&rProj);
    }
    else
    {
        m_pd3dDevice->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&rProj);
    }

    PblMatrix mViewProj;
    D3DXMatrixMultiply((D3DXMATRIX*)&mViewProj, (const D3DXMATRIX*)&rView,
                       (const D3DXMATRIX*)&rProj);
    RedRenderer::m_mViewProjection = mViewProj;

    if (m_renderCaps.pipeline != PIPELINE_FIXED)
    {
        pcRedVertexShaderConstantRegister* pRegs = m_VSConstants.GetRegisterArray(2, 7);
        pRegs[2].SetMatrix4x4(RedRenderer::m_mViewProjection);

        const PblMatrix& rCamera = ((const RedCamera*)RedRenderer::m_camera)->GetMatrix();
        pRegs[6].component[0] = rCamera.m[3][0];
        pRegs[6].component[1] = rCamera.m[3][1];
        pRegs[6].component[2] = rCamera.m[3][2];
        pRegs[6].component[3] = 1.0f;

        float fFogStart, fFogEnd;
        GetFogRange(fFogStart, fFogEnd);
        if (fFogEnd > fFogStart)
        {
            float fScale = 1.0f / (fFogEnd - fFogStart);
            pRegs[7].component[0] = -fScale;
            pRegs[7].component[1] = fScale * fFogEnd;
        }
        else
        {
            pRegs[7].component[0] = 0.0f;
            pRegs[7].component[1] = 1.0f;
        }

        if (RedRenderer::m_fWorldFogStart > RedRenderer::m_fWorldFogEnd)
        {
            float fScale = 1.0f / (RedRenderer::m_fWorldFogEnd - RedRenderer::m_fWorldFogStart);
            pRegs[7].component[2] = -fScale;
            pRegs[7].component[3] = RedRenderer::m_fWorldFogEnd * fScale;
        }
        else
        {
            pRegs[7].component[2] = 0.0f;
            pRegs[7].component[3] = 1.0f;
        }

        if (m_fNearSceneStart > 0.0f && m_fNearSceneEnd > m_fNearSceneStart)
        {
            float fScale = 1.0f / (m_fNearSceneEnd - m_fNearSceneStart);
            pRegs[8].component[0] = -fScale;
            pRegs[8].component[1] = m_fNearSceneEnd * fScale;
        }
        else
        {
            pRegs[8].component[0] = 0.0f;
            pRegs[8].component[1] = 1.0f;
        }
        pRegs[8].component[2] = RedRenderer::m_lightingScale;
        pRegs[8].component[3] = 1.0f;

        m_VSConstants.Update();
    }
    else
    {

        float fScale = 0.0f;
        if (m_fNearSceneStart > 0.0f && m_fNearSceneEnd > m_fNearSceneStart)
        {
            fScale = 1.0f / (m_fNearSceneEnd - m_fNearSceneStart);
        }
        PblMatrix& rFade = RedRenderer::m_nearSceneFadeTexTransform;
        memset(&rFade, 0, 2 * sizeof(rFade.m[0]));
        rFade.m[2][0] = fScale;
        rFade.m[2][1] = 0.0f;
        rFade.m[2][2] = 0.0f;
        rFade.m[2][3] = 0.0f;
        rFade.m[3][0] = -(m_fNearSceneStart * fScale);
        rFade.m[3][1] = 0.0f;
        rFade.m[3][2] = 0.0f;
        rFade.m[3][3] = 1.0f;
    }

    RedRenderer::internalBeginConstants();
}

bool RedAmbientLight::AABBIntersect(const PblVector3& vMin, const PblVector3& vMax) const
{
    return true;
}

void RedAmbientLight::DebugDraw() const
{
}

bool RedAmbientLight::IsVisible(const RedCamera* pCamera) const
{
    return true;
}

bool RedAmbientLight::SphereIntersect(const PblVector3& vCenter, float fRadius) const
{
    return true;
}

const PblMatrix& RedLight::GetProjectionMatrix() const
{
    return gMatrixIdentity;
}

template bool util::Vector<util::TKeyPair_<RenderItem*, unsigned int> >::Add(util::TKeyPair_<RenderItem*, unsigned int> const&);

template void util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >::ResetAll();

RedLightingState RedRenderer::m_aLightingStatePool[2051];

PblMatrix* RedRenderer::AllocBoneMatricesInCache(unsigned int uiCount)
{
    unsigned int uiOffset = (unsigned int)RedRenderer::m_uiCurMatrixPoolOffset;
    PblMatrix* pMatrices = &RedRenderer::m_amMatrixPool[uiOffset];
    if (uiOffset + uiCount >= 3062)
    {
        uiOffset = 0;
    }
    RedRenderer::m_uiCurMatrixPoolOffset = (int)(uiOffset + uiCount);
    return pMatrices;
}

RedLightingState* RedRenderer::AllocLightingStateInCache()
{
    if (R0StaleOn()) R0FpLightAlloc();
    unsigned int uiIndex = RedRenderer::m_uiCurLightingStatePoolOffset;
    RedLightingState* pState = &m_aLightingStatePool[uiIndex]; g_r0TwinMark[uiIndex] = 0;
    RedRenderer::m_uiCurLightingStatePoolOffset = (uiIndex + 1 < 2048 ? uiIndex : 0) + 1;
    memset(pState, 0, sizeof(RedLightingState));
    return pState;
}

const PblMatrix* RedRenderer::AllocMatrixInCache(const PblMatrix& mat)
{
    PblMatrix* pMatrix = &RedRenderer::m_amMatrixPool[RedRenderer::m_uiCurMatrixPoolOffset];
    if (g_r0Pld2) { __builtin_prefetch((const char*)(pMatrix + 2)); __builtin_prefetch((const char*)(pMatrix + 2) + 32); }
    if (RedRenderer::m_uiCurMatrixPoolOffset + 1 >= 3062)
    {
        RedRenderer::m_uiCurMatrixPoolOffset = 0;
    }
    *pMatrix = mat;
    RedRenderer::m_uiCurMatrixPoolOffset = RedRenderer::m_uiCurMatrixPoolOffset + 1;
    return pMatrix;
}

bool sWaitForFrameQuery = true;

bool sEnableOcclusionQueries = true;

void RedRenderer::BeginFrame()
{
    if (sWaitForFrameQuery && m_pd3dQuery)
    {
        BOOL bData;
        while (m_pd3dQuery->GetData(&bData, sizeof(bData), D3DGETDATA_FLUSH) == S_FALSE)
        {
            Sleep(0);
        }
    }

    if (hGlobalWnd == GetFocus() && m_pd3dDevice->TestCooperativeLevel() == D3DERR_DEVICENOTRESET)
    {
        internalReset();
    }

    m_pd3dDevice->Clear(0, 0, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL,
                        (((((unsigned int)m_clearColor.a << 8) | m_clearColor.r) << 8
                          | m_clearColor.g) << 8) | m_clearColor.b,
                        1.0f, 0);

    ++RedRenderer::m_frameNumber;
    RedRenderer::m_occlusionQueryFlushOffset = 0;
    RedRenderer::m_curVisibilityIndex = (RedRenderer::m_frameNumber & 1) ? 0x7E8 : 0;
    sOcclusionQuerySubmitIndex = (RedRenderer::m_frameNumber & 1) ? 700 : 0;

    static util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >& s_perFrame =
        util::Globals::GetInstance().GetSet("perFrame");
    s_perFrame.ResetAll();
}

void RedRenderer::BeginScene()
{
    m_pd3dDevice->BeginScene();
    RedRenderer::m_curRenderItemOffset = 0;
    RedRenderer::m_uiCurMatrixPoolOffset = 0;
    RedRenderer::m_uiCurLightingStatePoolOffset = 0;
    internalUpdateSceneConstants();
}

void RedRenderer::Cleanup()
{
    internalCleanupOcclusionQuery();

    for (int i = 0; i < MAX_SYSTEM_SHADER; ++i)
    {
        if (m_systemShaders[i])
        {
            m_systemShaders[i]->Release();
        }
        m_systemShaders[i] = 0;
    }

    if (m_pd3dQuery)
    {
        m_pd3dQuery->Release();
    }
    m_pd3dQuery = 0;

    pcRedShader::Cleanup();
    pcRedVertexBuffer::Cleanup();
    pcRedIndexBuffer::Cleanup();
    pcRedVertexFormat::Cleanup();

    RedRenderer::m_curPixelShader = 0;
    RedRenderer::m_curVertexShader = 0;
    RedRenderer::m_curFormat = 0;

    if (m_pBackBufferSurface)
    {
        m_pBackBufferSurface->Release();
    }
    m_pBackBufferSurface = 0;
    if (m_pDepthSurface)
    {
        m_pDepthSurface->Release();
    }
    m_pDepthSurface = 0;

    delete m_buffers[0];
    m_buffers[0] = 0;
    delete m_buffers[1];
    m_buffers[1] = 0;
    delete m_buffers[2];
    m_buffers[2] = 0;

    RedRenderer::m_camera = 0;
    RedRenderer::m_frameNumber = 0;

    for (int i = 0; i < 64; ++i)
    {
        SortHeap& rQueue = m_opaqueQueues._elements[i];
        if (rQueue.Reserve_(0, true))
        {
            rQueue._numElements = 0;
        }
    }
    if (m_opaqueQueues.Reserve_(0, true))
    {
        m_opaqueQueues._numElements = 0;
    }

    m_transparentItems.Flush();
    m_preShadowTransparentItems.Flush();
    m_posttransparentItems.Flush();

    memset(m_VSConstants.m_Registers, 0, sizeof(m_VSConstants.m_Registers));
    m_VSConstants.m_iMinConstantSet = 96;
    m_VSConstants.m_iMaxConstantSet = 0;

    RedRenderer::m_PrevSortID = 0;
    RedRenderer::m_pPrevShader = 0;
    RedRenderer::m_uiPrevShaderState = 0;
    RedRenderer::m_iImmediateMode = 0;

    memset(&RedRenderer::m_aLightingStatePool[2048], 0, sizeof(RedLightingState));
    memset(&RedRenderer::m_aLightingStatePool[2049], 0, sizeof(RedLightingState));
    memset(&RedRenderer::m_aLightingStatePool[2050], 0, sizeof(RedLightingState));
    RedRenderer::m_pLightingState = &RedRenderer::m_aLightingStatePool[2048];

    dx::StateManager_DX::ClearInstance();
}

void RedRenderer::CleanupStatic()
{
    if (m_pd3dDevice)
    {
        m_pd3dDevice->Release();
    }
    m_pd3dDevice = 0;
    if (m_pD3D)
    {
        m_pD3D->Release();
    }
    m_pD3D = 0;
}

IDirect3D9* RedRenderer::CreateFakeD3D()
{
    return new FakeD3D;
}

IDirect3DDevice9* RedRenderer::CreateFakeDevice()
{
    if (g_r0World) Stage2Log("R0WORLD CreateFakeDevice r0=%d noRender=%d", g_r0World, (int)g_bNoRender);
    if (g_r0World)
    {

        m_d3dpp.BackBufferWidth = 960;
        m_d3dpp.BackBufferHeight = 544;
        IDirect3DDevice9* p = R0CreateDevice();
        Stage2Log("R0WORLD device: platform GL shim %s", p ? "created" : "FAILED");
        if (p) return p;
    }
    return new FakeD3DDevice;
}

void RedRenderer::EndFrame()
{
    pcRedVertexBuffer::FlushAllDynamicVertexBuffers();
    pcRedIndexBuffer::FlushAllDynamicIndexBuffers();
    FlushOcclusionQueries();
    HRESULT hr = m_pd3dDevice->Present(0, 0, 0, 0);
    if (m_pd3dQuery && hr != D3DERR_DEVICELOST)
    {
        m_pd3dQuery->Issue(D3DISSUE_END);
    }
}

void RedRenderer::EndScene()
{
    Flush();
    pcRedVertexBuffer::FlushAllDynamicVertexBuffers();
    m_pd3dDevice->EndScene();
}

void RedRenderer::Flush()
{
    pcFlush(RENDERPHASE_ALL);
    RedRenderer::m_pLightingState = &RedRenderer::m_aLightingStatePool[2048];
}

bool bSortMaterial;

unsigned int GetShaderID_(const pcRedShader* pShader, const RenderItem* pItem, unsigned int uiPass)
{
    if (pShader->m_material && bSortMaterial)
    {
        return (unsigned int)const_cast<pcRedShader*>(pShader)->GetDiffuseMapHash(
            (int)pItem, (int)uiPass);
    }
    return pShader->GetID(uiPass);
}

struct OcclusionQueryT
{
    PblMatrix worldMat;
    OcclusionQueryShapeT shape;
    IDirect3DQuery9* pVisibilityQuery;
};

OcclusionQueryT RedRenderer::m_occlusionQueries[1400];

void RedRenderer::FlushOcclusionQueries()
{
    if (g_bNoRender)
    {
        return;
    }

    unsigned int uiCaps = m_systemShaders[SYSTEM_SHADER_ZPREPASS]->GetShaderDef()->m_states[0].pass[0].uiPassCaps;

    RenderItem* pItem = &m_renderItemPool[RedRenderer::m_curRenderItemOffset++];
    pItem->pBoneMatrices = 0;
    pItem->numBoneMatrices = 0;
    pItem->pShadingState = 0;
    pItem->pRootShader = m_systemShaders[SYSTEM_SHADER_NORMAL];
    pItem->pShaderChain[0] = m_systemShaders[SYSTEM_SHADER_ZPREPASS];
    pItem->uiShaderChainSize = 1;
    pItem->uiCurrentShader = 0;
    pItem->uiShaderState = 0;
    pItem->flags = 48;
    pItem->pLightingState = &RedRenderer::m_aLightingStatePool[2049];
    pItem->uiEnvState = 0;
    pItem->pVisibilityQuery = 0;

    SortIdT sortId;
    sortId.id = 0;
    sortId.o_tnl = internalGetTransformAndLightingID(0x1002, 0, uiCaps);
    sortId.o_customID = GetShaderID_(m_systemShaders[SYSTEM_SHADER_ZPREPASS], pItem, 0);

    unsigned int uiBase = 0;
    if (sOcclusionQuerySubmitIndex >= 700)
    {
        uiBase = 700;
    }
    for (unsigned int i = uiBase + RedRenderer::m_occlusionQueryFlushOffset; i < sOcclusionQuerySubmitIndex; ++i)
    {
        OcclusionQueryT& rQuery = m_occlusionQueries[i];
        pItem->pmObjWorld = &rQuery.worldMat;
        pItem->pPrim = m_occlusionQueryShapes[rQuery.shape];
        rQuery.pVisibilityQuery->Issue(D3DISSUE_BEGIN);
        internalRenderZPrepassProg1(pItem, sortId.o_shaderID);
        rQuery.pVisibilityQuery->Issue(D3DISSUE_END);
    }
    RedRenderer::m_occlusionQueryFlushOffset = sOcclusionQuerySubmitIndex - uiBase;
    --RedRenderer::m_curRenderItemOffset;
}

void RenderItem::Free()
{
    if (pPrim)
    {
        void* const vt = *(void* const*)pPrim;
        if (R0PrimVtOk(vt))
            pPrim->Release();
        else
        {
            static unsigned s_bad = 0;
            if (++s_bad <= 50)
                Stage2Log("R0BADPRIM #%u item=%d prim=%p class=%p word1=%08x root=%p id=%08x flags=%08x color.a=%u", s_bad,
                          (int)(this - RedRenderer::m_renderItemPool), (void*)pPrim, vt, ((const unsigned*)pPrim)[1],
                          (void*)pRootShader, pRootShader ? (unsigned)pRootShader->GetID(0) : 0u, flags, (unsigned)tweakColor.a);
        }
    }
    pPrim = 0;
    if (pShadingState)
    {
        pShadingState->Release();
    }
    pShadingState = 0;
    if (pRootShader)
    {
        pRootShader->Release();
    }
    pRootShader = 0;
    for (unsigned short i = 0; i < uiShaderChainSize; ++i)
    {
        if (pShaderChain[i])
        {
            pShaderChain[i]->Release();
        }
        pShaderChain[i] = 0;
    }
}

RenderItem::~RenderItem()
{
    Free();
}

RenderItem::RenderItem()
{
}

const RedCamera* RedRenderer::GetCamera()
{
    return (const RedCamera*)RedRenderer::m_camera;
}

const RedLightingState& RedRenderer::GetDefaultLightingState()
{
    return RedRenderer::m_aLightingStatePool[2050];
}

RedColor RedRenderer::GetFogColor()
{
    return RedRenderer::m_colorFog;
}

bool RedRenderer::GetFogEnable()
{
    return RedRenderer::m_bFogEnable;
}

int RedRenderer::GetFrameNumber()
{
    return RedRenderer::m_frameNumber;
}

bool RedRenderer::GetLightingEnable()
{
    return RedRenderer::sLightingEnable;
}

float RedRenderer::GetLightingScale()
{
    return m_lightingScale;
}

bool RedRenderer::GetOcclusionQueryPixelCount(unsigned int uiQuery, unsigned int& uiPixelCount)
{

    if (g_r0World)
    {
        return false;
    }
    if (!g_bNoRender)
    {
        return false;
    }
    if (m_occlusionQueries[uiQuery].pVisibilityQuery->GetData(&uiPixelCount, sizeof(uiPixelCount), 0) == S_OK)
    {
        return true;
    }
    return false;
}

int GetPhasePass_(RenderPhaseT ePhase)
{
    if (ePhase == RENDERPHASE_OPAQUE)
    {
        return 0;
    }
    if (ePhase == RENDERPHASE_SHADOW)
    {
        return 4;
    }
    if (ePhase == RENDERPHASE_POSTSHADOW)
    {
        return 6;
    }
    return ePhase == RENDERPHASE_TRANSPARENT ? 20 : 0;
}

PblMatrix RedRenderer::m_mProjectionTemp;

const PblMatrix& RedRenderer::GetProjectionMatrix()
{
    if (RedRenderer::m_bSetTransform_Projection || RedRenderer::m_bIsSetTransformProjectionUndo)
    {
        return RedRenderer::m_mProjection;
    }

    float fNear, fFar, fWidth, fHeight;
    ((const RedCamera*)RedRenderer::m_camera)->GetFrustum(fNear, fFar, fWidth, fHeight);

    PblMatrix& rProj = RedRenderer::m_mProjectionTemp;
    rProj = gMatrixIdentity;
    rProj.m[2][3] = -1.0f;
    rProj.m[3][3] = 0.0f;
    rProj.m[0][0] = fNear * 2.0f / fWidth;
    rProj.m[1][1] = fNear * -2.0f / fHeight;
    rProj.m[2][2] = -PROJECTION_FAR_PLANE / (PROJECTION_FAR_PLANE - fNear);
    rProj.m[3][2] = fNear * -PROJECTION_FAR_PLANE / (PROJECTION_FAR_PLANE - fNear);
    return rProj;
}

float RedRenderer::GetShadowIntensity()
{
    return RedRenderer::m_shadowIntensity;
}

float RedRenderer::GetStencilShadowLength()
{
    return RedRenderer::m_fStencilShadowLength;
}

void RedRenderer::GetWorldFogRange(float& fStart, float& fEnd)
{
    fStart = RedRenderer::m_fWorldFogStart;
    fEnd = RedRenderer::m_fWorldFogEnd;
}

void RedRenderer::PostLoad()
{
    RedLight::PostLoad();
}

template <class ITEM, class KEY>
void TransparentHeap<ITEM, KEY>::Push(ITEM& rItem, KEY idSort)
{
    Node* pPrev = 0;
    Node* pNext;
    for (pNext = m_pFirstNode; pNext; pNext = pNext->pNext)
    {
        if ((pNext->idSort & 0xffff0000) < (idSort & 0xffff0000))
        {
            break;
        }
        pPrev = pNext;
        ++s_r0TpWalk;
    }
    ++s_r0TpN;

    Node* pNode = AllocNode();
    if (pNode)
    {
        pNode->idSort = idSort;
        pNode->Item = rItem;
        pNode->pNext = pNext;
        if (pPrev)
        {
            pPrev->pNext = pNode;
            ++m_iCount;
        }
        else
        {
            ++m_iCount;
            m_pFirstNode = pNode;
        }
    }
}

template void TransparentHeap<RenderItem*, unsigned int>::Push(RenderItem*&, unsigned int);

void RedRenderer::SetAmbientFilter(bool bEnable)
{
}

void RedRenderer::SetAmbientIntensity(int iIntensity)
{
}

void RedRenderer::SetAmbientThreshold(int iThreshold)
{
}

void RedRenderer::SetColorFilter(bool bEnable)
{
}

void RedRenderer::SetFilterColor(RedColor color, int iAmount)
{
}

void RedRenderer::SetFogColor(const RedColor& color)
{
    RedRenderer::m_colorFog = color;
    RedColor c = RedRenderer::m_colorFog * m_lightingScaleColor;
    pcSetRenderState(D3DRS_FOGCOLOR,
                     (((((unsigned int)c.a << 8) | c.r) << 8 | c.g) << 8) | c.b);
}

void RedRenderer::SetFogRange(float fStart, float fEnd)
{
    pcSetRenderState(D3DRS_FOGSTART, *(unsigned long*)&fStart);
    pcSetRenderState(D3DRS_FOGEND, *(unsigned long*)&fEnd);
}

extern "C" int g_r0FogPowOld;
void RedRenderer::SetMultiplicativeFog(int iPower)
{

    static int s_iPower = 0; static float s_fScale = 0.0f; static RedColor s_fog; static unsigned int s_uiFog = 0;
    if (!g_r0FogPowOld && iPower == s_iPower && memcmp(&s_fScale, &m_lightingScale, 4) == 0 && s_fog.r == m_colorFog.r &&
        s_fog.g == m_colorFog.g && s_fog.b == m_colorFog.b && s_fog.a == m_colorFog.a)
    {
        pcSetRenderState(D3DRS_FOGCOLOR, s_uiFog);
        return;
    }
    s_iPower = iPower; s_fScale = m_lightingScale; s_fog = m_colorFog;
    unsigned char ucGrey = (unsigned char)(int)(m_lightingScale * 255.0f);
    RedColor grey;
    grey.b = ucGrey;
    grey.g = ucGrey;
    grey.r = ucGrey;
    grey.a = ucGrey;
    RedColor c = grey * RedRenderer::m_colorFog;

    RedColorValue value(c);
    float fExp = 1.0f / (float)iPower;
    value.r = (float)pow((double)value.r, (double)fExp);
    value.g = (float)pow((double)value.g, (double)fExp);
    value.b = (float)pow((double)value.b, (double)fExp);
    value.a = (float)pow((double)value.a, (double)fExp);

    const unsigned char b = (unsigned char)(int)(value.b * 255.0f);
    const unsigned char g = (unsigned char)(int)(value.g * 255.0f);
    const unsigned char r = (unsigned char)(int)(value.r * 255.0f);
    const unsigned char a = (unsigned char)(int)(value.a * 255.0f);
    s_uiFog = ((unsigned int)a << 24) | ((unsigned int)r << 16) | ((unsigned int)g << 8) | (unsigned int)b;
    pcSetRenderState(D3DRS_FOGCOLOR, s_uiFog);
}

void RedRenderer::SetScreenOffset(float fX, float fY)
{
    RedRenderer::m_screenOffsetX = fX;
    RedRenderer::m_screenOffsetY = fY;
}

void RedRenderer::SetShadowIntensity(float fIntensity)
{
    RedRenderer::m_shadowIntensity = fIntensity;
}

void RedRenderer::SetSky(bool)
{
}

void RedRenderer::SetSoftnessEnable(bool bEnable)
{
}

void RedRenderer::SetSoftnessValue(int iValue)
{
}

void RedRenderer::SetStencilShadowLength(float fLength)
{
    RedRenderer::m_fStencilShadowLength = fLength;
}

void RedRenderer::SetStencilShadowZFail(bool bZFail)
{
    RedRenderer::m_bStencilShadowZFail = bZFail;
}

void RedRenderer::SetWorldFogRange(float fStart, float fEnd)
{
    RedRenderer::m_fWorldFogStart = fStart;
    RedRenderer::m_fWorldFogEnd = fEnd;
}

void pcRedVertexShaderConstantRegister::SetMatrix4x3(const PblMatrix& rMatrix)
{
#ifdef VITA
    if (g_r0LitSame)
    {

        const float32x4x4_t v = vld4q_f32((const float*)&rMatrix);
        vst1q_f32((float*)&this[0], v.val[0]);
        vst1q_f32((float*)&this[1], v.val[1]);
        vst1q_f32((float*)&this[2], v.val[2]);
        return;
    }
#endif
    for (int i = 0; i < 4; i++)
    {
        this[0].component[i] = rMatrix.m[i][0];
        this[1].component[i] = rMatrix.m[i][1];
        this[2].component[i] = rMatrix.m[i][2];
    }
}

void dx::StateManager_DX::SetIndices(IDirect3DIndexBuffer9* pIndexData)
{
    if (m_bForce || m_CurrentState.m_IndexData.m_pIndexData != pIndexData
        || m_CurrentState.m_IndexData.m_BaseVertexIndex != 0)
    {
        m_DirtyStates.Add(NVStateID(13, 0, 0));
        m_CurrentState.m_IndexData.m_pIndexData = pIndexData;
        m_CurrentState.m_IndexData.m_BaseVertexIndex = 0;
    }
}

void dx::StateManager_DX::SetPixelShader(IDirect3DPixelShader9* pShader)
{
    if (m_bForce || m_CurrentState.m_PixelShader != pShader)
    {
        m_DirtyStates.Add(NVStateID(8, 0, 0));
        m_CurrentState.m_PixelShader = pShader;
    }
}

void dx::StateManager_DX::SetSamplerState(unsigned long ulSampler, D3DSAMPLERSTATETYPE eType,
                                          unsigned long ulValue)
{
    if (m_bForce || m_CurrentState.m_SamplerStates[ulSampler][eType] != ulValue)
    {
        samplerStates_.Add(NVStateID(4, ulSampler, eType));
        m_CurrentState.m_SamplerStates[ulSampler][eType] = ulValue;
    }
}

void dx::StateManager_DX::SetStreamSource(unsigned int uiStream, IDirect3DVertexBuffer9* pStreamData,
                                          unsigned int uiOffset, unsigned int uiStride)
{
    if (m_bForce || m_CurrentState.m_StreamData[uiStream].m_pStreamData != pStreamData
        || m_CurrentState.m_StreamData[uiStream].m_Stride != 0)
    {
        m_DirtyStates.Add(NVStateID(12, uiStream, 0));
        NVStreamData newData;
        newData.m_pStreamData = pStreamData;
        newData.m_Offset = uiOffset;
        newData.m_Stride = uiStride;
        m_CurrentState.m_StreamData[uiStream] = newData;
    }
}

bool dx::StateManager_DX::SetTexture(unsigned long ulStage, IDirect3DBaseTexture9* pTexture)
{
    if (!m_bForce && m_CurrentState.m_Textures[ulStage] == pTexture)
    {
        return false;
    }
    textureStates_.Add(NVStateID(2, ulStage, 0));
    m_CurrentState.m_Textures[ulStage] = pTexture;
    return true;
}

void dx::StateManager_DX::SetTextureStageState(unsigned long ulStage, D3DTEXTURESTAGESTATETYPE eType,
                                               unsigned long ulValue)
{
    if (m_bForce || m_CurrentState.m_TextureStates[ulStage][eType] != ulValue)
    {
        textureStageStates_.Add(NVStateID(3, ulStage, eType));
        m_CurrentState.m_TextureStates[ulStage][eType] = ulValue;
    }
}

void dx::StateManager_DX::SetVertexShader(IDirect3DVertexShader9* pShader)
{
    if (m_bForce || m_CurrentState.m_VertexShader != pShader)
    {
        m_DirtyStates.Add(NVStateID(5, 0, 0));
        m_CurrentState.m_VertexShader = pShader;
    }
}

unsigned int RedRenderer::SubmitOcclusionQuery(const PblMatrix& mWorld, OcclusionQueryShapeT eShape,
                                               const PblVector3& vScale, bool)
{

    if (g_r0World)
    {
        return (unsigned int)-1;
    }
    if (!g_bNoRender)
    {
        return (unsigned int)-1;
    }
    if (!sEnableOcclusionQueries)
    {
        return (unsigned int)-1;
    }

    unsigned int uiIndex = sOcclusionQuerySubmitIndex;
    if (uiIndex >= 700)
    {
        if (uiIndex - 700 >= 699)
        {
            return (unsigned int)-1;
        }
    }
    else if (uiIndex == 699)
    {
        return (unsigned int)-1;
    }

    m_occlusionQueries[uiIndex].pVisibilityQuery = internalGetD3DVisibilityQuery();
    if (!m_occlusionQueries[uiIndex].pVisibilityQuery)
    {
        return (unsigned int)-1;
    }

    m_occlusionQueries[uiIndex].worldMat = mWorld;
    m_occlusionQueries[uiIndex].worldMat.m[0][0] = vScale.x * m_occlusionQueries[uiIndex].worldMat.m[0][0];
    m_occlusionQueries[uiIndex].worldMat.m[1][1] = vScale.y * m_occlusionQueries[uiIndex].worldMat.m[1][1];
    m_occlusionQueries[uiIndex].worldMat.m[2][2] = vScale.z * m_occlusionQueries[uiIndex].worldMat.m[2][2];
    m_occlusionQueries[uiIndex].shape = eShape;
    ++sOcclusionQuerySubmitIndex;
    return sOcclusionQuerySubmitIndex - 1;
}

const PblVector3 RedRenderer::TransformCameraPointToProjectionSpace(const PblVector3& vPoint)
{
    return ((const RedCamera*)RedRenderer::m_camera)->TransformCameraPointToProjectionSpace(vPoint);
}

const PblVector3 RedRenderer::TransformProjectionPointToScreenSpace(const PblVector3& vPoint)
{
    return PblVector3((vPoint.x + 1.0f) * 0.5f * (float)m_viewport.Width + (float)m_viewport.X,
                      (vPoint.y + 1.0f) * 0.5f * (float)m_viewport.Height + (float)m_viewport.Y,
                      vPoint.z * m_viewport.MaxZ);
}

const PblVector3 RedRenderer::TransformWorldPointToProjectionSpace(const PblVector3& vPoint)
{
    const RedCamera* pCamera = (const RedCamera*)RedRenderer::m_camera;
    return pCamera->TransformWorldPointToProjectionSpace(vPoint);
}

bool sFlushVertexConstantsOnShaderChange = true;

bool sCurrentFormatHasNormals;

unsigned int sAccumulatedLightingBits;

unsigned int RedRenderer::internalGetTransformAndLightingID(unsigned int uiRVF,
                                                            unsigned int uiEnvState,
                                                            unsigned int uiPassCaps)
{
    unsigned int uiID = 0;
    if (uiPassCaps & 0x10)
    {
        return uiID;
    }

    unsigned int uiWeights = (uiRVF >> 2) & 7;
    if (uiWeights > 1)
    {
        uiID = 0x40;
    }
    else if (uiWeights)
    {
        uiID = 0x40;
    }

    if ((uiPassCaps & 0x100) && (uiRVF & 0x180))
    {
        uiID |= 0x80;
    }
    if (uiPassCaps & 6)
    {
        uiID |= uiEnvState & 0x1f;
    }
    return uiID;
}

void RedRenderer::internalRenderImmediate(RenderItem* pItem)
{
    R0VscForget();
    unsigned int uiRVF = pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF;
    for (; pItem->uiCurrentShader < pItem->uiShaderChainSize; ++pItem->uiCurrentShader)
    {
        if (pItem->uiCurrentShader)
        {
            pcRedShader* pNext = pItem->pShaderChain[pItem->uiCurrentShader];
            pItem->uiShaderState = (pNext->*pNext->GetStateFunc)(pItem);
        }

        unsigned int uiState = pItem->uiShaderState;
        unsigned int uiCaps = pItem->pShaderChain[pItem->uiCurrentShader]
                                  ->GetShaderDef()->m_states[uiState].pass[0].uiPassCaps;
        SortIdT sortId;
        sortId.id = 0;
        sortId.o_customID = GetShaderID_(pItem->pShaderChain[pItem->uiCurrentShader], pItem,
                                         pItem->uiShaderState);
        sortId.o_tnl = internalGetTransformAndLightingID(uiRVF, pItem->uiEnvState, uiCaps);
        internalRenderFunc(pItem, sortId.o_shaderID, sortId.o_pass);

        unsigned int uiPassState = pItem->uiShaderState;
        while (sortId.o_pass + 1 < pItem->pShaderChain[pItem->uiCurrentShader]
                                       ->GetShaderDef()->m_states[uiPassState].uiNumPasses)
        {
            uiPassState = pItem->uiShaderState;
            ++sortId.o_pass;
            sortId.o_tnl = internalGetTransformAndLightingID(
                uiRVF, pItem->uiEnvState,
                pItem->pShaderChain[pItem->uiCurrentShader]
                    ->GetShaderDef()->m_states[uiPassState].pass[sortId.o_pass].uiPassCaps);
            internalRenderFunc(pItem, sortId.o_shaderID, sortId.o_pass);
            uiPassState = pItem->uiShaderState;
        }
    }
    R0VscForget();
    pItem->Free();
}

namespace
{

inline void SetRGBW_(pcRedVertexShaderConstantRegister& rReg, const RedColorValue& rColor, float fW)
{
    rReg.component[0] = rColor.r;
    rReg.component[1] = rColor.g;
    rReg.component[2] = rColor.b;
    rReg.component[3] = fW;
}

inline void SetColor_(pcRedVertexShaderConstantRegister& rReg, const RedColorValue& rColor)
{
    rReg.component[0] = rColor.r;
    rReg.component[1] = rColor.g;
    rReg.component[2] = rColor.b;
    rReg.component[3] = rColor.a;
}

inline void SetXYZ_(pcRedVertexShaderConstantRegister& rReg, const PblVector3& rV)
{
    rReg.component[0] = rV.x;
    rReg.component[1] = rV.y;
    rReg.component[2] = rV.z;
}

inline RedColorValue ScaledColor_(const RedLight* pLight, float fFactor)
{
    RedColorValue c;
    c.r = pLight->m_color.r * fFactor;
    c.g = pLight->m_color.g * fFactor;
    c.b = pLight->m_color.b * fFactor;
    c.a = pLight->m_color.a * fFactor;
    return c;
}

inline bool LightFlag0_(const RedLight* pLight) { return (pLight->m_uiFlags & 1) != 0; }
inline float LightFlag1_(const RedLight* pLight) { return (float)(int)((pLight->m_uiFlags >> 1) & 1); }
}

static inline float Saturate_(float f)
{
    if (f < 0.0f)
    {
        return 0.0f;
    }
    if (f > 1.0f)
    {
        return 1.0f;
    }
    return f;
}

void __cdecl RedRenderer::internalRenderFixed(RenderItem* pItem, unsigned int uiShaderID,
                                              unsigned int uiPass)
{
    const unsigned int uiRVF = pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF;
    const unsigned int uiPassCaps = pItem->pShaderChain[pItem->uiCurrentShader]
                                        ->GetPassCaps(pItem->uiShaderState, uiPass);
    const unsigned int uiTnl = uiShaderID & 0xff;
    unsigned int uiNumLights = 0;
    internalShaderBeginEnd(pItem, uiShaderID, uiPass);

    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetTransform(D3DTS_WORLD,
                                                         (const D3DMATRIX*)pItem->pmObjWorld);
    }
    else
    {
        m_pd3dDevice->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)pItem->pmObjWorld);
    }
    pcSetRenderState(D3DRS_LIGHTING, TRUE);

    if ((uiTnl & 0x1f) && !(pItem->flags & 0x10) && (uiPassCaps & 6))
    {
        const RedLightingState* pLS = pItem->pLightingState;
        const unsigned int uiNormals = uiRVF & 0x100;
        const bool bAmbient = !uiNormals && (uiPassCaps & 2);
        const bool bDirectional = pLS->pDirectionalLights[0] && (!uiNormals || (uiPassCaps & 4));
        if (bDirectional || pLS->pOmniLights[0])
        {
            const PblMatrix mWorldInverse = pItem->pmObjWorld->GetInverseFast();
        }

        const unsigned int uiAmbient = bAmbient ? RedColor(pLS->ambientLight.m_color).GetARGB()
                                                : RedColor::BLACK.GetARGB();
        pcSetRenderState(D3DRS_AMBIENT, uiAmbient);

        if (bDirectional)
        {
            D3DLIGHT9 sun = pLS->pDirectionalLights[0]->m_d3dLight;
            float fFactor = pLS->pDirectionalFactor[0];
            if (pItem->flags & 0x800)
            {
                fFactor *= 0.5f;
            }
            RedColorValue color;
            color.r = Clamp(sun.Diffuse.r * fFactor, 0.0f, 1.0f);
            color.g = Clamp(sun.Diffuse.g * fFactor, 0.0f, 1.0f);
            color.b = Clamp(sun.Diffuse.b * fFactor, 0.0f, 1.0f);
            color.a = 1.0f;
            sun.Specular = *(const D3DCOLORVALUE*)&color;
            sun.Diffuse = *(const D3DCOLORVALUE*)&color;
            m_pd3dDevice->SetLight(0, &sun);
            m_pd3dDevice->LightEnable(0, TRUE);
            uiNumLights = 1;
        }

        if (pLS->pOmniLights[0])
        {
            if (pItem->flags & 0x800)
            {
                D3DLIGHT9 d3dLight = pLS->pOmniLights[0]->m_d3dLight;
                RedColorValue color;
                color.r = d3dLight.Diffuse.r * 0.5f;
                color.g = d3dLight.Diffuse.g * 0.5f;
                color.b = d3dLight.Diffuse.b * 0.5f;
                color.a = 1.0f;
                d3dLight.Specular = *(const D3DCOLORVALUE*)&color;
                d3dLight.Diffuse = *(const D3DCOLORVALUE*)&color;
                m_pd3dDevice->SetLight(uiNumLights, &d3dLight);
                m_pd3dDevice->LightEnable(uiNumLights, TRUE);
                ++uiNumLights;
                if (pLS->pOmniLights[1])
                {
                    D3DLIGHT9 d3dLight = pLS->pOmniLights[1]->m_d3dLight;
                    RedColorValue color;
                    color.r = d3dLight.Diffuse.r * 0.5f;
                    color.g = d3dLight.Diffuse.g * 0.5f;
                    color.b = d3dLight.Diffuse.b * 0.5f;
                    color.a = 1.0f;
                    d3dLight.Specular = *(const D3DCOLORVALUE*)&color;
                    d3dLight.Diffuse = *(const D3DCOLORVALUE*)&color;
                    m_pd3dDevice->SetLight(uiNumLights, &d3dLight);
                    m_pd3dDevice->LightEnable(uiNumLights, TRUE);
                    ++uiNumLights;
                    if (pLS->pOmniLights[2])
                    {
                        D3DLIGHT9 d3dLight = pLS->pOmniLights[2]->m_d3dLight;
                        RedColorValue color;
                        color.r = d3dLight.Diffuse.r * 0.5f;
                        color.g = d3dLight.Diffuse.g * 0.5f;
                        color.b = d3dLight.Diffuse.b * 0.5f;
                        color.a = 1.0f;
                        d3dLight.Specular = *(const D3DCOLORVALUE*)&color;
                        d3dLight.Diffuse = *(const D3DCOLORVALUE*)&color;
                        m_pd3dDevice->SetLight(uiNumLights, &d3dLight);
                        m_pd3dDevice->LightEnable(uiNumLights, TRUE);
                        ++uiNumLights;

                        if (pLS->pOmniLights[3])
                        {
                            D3DLIGHT9 d3dLight = pLS->pOmniLights[0]->m_d3dLight;
                            RedColorValue color;
                            color.r = d3dLight.Diffuse.r * 0.5f;
                            color.g = d3dLight.Diffuse.g * 0.5f;
                            color.b = d3dLight.Diffuse.b * 0.5f;
                            color.a = 1.0f;
                            d3dLight.Specular = *(const D3DCOLORVALUE*)&color;
                            d3dLight.Diffuse = *(const D3DCOLORVALUE*)&color;
                            m_pd3dDevice->SetLight(uiNumLights, &d3dLight);
                            m_pd3dDevice->LightEnable(uiNumLights, TRUE);
                            ++uiNumLights;
                        }
                    }
                }
            }
            else
            {
                for (unsigned int i = 0; i < 4 && pLS->pOmniLights[i]; ++i)
                {
                    m_pd3dDevice->SetLight(uiNumLights,
                                           &pLS->pOmniLights[i]->m_d3dLight);
                    m_pd3dDevice->LightEnable(uiNumLights, TRUE);
                    ++uiNumLights;
                }
            }
        }
    }
    else
    {
        pcSetRenderState(D3DRS_AMBIENT, RedColor::WHITE.GetARGB());
    }

    pcRedShader* pShader;
    if (pItem->flags & 0x100)
    {
        pcRedFrontT eFront = m_FrontFace;
        if (eFront == PCREDFRONT_CCW)
        {
            pcSetFrontFace(PCREDFRONT_CW);
        }
        else if (eFront == PCREDFRONT_CW)
        {
            pcSetFrontFace(PCREDFRONT_CCW);
        }
        pShader = pItem->pShaderChain[pItem->uiCurrentShader];
        pShader->Render(pItem, uiPass);
        pcSetFrontFace(eFront);
    }
    else
    {
        pShader = pItem->pShaderChain[pItem->uiCurrentShader];
        pShader->Render(pItem, uiPass);
    }

    for (unsigned int i = 0; i < uiNumLights; ++i)
    {
        m_pd3dDevice->LightEnable(i, FALSE);
    }
}

static inline void R0PldDeep(const RenderItem* n)
{
    const pcRedPrimitive* const pr = n->pPrim; const pcRedShader* const sh = n->pRootShader;
    if (sh) { const char* s = (const char*)sh; __builtin_prefetch(s + 32); __builtin_prefetch(s + 64); __builtin_prefetch(s + 96); __builtin_prefetch(s + 128); }
    if (!pr) return;
    if (pr->m_vertexBuffer) { __builtin_prefetch(pr->m_vertexBuffer); __builtin_prefetch((const char*)pr->m_vertexBuffer + offsetof(pcRedVertexBuffer, m_buffer)); }
    if (pr->m_indexBuffer) __builtin_prefetch((const char*)pr->m_indexBuffer + offsetof(pcRedIndexBuffer, m_buffer));
}
struct R0LitKeyT { unsigned bits; const void* light[8]; float factor[2]; float ambient[8]; };
static R0LitKeyT s_r0LitKey;
static bool R0LitSame(const RedLightingState* pLS, unsigned uiLights, bool bNormals)
{
    if (!g_r0LitSame) return false;
    const unsigned uiOmni = uiLights & 3, nOmni = uiOmni == 3 ? 4 : uiOmni, bits = uiLights | (bNormals ? 0x100u : 0u);
    ++s_r0LitN;
    static const RedLightingState* s_pLast = 0;
    if (s_r0LitKnown && pLS == s_pLast && bits == s_r0LitKey.bits) { ++s_r0LitHit; return true; }
    R0LitKeyT k;
    k.bits = bits;
    s_pLast = pLS;
    k.light[0] = pLS->pDirectionalLights[0]; k.light[1] = pLS->pDirectionalLights[1];
    for (unsigned i = 0; i < 4; ++i) k.light[2 + i] = i < nOmni ? pLS->pOmniLights[i] : 0;
    k.light[6] = (uiLights & 0xc) == 4 ? pLS->pSpotLights[0] : 0;
    k.light[7] = pLS->pProjectedLight;
    memcpy(k.factor, pLS->pDirectionalFactor, 8);
    if (bNormals) memset(k.ambient, 0, 32);
    else { memcpy(k.ambient, &pLS->ambientLight.m_topColor, 16); memcpy(k.ambient + 4, &pLS->ambientLight.m_bottomColor, 16); }
    const unsigned* a = (const unsigned*)&k; const unsigned* b = (const unsigned*)&s_r0LitKey;
    if (s_r0LitKnown)
    {
        unsigned d = 0;
        for (unsigned i = 0; i < sizeof(k) / 4 && !d; ++i) d = a[i] ^ b[i];
        if (!d) { ++s_r0LitHit; return true; }
    }
    s_r0LitKey = k;
    return false;
}

void __cdecl RedRenderer::internalRenderProg1(RenderItem* pItem, unsigned int uiShaderID,
                                              unsigned int uiPass)
{
    unsigned int uiRVF = pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF;
    unsigned int uiTnl = uiShaderID & 0xff;
    { S4P_RSCOPE(s4pSbe, PF_R_SBE); internalShaderBeginEnd(pItem, uiShaderID, uiPass); }

    const int fpSkipB = (pItem->pBoneMatrices && RedRenderer::m_pmBoneMatricesPrev == pItem->pBoneMatrices) ? 1 : 0;
    const int fpSkipW = (RedRenderer::m_pmObjWorldPrev == pItem->pmObjWorld) ? 1 : 0;

    pcRedVertexShaderConstantRegister* pRegs;
    if (pItem->pBoneMatrices && RedRenderer::m_pmBoneMatricesPrev != pItem->pBoneMatrices)
    {
        RedRenderer::m_pmBoneMatricesPrev = pItem->pBoneMatrices;
        pRegs = m_VSConstants.GetRegisterArray(51, 3 * pItem->numBoneMatrices);
        for (unsigned short i = 0; i < pItem->numBoneMatrices; ++i)
        {
            pRegs[51 + 3 * i].SetMatrix4x3(pItem->pBoneMatrices[i]);
        }
        m_VSConstants.Update();
    }

    float fSpotW = 2.0f;
    float fSpotProjected = 0.0f;

    const unsigned uiR0PrimKey = (uiRVF & 0x1000) ? 0u : ((uiRVF & 0xC080) | 1u);
    if (RedRenderer::m_pPrimPrev != pItem->pPrim && s_r0PrimKnown && s_r0PrimKnown == uiR0PrimKey)
    {
        RedRenderer::m_pPrimPrev = pItem->pPrim;
        ++s_r0PrimHit;
    }
    else if (RedRenderer::m_pPrimPrev != pItem->pPrim)
    {
        RedRenderer::m_pPrimPrev = pItem->pPrim;
        pRegs = m_VSConstants.GetRegisterArray(12, 4);
        if (g_r0LitSame) s_r0PrimKnown = uiR0PrimKey;
        if (uiRVF & 0x4000)
        {
            pRegs[12].component[0] = 2.0f;
            pRegs[12].component[1] = -1.0f;
        }
        else
        {
            pRegs[12].component[0] = 1.0f;
            pRegs[12].component[1] = 0.0f;
        }
        pRegs[12].component[2] = 1.0f / 2048.0f;
        if (!(uiRVF & 0x8000))
        {
            pRegs[12].component[2] = 1.0f;
        }
        pRegs[12].component[3] = 1.0f;

        if (uiRVF & 0x1000)
        {
            const PblBox& box = pItem->pPrim->m_bbox;
            const PblVector3 vSize = (box._vMax - box._vMin) * (1.0f / 65534.0f);
            pRegs[13].SetFloats(vSize.x, vSize.y, vSize.z, 0.0f);
            const PblVector3 vCenter = (box._vMin + box._vMax) * 0.5f;
            pRegs[14].SetFloats(vCenter.x, vCenter.y, vCenter.z, 1.0f);
        }
        else
        {
            pRegs[13].component[0] = 1.0f;
            pRegs[13].component[1] = 1.0f;
            pRegs[13].component[2] = 1.0f;
            pRegs[13].component[3] = 0.0f;
            pRegs[14].component[0] = 0.0f;
            pRegs[14].component[1] = 0.0f;
            pRegs[14].component[2] = 0.0f;
            pRegs[14].component[3] = 1.0f;
        }

        if (uiRVF & 0x80)
        {
            pRegs[15].SetFloats(0.0f, 1.0f, 0.0f, 1.0f);
        }
        else
        {
            pRegs[15].SetFloats(1.0f, 0.0f, 0.0f, 1.0f);
        }
    }

    if (RedRenderer::m_pmObjWorldPrev != pItem->pmObjWorld)
    {
        RedRenderer::m_pmObjWorldPrev = pItem->pmObjWorld;
        pRegs = m_VSConstants.GetRegisterArray(16, 3);
        pRegs[16].SetMatrix4x3(*pItem->pmObjWorld);
    }

    bool bNormals = ((uiRVF >> 8) & 1) != 0;
    unsigned int uiLights = uiTnl & 0x1f;
    if (uiLights && !(pItem->flags & 0x10) && R0LitSame(pItem->pLightingState, uiLights, bNormals))
    {
        sAccumulatedLightingBits |= uiLights;
        RedRenderer::m_pLightingStatePrev = pItem->pLightingState;
        sCurrentFormatHasNormals = bNormals;
    }
    else if (uiLights && !(pItem->flags & 0x10))
    {
        const RedLightingState* pLS = pItem->pLightingState;
        sAccumulatedLightingBits |= uiLights;
        pRegs = m_VSConstants.GetRegisterArray(19, 6);
        RedRenderer::m_pLightingStatePrev = pLS;
        sCurrentFormatHasNormals = bNormals;
        float fDirProjected = 0.0f;
        float fOmniProjected = 0.0f;
        const RedColorValue black = RedColorValue::BLACK;

        if (!bNormals)
        {
            const RedAmbientLight& rAmbient = pLS->ambientLight;
            SetColor_(pRegs[19], rAmbient.m_topColor);
            SetColor_(pRegs[20], rAmbient.m_bottomColor);
            if (pLS->pDirectionalLights[0])
            {
                SetRGBW_(pRegs[21],
                         ScaledColor_(pLS->pDirectionalLights[0], pLS->pDirectionalFactor[0]),
                         (float)pLS->pDirectionalLights[0]->IsShadowCaster());
                SetXYZ_(pRegs[22], pLS->pDirectionalLights[0]->m_vDirection);
                fDirProjected = (float)(int)((const RedLight*)pLS->pDirectionalLights[0] ==
                                             pItem->pLightingState->pProjectedLight);
                if (pLS->pDirectionalLights[1])
                {
                    SetRGBW_(pRegs[23],
                             ScaledColor_(pLS->pDirectionalLights[1], pLS->pDirectionalFactor[1]),
                             (float)pLS->pDirectionalLights[1]->IsShadowCaster());
                    SetXYZ_(pRegs[24], pLS->pDirectionalLights[1]->m_vDirection);
                }
                else
                {
                    SetRGBW_(pRegs[23], black, 0.0f);
                }
            }
            else
            {
                SetRGBW_(pRegs[21], black, 0.0f);
                SetRGBW_(pRegs[23], black, 0.0f);
            }
        }
        else
        {
            SetColor_(pRegs[19], black);
            SetColor_(pRegs[20], black);
            if (pLS->pDirectionalLights[0])
            {
                RedColorValue color =
                    LightFlag0_(pLS->pDirectionalLights[0])
                        ? black
                        : ScaledColor_(pLS->pDirectionalLights[0], pLS->pDirectionalFactor[0]);
                SetRGBW_(pRegs[21], color,
                         (float)pLS->pDirectionalLights[0]->IsShadowCaster() *
                             pLS->pDirectionalFactor[0]);
                SetXYZ_(pRegs[22], pLS->pDirectionalLights[0]->m_vDirection);
                fDirProjected = (float)(int)((const RedLight*)pLS->pDirectionalLights[0] ==
                                             pItem->pLightingState->pProjectedLight);
                if (pLS->pDirectionalLights[1])
                {
                    color = LightFlag0_(pLS->pDirectionalLights[0])
                                ? black
                                : ScaledColor_(pLS->pDirectionalLights[1],
                                               pLS->pDirectionalFactor[1]);
                    SetRGBW_(pRegs[23], color,
                             (float)pLS->pDirectionalLights[1]->IsShadowCaster() *
                                 pLS->pDirectionalFactor[1]);
                    SetXYZ_(pRegs[24], pLS->pDirectionalLights[1]->m_vDirection);
                }
                else
                {
                    SetRGBW_(pRegs[23], black, 0.0f);
                }
            }
            else
            {
                SetRGBW_(pRegs[21], black, 0.0f);
                SetRGBW_(pRegs[23], black, 0.0f);
            }
        }

        unsigned int uiOmni = uiTnl & 3;
        if (uiOmni)
        {
            if (uiOmni == 3)
            {
                pRegs = m_VSConstants.GetRegisterArray(25, 8);
                const RedOmniLight* pOmni3 = pLS->pOmniLights[3];
                if (pOmni3)
                {
                    SetRGBW_(pRegs[31], pOmni3->m_color, (float)pOmni3->IsShadowCaster());
                    pRegs[32].SetFloats(pOmni3->m_pos.x, pOmni3->m_pos.y, pOmni3->m_pos.z,
                                        pOmni3->m_fRadiusInvSq);
                }
                else
                {
                    SetRGBW_(pRegs[31], black, 0.0f);
                    pRegs[32].component[0] = 0.0f;
                    pRegs[32].component[1] = 0.0f;
                    pRegs[32].component[2] = 0.0f;
                    pRegs[32].component[3] = 1.0f;
                }
            }
            else
            {
                pRegs = m_VSConstants.GetRegisterArray(25, 2 * uiOmni);
            }

            switch (uiOmni)
            {
            case 3:
            {
                const RedOmniLight* pOmni = pLS->pOmniLights[2];
                SetRGBW_(pRegs[29], pOmni->m_color, (float)pOmni->IsShadowCaster());
                pRegs[30].SetFloats(pOmni->m_pos.x, pOmni->m_pos.y, pOmni->m_pos.z,
                                    pOmni->m_fRadiusInvSq);
            }

            case 2:
            {
                const RedOmniLight* pOmni = pLS->pOmniLights[1];
                SetRGBW_(pRegs[27], pOmni->m_color, (float)pOmni->IsShadowCaster());
                pRegs[28].SetFloats(pOmni->m_pos.x, pOmni->m_pos.y, pOmni->m_pos.z,
                                    pOmni->m_fRadiusInvSq);
            }

            case 1:
            {
                const RedOmniLight* pOmni = pLS->pOmniLights[0];
                SetRGBW_(pRegs[25], pOmni->m_color, (float)pOmni->IsShadowCaster());
                pRegs[26].SetFloats(pOmni->m_pos.x, pOmni->m_pos.y, pOmni->m_pos.z,
                                    pOmni->m_fRadiusInvSq);
                fOmniProjected = (float)(int)((const RedLight*)pOmni ==
                                              pItem->pLightingState->pProjectedLight);
            }
            }
        }

        unsigned int uiSpot = uiTnl & 0xc;
        if (uiSpot)
        {
            if (uiSpot == 4)
            {
                pRegs = m_VSConstants.GetRegisterArray(29, 4);
                const RedSpotLight* pSpot = pLS->pSpotLights[0];
                if (pSpot)
                {
                    SetRGBW_(pRegs[29], pSpot->m_color, (float)pSpot->IsShadowCaster());
                    pRegs[30].SetFloats(pSpot->m_vPos.x, pSpot->m_vPos.y, pSpot->m_vPos.z,
                                        pSpot->m_fRadiusInvSq);
                    if (!pSpot->m_bBidirectional)
                    {
                        fSpotW = 0.0f;
                    }
                    SetXYZ_(pRegs[31], pSpot->m_vDirection);
                    pRegs[31].component[3] = fSpotW;
                    const float fCosInner = pSpot->m_fCosHalfInnerConeAngle;
                    const float fCosOuter = pSpot->m_fCosHalfOuterConeAngle;
                    const float fFalloff = pSpot->m_fFalloff;
                    pRegs[32].component[1] = fCosInner;
                    pRegs[32].component[0] = fCosOuter;
                    pRegs[32].component[3] = fFalloff;
                    pRegs[32].component[2] = 1.0f / (fCosInner - fCosOuter);
                    fSpotProjected = (float)(int)((const RedLight*)pSpot ==
                                                  pItem->pLightingState->pProjectedLight);
                }
                else
                {
                    SetRGBW_(pRegs[29], black, 0.0f);
                }
            }
        }

        if (pItem->pLightingState->pProjectedLight)
        {
            pRegs = m_VSConstants.GetRegisterArray(33, 6);
            pRegs[35].SetMatrix4x4(pItem->pLightingState->pProjectedLight->GetProjectionMatrix());
            pRegs[34].component[0] = fDirProjected;
            pRegs[34].component[1] = fOmniProjected;
            pRegs[34].component[2] = fSpotProjected;
            pRegs[34].component[3] = 0.0f;
            const RedLightingState* pState = pItem->pLightingState;
            const RedLight* pProjected = pState->pProjectedLight;
            if (pProjected->m_eType == RedLight::TYPE_DIRECTIONAL)
            {
                SetColor_(pRegs[33], ScaledColor_(pProjected, pState->pDirectionalFactor[0]));
            }
            else
            {
                SetColor_(pRegs[33], pProjected->m_color);
            }
        }
        else
        {
            SetColor_(pRegs[33], black);
            pRegs = m_VSConstants.GetRegisterArray(33, 1);
        }
        s_r0LitKnown = g_r0LitSame;
    }
    else
    {
        const RedLightingState* pDefault =
            bNormals ? &RedRenderer::m_aLightingStatePool[2048]
                     : &RedRenderer::m_aLightingStatePool[2049];
        if (pDefault != RedRenderer::m_pLightingStatePrev)
        {
            RedRenderer::m_pLightingStatePrev = pDefault;
            pRegs = m_VSConstants.GetRegisterArray(19, 2);
            const RedAmbientLight& rAmbient = pDefault->ambientLight;
            SetColor_(pRegs[19], rAmbient.m_topColor);
            SetColor_(pRegs[20], rAmbient.m_bottomColor);
        }
        sCurrentFormatHasNormals = bNormals;
    }

    if (sFlushVertexConstantsOnShaderChange)
    {
        m_VSConstants.Update();
    }

    if (R0StaleOn())
        R0FpDraw((int)(pItem - m_renderItemPool), pItem->pmObjWorld, pItem->pBoneMatrices,
                 pItem->numBoneMatrices, fpSkipW, fpSkipB);

    if (s_r0Next) { const RenderItem* const n = s_r0Next; s_r0Next = 0; R0PldDeep(n); }
    pcRedShader* pShader;
    const unsigned uiR0Twin = g_r0PartAb && pItem->pLightingState >= m_aLightingStatePool && pItem->pLightingState < m_aLightingStatePool + 2051 ? g_r0TwinMark[pItem->pLightingState - m_aLightingStatePool] : 0;
    if (uiR0Twin) m_pd3dDevice->SetRenderState((D3DRENDERSTATETYPE)247, uiR0Twin);
    if (pItem->flags & 0x100)
    {
        pcRedFrontT eFront = m_FrontFace;
        if (eFront == PCREDFRONT_CCW)
        {
            pcSetFrontFace(PCREDFRONT_CW);
        }
        else if (eFront == PCREDFRONT_CW)
        {
            pcSetFrontFace(PCREDFRONT_CCW);
        }
        pShader = pItem->pShaderChain[pItem->uiCurrentShader];
        { S4P_RSCOPE(s4pShr, PF_R_SHR); (pShader->*pShader->RenderFunc)(pItem, uiPass); }
        pcSetFrontFace(eFront);
    }
    else
    {
        pShader = pItem->pShaderChain[pItem->uiCurrentShader];
        { S4P_RSCOPE(s4pShr, PF_R_SHR); (pShader->*pShader->RenderFunc)(pItem, uiPass); }
    }
    if (uiR0Twin) m_pd3dDevice->SetRenderState((D3DRENDERSTATETYPE)247, 0);
}

void RedRenderer::internalRenderZPrepassProg1(RenderItem* pItem, unsigned int uiShaderID)
{
    const unsigned int uiRVF = pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF;
    pcRedShader* pShader = pItem->pShaderChain[pItem->uiCurrentShader];
    const unsigned int uiState = pItem->uiShaderState;

    pItem->pShaderChain[pItem->uiCurrentShader] = m_systemShaders[SYSTEM_SHADER_ZPREPASS];
    pItem->uiShaderState = pItem->pRootShader->GetZPrepassState();
    internalShaderBeginEnd(pItem, uiShaderID, 0);
    pItem->pShaderChain[pItem->uiCurrentShader] = pShader;
    pItem->uiShaderState = uiState;

    const int fpSkipB = (pItem->pBoneMatrices && RedRenderer::m_pmBoneMatricesPrev == pItem->pBoneMatrices) ? 1 : 0;
    const int fpSkipW = (RedRenderer::m_pmObjWorldPrev == pItem->pmObjWorld) ? 1 : 0;

    pcRedVertexShaderConstantRegister* pRegs;
    if (pItem->pBoneMatrices &&
        RedRenderer::m_pmBoneMatricesPrev != pItem->pBoneMatrices)
    {
        RedRenderer::m_pmBoneMatricesPrev = pItem->pBoneMatrices;
        const int iBoneRegs = 3 * pItem->numBoneMatrices;
        pRegs = m_VSConstants.GetRegisterArray(51, iBoneRegs);
        for (unsigned short i = 0; i < pItem->numBoneMatrices; ++i)
        {
            pRegs[51 + 3 * i].SetMatrix4x3(pItem->pBoneMatrices[i]);
        }
        m_VSConstants.Update();
    }

    if (RedRenderer::m_pPrimPrev != pItem->pPrim)
    {
        RedRenderer::m_pPrimPrev = pItem->pPrim;
        pRegs = m_VSConstants.GetRegisterArray(12, 4);
        if (uiRVF & 0x4000)
        {
            pRegs[12].component[0] = 2.0f;
            pRegs[12].component[1] = -1.0f;
        }
        else
        {
            pRegs[12].component[0] = 1.0f;
            pRegs[12].component[1] = 0.0f;
        }
        pRegs[12].component[2] = 1.0f / 2048.0f;
        if (!(uiRVF & 0x8000))
        {
            pRegs[12].component[2] = 1.0f;
        }
        pRegs[12].component[3] = 1.0f;

        if (uiRVF & 0x1000)
        {
            const PblBox& box = pItem->pPrim->m_bbox;
            const PblVector3 vSize = (box._vMax - box._vMin) * (1.0f / 65534.0f);
            pRegs[13].SetFloats(vSize.x, vSize.y, vSize.z, 0.0f);
            const PblVector3 vCenter = (box._vMax + box._vMin) * 0.5f;
            pRegs[14].SetFloats(vCenter.x, vCenter.y, vCenter.z, 1.0f);
        }
        else
        {
            pRegs[13].component[0] = 1.0f;
            pRegs[13].component[1] = 1.0f;
            pRegs[13].component[2] = 1.0f;
            pRegs[13].component[3] = 0.0f;
            pRegs[14].component[0] = 0.0f;
            pRegs[14].component[1] = 0.0f;
            pRegs[14].component[2] = 0.0f;
            pRegs[14].component[3] = 1.0f;
        }
        if (uiRVF & 0x80)
        {
            pRegs[15].SetFloats(0.0f, 1.0f, 0.0f, 1.0f);
        }
        else
        {
            pRegs[15].SetFloats(1.0f, 0.0f, 0.0f, 1.0f);
        }
    }

    if (RedRenderer::m_pmObjWorldPrev != pItem->pmObjWorld)
    {
        RedRenderer::m_pmObjWorldPrev = pItem->pmObjWorld;
        pRegs = m_VSConstants.GetRegisterArray(16, 3);
        const PblMatrix& world = *pItem->pmObjWorld;
        pRegs[16].SetMatrix4x3(world);
    }

    if (R0StaleOn())
        R0FpDraw((int)(pItem - m_renderItemPool), pItem->pmObjWorld, pItem->pBoneMatrices,
                 pItem->numBoneMatrices, fpSkipW, fpSkipB);
    m_VSConstants.Update();
    pItem->pRootShader->RenderZPrepass(pItem);
}

void RedRenderer::internalShaderBeginEnd(RenderItem* pItem, unsigned int uiShaderID,
                                         unsigned int uiPass)
{
    SortIdT sortId;
    sortId.id = 0;
    sortId.t_shaderID = uiShaderID;
    sortId.t_pass = uiPass;
    sortId.transparent = 1;

    SortIdT prevId;
    prevId.id = (unsigned int)RedRenderer::m_PrevSortID;
    bool bNewID = prevId.id != sortId.id;
    bool bNewShader;
    unsigned int uiPrevPass = ((unsigned int)RedRenderer::m_PrevSortID >> 16) & 3;
    if (uiPrevPass == sortId.t_pass && (unsigned char)prevId.t_customID == (unsigned char)sortId.t_customID)
    {
        bNewShader = false;
    }
    else
    {
        bNewShader = true;
        if (RedRenderer::m_pPrevShader)
        {
            (RedRenderer::m_pPrevShader->*RedRenderer::m_pPrevShader->EndFunc)(RedRenderer::m_uiPrevShaderState, uiPrevPass);
            internalStateStackPop();
            RedRenderer::m_pPrevShader->Release();
        }
    }

    if (bNewID)
    {
        pItem->pShaderChain[pItem->uiCurrentShader]->GetShaderDef()->LoadVertexAndPixelShader(
            pItem->uiShaderState, uiPass, sortId.t_tnl);
    }

    if (bNewShader)
    {
        internalStateStackPush();
        pcRedShader* pShader = pItem->pShaderChain[pItem->uiCurrentShader];
        (pShader->*pShader->BeginFunc)(pItem->uiShaderState, uiPass);
        RedRenderer::m_pPrevShader = pItem->pShaderChain[pItem->uiCurrentShader];
        RedRenderer::m_pPrevShader->AddRef();
        RedRenderer::m_uiPrevShaderState = pItem->uiShaderState;
    }
    RedRenderer::m_PrevSortID = (int)sortId.id;
}

void RedRenderer::internalStateStackPush()
{
    m_iStateStackFrame = 1;
}

void RedRenderer::pcLoadVertexShader(const pcRedVertexShader* pShader)
{
    if (RedRenderer::m_curVertexShader == pShader)
    {
        return;
    }
    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetVertexShader(pShader ? pShader->m_pD3DVertexShader : 0);
    }
    else
    {
        m_pd3dDevice->SetVertexShader(pShader ? pShader->m_pD3DVertexShader : 0);
    }
    RedRenderer::m_curVertexShader = pShader;
}

void RedRenderer::pcLoadPixelShader(const pcRedPixelShader* pShader)
{
    if (RedRenderer::m_curPixelShader == pShader)
    {
        return;
    }
    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetPixelShader(pShader ? pShader->m_pD3DPixelShader : 0);
    }
    else
    {
        m_pd3dDevice->SetPixelShader(pShader ? pShader->m_pD3DPixelShader : 0);
    }
    RedRenderer::m_curPixelShader = pShader;
}

void RedRenderer::pcSetSamplerState(unsigned int uiSampler, D3DSAMPLERSTATETYPE eType,
                                    unsigned int uiValue)
{
    if (uiValue == m_curSamplerState[uiSampler][eType])
    {
        return;
    }

    if (m_iStateStackFrame != 0 && !m_bIsSamplerStateUndo[uiSampler][eType])
    {
        m_bIsSamplerStateUndo[uiSampler][eType] = true;
        m_SamplerStateUndo[m_uiNumSamplerStateUndo].sampler = uiSampler;
        m_SamplerStateUndo[m_uiNumSamplerStateUndo].type = eType;
        m_SamplerStateUndo[m_uiNumSamplerStateUndo].value = m_curSamplerState[uiSampler][eType];
        ++m_uiNumSamplerStateUndo;
    }

    m_curSamplerState[uiSampler][eType] = uiValue;
    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetSamplerState(uiSampler, eType, uiValue);
    }
    else
    {
        m_pd3dDevice->SetSamplerState(uiSampler, eType, uiValue);
    }
}

void RedRenderer::pcSetTextureStageState(unsigned int uiStage, D3DTEXTURESTAGESTATETYPE eType,
                                         unsigned long ulValue)
{
    if (ulValue == m_curTextureStageState[uiStage][eType])
    {
        return;
    }

    if (m_iStateStackFrame != 0 && !m_bIsTextureStageStateUndo[uiStage][eType])
    {
        unsigned int uiSlot = m_uiNumTextureStageStateUndo;
        m_bIsTextureStageStateUndo[uiStage][eType] = true;
        m_TextureStageStateUndo[uiSlot].stage = uiStage;
        m_TextureStageStateUndo[uiSlot].type = eType;
        m_TextureStageStateUndo[uiSlot].value = m_curTextureStageState[uiStage][eType];
        ++m_uiNumTextureStageStateUndo;
    }

    m_curTextureStageState[uiStage][eType] = ulValue;
    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetTextureStageState(uiStage, eType, ulValue);
    }
    else
    {
        m_pd3dDevice->SetTextureStageState(uiStage, eType, ulValue);
    }
}

void RedRenderer::pcLoadFormat(const pcRedVertexFormat* pFormat)
{
    if (RedRenderer::m_curFormat == pFormat)
    {
        return;
    }
    m_pd3dDevice->SetVertexDeclaration(pFormat->m_pVertexDeclaration);
    RedRenderer::m_curFormat = pFormat;
}

void RedRenderer::pcSetIndices(const pcRedIndexBuffer* pIndexBuffer)
{
    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetIndices(pIndexBuffer->m_buffer);
    }
    else
    {
        m_pd3dDevice->SetIndices(pIndexBuffer->m_buffer);
    }
}

void RedRenderer::pcSetStreamSource(unsigned int uiStream, const pcRedVertexBuffer* pVertexBuffer)
{
    if (m_curStream[uiStream] == pVertexBuffer->m_buffer)
    {
        return;
    }
    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetStreamSource(uiStream, pVertexBuffer->m_buffer, 0,
                                                           pVertexBuffer->m_vertexSize);
    }
    else
    {
        m_pd3dDevice->SetStreamSource(uiStream, pVertexBuffer->m_buffer, 0,
                                      pVertexBuffer->m_vertexSize);
    }
    m_curStream[uiStream] = pVertexBuffer->m_buffer;
}

void RedRenderer::pcSetTexture(unsigned int uiStage, const RedTexture* pTexture)
{
    if (m_curSetTextures[uiStage] == pTexture)
    {
        return;
    }

    if (stateManagerEnabled_)
    {
        dx::StateManager_DX::GetInstance().SetTexture(uiStage, pTexture ? pTexture->m_pTexture : 0);
    }
    else
    {
        m_pd3dDevice->SetTexture(uiStage, pTexture ? pTexture->m_pTexture : 0);
    }
    m_curSetTextures[uiStage] = const_cast<RedTexture*>(pTexture);

    if (!pTexture)
    {
        m_curSetTextures[uiStage] = 0;
        return;
    }
    if (pTexture->m_uiLastFrameUsed < (unsigned int)RedRenderer::m_frameNumber)
    {
        const_cast<RedTexture*>(pTexture)->m_uiLastFrameUsed = RedRenderer::m_frameNumber;

        static util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >& s_perFrame =
            util::Globals::GetInstance().GetSet("perFrame");

        static int& s_numTexUsed = s_perFrame.GetInt("numTexUsed");
        ++s_numTexUsed;
    }
}

#define COUNT_PERFRAME_VALUE(NAME)                                                              \
    {                                                                                            \
        static util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >&       \
            s_perFrame = util::Globals::GetInstance().GetSet("perFrame");                        \
        static int& s_count = s_perFrame.GetInt(NAME);                                           \
        ++s_count;                                                                               \
    }

void dx::StateManager_DX::FlushState()
{
    FlushStateEx_();

    for (NVStateID* pState = m_DirtyStates.Begin(); pState != m_DirtyStates.End(); ++pState)
    {
        switch (pState->m_Type)
        {
        case 0:
            m_pD3DDev->SetMaterial(&m_CurrentState.m_D3DMaterial);
            m_ChipState.m_D3DMaterial = m_CurrentState.m_D3DMaterial;
            break;
        case 7:
            m_pD3DDev->SetFVF(m_CurrentState.m_FVF);
            m_ChipState.m_FVF = m_CurrentState.m_FVF;
            break;
        case 5:
            if (m_bForce || m_ChipState.m_VertexShader != m_CurrentState.m_VertexShader)
            {
                COUNT_PERFRAME_VALUE("numSetVShader");
                m_pD3DDev->SetVertexShader(m_CurrentState.m_VertexShader);
                m_ChipState.m_VertexShader = m_CurrentState.m_VertexShader;
            }
            break;
        case 6:
            m_pD3DDev->SetVertexDeclaration(m_CurrentState.m_VertexShaderDecl);
            m_ChipState.m_VertexShaderDecl = m_CurrentState.m_VertexShaderDecl;
            break;
        case 8:
            if (m_bForce || m_ChipState.m_PixelShader != m_CurrentState.m_PixelShader)
            {
                COUNT_PERFRAME_VALUE("numSetPShader");
                m_pD3DDev->SetPixelShader(m_CurrentState.m_PixelShader);
                m_ChipState.m_PixelShader = m_CurrentState.m_PixelShader;
            }
            break;
        case 9:
        {
            m_pD3DDev->SetTransform((D3DTRANSFORMSTATETYPE)pState->m_dwValue0,
                                    &m_CurrentState.m_Matrices[pState->m_dwValue0]);
            const D3DMATRIX matrix = m_CurrentState.m_Matrices[pState->m_dwValue0];
            memcpy(&m_ChipState.m_Matrices[pState->m_dwValue0], &matrix, sizeof(D3DMATRIX));
            break;
        }
        case 10:
            if (!m_bForce)
            {
                if (m_ChipState.m_VertexShaderConstants[pState->m_dwValue0] == m_CurrentState.m_VertexShaderConstants[pState->m_dwValue0])
                {
                    break;
                }
            }
            m_pD3DDev->SetVertexShaderConstantF(pState->m_dwValue0, m_CurrentState.m_VertexShaderConstants[pState->m_dwValue0], 1);
            m_ChipState.m_VertexShaderConstants[pState->m_dwValue0] = m_CurrentState.m_VertexShaderConstants[pState->m_dwValue0];
            break;
        case 11:
            if (!m_bForce)
            {
                if (m_ChipState.m_PixelShaderConstants[pState->m_dwValue0] == m_CurrentState.m_PixelShaderConstants[pState->m_dwValue0])
                {
                    break;
                }
            }
            m_pD3DDev->SetPixelShaderConstantF(pState->m_dwValue0, m_CurrentState.m_PixelShaderConstants[pState->m_dwValue0], 1);
            m_ChipState.m_PixelShaderConstants[pState->m_dwValue0] = m_CurrentState.m_PixelShaderConstants[pState->m_dwValue0];
            break;
        case 12:
            if (m_bForce
                || m_ChipState.m_StreamData[pState->m_dwStage].m_pStreamData
                       != m_CurrentState.m_StreamData[pState->m_dwStage].m_pStreamData
                || m_ChipState.m_StreamData[pState->m_dwStage].m_Stride
                       != m_CurrentState.m_StreamData[pState->m_dwStage].m_Stride)
            {
                COUNT_PERFRAME_VALUE("numSetStream");
                m_pD3DDev->SetStreamSource(pState->m_dwStage,
                                           m_CurrentState.m_StreamData[pState->m_dwStage].m_pStreamData,
                                           m_CurrentState.m_StreamData[pState->m_dwStage].m_Offset,
                                           m_CurrentState.m_StreamData[pState->m_dwStage].m_Stride);
                m_ChipState.m_StreamData[pState->m_dwStage] = m_CurrentState.m_StreamData[pState->m_dwStage];
            }
            break;
        case 13:
            if (m_bForce
                || m_ChipState.m_IndexData.m_pIndexData != m_CurrentState.m_IndexData.m_pIndexData
                || m_ChipState.m_IndexData.m_BaseVertexIndex != m_CurrentState.m_IndexData.m_BaseVertexIndex)
            {
                COUNT_PERFRAME_VALUE("numSetIndices");
                m_pD3DDev->SetIndices((IDirect3DIndexBuffer9*)m_CurrentState.m_IndexData.m_pIndexData);
                m_ChipState.m_IndexData = m_CurrentState.m_IndexData;
            }
            break;
        default:
            break;
        }
    }

    if (!g_r0CpuOld)
    {
        m_DirtyStates.SetNumElements(0);
        renderStates_.SetNumElements(0);
        textureStageStates_.SetNumElements(0);
        samplerStates_.SetNumElements(0);
        textureStates_.SetNumElements(0);
        return;
    }
    m_DirtyStates.SetSize(0);
    renderStates_.SetSize(0);
    textureStageStates_.SetSize(0);
    samplerStates_.SetSize(0);
    textureStates_.SetSize(0);
}

void dx::StateManager_DX::FlushStateEx_()
{
    if (m_bForce)
    {
        for (int i = 0; i < renderStates_.GetSize(); ++i)
        {
            const NVStateID& rId = renderStates_[i];
            m_pD3DDev->SetRenderState(rId.m_RenderStateType,
                                      m_CurrentState.m_RenderStates[rId.m_RenderStateType]);
            m_ChipState.m_RenderStates[rId.m_RenderStateType] =
                m_CurrentState.m_RenderStates[rId.m_RenderStateType];
        }
        for (int i = 0; i < textureStageStates_.GetSize(); ++i)
        {
            const NVStateID& rId = textureStageStates_[i];
            m_pD3DDev->SetTextureStageState(rId.m_dwStage, rId.m_TextureStageStateType,
                                            m_CurrentState.m_TextureStates[rId.m_dwStage][rId.m_TextureStageStateType]);
            m_ChipState.m_TextureStates[rId.m_dwStage][rId.m_TextureStageStateType] =
                m_CurrentState.m_TextureStates[rId.m_dwStage][rId.m_TextureStageStateType];
        }
        for (int i = 0; i < samplerStates_.GetSize(); ++i)
        {
            const NVStateID& rId = samplerStates_[i];
            m_pD3DDev->SetSamplerState(rId.m_dwStage, rId.m_SamplerStateType,
                                       m_CurrentState.m_SamplerStates[rId.m_dwStage][rId.m_SamplerStateType]);
            m_ChipState.m_SamplerStates[rId.m_dwStage][rId.m_SamplerStateType] =
                m_CurrentState.m_SamplerStates[rId.m_dwStage][rId.m_SamplerStateType];
        }
        for (int i = 0; i < textureStates_.GetSize(); ++i)
        {
            COUNT_PERFRAME_VALUE("numSetTex");
            const NVStateID& rId = textureStates_[i];
            m_pD3DDev->SetTexture(rId.m_dwStage, m_CurrentState.m_Textures[rId.m_dwStage]);
            m_ChipState.m_Textures[rId.m_dwStage] = m_CurrentState.m_Textures[rId.m_dwStage];
        }
    }
    else
    {
        for (int i = 0; i < renderStates_.GetSize(); ++i)
        {
            const NVStateID& rId = renderStates_[i];
            if (m_ChipState.m_RenderStates[rId.m_RenderStateType] !=
                m_CurrentState.m_RenderStates[rId.m_RenderStateType])
            {
                m_pD3DDev->SetRenderState(rId.m_RenderStateType,
                                          m_CurrentState.m_RenderStates[rId.m_RenderStateType]);
                m_ChipState.m_RenderStates[rId.m_RenderStateType] =
                    m_CurrentState.m_RenderStates[rId.m_RenderStateType];
            }
        }
        for (int i = 0; i < textureStageStates_.GetSize(); ++i)
        {
            const NVStateID& rId = textureStageStates_[i];
            const unsigned long ulValue =
                m_CurrentState.m_TextureStates[rId.m_dwStage][rId.m_TextureStageStateType];
            if (m_ChipState.m_TextureStates[rId.m_dwStage][rId.m_TextureStageStateType] != ulValue)
            {
                m_pD3DDev->SetTextureStageState(rId.m_dwStage, rId.m_TextureStageStateType, ulValue);
                m_ChipState.m_TextureStates[rId.m_dwStage][rId.m_TextureStageStateType] =
                    m_CurrentState.m_TextureStates[rId.m_dwStage][rId.m_TextureStageStateType];
            }
        }
        for (int i = 0; i < samplerStates_.GetSize(); ++i)
        {
            const NVStateID& rId = samplerStates_[i];
            const unsigned long ulValue =
                m_CurrentState.m_SamplerStates[rId.m_dwStage][rId.m_SamplerStateType];
            if (m_ChipState.m_SamplerStates[rId.m_dwStage][rId.m_SamplerStateType] != ulValue)
            {
                m_pD3DDev->SetSamplerState(rId.m_dwStage, rId.m_SamplerStateType, ulValue);
                m_ChipState.m_SamplerStates[rId.m_dwStage][rId.m_SamplerStateType] =
                    m_CurrentState.m_SamplerStates[rId.m_dwStage][rId.m_SamplerStateType];
            }
        }
        for (int i = 0; i < textureStates_.GetSize(); ++i)
        {
            const NVStateID& rId = textureStates_[i];
            if (m_ChipState.m_Textures[rId.m_dwStage] != m_CurrentState.m_Textures[rId.m_dwStage])
            {
                COUNT_PERFRAME_VALUE("numSetTex");
                m_pD3DDev->SetTexture(rId.m_dwStage, m_CurrentState.m_Textures[rId.m_dwStage]);
                m_ChipState.m_Textures[rId.m_dwStage] = m_CurrentState.m_Textures[rId.m_dwStage];
            }
        }
    }
}

PblMatrix RedRenderer::m_mViewUndo;

PblMatrix RedRenderer::m_mProjectionUndo;

bool bSetNullTexture;

void RedRenderer::internalStateStackPop()
{
    m_iStateStackFrame = 0;

    for (unsigned int i = 0; i < m_uiNumRenderStateUndo; ++i)
    {
        pcSetRenderState(m_RenderStateUndo[i].state, m_RenderStateUndo[i].mode);
        m_bIsRenderStateUndo[m_RenderStateUndo[i].state] = false;
    }
    m_uiNumRenderStateUndo = 0;

    if (bSetNullTexture)
    {
        for (unsigned int i = 0; i < 8; ++i)
        {
            if (m_curSetTextures[i])
            {
                pcSetTexture(i, 0);
            }
        }
    }

    for (unsigned int i = 0; i < m_uiNumTextureStageStateUndo; ++i)
    {
        pcSetTextureStageState(m_TextureStageStateUndo[i].stage, m_TextureStageStateUndo[i].type,
                               m_TextureStageStateUndo[i].value);
        m_bIsTextureStageStateUndo[m_TextureStageStateUndo[i].stage][m_TextureStageStateUndo[i].type] = false;
    }
    m_uiNumTextureStageStateUndo = 0;

    for (unsigned int i = 0; i < m_uiNumSamplerStateUndo; ++i)
    {
        pcSetSamplerState(m_SamplerStateUndo[i].sampler, m_SamplerStateUndo[i].type,
                          m_SamplerStateUndo[i].value);
        m_bIsSamplerStateUndo[m_SamplerStateUndo[i].sampler][m_SamplerStateUndo[i].type] = false;
    }
    m_uiNumSamplerStateUndo = 0;

    PblMatrix& rView = *(PblMatrix*)&RedRenderer::m_mView;
    PblMatrix& rProj = RedRenderer::m_mProjection;
    if (!RedRenderer::m_bIsSetTransformViewUndo && !RedRenderer::m_bIsSetTransformProjectionUndo)
    {
        return;
    }

    if (RedRenderer::m_bIsSetTransformViewUndo)
    {
        RedRenderer::m_bIsSetTransformViewUndo = 0;
        rView = RedRenderer::m_mViewUndo;
        if (stateManagerEnabled_)
        {
            dx::StateManager_DX::GetInstance().SetTransform(D3DTS_VIEW, (const D3DMATRIX*)&rView);
        }
        else
        {
            m_pd3dDevice->SetTransform(D3DTS_VIEW, (const D3DMATRIX*)&rView);
        }
    }
    if (RedRenderer::m_bIsSetTransformProjectionUndo)
    {
        RedRenderer::m_bIsSetTransformProjectionUndo = 0;
        rProj = RedRenderer::m_mProjectionUndo;
        if (stateManagerEnabled_)
        {
            dx::StateManager_DX::GetInstance().SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&rProj);
        }
        else
        {
            m_pd3dDevice->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&rProj);
        }
    }

    PblMatrix mViewProj = rView * rProj;
    RedRenderer::m_mViewProjection = mViewProj;
}

template void util::HeapInsert_<util::TKeyPair_<RenderItem*, unsigned int>, util::Vector<util::TKeyPair_<RenderItem*, unsigned int> >,
                                util::GreaterEqOp<util::TKeyPair_<RenderItem*, unsigned int> > >(
    util::Vector<util::TKeyPair_<RenderItem*, unsigned int> >&, int, util::TKeyPair_<RenderItem*, unsigned int> const&);

template void util::HeapPop_<util::TKeyPair_<RenderItem*, unsigned int>, util::Vector<util::TKeyPair_<RenderItem*, unsigned int> >,
                             util::GreaterEqOp<util::TKeyPair_<RenderItem*, unsigned int> > >(
    util::Vector<util::TKeyPair_<RenderItem*, unsigned int> >&, int);

bool sUseSecondOpaqueQueue = true;

extern "C" { int g_r0Pld = 1; }
#define R0PLD(p, off) __builtin_prefetch((const char*)(p) + (off))
static inline void R0PldItem(const RenderItem* p) { R0PLD(p, 0); R0PLD(p, 32); R0PLD(p, 64); }
static inline void R0PldParts(const RenderItem* p)
{
    R0PLD(p->pPrim, 0); R0PLD(p->pPrim, 32); R0PLD(p->pmObjWorld, 0); R0PLD(p->pmObjWorld, 32);
    R0PLD(p->pShaderChain[p->uiCurrentShader < 3 ? p->uiCurrentShader : 0], 0);
    if (p->pShadingState) { R0PLD(p->pShadingState, 0); R0PLD(p->pShadingState, 32); }
    if (p->pLightingState)
    {
        if (!g_r0Pld2) { R0PLD(p->pLightingState, 0); R0PLD(p->pLightingState, 32); }
        else
        {
            R0PLD(&p->pLightingState->ambientLight.m_topColor, 0); R0PLD(p->pLightingState->pDirectionalLights, 0); R0PLD(p->pLightingState->pDirectionalFactor, 0);
        }
    }
    if (p->pBoneMatrices) for (int i = 0; i < 4; ++i) R0PLD(p->pBoneMatrices, 32 * i);
}
static inline const RenderItem* R0PeekNext(RedRenderer::SortHeap& h) { return h._numElements > 0 ? R0HEAPITEM(h._elements[0].elem_) : 0; }
static inline const RenderItem* R0PeekNext(TransparentHeap<RenderItem*, unsigned int>& h) { return h.m_pFirstNode ? h.m_pFirstNode->Item : 0; }
static inline void R0PldNext(RedRenderer::SortHeap& h)
{
    const int n = h._numElements; if (n <= 0) return;
    R0PldParts(R0HEAPITEM(h._elements[0].elem_)); if (n > 1) R0PldItem(R0HEAPITEM(h._elements[1].elem_)); if (n > 2) R0PldItem(R0HEAPITEM(h._elements[2].elem_));
}

static inline bool R0HeapGe(unsigned ta, unsigned ka, unsigned tb, unsigned kb) { return ta != tb ? tb != 0 : ka >= kb; }
static inline void R0HeapPop(TransparentHeap<RenderItem*, unsigned int>& h) { h.Pop(); }
static void R0HeapPop(RedRenderer::SortHeap& h)
{
    if (!g_r0SortTag) { h.Pop(); return; }
    if (!h._numElements) return;
    typedef util::TKeyPair_<RenderItem*, unsigned int> P;
    P* const e = h._elements;
    const int iLast = --h._numElements;
    if (iLast <= 0) return;
    const unsigned tagMask = g_r0ATLast ? 1u : 0u;
    const int rot0 = g_r0DepthSort != 0, rot1 = rot0 || (g_r0ATLast && g_r0ATDepth);
#define R0KEY(t, k) (((t) ? rot1 : rot0) ? (((k) << 19) | ((k) >> 13)) : (k))
    const P elem = e[iLast];
    const unsigned te = (unsigned)(size_t)elem.elem_ & tagMask, ke = R0KEY(te, elem.key_);
    int i = 0;
    e[0] = elem;
    const int iEnd = iLast - 1, iHalf = iEnd >> 1;
    while (i <= iHalf)
    {
        int c = i * 2;
        unsigned tc = (unsigned)(size_t)e[c].elem_ & tagMask, kc = R0KEY(tc, e[c].key_);
        if (c < iEnd)
        {
            const unsigned td = (unsigned)(size_t)e[c + 1].elem_ & tagMask, kd = R0KEY(td, e[c + 1].key_);
            if (!R0HeapGe(tc, kc, td, kd)) { ++c; tc = td; kc = kd; }
        }
        if (R0HeapGe(te, ke, tc, kc)) break;
        e[i] = e[c];
        i = c;
    }
    e[i] = elem;
#undef R0KEY
}
static inline void R0PldNext(TransparentHeap<RenderItem*, unsigned int>& h)
{
    if (!h.m_pFirstNode) return;
    R0PldParts(h.m_pFirstNode->Item);
    if (h.m_pFirstNode->pNext) { R0PldItem(h.m_pFirstNode->pNext->Item); R0PLD(h.m_pFirstNode->pNext->pNext, 0); }
}

template <class HEAP>
void RedRenderer::internalRenderFromHeap(HEAP& heap)
{
    S4P_RSCOPE(s4pItem, PF_R_ITEM);
    SortIdT sortId;
    RenderItem* pItem;
    {
        S4P_RSCOPE(s4pPop, PF_R_POP);
        sortId.id = ~heap.Value();
        pItem = heap.Get();
        R0HeapPop(heap);
    }
    if (g_r0Pld) R0PldNext(heap);
    if (g_r0Pld2)
    {
        s_r0Next = R0PeekNext(heap);
        const RedMaterial* const m = pItem->pRootShader ? pItem->pRootShader->m_material : 0;
        if (m) { R0TexPld(m->diffuseMapHash); R0TexPld(m->detailMapHash); }
    }

    if (pItem->pVisibilityQuery)
    {
        unsigned int uiPixels;
        if (pItem->pVisibilityQuery->GetData(&uiPixels, sizeof(uiPixels), 0) == S_OK && uiPixels == 0)
        {
            pItem->Free();
            return;
        }
    }

    if (pItem->flags & 0x1000)
    {
        pItem->pVisibilityQuery = internalGetD3DVisibilityQuery();
        unsigned int uiFlags = pItem->flags;
        pItem->flags = uiFlags & ~0x20;
        if (!pItem->pVisibilityQuery)
        {
            internalRenderZPrepassProg1(pItem, sortId.o_shaderID);
        }
        else
        {
            pItem->pVisibilityQuery->Issue(D3DISSUE_BEGIN);
            internalRenderZPrepassProg1(pItem, sortId.o_shaderID);
            pItem->pVisibilityQuery->Issue(D3DISSUE_END);
        }
        pItem->flags = uiFlags & ~0x1000;
        return;
    }

    if (sortId.transparent)
    {
        { S4P_RSCOPE(s4pFunc, PF_R_FUNC); internalRenderFunc(pItem, sortId.t_shaderID, sortId.t_pass); }
        if (sortId.t_pass + 1 < pItem->pShaderChain[pItem->uiCurrentShader]
                                    ->GetShaderDef()->m_states[pItem->uiShaderState].uiNumPasses)
        {
            ++sortId.t_pass;
            const pcRedShaderDef::StateT& rState = pItem->pShaderChain[pItem->uiCurrentShader]
                                                       ->GetShaderDef()->m_states[pItem->uiShaderState];
            sortId.t_tnl = internalGetTransformAndLightingID(
                pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF, pItem->uiEnvState,
                rState.pass[sortId.t_pass].uiPassCaps);
            heap.Push(pItem, ~sortId.id);
            return;
        }
        if (pItem->uiCurrentShader + 1 < pItem->uiShaderChainSize)
        {
            ++pItem->uiCurrentShader;
            pcRedShader* pShader = pItem->pShaderChain[pItem->uiCurrentShader];
            pItem->uiShaderState = (pShader->*pShader->GetStateFunc)(pItem);
            sortId.t_pass = 0;
            sortId.t_customID = pItem->pShaderChain[pItem->uiCurrentShader]->GetID(pItem->uiShaderState);
            sortId.t_tnl = internalGetTransformAndLightingID(
                pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF, pItem->uiEnvState,
                pItem->pShaderChain[pItem->uiCurrentShader]->GetPassCaps(pItem->uiShaderState,
                                                                         sortId.t_pass));
            heap.Push(pItem, ~sortId.id);
            return;
        }
    }
    else
    {
        { S4P_RSCOPE(s4pFunc, PF_R_FUNC); internalRenderFunc(pItem, sortId.o_shaderID, sortId.o_pass); }
        SortHeap& rQueue = m_opaqueQueues._elements[heap.globalPass_ + (sUseSecondOpaqueQueue ? 1 : 0)];
        if (sortId.o_pass + 1 < pItem->pShaderChain[pItem->uiCurrentShader]
                                    ->GetShaderDef()->m_states[pItem->uiShaderState].uiNumPasses)
        {
            ++sortId.o_pass;
            const pcRedShaderDef::StateT& rState = pItem->pShaderChain[pItem->uiCurrentShader]
                                                       ->GetShaderDef()->m_states[pItem->uiShaderState];
            sortId.o_tnl = internalGetTransformAndLightingID(
                pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF, pItem->uiEnvState,
                rState.pass[sortId.o_pass].uiPassCaps);
            rQueue.Push(pItem, ~sortId.id);
            return;
        }
        if (pItem->uiCurrentShader + 1 < pItem->uiShaderChainSize)
        {
            ++pItem->uiCurrentShader;
            pcRedShader* pShader = pItem->pShaderChain[pItem->uiCurrentShader];
            pItem->uiShaderState = (pShader->*pShader->GetStateFunc)(pItem);
            sortId.o_pass = 0;
            sortId.o_customID = GetShaderID_(pItem->pShaderChain[pItem->uiCurrentShader], pItem,
                                             pItem->uiShaderState);
            sortId.o_tnl = internalGetTransformAndLightingID(
                pItem->pPrim->m_vertexFormat->m_uiVertexBufferRVF, pItem->uiEnvState,
                pItem->pShaderChain[pItem->uiCurrentShader]->GetPassCaps(pItem->uiShaderState,
                                                                         sortId.o_pass));
            rQueue.Push(pItem, ~sortId.id);
            return;
        }
    }
    pItem->Free();
}

template void RedRenderer::internalRenderFromHeap<TransparentHeap<RenderItem*, unsigned int> >(
    TransparentHeap<RenderItem*, unsigned int>&);

template void RedRenderer::internalRenderFromHeap<RedRenderer::SortHeap>(RedRenderer::SortHeap&);

RedLightingState& RedLightingState::operator=(const RedLightingState& rOther)
{
    ambientLight = rOther.ambientLight;
    pDirectionalLights[0] = rOther.pDirectionalLights[0];
    pDirectionalLights[1] = rOther.pDirectionalLights[1];
    pOmniLights[0] = rOther.pOmniLights[0];
    pOmniLights[1] = rOther.pOmniLights[1];
    pOmniLights[2] = rOther.pOmniLights[2];
    pOmniLights[3] = rOther.pOmniLights[3];
    pSpotLights[0] = rOther.pSpotLights[0];
    pDirectionalFactor[0] = rOther.pDirectionalFactor[0];
    pDirectionalFactor[1] = rOther.pDirectionalFactor[1];
    pProjectedLight = rOther.pProjectedLight;
    pEnvMap = rOther.pEnvMap;
    envMapFactor = rOther.envMapFactor;
    numDirectionalLights = rOther.numDirectionalLights;
    numOmniLights = rOther.numOmniLights;
    numSpotLights = rOther.numSpotLights;
    bStaticLighting = rOther.bStaticLighting;
    numSpecularLights = rOther.numSpecularLights;
    return *this;
}

inline void RedRenderer::SortHeap::Push(RenderItem* pItem, unsigned int uiKey)
{
    pItem->unknown44 = (unsigned int)R0ItemOpaqueAT(pItem);
    util::TKeyPair_<RenderItem*, unsigned int> pair((RenderItem*)((size_t)pItem | (g_r0SortTag ? pItem->unknown44 : 0)), uiKey);
    s_r0QUsed |= 1ull << (globalPass_ & 63);
    int iIndex = GetSize();
    Add(pair);
    util::HeapInsert_<util::TKeyPair_<RenderItem*, unsigned int>, util::Vector<util::TKeyPair_<RenderItem*, unsigned int> >,
                      util::GreaterEqOp<util::TKeyPair_<RenderItem*, unsigned int> > >(*this, iIndex, pair);
}

void RedRenderer::SetDefaultLightingState(const RedLightingState& state)
{
    RedRenderer::m_aLightingStatePool[2050] = state;
}

void RedRenderer::SetLightingState(const RedLightingState& state)
{
    if (&state >= m_aLightingStatePool && &state < m_aLightingStatePool + 2051)
    {
        RedRenderer::m_pLightingState = (RedLightingState*)&state;
        return;
    }
    RedLightingState* pState = AllocLightingStateInCache();
    *pState = state;
    RedRenderer::m_pLightingState = pState;
}

void RedRenderer::pcEnableScreenSpaceShadow(bool bEnable)
{
    if (RedRenderer::m_renderCaps.pipeline == PIPELINE_FIXED)
    {
        bEnable = false;
    }
    RedRenderer::m_bScreenSpaceShadows = bEnable;
}

const D3DPRESENT_PARAMETERS& RedRenderer::pcGetPresentParameters()
{
    return m_d3dpp;
}

pcRedShader* RedRenderer::pcGetSystemShader(SystemShaderT eShader)
{
    return m_systemShaders[eShader];
}

bool RedRenderer::pcGetUserNearClipPlaneEnable()
{
    return RedRenderer::m_userNearClipPlaneEnable;
}

bool RedRenderer::pcIsNearScene()
{
    return m_bIsNearScene;
}

void RedRenderer::pcSetFogForBlendMode(FOGFORBLEND_MODE eMode)
{
    if (!RedRenderer::m_bFogEnable)
    {
        return;
    }

    switch (eMode)
    {
    case FOGFORBLEND_ADD:
        pcSetRenderState(D3DRS_FOGCOLOR, 0xFF000000);
        break;
    case FOGFORBLEND_MODULATE:
        pcSetRenderState(D3DRS_FOGCOLOR, (RedColor::WHITE * m_lightingScaleColor).GetARGB());
        break;
    case FOGFORBLEND_MODULATE2X:
    {
        RedColor grey;
        grey.b = 0x80;
        grey.g = 0x80;
        grey.r = 0x80;
        grey.a = 0xFF;
        pcSetRenderState(D3DRS_FOGCOLOR, (grey * m_lightingScaleColor).GetARGB());
        break;
    }
    default:
        if (g_r0LitSame)
        {

            static unsigned s_in[2], s_out; static bool s_have = false; unsigned in[2];
            memcpy(&in[0], &RedRenderer::m_colorFog, 4); memcpy(&in[1], &m_lightingScaleColor, 4);
            if (!s_have || in[0] != s_in[0] || in[1] != s_in[1])
            {
                s_out = (RedRenderer::m_colorFog * m_lightingScaleColor).GetARGB(); s_in[0] = in[0]; s_in[1] = in[1]; s_have = true;
            }
            pcSetRenderState(D3DRS_FOGCOLOR, s_out);
            break;
        }
        pcSetRenderState(D3DRS_FOGCOLOR, (RedRenderer::m_colorFog * m_lightingScaleColor).GetARGB());
        break;
    }
}

void RedRenderer::pcSetImmediateMode(int iValue)
{
    RedRenderer::m_iImmediateMode = iValue;
}

void RedRenderer::pcSetRenderTarget(RedTexture* pTarget, IDirect3DSurface9* pDepth)
{

    static const RedViewport s_fullViewport = { 0.0f, 0.0f, 1.0f, 1.0f };

    for (int i = 0; i < 4; ++i)
    {
        if (m_curSetTextures[i] && m_curSetTextures[i] == m_curRenderTarget)
        {
        }
    }

    if (pDepth)
    {
        m_curDepthTarget = pDepth;
        D3DSURFACE_DESC desc;
        pDepth->GetDesc(&desc);
        if (desc.Format == D3DFMT_D16 || desc.Format == D3DFMT_D16_LOCKABLE)
        {
            m_fMaxZDepth = 65535.0f;
        }
        else
        {
            m_fMaxZDepth = 16777215.0f;
        }
    }
    else
    {
        m_curDepthTarget = 0;
        m_fMaxZDepth = 16777215.0f;
    }

    IDirect3DSurface9* pSurface;
    if (pTarget)
    {
        ((IDirect3DTexture9*)pTarget->m_pTexture)->GetSurfaceLevel(0, &pSurface);
        m_curRenderTarget = pTarget;
    }
    else
    {
        m_pBackBufferSurface->AddRef();
        pSurface = m_pBackBufferSurface;
        m_curRenderTarget = 0;
    }
    m_pd3dDevice->SetRenderTarget(0, pSurface);
    m_pd3dDevice->SetDepthStencilSurface(pDepth);
    pSurface->Release();
    pcSetViewport(s_fullViewport);
}

void RedRenderer::pcSetUserNearClipPlaneEnable(bool bEnable)
{
    if (RedRenderer::m_userNearClipPlaneEnable == bEnable)
    {
        return;
    }
    RedRenderer::m_userNearClipPlaneEnable = bEnable;
    internalUpdateSceneConstants();
}

int R0ItemOpaqueAT(const RenderItem* pItem)
{
    if (!pItem || !pItem->pRootShader || !pItem->pRootShader->m_material) return 0;
    const RedMaterial* m = pItem->pRootShader->m_material;
    if ((m->materialFlags & 0x44) || pItem->tweakColor.a < 0xff) return 0;
    return ((m->materialFlags & 2) || m->diffuseColor.a < 1.0f || (pItem->flags & 0x20000000)) ? 1 : 0;
}

static_assert(offsetof(RenderItem, unknown44) == 0x44, "r0_atlast.py comparator reads the AT cache at 0x44");
