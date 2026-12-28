void R0SetPrevFrameTexCpp(void* t);
extern "C" int R0SkyFadeOn(void); extern "C" void R0SkyFadeBlend(float);
extern "C" int R0SunCopyOnScreen(void);
extern "C" int R0ListOn(int);
extern "C" int R0IfaceOn(void);
extern "C" void R0SetIfacePass(int);
extern "C" int R0FarLateFrame(void);
extern "C" void R0SetFarLateDefer(int);
extern "C" void R0FarLateObserve(int);
extern "C" float R0FarLateK(void);
extern "C" { int g_r0ZoomOld = 0; float g_r0TestZoom = 0.0f; }
extern "C" int R0FarHalfOn(void);
extern "C" void R0SetSkyPass(int);
extern "C" unsigned R0TranspPushes(void);
extern "C" unsigned R0FarStartPushes(void);
extern "C" void R0FarTerrainLate(void);
extern "C" int R0SkyLateOn(void);
extern "C" void R0WaterPreAccumulate(void);
extern "C" void R0SetNoPoolRewind(int);
extern "C" int R0ConsoleSkyOn(void);
extern "C" { int R0NoWaterRefl(); }
extern "C" { extern int g_r0World; int R0SkyOn(); int R0FxOn(); void R0SetSkyPass(int); unsigned R0DrawCount(); int R0SkyStarsOn(); void R0SetWalkMs(double); void R0Phase(int); int R0TerrainOn(); int R0FarClearOn(); int R0FarObjOn(); }
extern "C" double Stage2NowMs(void);
#include "Battlefront2/Source/SkyDome.h"
extern "C" void R0SkyColor(int r, int g, int b);
#include <d3dx9math.h>
#include "RedEngineFL/Util/RedCommandConsole.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcStencilShadowShader.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "pcRedParticle.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include <string.h>
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Util/RedLodManager.h"
#include "RedEngineFL/Util/RedRegion.h"
#include "RedEngineFL/Util/RedSceneManager.h"
#include "RedEngineFL/Application/pc/pcRenderStateHelpers.h"
#include "pcShadowQuadRenderable.h"
#include <float.h>
#include "RedEngineFL/Interface/RedBitmapElement.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "pcFLRender.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Graphics/PC/pcRedStencilShadow.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcClearShader.h"
#include "Battlefront2/Source/GameMovie.h"
#include "Battlefront2/Source/GameLoop.h"
#include "Battlefront2/Source/PauseMenu.h"
bool R0MenuBgActive();
bool R0MenuBgHeld();
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include <math.h>

bool enableReflection = true;

bool bReflectionsEnable = true;

bool gEnable = true;

namespace FLRenderer
{
extern bool m_bFarSceneEnable[1];
}

bool FLRenderer::m_bFarSceneEnable[1] = { true };

int FAR_SCENE_IMMEDIATE_MODE = 32;

int REFLECTION_SCENE_IMMEDIATE_MODE = 32;

bool bReflectionsDraw;

bool NearScenePushInf;

static RedCommandConsole g_Enable("Interface.Enable", MultiVar(&gEnable));

static RedCommandConsole cvReflectionsEnable("Reflections.Enable", MultiVar(&bReflectionsEnable));

static RedCommandConsole cvReflectionsDraw("Reflections.Draw", MultiVar(&bReflectionsDraw));

static RedCommandConsole cvarNearScenePushInf("nearScene.PushInfinite", MultiVar(&NearScenePushInf));

static RedCommandConsole s_cvRenderFarScene("render.FarScene", MultiVar(&FLRenderer::m_bFarSceneEnable[0]));

static RedCommandConsole _enableReflection("render.Reflections", MultiVar(&enableReflection));

namespace FLRenderer
{
void AddInterfaceElement(RedScreenGroupElement* pElement, float fX, float fY,
                         bool bUseSafeZone);
}

void FLRenderer::AddInterfaceElement(RedScreenGroupElement* pElement, float fX,
                                     float fY, bool bUseSafeZone)
{
    pElement->m_fScreenRelativeX = fX;
    pElement->m_fScreenRelativeY = fY;
    pElement->SetUseSafezone(bUseSafeZone);

    RedInterfaceScreen::s_screenFull.AddElement(pElement);
}

extern bool g_bNoRender;

PblList<ReflectionRegion> ReflectionRegion::s_List;

PblList<ReflectionRegion> ReflectionRegion::s_VisibleList;

FLRenderer::RenderableList FLRenderer::_RenderableLists[10];

FLRenderer::TransitionT sViewTransitions[2] = {
    { { 0, 0, 0, 0 }, { 0 }, 0.0f, { 0, 0, 0, 0 }, 0.0f, 0.0f, 1.0f, 1.0f },
    { { 0, 0, 0, 0 }, { 0 }, 0.0f, { 0, 0, 0, 0 }, 0.0f, 0.0f, 1.0f, 1.0f },
};

bool FLRenderer::m_bEnableFadeAdjustWithZoom;

bool FLRenderer::m_bSceneEnable[1];
namespace FLRenderer
{

bool m_bInterfaceEnable[1];
}
namespace FLRenderer
{
extern float m_fWorldFogStart;
}
namespace FLRenderer
{
extern float m_fWorldFogEnd;
}
namespace FLRenderer
{
extern RedColor m_colorReflectionFog;
}

void FLRenderer::RenderableList::RenderReflections(unsigned int uiFlags) const
{
    for (Itor it(this); it; ++it)
    {
        if (it->IsReflected())
        {
            it->Render(uiFlags | 0x200000);
        }
    }
}

void FLRenderer::SetFadeAdjustWithZoom(bool bEnable)
{
    m_bEnableFadeAdjustWithZoom = bEnable;
}

void FLRenderer::SetInterfaceEnable(unsigned int uiView, bool bEnable)

{
    FLRenderer::m_bInterfaceEnable[uiView] = bEnable;
}

void FLRenderer::SetReflectionFogColor(const RedColor& color)
{
    FLRenderer::m_colorReflectionFog = color;
}

void FLRenderer::SetWorldFogRange(float fStart, float fEnd)
{
    FLRenderer::m_fWorldFogStart = fStart;
    FLRenderer::m_fWorldFogEnd = fEnd;
}

RedTexture* FLRenderer::pcGetReflectionTexture(char)
{
    return m_reflectionRenderTarget;
}

void ReflectionRegion::_UpdateReflectionMatrix()
{
    m_reflectionMat = gMatrixIdentity;
    const float inverse = 1.0f / ((m_reflectionPlane.GetA() * m_reflectionPlane.GetA() +
                                   m_reflectionPlane.GetB() * m_reflectionPlane.GetB()) +
                                  m_reflectionPlane.GetC() * m_reflectionPlane.GetC());
    m_reflectionMat.m[0][0] = ((m_reflectionPlane.GetB() * m_reflectionPlane.GetB() -
                                m_reflectionPlane.GetA() * m_reflectionPlane.GetA()) +
                               m_reflectionPlane.GetC() * m_reflectionPlane.GetC()) * inverse;
    m_reflectionMat.m[0][1] = (inverse * -2.0f * m_reflectionPlane.GetA()) * m_reflectionPlane.GetB();
    m_reflectionMat.m[0][2] = (inverse * -2.0f * m_reflectionPlane.GetA()) * m_reflectionPlane.GetC();
    m_reflectionMat.m[1][0] = (inverse * -2.0f * m_reflectionPlane.GetA()) * m_reflectionPlane.GetB();
    m_reflectionMat.m[1][1] = ((m_reflectionPlane.GetA() * m_reflectionPlane.GetA() -
                                m_reflectionPlane.GetB() * m_reflectionPlane.GetB()) +
                               m_reflectionPlane.GetC() * m_reflectionPlane.GetC()) * inverse;
    m_reflectionMat.m[1][2] = (inverse * -2.0f * m_reflectionPlane.GetB()) * m_reflectionPlane.GetC();
    m_reflectionMat.m[2][0] = (inverse * -2.0f * m_reflectionPlane.GetA()) * m_reflectionPlane.GetC();
    m_reflectionMat.m[2][1] = (inverse * -2.0f * m_reflectionPlane.GetB()) * m_reflectionPlane.GetC();
    m_reflectionMat.m[2][2] = ((m_reflectionPlane.GetA() * m_reflectionPlane.GetA() +
                                m_reflectionPlane.GetB() * m_reflectionPlane.GetB()) -
                               m_reflectionPlane.GetC() * m_reflectionPlane.GetC()) * inverse;
    m_reflectionMat.m[3][0] = (inverse * -2.0f * m_reflectionPlane.GetA()) * m_reflectionPlane.GetD();
    m_reflectionMat.m[3][1] = (inverse * -2.0f * m_reflectionPlane.GetB()) * m_reflectionPlane.GetD();
    m_reflectionMat.m[3][2] = (inverse * -2.0f * m_reflectionPlane.GetC()) * m_reflectionPlane.GetD();
}

RedViewport FLRenderer::m_Viewport[1];

RedCamera* FLRenderer::m_pViewCamera[1];

unsigned int FLRenderer::mView;

unsigned int FLRenderer::mViewCount;

float fl_fog_start;

float fl_fog_end;
namespace FLRenderer
{

float m_fWorldFogStart;
}
namespace FLRenderer
{

float m_fWorldFogEnd;
}

float FLRenderer::m_fViewNearPlane;

float FLRenderer::m_fViewNearSceneFadeStart[2];

float FLRenderer::m_fViewNearSceneFadeEnd[2];

float FLRenderer::m_fViewFarPlane[2];
namespace FLRenderer
{

float m_fNearSceneRangeFactor;
}

bool sFarSceneRangeEnabled[1];

RedInterfaceScreen* FLRenderer::m_pViewInterfaceScreen[1];

ReflectionRegionFactory* FLRenderer::m_pReflectionRegionFactory;

RedTexture* FLRenderer::m_reflectionRenderTarget;
namespace FLRenderer
{

IDirect3DSurface9* m_reflectionDepthBuffer;
}
namespace FLRenderer
{

IDirect3DSurface9* m_FarSceneDepthBuffer;
}

unsigned int FLRenderer::m_numCurFrameReflections;

RedTexture* FLRenderer::m_previousFrameTex;

_D3DFORMAT FLRenderer::m_formatReflectionTarget_Medium;

_D3DFORMAT FLRenderer::m_formatReflectionDepth_Medium;

RedBitmapElement FLRenderer::mCursorImage;

RedColor FLRenderer::m_colorFog;
namespace FLRenderer
{

RedColor m_colorReflectionFog;
}

RedScreenGroupElement FLRenderer::mCursorGroup;

FLRenderer::ReflectionT FLRenderer::m_curFrameReflections[255];

FLRenderer::ReflectionT::ReflectionT()
{
}

template void PblOrderedList<Renderable, int>::Add(PblOrderedList<Renderable, int>::Node*, Renderable*, int);

void FLRenderer::RenderableList::Add(Renderable* pRenderable, int iOrder)
{
    PblOrderedList<Renderable, int>::Add(&pRenderable->_RenderableNode, pRenderable, iOrder);
}

unsigned int FLRenderer::AddView(const RedViewport& rViewport, RedCamera* pCamera)
{
    unsigned int uiView;
    for (uiView = 0; uiView < mViewCount; uiView++)
    {
        if (!m_pViewCamera[uiView])
        {
            break;
        }
    }
    if (uiView >= 1)
    {
        return (unsigned int)-1;
    }
    if (mViewCount <= uiView)
    {
        mViewCount = uiView + 1;
    }

    m_Viewport[uiView] = rViewport;
    m_pViewCamera[uiView] = pCamera;
    m_pViewCamera[uiView]->SetNearFarPlane(GetNearPlane(), GetNearSceneFadeEnd());
    FLRenderer::m_bInterfaceEnable[uiView] = true;
    m_bSceneEnable[uiView] = true;

    m_pViewInterfaceScreen[uiView]->SetDimensions(
        (unsigned int)((float)RedInterfaceScreen::GetScreenWidth() * rViewport.fWidth),
        (unsigned int)((float)RedInterfaceScreen::GetScreenHeight() * rViewport.fHeight));

    float fMargin = 0.5f - RedInterfaceScreen::s_screenFull.m_fSafeZoneWidth * 0.5f;
    float fLeft = (fMargin >= rViewport.fOffsetX) ? fMargin : rViewport.fOffsetX + 0.01f;
    float fTop = (fMargin >= rViewport.fOffsetY) ? fMargin : rViewport.fOffsetY + 0.01f;
    float fRight = rViewport.fOffsetX + rViewport.fWidth;
    float fLimit = 1.0f - fMargin;
    fRight = (fRight >= fLimit) ? fLimit : fRight - 0.01f;
    float fBottom = rViewport.fOffsetY + rViewport.fHeight;
    fBottom = (fBottom >= fLimit) ? fLimit : fBottom - 0.01f;

    m_pViewInterfaceScreen[uiView]->SetSafeZone((fRight - fLeft) / rViewport.fWidth,
                                                (fBottom - fTop) / rViewport.fHeight,
                                                (fLeft - rViewport.fOffsetX) / rViewport.fWidth,
                                                (fTop - rViewport.fOffsetY) / rViewport.fHeight);
    return uiView;
}

float FLRenderer::GetNearPlane()
{
    return m_fViewNearPlane;
}

static inline void ClampToUnit(float& f)
{
    if (0.0f > f)
    {
        f = 0.0f;
    }
    else if (f > 1.0f)
    {
        f = 1.0f;
    }
}

float FLRenderer::GetNearSceneFadeEnd()
{
    float fFactor = RedRenderer::pcGetRenderOptions().mNearSceneFadeFactor;
    ClampToUnit(fFactor);
    return (m_fViewNearSceneFadeEnd[1] - m_fViewNearSceneFadeEnd[0]) * fFactor +
           m_fViewNearSceneFadeEnd[0];
}

unsigned int FLRenderer::GetViewportCount()
{
    return mViewCount;
}

void FLRenderer::Init(bool bUberMode)
{
    RedSceneManager::Init();

    RedLodManager::Init(4);
    RedLodManager::SetClassMaxCost(2, 100, 18000, 0, 1000, 40000);
    RedLodManager::SetFadeSpeed(2, 10.0f);
    RedLodManager::SetClassLodHint(2, 100, 0, 0);
    RedLodManager::SetClassMaxCost(1, 600, 100000, 22000, 22000, 40000);
    RedLodManager::SetFadeSpeed(1, 5.0f);
    RedLodManager::SetClassLodHint(1, 12000, 2000, 1000);
    if (bUberMode)
    {
        RedLodManager::SetClassMaxCost(3, 1500, 10000, 10000, 10000, 40000);
    }
    else
    {
        RedLodManager::SetClassMaxCost(3, 300, 1000, 1000, 1000, 40000);
    }
    RedLodManager::SetFadeSpeed(3, 10.0f);
    RedLodManager::SetClassMaxCost(0, 200, 50000, 3000, 3000, 40000);
    RedLodManager::SetFadeSpeed(0, 5.0f);
    RedLodManager::SetClassLodHint(0, 5000, 200, 100);

    RedRenderer::pcSetClearColor(RedColor::BLACK);
    RedLight::InitSys();

    m_fViewNearSceneFadeStart[0] = 72.0f;
    m_fViewNearSceneFadeEnd[0] = 120.0f;
    m_fViewNearSceneFadeStart[1] = 300.0f;
    m_fViewNearSceneFadeEnd[1] = 500.0f;
    m_fViewNearPlane = 0.69901854f;
    m_fViewFarPlane[0] = 1500.0f;
    m_fViewFarPlane[1] = 3000.0f;
    m_colorFog = RedColor::BLACK;
    FLRenderer::m_colorReflectionFog = RedColor::BLACK;
    fl_fog_start = 0.0f;
    fl_fog_end = 0.0f;
    FLRenderer::m_fWorldFogStart = 0.0f;
    FLRenderer::m_fWorldFogEnd = 0.0f;
    FLRenderer::m_fNearSceneRangeFactor = 1.0f;
    m_bEnableFadeAdjustWithZoom = true;
    m_Viewport[0].fOffsetY = 0.0f;
    m_Viewport[0].fOffsetX = 0.0f;
    m_Viewport[0].fWidth = 1.0f;
    m_Viewport[0].fHeight = 1.0f;
    m_pViewCamera[0] = 0;
    m_bSceneEnable[0] = true;
    FLRenderer::m_bInterfaceEnable[0] = true;
    sFarSceneRangeEnabled[0] = true;

    m_pViewInterfaceScreen[0] = new RedInterfaceScreen;
    m_reflectionRenderTarget = 0;
    FLRenderer::m_reflectionDepthBuffer = 0;
    FLRenderer::m_FarSceneDepthBuffer = 0;

    if (!g_bNoRender)
    {
        m_previousFrameTex = new RedTexture(512, 256, D3DFMT_A8R8G8B8, 1,
                                            D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, 0);

        if (RedRenderer::pcCheckDepthStencilMatch(D3DFMT_R5G6B5, D3DFMT_D24S8))
        {
            m_formatReflectionTarget_Medium = D3DFMT_R5G6B5;
            m_formatReflectionDepth_Medium = D3DFMT_D24S8;
        }
        else if (RedRenderer::pcCheckDepthStencilMatch(D3DFMT_R5G6B5, D3DFMT_D16))
        {
            m_formatReflectionTarget_Medium = D3DFMT_R5G6B5;
            m_formatReflectionDepth_Medium = D3DFMT_D16;
        }
        else
        {
            m_formatReflectionTarget_Medium = D3DFMT_A8R8G8B8;
            m_formatReflectionDepth_Medium = D3DFMT_D16;
        }
    }
    else
    {
        m_previousFrameTex = 0;
    }

    memset(FLRenderer::m_potentialReflections, 0, sizeof(FLRenderer::m_potentialReflections));
    memset(m_curFrameReflections, 0, sizeof(m_curFrameReflections));
    FLRenderer::m_numPotentialReflections = 0;
    m_numCurFrameReflections = 0;

    pcShadowQuadRenderable::Create();

    mView = 0;
    mViewCount = 0;

    ReflectionRegion::Init();
    m_pReflectionRegionFactory = new ReflectionRegionFactory;

    RedRenderer::pcRegisterResetFunction(pcReset);
}

inline void pcShadowQuadRenderable::Create()
{
    s_pInstance = new pcShadowQuadRenderable;
    s_pInstance->Init();
}

inline void ReflectionRegion::Init()
{
    s_VisibleList.Clear();
    s_List.Clear();
}

inline void pcShadowQuadRenderable::Destroy()
{
    s_pInstance->Cleanup();
    delete s_pInstance;
    s_pInstance = 0;
}

inline void ReflectionRegion::Cleanup()
{
    s_VisibleList.Clear();
    s_List.Clear();
}

void FLRenderer::Cleanup()
{
    if (!g_bNoRender)
    {
        pcShadowQuadRenderable::Destroy();
    }

    RedSceneManager::Cleanup();
    RedLodManager::Cleanup();
    RedLight::DeinitSys();

    for (unsigned int i = 0; i < 10; i++)
    {
        _RenderableLists[i].Clear();
    }

    for (unsigned int i = 0; i < mViewCount; i++)
    {
        delete m_pViewInterfaceScreen[i];
        m_pViewInterfaceScreen[i] = 0;
        m_pViewCamera[i] = 0;
    }

    RedRenderer::pcUnregisterResetFunction(pcReset);

    delete m_reflectionRenderTarget;
    m_reflectionRenderTarget = 0;
    if (FLRenderer::m_reflectionDepthBuffer)
    {
        FLRenderer::m_reflectionDepthBuffer->Release();
        FLRenderer::m_reflectionDepthBuffer = 0;
    }
    if (FLRenderer::m_FarSceneDepthBuffer)
    {
        FLRenderer::m_FarSceneDepthBuffer->Release();
        FLRenderer::m_FarSceneDepthBuffer = 0;
    }
    R0SetPrevFrameTexCpp(0);
    delete m_previousFrameTex;
    m_previousFrameTex = 0;

    RemoveInterfaceElement(&mCursorGroup);
    mCursorGroup.RemoveElement(&mCursorImage);
    mCursorImage.Cleanup();

    ReflectionRegion::Cleanup();
    delete m_pReflectionRegionFactory;
    m_pReflectionRegionFactory = 0;
}

void FLRenderer::RenderableList::Remove(Renderable* pRenderable)
{
    PblOrderedList<Renderable, int>::Remove(&pRenderable->_RenderableNode);
}

void FLRenderer::SetFarSceneRange(float fStart, float fEnd)
{
    m_fViewFarPlane[0] = fStart;
    m_fViewFarPlane[1] = fEnd;
    for (unsigned int i = 0; i < mViewCount; ++i)
    {
        if (m_pViewCamera[i])
        {
            sFarSceneRangeEnabled[i] = fStart > 0.0f;
        }
    }
}

void FLRenderer::SetFogColor(const RedColor& color)
{
    m_colorFog = color;
    R0SkyColor((int)color.r, (int)color.g, (int)color.b);
}

void FLRenderer::SetFogRange(float fStart, float fEnd)
{
    fl_fog_start = fStart;
    fl_fog_end = fEnd;
}

void FLRenderer::SetNearSceneRange(float fNearPlane, float fFadeStartLow, float fFadeStartHigh,
                                   float fFadeEndLow, float fFadeEndHigh)
{
    if (NearScenePushInf)
    {
        fFadeEndHigh = 100000.0f;
        fFadeEndLow = 100000.0f;
    }
    m_fViewNearPlane = fNearPlane;
    m_fViewNearSceneFadeStart[0] = fFadeStartLow > 0.0f ? fFadeStartLow : 0.0f;
    m_fViewNearSceneFadeStart[1] = fFadeStartHigh > 0.0f ? fFadeStartHigh : 0.0f;
    m_fViewNearSceneFadeEnd[0] = fFadeEndLow > 0.0f ? fFadeEndLow : 0.0f;
    m_fViewNearSceneFadeEnd[1] = fFadeEndHigh > 0.0f ? fFadeEndHigh : 0.0f;
    for (unsigned int i = 0; i < mViewCount; ++i)
    {
        if (m_pViewCamera[i])
        {
            m_pViewCamera[i]->SetNearFarPlane(GetNearPlane(), GetNearSceneFadeEnd());
        }
    }
    RedRenderer::pcSetNearSceneStart(GetNearSceneFadeStart());
    RedRenderer::pcSetNearSceneEnd(GetNearSceneFadeEnd());
}

void FLRenderer::SetSceneEnable(unsigned int uiView, bool bEnable)
{
    m_bSceneEnable[uiView] = bEnable;
}

void FLRenderer::SetTransitionBlurColor(int iView, RedColor const& rColor)
{
    sViewTransitions[iView].blurColor = rColor;
}

void FLRenderer::SetTransitionBlurZoom(int iView, float fZoom)
{
    sViewTransitions[iView].blurZoom = fZoom;
}

void FLRenderer::SetTransitionOverlayColor(int iView, RedColor const& rColor)
{
    sViewTransitions[iView].overlayColor = rColor;
}

void FLRenderer::SetTransitionOverlayRect(int iView, float fX0, float fY0, float fX1, float fY1)
{
    sViewTransitions[iView].overlayX0 = fX0;
    sViewTransitions[iView].overlayY0 = fY0;
    sViewTransitions[iView].overlayX1 = fX1;
    sViewTransitions[iView].overlayY1 = fY1;
}

void ReflectionRegion::UpdateAllVisibility(const RedCamera* pCamera)
{
    s_VisibleList.Clear();
    if (!pCamera)
    {
        return;
    }
    for (PblList<ReflectionRegion>::Itor it = s_List.Begin(); it != s_List.End(); ++it)
    {
        if (it->_IsVisible(pCamera))
        {
            s_VisibleList.AddLast(&it->m_VisibleNode, it);
        }
    }
}

bool ReflectionRegion::_IsVisible(const RedCamera* pCamera) const
{
    const float fMargin = 25.0f;
    switch (mType)
    {
    case type_sphere:
        return pCamera->ClassifySphere(mMatrix.GetTranslation(),
                                       mSize.w + fMargin, -1.0f) != RedCamera::VISIBILITY_NONE;
    case type_box:
        return pCamera->ClassifyBox(mMatrix,
                     PblVector3(mSize.x + fMargin, mSize.y + fMargin, mSize.z + fMargin))
               != RedCamera::VISIBILITY_NONE;
    case type_box_aligned:
        return pCamera->ClassifyAABox(mMatrix.GetTranslation(),
                     PblVector3(mSize.x + fMargin, mSize.y + fMargin, mSize.z + fMargin))
               != RedCamera::VISIBILITY_NONE;
    case type_plane:
        return pCamera->ClassifyPlane(mMatrix.GetZAxis(), mSize.w + fMargin)
               != RedCamera::VISIBILITY_NONE;
    case type_cylinder:
        return pCamera->ClassifyBox(mMatrix,
                     PblVector3(mSize.x + fMargin, mSize.y + fMargin, mSize.z + fMargin))
               != RedCamera::VISIBILITY_NONE;
    case type_cylinder_yaligned:
        return pCamera->ClassifyAABox(mMatrix.GetTranslation(),
                     PblVector3(mSize.x + fMargin, mSize.y + fMargin, mSize.z + fMargin))
               != RedCamera::VISIBILITY_NONE;
    case type_cylinder_xaligned:
        return pCamera->ClassifyAABox(mMatrix.GetTranslation(),
                     PblVector3(mSize.y + fMargin, mSize.x + fMargin, mSize.x + fMargin))
               != RedCamera::VISIBILITY_NONE;
    case type_cylinder_zaligned:
        return pCamera->ClassifyAABox(mMatrix.GetTranslation(),
                     PblVector3(mSize.x + fMargin, mSize.x + fMargin, mSize.y + fMargin))
               != RedCamera::VISIBILITY_NONE;
    default:
        return false;
    }
}

void FLRenderer::pcReset(ResetFlagsT flags)
{
    if (flags & RESETFLAGS_FREE_RESOURCES)
    {
        if (FLRenderer::m_reflectionDepthBuffer)
        {
            FLRenderer::m_reflectionDepthBuffer->Release();
            FLRenderer::m_reflectionDepthBuffer = 0;
        }
        if (FLRenderer::m_FarSceneDepthBuffer)
        {
            FLRenderer::m_FarSceneDepthBuffer->Release();
            FLRenderer::m_FarSceneDepthBuffer = 0;
        }
    }
}

ReflectionRegion::ReflectionRegion(RedRegionDesc& desc) : RedRegion(desc)
{
    switch (mType)
    {
    case type_box:
    case type_cylinder:
    case type_box_aligned:
    case type_cylinder_xaligned:
    case type_cylinder_yaligned:
    case type_cylinder_zaligned:
    {
        const PblVector3 vPoint = mMatrix[3] - mMatrix[1] * mSize.y;
        m_reflectionPlane = PblPlane(mMatrix[1], vPoint);
        break;
    }
    default:
        break;
    }

    _UpdateReflectionMatrix();
    s_List.AddLast(&m_Node, this);
}

void FLRenderer::AddInterfaceElement(unsigned int uiView, RedScreenGroupElement* pElement,
                                     float fX, float fY, bool bUseSafeZone)
{
    pElement->m_fScreenRelativeX = fX;
    pElement->m_fScreenRelativeY = fY;
    pElement->SetUseSafezone(bUseSafeZone);

    m_pViewInterfaceScreen[uiView]->AddElement(pElement);
}

void FLRenderer::AddReflectionObject(char reflectionID, const PblBox& box, bool bVisible)
{
    PblBox& rScreenBox = m_curFrameReflections[reflectionID - 1].bbox;
    float fNear, fFar, fWidth, fHeight;
    RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
    const PblMatrix& mView = RedRenderer::GetCamera()->GetMatrixInverse();

    PblVector3 aPoints[32];
    PblVector3* pPoints = aPoints;
    if (!bVisible)
    {
        return;
    }

    aPoints[0] = mView.ApplyTransform(box._vMin);
    const PblVector3 vCornerMaxX(box._vMax.x, box._vMin.y, box._vMin.z);
    aPoints[1] = mView.ApplyTransform(vCornerMaxX);
    const PblVector3 vCornerMaxXZ(box._vMax.x, box._vMin.y, box._vMax.z);
    aPoints[2] = mView.ApplyTransform(vCornerMaxXZ);
    const PblVector3 vCornerMaxZ(box._vMin.x, box._vMin.y, box._vMax.z);
    aPoints[3] = mView.ApplyTransform(vCornerMaxZ);
    aPoints[0].z = -aPoints[0].z;
    aPoints[1].z = -aPoints[1].z;
    aPoints[2].z = -aPoints[2].z;
    aPoints[3].z = -aPoints[3].z;

    int nPoints = 4;
    PblVector3* pClipped;
    int nClipped;

    pClipped = pPoints + nPoints;
    nClipped = 0;
    if (ClipLoopToZPlanes(pClipped, nClipped, pPoints, nPoints, fNear, fFar))
    {
        nPoints = nClipped;
        if (!nPoints)
        {
            return;
        }
        pPoints = pClipped;
    }

    const float fInvNear = 1.0f / fNear;

    pClipped = pPoints + nPoints;
    nClipped = 0;
    if (ClipLoopToFrustumPlanes(pClipped, nClipped, pPoints, nPoints, COMPONENT_X,
                                -(fInvNear * fWidth * 0.5f), fInvNear * fWidth * 0.5f))
    {
        nPoints = nClipped;
        if (!nPoints)
        {
            return;
        }
        pPoints = pClipped;
    }

    pClipped = pPoints + nPoints;
    nClipped = 0;
    if (ClipLoopToFrustumPlanes(pClipped, nClipped, pPoints, nPoints, COMPONENT_Y,
                                -(fInvNear * fHeight * 0.5f), fInvNear * fHeight * 0.5f))
    {
        nPoints = nClipped;
        if (!nPoints)
        {
            return;
        }
        pPoints = pClipped;
    }

    const float fScaleX = (fNear * 2.0f) / fWidth;
    const float fScaleY = (fNear * 2.0f) / fHeight;
    for (int i = 0; i < nPoints; i++)
    {
        const float fInvZ = 1.0f / pPoints[i].z;
        pPoints[i].y = fInvZ * fScaleY * pPoints[i].y;
        pPoints[i].x = fInvZ * fScaleX * pPoints[i].x;
        rScreenBox.AddPoint(pPoints[i]);
    }
}

void FLRenderer::CaptureFrame(unsigned int uiView)
{
    return;
    if (!(RedRenderer::pcGetDeviceCaps().DevCaps2 & D3DDEVCAPS2_CAN_STRETCHRECT_FROM_TEXTURES))
    {
        return;
    }
    if (!RedRenderer::pcGetRenderOptions().motionBlur)
    {
        return;
    }

    float fMinX, fMinY, fMaxX, fMaxY;
    RedRenderer::pcGetViewportExtents(fMinX, fMinY, fMaxX, fMaxY);

    RECT rcSource;
    rcSource.left = (LONG)fMinX;
    rcSource.top = (LONG)fMinY;
    rcSource.right = (LONG)fMaxX;
    rcSource.bottom = (LONG)fMaxY;

    RECT rcDest;
    rcDest.left = (LONG)((float)m_previousFrameTex->m_uiWidth * m_Viewport[uiView].fOffsetX);
    rcDest.top = (LONG)((float)m_previousFrameTex->m_uiHeight * m_Viewport[uiView].fOffsetY);
    rcDest.right = (LONG)((m_Viewport[uiView].fWidth + m_Viewport[uiView].fOffsetX) *
                          (float)m_previousFrameTex->m_uiWidth);
    rcDest.bottom = (LONG)((m_Viewport[uiView].fHeight + m_Viewport[uiView].fOffsetY) *
                           (float)m_previousFrameTex->m_uiHeight);

    IDirect3DSurface9* pBackBuffer;
    RedRenderer::pcGetDevice()->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer);
    IDirect3DSurface9* pTarget;
    ((IDirect3DTexture9*)m_previousFrameTex->m_pTexture)->GetSurfaceLevel(0, &pTarget);
    RedRenderer::pcGetDevice()->StretchRect(pBackBuffer, &rcSource, pTarget, &rcDest,
                                            D3DTEXF_NONE);
    pBackBuffer->Release();
    pTarget->Release();
}

template void PblList<ReflectionRegion>::Clear();

bool ClipLoopToFrustumPlanes(PblVector3* pOut, int& nOut, const PblVector3* pIn,
                             const int nIn, const COMPONENT eComponent,
                             const float fMin, const float fMax)
{
    unsigned int auiClipped[32];
    unsigned int uiAnyClipped = 0;
    for (int i = 0; i < nIn; i++)
    {
        const float fC = pIn[i][eComponent];
        if (pIn[i].z * fMin > fC)
        {
            auiClipped[i] = 1;
            uiAnyClipped |= 1;
        }
        else if (fC > pIn[i].z * fMax)
        {
            auiClipped[i] = 2;
            uiAnyClipped |= 2;
        }
        else
        {
            auiClipped[i] = 0;
        }
    }
    if (!uiAnyClipped)
    {
        return false;
    }

    const int iOther = 1 - eComponent;
    nOut = 0;
    for (int i = 0; i < nIn; i++)
    {
        const int iNext = (i + 1) % nIn;
        if (!auiClipped[i])
        {
            pOut[nOut++] = pIn[i];
        }

        const unsigned int uiClippedDelta = auiClipped[i] ^ auiClipped[iNext];
        if (!uiClippedDelta)
        {
            continue;
        }

        const float fDC = pIn[i][eComponent] - pIn[iNext][eComponent];
        const float fDZ = pIn[i].z - pIn[iNext].z;
        float fT;
        if (fDC >= 0.0f)
        {
            if (uiClippedDelta & 2)
            {
                fT = (pIn[i][eComponent] - pIn[i].z * fMax) / (fDC - fDZ * fMax);
                pOut[nOut].z = pIn[iNext].z * fT + (1.0f - fT) * pIn[i].z;
                pOut[nOut][eComponent] = pOut[nOut].z * fMax;
                pOut[nOut][iOther] = pIn[iNext][iOther] * fT + (1.0f - fT) * pIn[i][iOther];
                nOut++;
            }
            if (uiClippedDelta & 1)
            {
                fT = (pIn[i][eComponent] - pIn[i].z * fMin) / (fDC - fDZ * fMin);
                pOut[nOut].z = (1.0f - fT) * pIn[i].z + pIn[iNext].z * fT;
                pOut[nOut][eComponent] = pOut[nOut].z * fMin;
                pOut[nOut][iOther] = pIn[iNext][iOther] * fT + (1.0f - fT) * pIn[i][iOther];
                nOut++;
            }
        }
        else
        {
            if (uiClippedDelta & 1)
            {
                fT = (pIn[i][eComponent] - pIn[i].z * fMin) / (fDC - fDZ * fMin);
                pOut[nOut].z = pIn[iNext].z * fT + (1.0f - fT) * pIn[i].z;
                pOut[nOut][eComponent] = pOut[nOut].z * fMin;
                pOut[nOut][iOther] = pIn[iNext][iOther] * fT + (1.0f - fT) * pIn[i][iOther];
                nOut++;
            }
            if (uiClippedDelta & 2)
            {
                fT = (pIn[i][eComponent] - pIn[i].z * fMax) / (fDC - fDZ * fMax);
                pOut[nOut].z = pIn[iNext].z * fT + (1.0f - fT) * pIn[i].z;
                pOut[nOut][eComponent] = pOut[nOut].z * fMax;
                pOut[nOut][iOther] = pIn[iNext][iOther] * fT + (1.0f - fT) * pIn[i][iOther];
                nOut++;
            }
        }
    }
    return true;
}

bool ClipLoopToZPlanes(PblVector3* pOut, int& nOut, const PblVector3* pIn,
                       const int nIn, const float fNear, const float fFar)
{
    int aiCode[32];
    int iAll = 0;
    for (int i = 0; i < nIn; i++)
    {
        if (fNear > pIn[i].z)
        {
            aiCode[i] = 1;
            iAll |= 1;
        }
        else if (pIn[i].z > fFar)
        {
            aiCode[i] = 2;
            iAll |= 2;
        }
        else
        {
            aiCode[i] = 0;
        }
    }
    if (!iAll)
    {
        return false;
    }

    nOut = 0;
    for (int i = 0; i < nIn; i++)
    {
        const int iNext = (i + 1) % nIn;
        if (!aiCode[i])
        {
            pOut[nOut++] = pIn[i];
        }

        const int iCross = aiCode[i] ^ aiCode[iNext];
        if (!iCross)
        {
            continue;
        }

        const float fInvDZ = 1.0f / (pIn[i].z - pIn[iNext].z);
        float fT;
        if (0.0f > fInvDZ)
        {
            if (iCross & 1)
            {
                fT = (pIn[i].z - fNear) * fInvDZ;
                pOut[nOut].z = fNear;
                pOut[nOut].x = pIn[i].x * (1.0f - fT) + pIn[iNext].x * fT;
                pOut[nOut].y = pIn[i].y * (1.0f - fT) + pIn[iNext].y * fT;
                nOut++;
            }
            if (iCross & 2)
            {
                fT = (pIn[i].z - fFar) * fInvDZ;
                pOut[nOut].z = fFar;
                pOut[nOut].x = pIn[i].x * (1.0f - fT) + pIn[iNext].x * fT;
                pOut[nOut].y = pIn[i].y * (1.0f - fT) + pIn[iNext].y * fT;
                nOut++;
            }
        }
        else
        {
            if (iCross & 2)
            {
                fT = (pIn[i].z - fFar) * fInvDZ;
                pOut[nOut].z = fFar;
                pOut[nOut].x = pIn[i].x * (1.0f - fT) + pIn[iNext].x * fT;
                pOut[nOut].y = pIn[i].y * (1.0f - fT) + pIn[iNext].y * fT;
                nOut++;
            }
            if (iCross & 1)
            {
                fT = (pIn[i].z - fNear) * fInvDZ;
                pOut[nOut].z = fNear;
                pOut[nOut].x = pIn[i].x * (1.0f - fT) + pIn[iNext].x * fT;
                pOut[nOut].y = pIn[i].y * (1.0f - fT) + pIn[iNext].y * fT;
                nOut++;
            }
        }
    }
    return true;
}

void* ReflectionRegionFactory::CreateRegion(RedRegionDesc& desc, const char* pcName) const
{
    return new ReflectionRegion(desc);
}

#ifdef VITA
extern "C" int g_r0ConUi;
#endif
void FLRenderer::EnableCursor(bool bEnable)
{
#ifdef VITA
    if (g_r0ConUi)
    {
        bEnable = false;
    }
#endif
    mCursorGroup.Enable(bEnable);
}

unsigned int FLRenderer::GetCurrentViewport()
{
    return mView;
}

bool FLRenderer::GetFadeAdjustWithZoom()
{
    return m_bEnableFadeAdjustWithZoom;
}

float FLRenderer::GetFarSceneRange()
{
    float fFactor = RedRenderer::pcGetRenderOptions().mFarSceneRangeFactor;
    ClampToUnit(fFactor);
    return (m_fViewFarPlane[1] - m_fViewFarPlane[0]) * fFactor + m_fViewFarPlane[0];
}

RedInterfaceScreen* FLRenderer::GetInterfaceView(int iView)
{
    return m_pViewInterfaceScreen[iView];
}

float FLRenderer::GetNearSceneFadeStart()
{
    float fFactor = RedRenderer::pcGetRenderOptions().mNearSceneFadeFactor;
    ClampToUnit(fFactor);
    return (m_fViewNearSceneFadeStart[1] - m_fViewNearSceneFadeStart[0]) * fFactor +
           m_fViewNearSceneFadeStart[0];
}

unsigned int FLRenderer::GetViewHeight(unsigned int uiView)
{
    return m_pViewInterfaceScreen[uiView]->m_uiHeightInPixels;
}

unsigned int FLRenderer::GetViewWidth(unsigned int uiView)
{
    return m_pViewInterfaceScreen[uiView]->m_uiWidthInPixels;
}

void FLRenderer::InitCursor(unsigned int uiTextureHash, bool bInit)
{
    if (bInit)
    {
        mCursorImage.Init();
    }

    mCursorImage.SetBlendMode(RedInterfaceElement::BLEND_ALPHA);
    mCursorImage.m_color.a = 0xff;
    mCursorImage.SetTexture(uiTextureHash);
    mCursorImage.SetTexCoords(0.0f, 0.0f, 1.0f, 1.0f, false);

    const RedTexture* pTexture = RedTexture::Find(uiTextureHash);
    if (pTexture)
    {
        mCursorImage.SetRect(0.0f, 0.0f, (float)pTexture->m_uiWidth, (float)pTexture->m_uiHeight);
    }
    else
    {
        mCursorImage.SetRect(0.0f, 0.0f, 32.0f, 32.0f);
    }
    mCursorImage.Enable(true);

    mCursorGroup.AddElement(&mCursorImage);
    mCursorGroup.BringToFront();
    AddInterfaceElement(&mCursorGroup, 0.0f, 0.0f, false);
}

void FLRenderer::SetCursorPos(float fX, float fY)
{
    mCursorImage.SetPosition(fX, fY);
    RedColor white;
    white.b = white.g = white.r = white.a = 0xff;
    mCursorImage.SetColor(white);
    mCursorGroup.SetColor(white);
}

bool FLRenderer::IsReflected(const PblVector3& vPoint, float fRadius, PblMatrix& mReflection,
                             bool bAllRegions)
{
    return ReflectionRegion::IsReflected(vPoint, fRadius, mReflection, bAllRegions);
}

bool ReflectionRegion::IsReflected(const PblVector3& vPoint, float fRadius,
                                   PblMatrix& mReflection, bool bAllRegions)
{
    if (!bReflectionsEnable)
    {
        return false;
    }

    if (bAllRegions)
    {
        for (PblList<ReflectionRegion>::Node* pNode = s_List._head._pNext;
             pNode->_pObject != s_List._head._pObject; pNode = pNode->_pNext)
        {
            if (pNode->_pObject->IsPointInside(vPoint))
            {
                mReflection = pNode->_pObject->m_reflectionMat;
                return true;
            }
        }
    }
    else
    {
        for (PblList<ReflectionRegion>::Node* pNode = s_VisibleList._head._pNext;
             pNode->_pObject != s_VisibleList._head._pObject; pNode = pNode->_pNext)
        {
            if (pNode->_pObject->IsPointInside(vPoint))
            {
                mReflection = pNode->_pObject->m_reflectionMat;
                return true;
            }
        }
    }
    return false;
}

void InitMouseCursor()
{
    FLRenderer::InitCursor(PblHash("mousecursor"), true);
}

char FLRenderer::RegisterReflection(Renderable* pRenderable, const PblPlane& plane,
                                    unsigned int uiRenderFlags)
{
    if (m_numCurFrameReflections >= 255)
    {
        return -1;
    }

    const unsigned int uiIndex = m_numCurFrameReflections;
    m_curFrameReflections[uiIndex].renderable = pRenderable;
    m_curFrameReflections[uiIndex].reflectionPlane = plane;
    m_curFrameReflections[uiIndex].reflectionID = (char)(uiIndex + 1);
    m_curFrameReflections[uiIndex].bbox._vMin.x = FLT_MAX;
    m_curFrameReflections[uiIndex].bbox._vMin.y = FLT_MAX;
    m_curFrameReflections[uiIndex].bbox._vMin.z = FLT_MAX;
    m_curFrameReflections[uiIndex].bbox._vMax.x = -FLT_MAX;
    m_curFrameReflections[uiIndex].bbox._vMax.y = -FLT_MAX;
    m_curFrameReflections[uiIndex].bbox._vMax.z = -FLT_MAX;
    m_curFrameReflections[uiIndex].renderFlags = uiRenderFlags;
    m_numCurFrameReflections = uiIndex + 1;
    return m_curFrameReflections[m_numCurFrameReflections - 1].reflectionID;
}

void FLRenderer::RemoveInterfaceElement(unsigned int uiView, RedScreenGroupElement* pElement)
{
    m_pViewInterfaceScreen[uiView]->RemoveElement(pElement);
}

void FLRenderer::RemoveInterfaceElement(RedScreenGroupElement* pElement)
{
    RedInterfaceScreen::s_screenFull.RemoveElement(pElement);
}

void FLRenderer::RemoveView(unsigned int uiView)
{
    m_pViewCamera[uiView] = 0;
    while (mViewCount && !m_pViewCamera[mViewCount - 1])
    {
        mViewCount--;
    }
}

int ZPREPASS_SCENE_IMMEDIATE_MODE;

int NEAR_SCENE_IMMEDIATE_MODE;

static const RedViewport sFullScreenViewport = { 0.0f, 0.0f, 1.0f, 1.0f };

bool g_InGameMoviePlayerUpdateEnable;

void FLRenderer::Render()
{
    RedRenderer::BeginFrame();
    if (g_r0World)
    {

        const double s8_walk0 = Stage2NowMs();
        R0Phase(0);
        bool bR0SkyFade = false;
        bool bR0Scene = false;
        mView = 0;
        if (R0SkyFadeOn() && mViewCount == 1 && m_pViewCamera[0] && m_bSceneEnable[0] && _RenderableLists[0]._iCount
            && !sFarSceneRangeEnabled[0] && GetNearSceneFadeEnd() > GetNearSceneFadeStart() && GetNearSceneFadeStart() > 1.0f
            && R0SkyOn() && (!(SkyDome::sInstance && SkyDome::sInstance->m_pStars) || R0SkyStarsOn()))
        {
            RedRenderer::pcSetViewport(m_Viewport[0]);
            RedRenderer::SetCamera(m_pViewCamera[0]);
            if (!R0SunCopyOnScreen())
            {
                bR0SkyFade = true;
                const float fSNS = RedRenderer::pcGetNearSceneStart(), fSNE = RedRenderer::pcGetNearSceneEnd();
                const bool bSFog = RedRenderer::GetFogEnable(), bSDistort = RedParticleRenderer::s_blurEnable;
                RedParticleRenderer::s_blurEnable = false;
                RedRenderer::pcSetNearSceneStart(0.0f);
                RedRenderer::pcSetNearSceneEnd(0.0f);
                RedRenderer::SetFogEnable(false);
                R0SetSkyPass(2);
                RedRenderer::BeginScene();
                _RenderableLists[0].Render();
                RedRenderer::Flush();
                RedRenderer::EndScene();
                R0SetSkyPass(3);
                RedRenderer::SetFogEnable(bSFog);
                RedParticleRenderer::s_blurEnable = bSDistort;
                RedRenderer::pcSetNearSceneStart(fSNS);
                RedRenderer::pcSetNearSceneEnd(fSNE);
            }
        }
        RedRenderer::pcClear(D3DCLEAR_TARGET, RedColor(RedRenderer::pcGetClearColor(), 0), 1.0f, 0);
        RedRenderer::SetFogColor(m_colorFog);
        RedRenderer::SetFogRange(fl_fog_start, fl_fog_end);
        RedRenderer::SetWorldFogRange(FLRenderer::m_fWorldFogStart, FLRenderer::m_fWorldFogEnd);
        RedRenderer::SetFogEnable(FLRenderer::m_fWorldFogStart > FLRenderer::m_fWorldFogEnd || fl_fog_end > fl_fog_start);
        static int s_dbgn = 0;
        if (s_dbgn < 3) Stage2Log("R0STEP pre-view views=%d fog=%d,%d,%d", (int)mViewCount, (int)m_colorFog.r, (int)m_colorFog.g, (int)m_colorFog.b);
        for (mView = 0; mView < mViewCount; mView++)
        {
            RedCamera* pCamera = m_pViewCamera[mView];
            if (!pCamera || !m_bSceneEnable[mView]) continue;
            bR0Scene = true;

            if (g_r0TestZoom > 1.0f) pCamera->SetZoom(g_r0TestZoom);
            float fR0Zoom = 1.0f;
            if (!g_r0ZoomOld && GetFadeAdjustWithZoom()) fR0Zoom = pCamera->GetZoom();
            PblMatrix mR0Saved;
            if (fR0Zoom != 1.0f)
            {
                mR0Saved = pCamera->GetMatrix();
                PblMatrix mR0Pushed = mR0Saved;
                mR0Pushed.SetTranslation(mR0Saved.GetTranslation() + mR0Saved.GetZAxis() * (GetNearPlane() * (fR0Zoom - 1.0f)));
                pCamera->SetMatrix(mR0Pushed);
                pCamera->SetNearFarPlane(GetNearPlane() * fR0Zoom, GetNearSceneFadeEnd() * fR0Zoom);
                RedRenderer::pcSetNearSceneStart(GetNearSceneFadeStart() * fR0Zoom);
                RedRenderer::pcSetNearSceneEnd(GetNearSceneFadeEnd() * fR0Zoom);
                { static unsigned s_z = 0; if ((s_z++ % 300) == 0) Stage2Log("R0ZOOMFADE zoom=%.2f fade %.0f..%.0f -> %.0f..%.0f far=%.0f", fR0Zoom, GetNearSceneFadeStart(), GetNearSceneFadeEnd(), GetNearSceneFadeStart() * fR0Zoom, GetNearSceneFadeEnd() * fR0Zoom, GetFarSceneRange()); }
            }
            if (s_dbgn < 3) Stage2Log("R0STEP view %d camera ok", (int)mView);
            RedRenderer::pcSetViewport(m_Viewport[mView]);
            RedRenderer::SetCamera(pCamera);
            if (s_dbgn < 3) Stage2Log("R0STEP camera set near=%.1f far=%.1f fog=%.1f..%.1f",
                                      (double)GetNearSceneFadeStart(), (double)GetNearSceneFadeEnd(),
                                      (double)fl_fog_start, (double)fl_fog_end);
            RedSceneManager::GetInstance().Update(*pCamera);
            R0Phase(1);
            if (s_dbgn < 3) Stage2Log("R0STEP scene update ok");
            RedLight::UpdateAllVisibility(0, mView);
            if (s_dbgn < 3) Stage2Log("R0STEP lights0 ok");

            if ((R0FxOn() & 2) && !R0NoWaterRefl())
            {
                RenderReflections();
                RedRenderer::SetCamera(pCamera);
            }
            if ((R0FxOn() & 2) && mViewCount == 1) { RedRenderer::SetCamera(pCamera); R0WaterPreAccumulate(); }
            RedRenderer::pcClear(D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, RedColor::BLACK, 1.0f, 0);
            RedRenderer::BeginScene();
            RedRenderer::pcSetNearScene(true);
            RedLight::UpdateAllVisibility(pCamera, mView);
            R0Phase(2);

            bool bR0SkyRan = false, bR0FarLateNow = false, bR0FarHalfNow = false, bR0SkyLateNow = false;
            if (!bR0SkyFade && R0SkyOn() && (!(SkyDome::sInstance && SkyDome::sInstance->m_pStars) || R0SkyStarsOn()))
            {
                static int s_skybc = 0;
                if (s_skybc < 3) { Stage2Log("R0STEP sky list=%d", (int)_RenderableLists[0]._iCount); ++s_skybc; }
                const float fSkyNearSceneStart = RedRenderer::pcGetNearSceneStart();
                const float fSkyNearSceneEnd = RedRenderer::pcGetNearSceneEnd();
                RedRenderer::pcSetNearSceneStart(0.0f);
                RedRenderer::pcSetNearSceneEnd(0.0f);

                float fR0FogStart, fR0FogEnd, fR0WFogStart, fR0WFogEnd;
                RedRenderer::GetFogRange(fR0FogStart, fR0FogEnd);
                RedRenderer::GetWorldFogRange(fR0WFogStart, fR0WFogEnd);
                const bool bR0FogEnable = RedRenderer::GetFogEnable();
                const RedColor r0FogColor = RedRenderer::GetFogColor();
                const bool bR0Distort = RedParticleRenderer::s_blurEnable;
                RedParticleRenderer::s_blurEnable = false;
                RedRenderer::SetFogColor(m_colorFog);
                RedRenderer::SetFogRange(fl_fog_start, fl_fog_end);
                RedRenderer::SetWorldFogRange(FLRenderer::m_fWorldFogStart, FLRenderer::m_fWorldFogEnd);
                if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED)
                    RedRenderer::SetFogEnable(fl_fog_end > fl_fog_start);
                else
                    RedRenderer::SetFogEnable(FLRenderer::m_fWorldFogStart > FLRenderer::m_fWorldFogEnd || fl_fog_end > fl_fog_start);
                R0SetSkyPass(1);
                const unsigned uiSkyDraw0 = R0DrawCount();

                float fCamNear = 0.3f, fCamFar = 1000.0f, fCamW = 0.0f, fCamH = 0.0f;
                pCamera->GetFrustum(fCamNear, fCamFar, fCamW, fCamH);
                if (sFarSceneRangeEnabled[mView] || !R0ConsoleSkyOn()) pCamera->SetNearFarPlane(2.0f, GetFarSceneRange());
                RedRenderer::SetCamera(pCamera);
                if (s_skybc <= 3 && SkyDome::sInstance && SkyDome::sInstance->mNumDomeModels <= 3)
                {
                    for (int sd = 0; sd < SkyDome::sInstance->mNumDomeModels; ++sd)
                    {
                        SkyDome::DomeModel& dm = SkyDome::sInstance->mDomeModels[sd];
                        Stage2Log("R0STEP dome %d model=%p type=%d offset=%.2f mv=%.3f",
                                  sd, (void*)dm.mModel, (int)dm.mType, (double)dm.mOffset, (double)dm.mMovementScale);
                    }
                    const PblVector3 sv = pCamera->GetMatrix().GetTranslation();
                    Stage2Log("R0STEP domeheight=%.2f cam=%.1f,%.1f,%.1f",
                              (double)SkyDome::sInstance->mDomeHeight, (double)sv.x, (double)sv.y, (double)sv.z);
                }
                const int bR0FarLate = R0FarLateFrame() && !R0SunCopyOnScreen();
                bR0SkyRan = true; bR0FarLateNow = bR0FarLate != 0;

                bR0FarHalfNow = bR0FarLate && R0FarHalfOn() && mViewCount == 1 && m_bFarSceneEnable[0] && sFarSceneRangeEnabled[mView];
                if (bR0FarHalfNow) R0SetSkyPass(4);
                R0SetFarLateDefer(bR0FarLate && !bR0FarHalfNow);
                bR0SkyLateNow = bR0FarLate && !bR0FarHalfNow && R0SkyLateOn();
                if (!bR0SkyLateNow) _RenderableLists[0].Render();
                R0SetFarLateDefer(0);
                R0SetSkyPass(0);
                if (bR0FarHalfNow)
                {
                    RedRenderer::pcSetImmediateMode(FAR_SCENE_IMMEDIATE_MODE);
                    RedRenderer::Flush();
                    if (R0FarObjOn()) RedSceneManager::Render(0x60000, 0);
                    RedRenderer::pcFlush(RENDERPHASE_OPAQUE | RENDERPHASE_PRESHADOW_TRANSPARENT | RENDERPHASE_SHADOW | RENDERPHASE_POSTSHADOW
                                         | RENDERPHASE_TRANSPARENT | RENDERPHASE_POSTTRANSPARENT);
                    RedRenderer::pcSetImmediateMode(0);
                    R0SetSkyPass(5);
                }

                if (R0FarObjOn() && !bR0FarLate)
                {
                    const unsigned uiFarDraw0 = R0DrawCount();
                    RedRenderer::pcSetImmediateMode(FAR_SCENE_IMMEDIATE_MODE);
                    RedRenderer::Flush();
                    if (m_bFarSceneEnable[0] && sFarSceneRangeEnabled[mView])
                        RedSceneManager::Render(0x60000, 0);
                    RedRenderer::Flush();
                    _RenderableLists[1].Render();
                    RedRenderer::pcSetImmediateMode(0);
                    R0FarLateObserve(1);
                    static int s_farbc = 0;
                    if (s_farbc < 3) { Stage2Log("R0STEP farobj draws=%u en=%d range=%d", R0DrawCount() - uiFarDraw0, (int)m_bFarSceneEnable[0], (int)sFarSceneRangeEnabled[mView]); ++s_farbc; }
                }
                RedRenderer::SetFogEnable(bR0FogEnable);
                RedParticleRenderer::s_blurEnable = bR0Distort;
                RedRenderer::SetFogColor(r0FogColor);
                RedRenderer::SetFogRange(fR0FogStart, fR0FogEnd);
                RedRenderer::SetWorldFogRange(fR0WFogStart, fR0WFogEnd);
                pCamera->SetNearFarPlane(fCamNear, fCamFar);
                RedRenderer::SetCamera(pCamera);
                RedRenderer::pcSetNearSceneStart(fSkyNearSceneStart);
                RedRenderer::pcSetNearSceneEnd(fSkyNearSceneEnd);
                if (s_skybc <= 3) Stage2Log("R0STEP sky done draws=%u", R0DrawCount() - uiSkyDraw0);
            }

            R0Phase(3);
            if (R0ListOn(2)) _RenderableLists[2].Render();
            if (R0FarClearOn()) RedRenderer::pcClear(D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, RedColor::BLACK, 1.0f, 0);
            if (bR0FarLateNow) { RedRenderer::m_viewport.MinZ = 0.0f; RedRenderer::m_viewport.MaxZ = R0FarLateK(); RedRenderer::m_pd3dDevice->SetViewport(&RedRenderer::m_viewport); }
            if (s_dbgn < 3) Stage2Log("R0STEP terrain enter");
            if (R0TerrainOn()) RedTerrain::Render(0);
            R0Phase(4);
            if (s_dbgn < 3) Stage2Log("R0STEP terrain done");
            RedSceneManager::Render(0, 0);
            if (bR0FarLateNow && bR0SkyRan)
            {
                { static unsigned s_f = 0, s_n = 0; if (RedParticleRenderer::s_cacheIndex) ++s_n; if (++s_f % 600 == 0) Stage2Log("R0NEARPARTS %u of %u frames had near particles waiting", s_n, s_f); } RedParticleRenderer::RenderAll();

                RedRenderer::pcFlush(RENDERPHASE_OPAQUE | RENDERPHASE_PRESHADOW_TRANSPARENT | RENDERPHASE_SHADOW | RENDERPHASE_POSTSHADOW);
                RedRenderer::m_viewport.MinZ = R0FarLateK(); RedRenderer::m_viewport.MaxZ = 1.0f; RedRenderer::m_pd3dDevice->SetViewport(&RedRenderer::m_viewport);
                const float fLNS = RedRenderer::pcGetNearSceneStart(), fLNE = RedRenderer::pcGetNearSceneEnd();
                RedRenderer::pcSetNearSceneStart(0.0f);
                RedRenderer::pcSetNearSceneEnd(0.0f);
                float fLFS, fLFE, fLWS, fLWE;
                RedRenderer::GetFogRange(fLFS, fLFE);
                RedRenderer::GetWorldFogRange(fLWS, fLWE);
                const bool bLFog = RedRenderer::GetFogEnable();
                const RedColor lFogCol = RedRenderer::GetFogColor();
                const bool bLDistort = RedParticleRenderer::s_blurEnable;
                RedParticleRenderer::s_blurEnable = false;
                RedRenderer::SetFogColor(m_colorFog);
                RedRenderer::SetFogRange(fl_fog_start, fl_fog_end);
                RedRenderer::SetWorldFogRange(FLRenderer::m_fWorldFogStart, FLRenderer::m_fWorldFogEnd);
                if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED)
                    RedRenderer::SetFogEnable(fl_fog_end > fl_fog_start);
                else
                    RedRenderer::SetFogEnable(FLRenderer::m_fWorldFogStart > FLRenderer::m_fWorldFogEnd || fl_fog_end > fl_fog_start);
                float fLCN = 0.3f, fLCF = 1000.0f, fLCW = 0.0f, fLCH = 0.0f;
                pCamera->GetFrustum(fLCN, fLCF, fLCW, fLCH);
                if (sFarSceneRangeEnabled[mView] || !R0ConsoleSkyOn()) pCamera->SetNearFarPlane(2.0f, GetFarSceneRange());
                RedRenderer::SetCamera(pCamera);
                TransparentHeap<RenderItem*, unsigned int>::Node* const pR0T = RedRenderer::m_transparentItems.m_pFirstNode;
                TransparentHeap<RenderItem*, unsigned int>::Node* const pR0PT = RedRenderer::m_posttransparentItems.m_pFirstNode;
                const int nR0T = RedRenderer::m_transparentItems.m_iCount, nR0PT = RedRenderer::m_posttransparentItems.m_iCount;
                RedRenderer::m_transparentItems.m_pFirstNode = 0; RedRenderer::m_transparentItems.m_iCount = 0;
                RedRenderer::m_posttransparentItems.m_pFirstNode = 0; RedRenderer::m_posttransparentItems.m_iCount = 0;
                R0SetNoPoolRewind(1);
                if (bR0SkyLateNow)
                {

                    R0SetFarLateDefer(1);
                    R0SetSkyPass(-1);
                    _RenderableLists[0].Render();
                    R0SetSkyPass(-2);
                    R0SetFarLateDefer(0);
                }
                if (bR0FarHalfNow) R0SetSkyPass(6);
                else R0FarTerrainLate();
                if (R0FarObjOn())
                {
                    RedRenderer::pcSetImmediateMode(FAR_SCENE_IMMEDIATE_MODE);
                    if (!bR0FarHalfNow && m_bFarSceneEnable[0] && sFarSceneRangeEnabled[mView])
                        RedSceneManager::Render(0x60000, 0);
                    _RenderableLists[1].Render();
                    RedRenderer::pcSetImmediateMode(0);
                }
                RedRenderer::pcFlush(RENDERPHASE_OPAQUE | RENDERPHASE_PRESHADOW_TRANSPARENT | RENDERPHASE_SHADOW | RENDERPHASE_POSTSHADOW
                                     | RENDERPHASE_TRANSPARENT | RENDERPHASE_POSTTRANSPARENT);
                RedRenderer::m_transparentItems.m_pFirstNode = pR0T; RedRenderer::m_transparentItems.m_iCount = nR0T;
                RedRenderer::m_posttransparentItems.m_pFirstNode = pR0PT; RedRenderer::m_posttransparentItems.m_iCount = nR0PT;
                R0SetNoPoolRewind(0);
                RedRenderer::SetFogEnable(bLFog);
                RedParticleRenderer::s_blurEnable = bLDistort;
                RedRenderer::SetFogColor(lFogCol);
                RedRenderer::SetFogRange(fLFS, fLFE);
                RedRenderer::SetWorldFogRange(fLWS, fLWE);
                pCamera->SetNearFarPlane(fLCN, fLCF);
                RedRenderer::SetCamera(pCamera);
                RedRenderer::pcSetNearSceneStart(fLNS);
                RedRenderer::pcSetNearSceneEnd(fLNE);
                RedRenderer::m_viewport.MinZ = 0.0f; RedRenderer::m_viewport.MaxZ = R0FarLateK(); RedRenderer::m_pd3dDevice->SetViewport(&RedRenderer::m_viewport);
            }
            if (bR0SkyFade)
            {
                { static unsigned s_f = 0, s_n = 0; if (RedParticleRenderer::s_cacheIndex) ++s_n; if (++s_f % 600 == 0) Stage2Log("R0NEARPARTS %u of %u frames had near particles waiting", s_n, s_f); } RedParticleRenderer::RenderAll();

                RedRenderer::pcFlush(RENDERPHASE_OPAQUE | RENDERPHASE_PRESHADOW_TRANSPARENT | RENDERPHASE_SHADOW | RENDERPHASE_POSTSHADOW);
                float fSN = 0.5f, fSF = 100.0f, fSW = 0.0f, fSH = 0.0f;
                pCamera->GetFrustum(fSN, fSF, fSW, fSH); fSF = PROJECTION_FAR_PLANE;
                const float fSD = GetNearSceneFadeStart() * fR0Zoom * 0.8f;
                R0SkyFadeBlend(fSD > fSN && fSF > fSD ? fSF * (fSD - fSN) / (fSD * (fSF - fSN)) : 0.0f);
                if (R0FarObjOn()) _RenderableLists[1].Render();
            }
            R0Phase(5);
            if (s_dbgn < 3) Stage2Log("R0STEP scene render done");

            if (R0FxOn())
            {
                static int s_fxbc = 0;
                if (s_fxbc < 3) { Stage2Log("R0STEP fx lists %d/%d/%d", (int)_RenderableLists[3]._iCount, (int)_RenderableLists[4]._iCount, (int)_RenderableLists[5]._iCount); ++s_fxbc; }
                _RenderableLists[3].Render();
                RedRenderer::pcFlush(7);
                _RenderableLists[4].Render();
                RedRenderer::pcFlush(8);
                if (R0FxOn() & 2) _RenderableLists[5].Render();
                pcUpdateRefractionBuffer();
                if (s_fxbc <= 3) Stage2Log("R0STEP fx done");
            }

            RedRenderer::FlushOcclusionQueries();
            RedRenderer::pcFlush(0x10);
            RedRenderer::pcFlush(0x20);
            {
                static int s_l67 = 0;
                if (s_l67 < 3 && (_RenderableLists[6]._iCount || _RenderableLists[7]._iCount))
                { Stage2Log("R0LIST67 lists 6/7 = %d/%d", (int)_RenderableLists[6]._iCount, (int)_RenderableLists[7]._iCount); ++s_l67; }
            }
            if (R0ListOn(6)) _RenderableLists[6].Render();
            if (R0ListOn(7))
            {
                static int s_l7log = 0;
                if (s_l7log < 4 && _RenderableLists[7]._iCount && (++s_l7log, true))
                    for (const RenderableList::Node* pN = _RenderableLists[7]._head._pNext; pN->_pObject; pN = pN->_pNext)
                        Stage2Log("R0L7 obj=%p vt=%p phase=%d", (void*)pN->_pObject, *(void**)pN->_pObject, pN->_pObject->_ePhase);
                _RenderableLists[7].Render();
            }
            R0Phase(6);
            RedRenderer::pcFlush(7);
            RedRenderer::pcFlush(8);
            if (s_dbgn < 3) Stage2Log("R0STEP flush done");
            RedRenderer::Flush();
            if (fR0Zoom != 1.0f)
            {
                pCamera->SetMatrix(mR0Saved);
                pCamera->SetNearFarPlane(GetNearPlane(), GetNearSceneFadeEnd());
                RedRenderer::pcSetNearSceneStart(GetNearSceneFadeStart());
                RedRenderer::pcSetNearSceneEnd(GetNearSceneFadeEnd());
                RedRenderer::SetCamera(pCamera);
            }
            if (R0ListOn(8))
            {
                RedRenderer::pcClear(D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, RedColor::BLACK, 1.0f, 0);
                pCamera->SetNearFarPlane(0.3f, GetNearSceneFadeEnd());
                RedRenderer::SetCamera(pCamera);
                _RenderableLists[8].Render();
                RedRenderer::Flush();
                pCamera->SetNearFarPlane(GetNearPlane(), GetNearSceneFadeEnd());
                RedRenderer::SetCamera(pCamera);
                RedRenderer::pcSetNearSceneStart(GetNearSceneFadeStart());
                RedRenderer::pcSetNearSceneEnd(GetNearSceneFadeEnd());
                { static unsigned s_nl = 0; if ((s_nl++ % 300) == 0) {
                    Stage2Log("NEARLOG n=%u fade=%g..%g view0=%g,%g view1=%g,%g near=%g opts nearFade=%g farRange=%g far=%g",
                              s_nl, GetNearSceneFadeStart(), GetNearSceneFadeEnd(), m_fViewNearSceneFadeStart[0],
                              m_fViewNearSceneFadeEnd[0], m_fViewNearSceneFadeStart[1], m_fViewNearSceneFadeEnd[1], GetNearPlane(),
                              RedRenderer::pcGetRenderOptions().mNearSceneFadeFactor,
                              RedRenderer::pcGetRenderOptions().mFarSceneRangeFactor, GetFarSceneRange());
                    Stage2Log("NEARLOG fog %g..%g world %g..%g col %d,%d,%d en %d", fl_fog_start, fl_fog_end, FLRenderer::m_fWorldFogStart,
                              FLRenderer::m_fWorldFogEnd, (int)m_colorFog.r, (int)m_colorFog.g, (int)m_colorFog.b, (int)RedRenderer::GetFogEnable()); } }
            }
            if (R0ListOn(9))
            {
                _RenderableLists[9].Render();
                RedRenderer::Flush();
            }
            RedRenderer::EndScene();
            if (bR0FarLateNow) { RedRenderer::m_viewport.MinZ = 0.0f; RedRenderer::m_viewport.MaxZ = 1.0f; RedRenderer::m_pd3dDevice->SetViewport(&RedRenderer::m_viewport); }
            R0Phase(7);
            if (s_dbgn < 3) { Stage2Log("R0STEP endscene done"); ++s_dbgn; }
            if (R0IfaceOn() && gEnable && FLRenderer::m_bInterfaceEnable[mView])
            {
                RedRenderer::pcSetNearScene(true);
                R0SetIfacePass(1);
                m_pViewInterfaceScreen[mView]->Render();
                R0SetIfacePass(0);
                RedRenderer::pcSetNearScene(false);
            }
        }

        if (g_InGameMoviePlayerUpdateEnable)
        {
            RedRenderer::BeginScene();
            UpdatInGameMovie();
            GameMovie::Render();
            GameMovie::EndFrame();
            RedRenderer::EndScene();
        }
        else if (R0MenuBgActive() && !(bR0Scene && R0MenuBgHeld()))
        {

            RedRenderer::BeginScene();
            GameMovie::Render();
            RedRenderer::EndScene();
        }

        if (!bR0Scene && GameLoop::sShowStats && PauseMenu::GetPaused(0) && R0IfaceOn() && gEnable && m_pViewCamera[0]
            && FLRenderer::m_bInterfaceEnable[0])
        {
            static bool s_bLogged = false;
            if (!s_bLogged) { s_bLogged = true; Stage2Log("R0RESULTS pause menu drawn over the results screen"); }
            const float fLighting = RedRenderer::GetLightingScale();
            const bool bFog = RedRenderer::GetFogEnable();
            RedRenderer::pcSetViewport(m_Viewport[0]);
            RedRenderer::SetCamera(m_pViewCamera[0]);
            RedRenderer::pcClear(D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, RedColor::BLACK, 1.0f, 0);
            RedRenderer::SetLightingScale(1.0f);
            RedRenderer::SetFogEnable(false);
            RedRenderer::pcSetNearSceneStart(0.0f);
            RedRenderer::pcSetNearSceneEnd(0.0f);
            RedRenderer::pcSetNearScene(true);
            R0SetIfacePass(1);
            m_pViewInterfaceScreen[0]->Render();
            R0SetIfacePass(0);
            RedRenderer::pcSetNearScene(false);
            RedRenderer::SetLightingScale(fLighting);
            RedRenderer::SetFogEnable(bFog);
            RedRenderer::pcSetNearSceneStart(GetNearSceneFadeStart());
            RedRenderer::pcSetNearSceneEnd(GetNearSceneFadeEnd());
        }
        if (R0IfaceOn())
        {
            RedRenderer::pcSetViewport(sFullScreenViewport);
            mCursorGroup.BringToFront();
            RedRenderer::pcSetNearScene(true);
            const float fIfLighting = RedRenderer::GetLightingScale();
            const bool bIfFog = RedRenderer::GetFogEnable();
            RedRenderer::SetLightingScale(1.0f);
            RedRenderer::SetFogEnable(false);
            RedRenderer::pcSetNearSceneStart(0.0f);
            RedRenderer::pcSetNearSceneEnd(0.0f);
            if (gEnable)
            {
                R0SetIfacePass(1);
                RedInterfaceScreen::s_screenFull.Render();
                R0SetIfacePass(0);
            }
            RedRenderer::Flush();
            RedRenderer::SetLightingScale(fIfLighting);
            RedRenderer::SetFogEnable(bIfFog);
            RedRenderer::pcSetNearSceneStart(GetNearSceneFadeStart());
            RedRenderer::pcSetNearSceneEnd(GetNearSceneFadeEnd());
            RedRenderer::pcSetNearScene(false);
        }
        RedRenderer::EndFrame();
        R0Phase(8);
        R0SetWalkMs(Stage2NowMs() - s8_walk0);
        return;
    }
    if (!g_bNoRender)
    {
        RedRenderer::pcClear(D3DCLEAR_TARGET, RedColor(RedRenderer::pcGetClearColor(), 0), 1.0f, 0);
        RedRenderer::SetFogColor(m_colorFog);
        RedRenderer::SetFogRange(fl_fog_start, fl_fog_end);
        RedRenderer::SetWorldFogRange(FLRenderer::m_fWorldFogStart, FLRenderer::m_fWorldFogEnd);
        if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED)
        {
            RedRenderer::SetFogEnable(fl_fog_end > fl_fog_start);
        }
        else
        {
            RedRenderer::SetFogEnable(FLRenderer::m_fWorldFogStart > FLRenderer::m_fWorldFogEnd || fl_fog_end > fl_fog_start);
        }

        for (mView = 0; mView < mViewCount; mView++)
        {
            RedCamera* pCamera = m_pViewCamera[mView];
            if (!pCamera)
            {
                continue;
            }

            if (m_bSceneEnable[mView])
            {
                float fZoom = 1.0f;
                if (GetFadeAdjustWithZoom())
                {
                    fZoom = pCamera->GetZoom();
                }

                PblMatrix mSaved;
                if (fZoom != 1.0f)
                {
                    mSaved = pCamera->GetMatrix();
                    PblMatrix mPushed = mSaved;
                    float fPush = GetNearPlane() * (fZoom - 1.0f);
                    mPushed.SetTranslation(mSaved.GetTranslation() + mSaved.GetZAxis() * fPush);
                    pCamera->SetMatrix(mPushed);
                    m_pViewCamera[mView]->SetNearFarPlane(GetNearPlane() * fZoom,
                                                          GetNearSceneFadeEnd() * fZoom);
                    RedRenderer::pcSetNearSceneStart(GetNearSceneFadeStart() * fZoom);
                    RedRenderer::pcSetNearSceneEnd(GetNearSceneFadeEnd() * fZoom);
                }

                RedRenderer::pcSetViewport(m_Viewport[mView]);
                RedRenderer::SetCamera(m_pViewCamera[mView]);
                RedSceneManager::GetInstance().Update(*m_pViewCamera[mView]);
                RedLight::UpdateAllVisibility(0, mView);
                RenderReflections();
                RenderFarScene(mView);
                _RenderableLists[2].Render();
                RedRenderer::pcClear(D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, RedColor::BLACK, 1.0f,
                                     pcStencilShadowShader::s_stencilRef);
                RedRenderer::BeginScene();
                RedRenderer::pcSetNearScene(true);
                RedLight::UpdateAllVisibility(m_pViewCamera[mView], mView);
                ReflectionRegion::UpdateAllVisibility(m_pViewCamera[mView]);
                RedStencilShadow::SetVisibilityTestCamera(m_pViewCamera[mView]);

                bool bShadowMap;
                if (RedShadowMap::IsShadowMapEnabled() && RedStencilShadow::GetShadowEnable())
                {
                    bShadowMap = true;
                    RedRenderer::pcEnableScreenSpaceShadow(true);
                    RedRenderer::pcSetImmediateMode(ZPREPASS_SCENE_IMMEDIATE_MODE);
                }
                else
                {
                    bShadowMap = false;
                    RedRenderer::pcSetImmediateMode(NEAR_SCENE_IMMEDIATE_MODE);
                }
                RedTerrain::Render(0);
                if (!bShadowMap)
                {
                    RedRenderer::pcFlush(1);
                }
                RedSceneManager::Render(0, 0);
                _RenderableLists[3].Render();
                RedRenderer::pcEnableScreenSpaceShadow(false);
                RedRenderer::pcSetImmediateMode(0);
                RedRenderer::pcFlush(7);
                _RenderableLists[4].Render();
                RedRenderer::pcFlush(8);
                _RenderableLists[5].Render();
                pcUpdateRefractionBuffer();
                RedRenderer::FlushOcclusionQueries();
                RedRenderer::pcFlush(0x10);
                RedRenderer::pcFlush(0x20);
                _RenderableLists[6].Render();
                _RenderableLists[7].Render();
                RedRenderer::Flush();
                RedRenderer::pcClear(D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, RedColor::BLACK, 1.0f,
                                     pcStencilShadowShader::s_stencilRef);

                if (fZoom != 1.0f)
                {
                    m_pViewCamera[mView]->SetMatrix(mSaved);
                }
                m_pViewCamera[mView]->SetNearFarPlane(0.3f, GetNearSceneFadeEnd());
                RedRenderer::SetCamera(m_pViewCamera[mView]);

                bool bShadowMapEnabled = RedShadowMap::IsShadowMapEnabled();
                if (bShadowMap)
                {
                    RedRenderer::pcEnableScreenSpaceShadow(false);
                    if (bShadowMapEnabled)
                    {
                        RedShadowMap::_bShadowMapEnable = false;
                    }
                }
                _RenderableLists[8].Render();
                RedRenderer::Flush();
                if (bShadowMap)
                {
                    RedRenderer::pcEnableScreenSpaceShadow(false);
                    if (bShadowMapEnabled)
                    {
                        RedShadowMap::_bShadowMapEnable = true;
                    }
                }

                m_pViewCamera[mView]->SetNearFarPlane(GetNearPlane(), GetNearSceneFadeEnd());
                RedRenderer::pcSetNearSceneStart(GetNearSceneFadeStart());
                RedRenderer::pcSetNearSceneEnd(GetNearSceneFadeEnd());
                _RenderableLists[9].Render();
                RedRenderer::Flush();
                RedRenderer::pcSetNearScene(false);
                CaptureFrame(mView);
                RedRenderer::Flush();
                RedRenderer::EndScene();
            }
            else
            {
                RedRenderer::pcSetViewport(m_Viewport[mView]);
                RedRenderer::SetCamera(m_pViewCamera[mView]);
                RedRenderer::pcClear(D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, RedColor::BLACK, 1.0f,
                                     pcStencilShadowShader::s_stencilRef);
            }

            float fLightingScale = RedRenderer::GetLightingScale();
            bool bFogEnable = RedRenderer::GetFogEnable();
            RedRenderer::SetLightingScale(1.0f);
            RedRenderer::SetFogEnable(false);
            RedRenderer::pcSetNearSceneStart(0.0f);
            RedRenderer::pcSetNearSceneEnd(0.0f);
            RedRenderer::BeginScene();
            if (g_InGameMoviePlayerUpdateEnable)
            {
                UpdatInGameMovie();
            }
            GameMovie::Render();
            GameMovie::EndFrame();
            RedRenderer::EndScene();
            if (gEnable && FLRenderer::m_bInterfaceEnable[mView])
            {
                RedRenderer::pcSetNearScene(true);
                m_pViewInterfaceScreen[mView]->Render();
                RedRenderer::pcSetNearScene(false);
            }
            RedRenderer::BeginScene();
            RenderViewTransition(mView);
            RedRenderer::EndScene();
            RedRenderer::SetLightingScale(fLightingScale);
            RedRenderer::SetFogEnable(bFogEnable);
            RedRenderer::pcSetNearSceneStart(GetNearSceneFadeStart());
            RedRenderer::pcSetNearSceneEnd(GetNearSceneFadeEnd());
        }

        RedRenderer::pcSetViewport(sFullScreenViewport);
        mCursorGroup.BringToFront();
        RedRenderer::pcSetNearScene(true);
        float fLightingScale = RedRenderer::GetLightingScale();
        bool bFogEnable = RedRenderer::GetFogEnable();
        RedRenderer::SetLightingScale(1.0f);
        RedRenderer::SetFogEnable(false);
        RedRenderer::pcSetNearSceneStart(0.0f);
        RedRenderer::pcSetNearSceneEnd(0.0f);
        if (gEnable)
        {
            RedInterfaceScreen::s_screenFull.Render();
        }
        RedRenderer::Flush();
        RenderViewTransition(1);
        RedRenderer::SetLightingScale(fLightingScale);
        RedRenderer::SetFogEnable(bFogEnable);
        RedRenderer::pcSetNearSceneStart(GetNearSceneFadeStart());
        RedRenderer::pcSetNearSceneEnd(GetNearSceneFadeEnd());
        RedRenderer::pcSetNearScene(false);
    }
    RedRenderer::EndFrame();
}

static inline void Vec3Cross_(PblVector3& rOut, const PblVector3& a, const PblVector3& b)
{
    rOut.x = a.y * b.z - a.z * b.y;
    rOut.y = a.z * b.x - a.x * b.z;
    rOut.z = a.x * b.y - a.y * b.x;
}

void FLRenderer::RenderableList::Render() const
{
    const Node* pNode = _head._pNext;
    while (Renderable* pRenderable = pNode->_pObject)
    {
        pRenderable->Render(0);
        pNode = pNode->_pNext;
    }
}

void FLRenderer::RenderFarScene(unsigned int uiView)
{
    if (!_RenderableLists[0]._iCount)
    {
        return;
    }

    RedViewport oldViewport;
    RedRenderer::pcGetViewport(oldViewport);
    RedTexture* pOldTarget = RedRenderer::pcGetRenderTarget();
    IDirect3DSurface9* pOldDepth = RedRenderer::pcGetDepthTarget();

    RedTexture* pSky = RedRenderer::pcGetBuffer(PC_BUFFER_SKY);
    if (!FLRenderer::m_FarSceneDepthBuffer)
    {
        RedRenderer::pcGetDevice()->CreateDepthStencilSurface(
            pSky->m_uiWidth, pSky->m_uiHeight, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE,
            &FLRenderer::m_FarSceneDepthBuffer, 0);
    }
    RedRenderer::pcSetRenderTarget(pSky, FLRenderer::m_FarSceneDepthBuffer);
    RedRenderer::pcSetViewport(oldViewport);
    RedRenderer::pcClear(D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, RedColor::BLACK,
                         1.0f, pcStencilShadowShader::s_stencilRef);

    float fFogStart, fFogEnd;
    RedRenderer::GetFogRange(fFogStart, fFogEnd);
    float fWorldFogStart, fWorldFogEnd;
    RedRenderer::GetWorldFogRange(fWorldFogStart, fWorldFogEnd);
    bool bFogEnable = RedRenderer::GetFogEnable();
    RedColor fogColor = RedRenderer::GetFogColor();
    bool bDistort = RedParticleRenderer::s_blurEnable;
    RedParticleRenderer::s_blurEnable = false;

    RedRenderer::SetFogColor(m_colorFog);
    RedRenderer::SetFogRange(fl_fog_start, fl_fog_end);
    RedRenderer::SetWorldFogRange(FLRenderer::m_fWorldFogStart, FLRenderer::m_fWorldFogEnd);
    if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED)
    {
        RedRenderer::SetFogEnable(fl_fog_end > fl_fog_start);
    }
    else
    {
        RedRenderer::SetFogEnable(FLRenderer::m_fWorldFogStart > FLRenderer::m_fWorldFogEnd || fl_fog_end > fl_fog_start);
    }

    float fNearSceneStart = RedRenderer::pcGetNearSceneStart();
    float fNearSceneEnd = RedRenderer::pcGetNearSceneEnd();
    RedRenderer::pcSetNearSceneStart(0.0f);
    RedRenderer::pcSetNearSceneEnd(0.0f);

    float fZoom = 1.0f;
    if (GetFadeAdjustWithZoom())
    {
        fZoom = m_pViewCamera[mView]->GetZoom();
    }
    if (sFarSceneRangeEnabled[uiView])
    {
        m_pViewCamera[uiView]->SetNearFarPlane(2.0f, GetFarSceneRange());
    }

    RedRenderer::SetCamera(m_pViewCamera[uiView]);
    RedRenderer::pcSetImmediateMode(FAR_SCENE_IMMEDIATE_MODE);
    RedRenderer::BeginScene();
    _RenderableLists[0].Render();
    RedRenderer::Flush();
    if (m_bFarSceneEnable[0] && sFarSceneRangeEnabled[uiView])
    {
        RedSceneManager::Render(0x60000, 0);
    }
    RedRenderer::Flush();
    _RenderableLists[1].Render();
    RedRenderer::EndScene();
    RedRenderer::pcSetImmediateMode(0);

    RedRenderer::SetFogEnable(bFogEnable);
    RedParticleRenderer::s_blurEnable = bDistort;
    RedRenderer::SetFogColor(fogColor);
    RedRenderer::SetFogRange(fFogStart, fFogEnd);
    RedRenderer::SetWorldFogRange(fWorldFogStart, fWorldFogEnd);
    RedRenderer::pcSetNearSceneStart(fNearSceneStart);
    RedRenderer::pcSetNearSceneEnd(fNearSceneEnd);
    m_pViewCamera[uiView]->SetNearFarPlane(GetNearPlane() * fZoom, GetNearSceneFadeEnd() * fZoom);
    RedRenderer::pcSetRenderTarget(pOldTarget, pOldDepth);
    RedRenderer::pcSetViewport(oldViewport);
}

void FLRenderer::RenderReflections()
{
    if (!enableReflection || FLRenderer::m_numPotentialReflections <= 0)
    {
        return;
    }

    if (m_reflectionRenderTarget && m_reflectionRenderTarget->m_format != D3DFMT_A8R8G8B8)
    {
        delete m_reflectionRenderTarget;
        m_reflectionRenderTarget = 0;
        if (FLRenderer::m_reflectionDepthBuffer)
        {
            FLRenderer::m_reflectionDepthBuffer->Release();
            FLRenderer::m_reflectionDepthBuffer = 0;
        }
    }
    if (!m_reflectionRenderTarget)
    {
        m_reflectionRenderTarget = new RedTexture(512, 256, D3DFMT_A8R8G8B8, 1,
                                                  D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, 0);
    }
    if (!FLRenderer::m_reflectionDepthBuffer)
    {
        RedRenderer::pcGetDevice()->CreateDepthStencilSurface(
            512, 256, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE, &FLRenderer::m_reflectionDepthBuffer, 0);
    }

    bool bShadowMap = RedShadowMap::IsShadowMapEnabled();
    bool bDistort = RedParticleRenderer::s_blurEnable;
    if (bShadowMap)
    {
        RedShadowMap::_bShadowMapEnable = false;
    }
    RedParticleRenderer::s_blurEnable = false;

    RedViewport oldViewport;
    RedRenderer::pcGetViewport(oldViewport);
    RedTexture* pOldTarget = RedRenderer::pcGetRenderTarget();
    IDirect3DSurface9* pOldDepth = RedRenderer::pcGetDepthTarget();
    RedRenderer::pcSetRenderTarget(m_reflectionRenderTarget, FLRenderer::m_reflectionDepthBuffer);
    RedRenderer::pcClear(D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, RedColor::BLACK, 0.0f,
                         pcStencilShadowShader::s_stencilRef);

    const RedCamera* pCamera = RedRenderer::GetCamera();
    RedCamera reflectCamera(*pCamera);

    float fZoom = 1.0f;
    if (GetFadeAdjustWithZoom())
    {
        fZoom = pCamera->GetZoom();
    }

    float fNear, fFar, fWidth, fHeight;
    pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);
    float fTanX = fWidth / (fNear * 2.0f);
    float fTanY = fHeight / (fNear * 2.0f);
    if (GetFarSceneRange() > fFar)
    {
        fFar = GetFarSceneRange();
    }
    reflectCamera.SetNearFarPlane(fNear, fFar);
    RedRenderer::SetCamera(&reflectCamera);

    m_numCurFrameReflections = 0;
    RedRenderer::pcSetImmediateMode(1);
    RedRenderer::BeginScene();
    for (unsigned int i = 0; i < FLRenderer::m_numPotentialReflections; ++i)
    {
        FLRenderer::m_potentialReflections[i]->Render(0x100000);
    }
    RedRenderer::EndScene();
    RedRenderer::pcSetImmediateMode(0);

    bool bAnyVisible = false;
    for (unsigned int i = 0; i < m_numCurFrameReflections; ++i)
    {
        ReflectionT& r = m_curFrameReflections[i];
        if (r.bbox._vMin.x < 1.0f && r.bbox._vMax.x > -1.0f &&
            r.bbox._vMin.y < 1.0f && r.bbox._vMax.y > -1.0f &&
            r.bbox._vMin.z < fFar && r.bbox._vMax.z > fNear)
        {
            bAnyVisible = true;
        }
        else
        {
            r.reflectionID = 0;
        }
    }

    if (!bAnyVisible)
    {
        RedRenderer::pcSetRenderTarget(pOldTarget, pOldDepth);
        RedRenderer::pcSetViewport(oldViewport);
        if (bShadowMap)
        {
            RedShadowMap::_bShadowMapEnable = true;
        }
        RedParticleRenderer::s_blurEnable = bDistort;
        return;
    }

    RedCamera clipCamera;
    for (unsigned int i = 0; i < m_numCurFrameReflections; ++i)
    {
        ReflectionT& r = m_curFrameReflections[i];
        if (!r.reflectionID)
        {
            continue;
        }

        const PblPlane& plane = r.reflectionPlane;
        const PblMatrix& mCamera = pCamera->GetMatrix();
        const RedCamera* pSceneCamera = 0;
        bool bClipPlane;
        if (plane.Distance(mCamera.GetTranslation()) > 0.0f)
        {
            RedRenderer::pcSetFrontFace(PCREDFRONT_CW);

            PblMatrix mReflect = gMatrixIdentity;
            float fInvLenSq = 1.0f / (plane.GetA() * plane.GetA() + plane.GetB() * plane.GetB() + plane.GetC() * plane.GetC());
            float fScale = fInvLenSq * -2.0f;
            mReflect.m[0][0] = (plane.GetB() * plane.GetB() - plane.GetA() * plane.GetA() + plane.GetC() * plane.GetC()) * fInvLenSq;
            mReflect.m[0][1] = fScale * plane.GetA() * plane.GetB();
            mReflect.m[0][2] = fScale * plane.GetA() * plane.GetC();
            mReflect.m[1][0] = fScale * plane.GetA() * plane.GetB();
            mReflect.m[1][1] = (plane.GetA() * plane.GetA() - plane.GetB() * plane.GetB() + plane.GetC() * plane.GetC()) * fInvLenSq;
            mReflect.m[1][2] = plane.GetB() * fScale * plane.GetC();
            mReflect.m[2][0] = plane.GetA() * fScale * plane.GetC();
            mReflect.m[2][1] = plane.GetB() * fScale * plane.GetC();
            mReflect.m[2][2] = (plane.GetA() * plane.GetA() + plane.GetB() * plane.GetB() - plane.GetC() * plane.GetC()) * fInvLenSq;
            mReflect.m[3][0] = plane.GetA() * fScale * plane.GetD();
            mReflect.m[3][1] = plane.GetB() * fScale * plane.GetD();
            mReflect.m[3][2] = plane.GetC() * fScale * plane.GetD();
            bClipPlane = true;

            PblMatrix mReflected = mCamera * mReflect;
            reflectCamera.SetMatrix(mReflected);

            float fFadeEnd = GetNearSceneFadeEnd() * fZoom;
            const PblVector3& vMin = r.bbox._vMin;
            const PblVector3& vMax = r.bbox._vMax;
            if (vMin.x > -0.9f || 0.9f > vMax.x || vMin.y > -0.9f || 0.9f > vMax.y)
            {

                float fHalfX = (vMax.x - vMin.x) * 0.5f * fTanX;
                float fHalfY = (vMax.y - vMin.y) * 0.5f * fTanY;
                PblVector3 vCentre;
                vCentre.x = -((vMin.x + vMax.x) * 0.5f * fTanX);
                vCentre.y = -((vMin.y + vMax.y) * 0.5f * fTanY);
                vCentre.z = 1.0f;

                PblMatrix mBasis;
                mBasis.m[3][0] = 0.0f;
                mBasis.m[3][1] = 0.0f;
                mBasis.m[3][2] = 0.0f;
                mBasis.m[3][3] = 1.0f;
                PblVector3 vDir;
                D3DXVec3Normalize(&vDir, &vCentre);
                mBasis[2] = vDir;
                mBasis.m[2][3] = 0.0f;

                if (fHalfX > fHalfY)
                {
                    PblVector3 vCross;
                    D3DXVec3Cross(&vCross, &vDir, &gVectorUnitX);
                    PblVector3 vUp;
                    D3DXVec3Normalize(&vUp, &vCross);
                    mBasis[1] = vUp;
                    D3DXVec3Cross(&mBasis[0], &vUp, &mBasis[2]);
                }
                else
                {
                    PblVector3 vCross;
                    D3DXVec3Cross(&vCross, &gVectorUnitY, &vDir);
                    PblVector3 vRight;
                    D3DXVec3Normalize(&vRight, &vCross);
                    mBasis[0] = vRight;
                    D3DXVec3Cross(&mBasis[1], &mBasis[2], &vRight);
                }
                mBasis.m[0][3] = 0.0f;
                mBasis.m[1][3] = 0.0f;

                float fEdgeY = fabs(vMax.y) > fabs(vMin.y) ? vMax.y : vMin.y;
                float fNearPlane = vMin.z;
                float fCos = (mBasis.m[2][1] * -0.0f - fEdgeY * fTanY * mBasis.m[2][0]) + mBasis.m[2][2];

                PblMatrix mClip = mBasis * reflectCamera.GetMatrix();
                clipCamera.SetMatrix(mClip);
                clipCamera.SetFrustum(fNearPlane, fCos * fFadeEnd, fHalfX * 2.0f * fNearPlane,
                                      fHalfY * 2.0f * fNearPlane);
            }
            else
            {
                float fNearPlane = vMin.z;
                clipCamera.SetMatrix(reflectCamera.GetMatrix());
                clipCamera.SetFrustum(vMin.z, fFadeEnd, fWidth, fHeight);
                clipCamera.SetFrustum(fNearPlane, fFadeEnd, fTanX * 2.0f * fNearPlane,
                                      fTanY * 2.0f * fNearPlane);
            }
            pSceneCamera = &clipCamera;
        }
        else
        {
            RedRenderer::pcSetFrontFace(PCREDFRONT_CCW);
            bClipPlane = false;
            reflectCamera.SetMatrix(mCamera);
        }

        _RenderableLists[2].RenderReflections(0);
        RedRenderer::pcFlush(0);

        bool bStencilShadows = RedStencilShadow::GetShadowEnable();
        bool bShadowMapOff;
        if (bStencilShadows && RedShadowMap::IsShadowMapEnabled())
        {
            bShadowMapOff = true;
            RedShadowMap::_bShadowMapEnable = false;
        }
        else
        {
            bShadowMapOff = false;
        }
        if (bStencilShadows)
        {
            RedStencilShadow::s_bShadowsEnabled = false;
        }

        RedRenderer::pcSetUserNearClipPlane(r.reflectionPlane);
        RedRenderer::pcSetUserNearClipPlaneEnable(bClipPlane);

        bool bFarScene = GetFarSceneRange() > GetNearSceneFadeStart();
        bool bFogEnable = RedRenderer::GetFogEnable();
        float fFogStart, fFogEnd;
        RedRenderer::GetFogRange(fFogStart, fFogEnd);
        float fWorldFogEnd, fWorldFogStart;
        RedRenderer::GetWorldFogRange(fWorldFogStart, fWorldFogEnd);
        RedColor fogColor = RedRenderer::GetFogColor();
        if (!bFarScene)
        {
            RedRenderer::SetFogEnable(true);
            RedRenderer::SetFogRange(GetNearSceneFadeStart() * fZoom, GetNearSceneFadeEnd() * fZoom);
            RedRenderer::SetWorldFogRange(0.0f, 0.0f);
            RedRenderer::SetFogColor(FLRenderer::m_colorReflectionFog);
        }

        RedRenderer::pcSetImmediateMode(REFLECTION_SCENE_IMMEDIATE_MODE);
        RedRenderer::BeginScene();
        _RenderableLists[0].RenderReflections(r.renderFlags);
        if (!(r.renderFlags & 0x400000))
        {
            RedRenderer::pcSetNearScene(true);
            if (bFarScene)
            {
                RedSceneManager::Render(0x20200000, pSceneCamera);
            }
            else
            {
                RedTerrain::Render(0x200000);
                RedSceneManager::Render(0x200000, pSceneCamera);
            }
            _RenderableLists[3].RenderReflections(0);
        }
        RedRenderer::EndScene();
        RedRenderer::pcSetNearScene(false);
        RedRenderer::pcSetImmediateMode(0);

        if (!bFarScene)
        {
            RedRenderer::SetFogEnable(bFogEnable);
            RedRenderer::SetFogRange(fFogStart, fFogEnd);
            RedRenderer::SetWorldFogRange(fWorldFogStart, fWorldFogEnd);
            RedRenderer::SetFogColor(fogColor);
        }
        if (bShadowMapOff)
        {
            RedShadowMap::_bShadowMapEnable = true;
        }
        if (bStencilShadows)
        {
            RedStencilShadow::s_bShadowsEnabled = true;
        }
        RedRenderer::pcSetUserNearClipPlaneEnable(false);
    }

    RedRenderer::pcSetFrontFace(PCREDFRONT_CCW);
    RedRenderer::pcSetRenderTarget(pOldTarget, pOldDepth);
    RedRenderer::SetCamera(pCamera);
    RedRenderer::pcSetViewport(oldViewport);
    if (bShadowMap)
    {
        RedShadowMap::_bShadowMapEnable = true;
    }
    RedParticleRenderer::s_blurEnable = bDistort;
}

void RenderViewTransition(int iView)
{
    RedViewport viewport;
    RedRenderer::pcGetViewport(viewport);
    float fMinX, fMinY, fMaxX, fMaxY;
    RedRenderer::pcGetViewportExtents(fMinX, fMinY, fMaxX, fMaxY);
    float fHeight = fMaxY - fMinY;
    float fWidth = fMaxX - fMinX;

    if (sViewTransitions[iView].overlayColor.a > 0)
    {
        pcRedPrimitive* pPrimitive =
            pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x203, 24, 4, 0, false);
        float* pVerts = (float*)pPrimitive->BeginVertexData();
        if (!pVerts)
        {
            return;
        }
        pVerts[0] = sViewTransitions[iView].overlayX0 * fWidth;
        pVerts[1] = sViewTransitions[iView].overlayY0 * fHeight;
        pVerts[2] = 0.0f;
        pVerts[3] = 1.0f;
        pVerts[4] = viewport.fOffsetX;
        pVerts[5] = viewport.fOffsetY;
        pVerts[6] = sViewTransitions[iView].overlayX0 * fWidth;
        pVerts[7] = sViewTransitions[iView].overlayY1 * fHeight;
        pVerts[8] = 0.0f;
        pVerts[9] = 1.0f;
        pVerts[10] = viewport.fOffsetX;
        pVerts[11] = viewport.fHeight + viewport.fOffsetY;
        pVerts[12] = sViewTransitions[iView].overlayX1 * fWidth;
        pVerts[13] = sViewTransitions[iView].overlayY0 * fHeight;
        pVerts[14] = 0.0f;
        pVerts[15] = 1.0f;
        pVerts[16] = viewport.fWidth + viewport.fOffsetX;
        pVerts[17] = viewport.fOffsetY;
        pVerts[18] = sViewTransitions[iView].overlayX1 * fWidth;
        pVerts[19] = sViewTransitions[iView].overlayY1 * fHeight;
        pVerts[20] = 0.0f;
        pVerts[21] = 1.0f;
        pVerts[22] = viewport.fWidth + viewport.fOffsetX;
        pVerts[23] = viewport.fHeight + viewport.fOffsetY;
        pPrimitive->EndVertexData();

        pcClearShader* pShader = (pcClearShader*)pcRedShader::Create(
            0x5C6E1222  , 0x203, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
        pShader->m_pTex = RedTexture::Find(0xEA24E62E  );
        pShader->m_pAlphaMaskTex = RedTexture::Find(0xEA24E62E  );
        pShader->m_blendMode = pcClearShader::BLENDMODE_BLEND;
        RedRenderer::pcRenderPrimitive(pPrimitive, pShader, gMatrixIdentity,
                                       sViewTransitions[iView].overlayColor, 0x200, 0, 0, 0);
        pPrimitive->Release();
        pShader->Release();
    }

    if (sViewTransitions[iView].blurColor.a > 0 &&
        RedRenderer::pcGetRenderOptions().motionBlur)
    {
        pcRedPrimitive* pPrimitive =
            pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 0x403, 32, 4, 0, false);
        float* pVerts = (float*)pPrimitive->BeginVertexData();
        if (!pVerts)
        {
            return;
        }
        float fZoom = sViewTransitions[iView].blurZoom;
        pVerts[0] = fMinX;
        pVerts[1] = fMinY;
        pVerts[2] = 0.0f;
        pVerts[3] = 1.0f;
        pVerts[4] = fZoom + viewport.fOffsetX;
        pVerts[5] = fZoom + viewport.fOffsetY;
        pVerts[6] = 0.0f;
        pVerts[7] = 0.0f;
        pVerts[8] = fMinX;
        pVerts[9] = fMaxY;
        pVerts[10] = 0.0f;
        pVerts[11] = 1.0f;
        pVerts[12] = fZoom + viewport.fOffsetX;
        pVerts[13] = (viewport.fHeight + viewport.fOffsetY) - fZoom;
        pVerts[14] = 0.0f;
        pVerts[15] = 1.0f;
        pVerts[16] = fMaxX;
        pVerts[17] = fMinY;
        pVerts[18] = 0.0f;
        pVerts[19] = 1.0f;
        pVerts[20] = (viewport.fWidth + viewport.fOffsetX) - fZoom;
        pVerts[21] = fZoom + viewport.fOffsetY;
        pVerts[22] = 1.0f;
        pVerts[23] = 0.0f;
        pVerts[24] = fMaxX;
        pVerts[25] = fMaxY;
        pVerts[26] = 0.0f;
        pVerts[27] = 1.0f;
        pVerts[28] = (viewport.fWidth + viewport.fOffsetX) - fZoom;
        pVerts[29] = (viewport.fHeight + viewport.fOffsetY) - fZoom;
        pVerts[30] = 1.0f;
        pVerts[31] = 1.0f;
        pPrimitive->EndVertexData();

        pcClearShader* pShader = (pcClearShader*)pcRedShader::Create(
            0x5C6E1222  , 0x403, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
        pShader->m_pTex = FLRenderer::pcGetPreviousFrameTexture();
        pShader->m_pAlphaMaskTex = RedTexture::Find(0xEA24E62E  );
        pShader->m_blendMode = pcClearShader::BLENDMODE_BLEND;
        RedRenderer::pcRenderPrimitive(pPrimitive, pShader, gMatrixIdentity,
                                       sViewTransitions[iView].blurColor, 0x200, 0, 0, 0);
        pPrimitive->Release();
        pShader->Release();
    }
}

RedTexture* FLRenderer::pcGetPreviousFrameTexture()
{
    if (!m_previousFrameTex)
    {
        m_previousFrameTex = new RedTexture(8, 8, D3DFMT_A8R8G8B8, 1, 0, D3DPOOL_MANAGED, 0);
        R0SetPrevFrameTexCpp(m_previousFrameTex->m_pTexture);
    }
    return m_previousFrameTex;
}

extern int g_r0BlurSeen;
extern int g_r0HazeOld, g_r0HazeFresh; extern unsigned g_r0HazeStale;

void FLRenderer::pcUpdateRefractionBuffer()
{

    static int s_r0Window = 0; static unsigned s_r0Seen = 0, s_r0Copies = 0;
    s_r0Seen += g_r0BlurSeen != 0;
    if (g_r0HazeOld) { if (g_r0BlurSeen) s_r0Window = 60; } else s_r0Window = g_r0BlurSeen ? 1 : 0;
    g_r0BlurSeen = 0; g_r0HazeFresh = 0;
    { static unsigned s_c = 0; if (++s_c % 300 == 1) Stage2Log("R0REFRACT calls=%u window=%d buf=%p | haze frames=%u copies=%u stale draws=%u", s_c, s_r0Window, (void*)RedRenderer::pcGetBuffer(PC_BUFFER_REFRACTION), s_r0Seen, s_r0Copies, g_r0HazeStale); }
    if (s_r0Window <= 0 || !RedRenderer::pcGetBuffer(PC_BUFFER_REFRACTION))
    {
        return;
    }
    --s_r0Window;
    if (!RedRenderer::pcGetRenderOptions().distortion)
    {
        return;
    }

    float fMinX, fMinY, fMaxX, fMaxY;
    RedRenderer::pcGetViewportExtents(fMinX, fMinY, fMaxX, fMaxY);
    RECT srcRect;
    RECT destRect;
    destRect.left = 0;
    destRect.top = 0;
    srcRect.left = (int)fMinX;
    srcRect.top = (int)fMinY;
    srcRect.right = (int)fMaxX;
    srcRect.bottom = (int)fMaxY;
    destRect.right = RedRenderer::pcGetBuffer(PC_BUFFER_REFRACTION)->m_uiWidth;
    destRect.bottom = RedRenderer::pcGetBuffer(PC_BUFFER_REFRACTION)->m_uiHeight;

    IDirect3DSurface9* pBackBuffer;
    RedRenderer::pcGetDevice()->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer);
    IDirect3DSurface9* pSurface;
    ((IDirect3DTexture9*)RedRenderer::pcGetBuffer(PC_BUFFER_REFRACTION)->m_pTexture)
        ->GetSurfaceLevel(0, &pSurface);
    RedRenderer::pcGetDevice()->StretchRect(pBackBuffer, &srcRect, pSurface, &destRect,
                                            D3DTEXF_NONE);
    pBackBuffer->Release();
    pSurface->Release();
    g_r0HazeFresh = 1; ++s_r0Copies;
}

namespace FLRenderer
{

unsigned int m_numPotentialReflections;

Renderable* m_potentialReflections[50];
}

void FLRenderer::AddRenderable(Renderable* renderable, int index, int value)
{
    FLRenderer::RenderableList* bucket = &FLRenderer::_RenderableLists[index];
    PblOrderedList<Renderable, int>* list = renderable->_RenderableNode._pList;
    if (list == bucket)
    {
        if (value != renderable->_RenderableNode._iOrder)
        {
            bucket->Remove(renderable);
            bucket->Add(renderable, value);
        }
    }
    else if (!list)
    {
        bucket->Add(renderable, value);
        if (renderable->HasReflection() &&
            RedRenderer::pcGetRenderCaps().pipeline)
        {
            unsigned int count = FLRenderer::m_numPotentialReflections;
            FLRenderer::m_potentialReflections[count] = renderable;
            FLRenderer::m_numPotentialReflections = count + 1;
        }
    }
}

bool FLRenderer::IsRenderableActive(const Renderable* renderable, int index)
{
    if (index < 10)
    {
        return renderable->_RenderableNode._pList == &FLRenderer::_RenderableLists[index];
    }
    return renderable->_RenderableNode._pList != 0;
}

void FLRenderer::RemoveRenderable(Renderable* renderable)
{

    if (!renderable->_RenderableNode._pList)
    {
        return;
    }

    renderable->_RenderableNode._pList->Remove(&renderable->_RenderableNode);

    if (!renderable->HasReflection())
    {
        return;
    }
    if (!RedRenderer::pcGetRenderCaps().pipeline)
    {
        return;
    }

    unsigned int count = FLRenderer::m_numPotentialReflections;
    for (unsigned int i = 0; i < count; ++i)
    {
        if (FLRenderer::m_potentialReflections[i] == renderable)
        {
            FLRenderer::m_potentialReflections[i] =
                FLRenderer::m_potentialReflections[--count];
            FLRenderer::m_numPotentialReflections = count;
            return;
        }
    }
}
