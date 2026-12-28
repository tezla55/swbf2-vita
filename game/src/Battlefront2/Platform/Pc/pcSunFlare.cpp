extern "C" void R0FlareSample(void* src, void* dst, int outX, int outY, int inX, int inY);
extern "C" void R0SunTexNote(void* t);
extern int g_r0HaloProbe; extern "C" unsigned R0FlareFrame(void);
extern "C" void R0HaloPush(const void* dst, int slot, int group, int rays, int col, const float* wp, float vz, float size, float hit, const long* rc);
#include "Battlefront2/Source/CollisionManager.h"
#include "Battlefront2/Source/CollisionObject.h"
#include <d3dx9math.h>
#include "Battlefront2/Source/SunFlare.h"
#include "pcSunFlare.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexBuffer.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcClearShader.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcFlareShader.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcSampleShader.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "PebbleFL/Common/PblConfig.h"
#include "PebbleFL/Common/PblMath.h"
#include "RedEngineFL/Application/RedWater.h"
#include "RedEngineFL/Graphics/RedCamera.h"

namespace FLRenderer
{
float GetNearSceneFadeStart();
float GetFarSceneRange();
}

SunFlareEffect* SunFlareEffect::s_pInstance;

void SunFlareEffect::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new SunFlareEffect();
    }
}

SunSkyRenderable s_SunSkyRenderable;

static RedTexture* s_sampleTex;

static RedTexture* s_intensityTex;

static pcClearShader* s_pClearShader;

static pcSampleShader* s_pSampleShader;

static pcRedPrimitive* s_samplePoints;

static pcFlareShader* s_pFlareOutShader;

static pcFlareShader* s_pRingShader;

static pcFlareShader* s_pSunAndHaloShader;

static PblBox s_boundingBox(-3000.0f, -3000.0f, -3000.0f, 3000.0f, 3000.0f, 3000.0f);

struct FlareVertex
{
    PosXYZ pos;
    RedColor color;
    TexCoord uv;
};

struct FlareCompressedVertex
{
    CompressedPos pos;
    RedColor color;
    CompressedTexCoord uv;
};

struct SampleVertex
{
    PblVector4 pos;
    TexCoord uv;
};

template <class VERTEX, int RVF>
bool CreateTextures(RedTexture* pTexture, const PblVector3& vPosition, float fSize,
                    SunFlare::Rect& rect, bool bSunAndHalo);
template <class VERTEX, int RVF>
void RenderFlareOuts(RedTexture* pTexture, const PblVector3& vPosition, float fSize,
                     const SunFlare::Rect& rect, float fFlareOutSize, int iNumFlareOuts,
                     unsigned char initialAlpha);
template <class VERTEX>
void EmitRing(VERTEX*& pVertices, const PblVector3& vPosition, float, float, float, float,
              const RedColor&, const RedColor&, const RedColor&, int, float, float);

void SunFlareEffect::Init()
{
    s_sampleTex = new RedTexture(16, 16, D3DFMT_A8R8G8B8, 1, D3DUSAGE_RENDERTARGET,
                                 D3DPOOL_DEFAULT, 0);
    s_intensityTex = new RedTexture(2, 2, D3DFMT_A8R8G8B8, 1, D3DUSAGE_RENDERTARGET,
                                    D3DPOOL_DEFAULT, 0);
    s_pClearShader = (pcClearShader*)pcRedShader::Create(
        0x5c6e1222  , 0x203, 0, 0, 0x80000, RedColor::WHITE, RedColor::BLACK, 32.0f);

    if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_UNCOMPRESSED)
    {
        s_samplePoints = pcRedPrimitive::Create(D3DPT_POINTLIST, 2, 12, 256, 0, true);
        float* v = (float*)s_samplePoints->BeginVertexData();
        if (!v)
        {
            return;
        }
        for (int i = 0; i < 16; i++)
        {
            for (int j = 0; j < 16; j++)
            {
                v[0] = (float)i;
                v[1] = (float)j;
                v[2] = 0.0f;
                v += 3;
            }
        }
        s_samplePoints->EndVertexData();

        s_pFlareOutShader = (pcFlareShader*)pcRedShader::Create(
            kuiFlareShader, 0x282, 0, 0, 0x30000, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pSampleShader = (pcSampleShader*)pcRedShader::Create(
            kuiSampleShader, 2, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pSampleShader->SetInputTexture(s_sampleTex);
        s_pSampleShader->SetScale(1.0f / 120.0f);
        s_pSampleShader->SetOutputPosition(0.0f, 0.0f);
        s_pRingShader = (pcFlareShader*)pcRedShader::Create(
            kuiFlareShader, 0x282, 0, 0, 0x130040, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pRingShader->SetTexture(s_intensityTex);
        s_pSunAndHaloShader = (pcFlareShader*)pcRedShader::Create(
            kuiFlareShader, 0x82, 0, 0, 0x10040, RedColor::WHITE, RedColor::BLACK, 32.0f);
    }
    else
    {
        s_samplePoints = pcRedPrimitive::Create(D3DPT_POINTLIST, 0x9282, 8, 256, 0, true);
        s_samplePoints->m_bbox = PblBox(0.0f, 0.0f, 0.0f, 15.0f, 15.0f, 0.0f);
        CompressedPos::SetBoundingBox(PblBox(0.0f, 0.0f, 0.0f, 15.0f, 15.0f, 0.0f));
        CompressedPos* v = (CompressedPos*)s_samplePoints->BeginVertexData();
        if (!v)
        {
            return;
        }
        for (int i = 0; i < 16; i++)
        {
            for (int j = 0; j < 16; j++)
            {
                v->SetPos((float)i, (float)j, 0.0f);
                ++v;
            }
        }
        s_samplePoints->EndVertexData();

        s_pFlareOutShader = (pcFlareShader*)pcRedShader::Create(
            kuiFlareShader, 0x9282, 0, 0, 0x30000, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pSampleShader = (pcSampleShader*)pcRedShader::Create(
            kuiSampleShader, 0x1002, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pSampleShader->SetInputTexture(s_sampleTex);
        s_pSampleShader->SetScale(1.0f / 120.0f);
        s_pSampleShader->SetOutputPosition(0.0f, 0.0f);
        s_pRingShader = (pcFlareShader*)pcRedShader::Create(
            kuiFlareShader, 0x9282, 0, 0, 0x130040, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pRingShader->SetTexture(s_intensityTex);
        s_pSunAndHaloShader = (pcFlareShader*)pcRedShader::Create(
            kuiFlareShader, 0x1082, 0, 0, 0x10040, RedColor::WHITE, RedColor::BLACK, 32.0f);
    }

    s_SunSkyRenderable.Activate(0);
}

void SunFlareEffect::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}

void SunSkyRenderable::Render(int value)
{
    if (SunFlareEffect::s_pInstance)
    {
        SunFlareEffect::s_pInstance->RenderSky(value);
    }
}

RedColor ReadColor(const PblConfig::Data& data)
{
    RedColor color;
    color.r = data.GetUint8Arg(0);
    color.g = data.GetUint8Arg(1);
    color.b = data.GetUint8Arg(2);
    color.a = data.GetNumArgs() > 3 ? data.GetUint8Arg(3) : (unsigned char)0xff;
    return color;
}

FLEffectClass* SunFlareEffect::BuildClass(PblConfig& config) const
{
    SunFlare* pFlare = new SunFlare();
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0x3D7E6258u:
            pFlare->SetColor(ReadColor(data));
            break;
        case 0x23A0D95Cu:
            pFlare->SetSize(data.GetFloatArg(0));
            break;
        case 0x4D609778u:
            pFlare->SetFlareOutSize(data.GetFloatArg(0));
            break;
        case 0x9EBE759Fu:
        {
            RedColor color;
            color.r = data.GetUint8Arg(1);
            color.g = data.GetUint8Arg(2);
            color.b = data.GetUint8Arg(3);
            color.a = data.GetNumArgs() > 4 ? data.GetUint8Arg(4) : 0xff;
            pFlare->SetHaloInnerRing(data.GetFloatArg(0), color);
            break;
        }
        case 0x5671AC28u:
        {
            RedColor color;
            color.r = data.GetUint8Arg(1);
            color.g = data.GetUint8Arg(2);
            color.b = data.GetUint8Arg(3);
            color.a = data.GetNumArgs() > 4 ? data.GetUint8Arg(4) : 0xff;
            pFlare->SetHaloMiddleRing(data.GetFloatArg(0), color);
            break;
        }
        case 0x59B407CEu:
        {
            RedColor color;
            color.r = data.GetUint8Arg(1);
            color.g = data.GetUint8Arg(2);
            color.b = data.GetUint8Arg(3);
            color.a = data.GetNumArgs() > 4 ? data.GetUint8Arg(4) : 0xff;
            pFlare->SetHaloOutterRing(data.GetFloatArg(0), color);
            break;
        }
        case 0xB9BAA468u:
        {
            RedColor color;
            color.r = data.GetUint8Arg(0);
            color.g = data.GetUint8Arg(1);
            color.b = data.GetUint8Arg(2);
            color.a = data.GetNumArgs() > 3 ? data.GetUint8Arg(3) : 0xff;
            pFlare->SetSpikeColor(color);
            break;
        }
        case 0xACAAECACu:
            pFlare->SetSpikeSize(data.GetFloatArg(0));
            break;
        case 0xAD544418u:
        {
            float fPitch = data.GetFloatArg(0) * 0.017453292f;
            float fYaw = data.GetNumArgs() > 1 ? data.GetFloatArg(1) * 0.017453292f : 0.0f;
            float fSinPitch, fCosPitch;
            PblMath::SinCos(&fSinPitch, &fCosPitch, fPitch);
            PblVector3 v(fSinPitch, -fCosPitch, 0.0f);
            PblVector3 vDirection = RotateY(v, fYaw);
            pFlare->SetDirection(vDirection);
            if (!RedWater::IsSpecularDirectionSet())
            {
                RedWater::SetSpecularDirection(-vDirection);
            }
            break;
        }
        case 0xE3C8D91Eu:
            pFlare->SetFlareEnable(data.GetInt32Arg(0) != 0);
            break;
        case 0xE453BE48u:
            pFlare->SetNumFlareOuts(data.GetInt32Arg(0));
            break;
        }
    }
    pFlare->ActivateEffect();
    return 0;
}

void SunFlareEffect::Cleanup()
{
    if (s_samplePoints)
    {
        s_samplePoints->Release();
        s_samplePoints = 0;
    }
    delete s_sampleTex;
    delete s_intensityTex;
    if (s_pClearShader)
    {
        s_pClearShader->Release();
        s_pClearShader = 0;
    }
    if (s_pFlareOutShader)
    {
        s_pFlareOutShader->Release();
        s_pFlareOutShader = 0;
    }
    if (s_pSampleShader)
    {
        s_pSampleShader->Release();
        s_pSampleShader = 0;
    }
    if (s_pRingShader)
    {
        s_pRingShader->Release();
        s_pRingShader = 0;
    }
    if (s_pSunAndHaloShader)
    {
        s_pSunAndHaloShader->Release();
        s_pSunAndHaloShader = 0;
    }
    _List.Cleanup();
    s_SunSkyRenderable.Deactivate();
}

void SunFlareEffect::Render(int value)
{
    if (value & 0x200000)
    {
        return;
    }
    for (PblList<SunFlare>::Itor it = _List.Begin(); it != _List.End(); ++it)
    {
        it->_Render();
    }
}

void SunFlareEffect::RenderSky(unsigned int uiPass) const
{
    if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_UNCOMPRESSED)
    {
        for (PblList<SunFlare>::Itor it = _List.Begin(); it != _List.End(); ++it)
        {
            it->RenderSunAndHalo<FlareVertex, 642>(uiPass);
        }
    }
    else
    {
        for (PblList<SunFlare>::Itor it = _List.Begin(); it != _List.End(); ++it)
        {
            it->RenderSunAndHalo<FlareCompressedVertex, 37506>(uiPass);
        }
    }
}

void SunFlareEffect::SunFlareList::Cleanup()
{
    for (Itor it = Begin(); it != End(); ++it)
    {
        delete (SunFlare*)it;
    }
    Clear();
}

void SunFlareEffect::SunFlareList::Add(SunFlare* pFlare)
{
    PblList<SunFlare>::Add(&pFlare->_Node, pFlare);
}

void SunFlareEffect::SunFlareList::Remove(SunFlare* pFlare)
{
    PblList<SunFlare>::Remove(&pFlare->_Node);
}

FLEffectObject* SunFlare::BuildEffect()
{
    SunFlare* pFlare = new SunFlare(*this);
    pFlare->ActivateEffect();
    return pFlare;
}

bool SunFlare::IsEffectActive() const
{
    return _Node.IsInList();
}

void SunFlare::ActivateEffect()
{
    if (!IsEffectActive())
    {
        SunFlareEffect::s_pInstance->_List.Add(this);
        FLEffectObject::ActivateEffect();
    }
}

void SunFlare::DeactivateEffect()
{
    if (IsEffectActive())
    {
        SunFlareEffect::s_pInstance->_List.Remove(this);
        FLEffectObject::DeactivateEffect();
    }
}

SunFlare::SunFlare()
    : _fSize(1.0f)
    , _color(RedColor::WHITE)
    , _initialFlareOutAlpha(70)
    , _spikeColor(RedColor(255, 255, 0, 128))
    , _flareEnable(true)
{
    _sunHaloColor[0] = RedColor(255, 255, 0, 255);
    _sunHaloColor[1] = RedColor(255, 255, 0, 128);
    _sunHaloColor[2] = RedColor(255, 255, 0, 0);
    _sunHaloSize[0] = 0.0f;
    _sunHaloSize[1] = 5.0f;
    _sunHaloSize[2] = 40.0f;
    m_sunTex = new RedTexture(256, 256, D3DFMT_A8R8G8B8, 1, D3DUSAGE_RENDERTARGET,
                              D3DPOOL_DEFAULT, 0);
}

SunFlare::SunFlare(const SunFlare& that)
    : FLEffectClass()
    , FLEffectObject()
    , _fSize(that._fSize)
    , _color(that._color)
    , _fFlareOutSize(that._fFlareOutSize)
    , _iNumFlareOuts(that._iNumFlareOuts)
    , _flareEnable(that._flareEnable)
{
    m_sunTex = new RedTexture(256, 256, D3DFMT_A8R8G8B8, 1, D3DUSAGE_RENDERTARGET,
                              D3DPOOL_DEFAULT, 0);
}

SunFlare::~SunFlare()
{
    delete m_sunTex;
    DeactivateEffect();
}

const PblMatrix& SunFlare::GetMatrix() const
{
    float fDistance = GetDistance();
    PblVector3 vOffset(_vDirection.x * fDistance, _vDirection.y * fDistance,
                       _vDirection.z * fDistance);
    const PblVector3& vCamera = RedRenderer::GetCamera()->GetMatrix().GetTranslation();
    const_cast<SunFlare*>(this)->SetPosition(
        PblVector3(vCamera.x + vOffset.x, vCamera.y + vOffset.y, vCamera.z + vOffset.z));
    return m_mWorldMatrix;
}

const PblVector3& SunFlare::GetPosition() const
{
    float fDistance = GetDistance();
    PblVector3 vOffset(_vDirection.x * fDistance, _vDirection.y * fDistance,
                       _vDirection.z * fDistance);
    const PblVector3& vCamera = RedRenderer::GetCamera()->GetMatrix().GetTranslation();
    const_cast<SunFlare*>(this)->SetPosition(
        PblVector3(vCamera.x + vOffset.x, vCamera.y + vOffset.y, vCamera.z + vOffset.z));
    return m_mWorldMatrix.GetTranslation();
}

float SunFlare::GetSize() const
{
    float fZoom = RedRenderer::GetCamera()->GetZoom();
    return GetDistance() * _fSize * 0.00833f / fZoom;
}

float SunFlare::GetDistance()
{
    float fDistance;
    if (FLRenderer::GetFarSceneRange() > FLRenderer::GetNearSceneFadeStart())
    {
        fDistance = FLRenderer::GetFarSceneRange() * 0.9f;
    }
    else
    {
        float fNear, fFar, fWidth, fHeight;
        RedRenderer::GetCamera()->GetFrustum(fNear, fFar, fWidth, fHeight);
        fDistance = fFar * 0.9f;
    }
    if (fDistance > 2000.0f)
    {
        fDistance = 2000.0f;
    }
    return fDistance;
}

void sub_42E960()
{
}

void SunFlare::_Render() const
{
    if (!_flareEnable)
    {
        return;
    }
    const PblVector3& vAxis = RedRenderer::GetCamera()->GetMatrix().GetZAxis();
    if (DotProduct(_vDirection, vAxis) > 0.0f)
    {
        return;
    }

    float fDistance = GetDistance();
    const PblVector3 vOffset = _vDirection * fDistance;
    const PblVector3& vCamera = RedRenderer::GetCamera()->GetMatrix().GetTranslation();
    PblVector3 vPosition = vCamera + vOffset;
    {
        PblVector3 vView;
        D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vView), reinterpret_cast<const D3DXVECTOR3*>(&vPosition), reinterpret_cast<const D3DXMATRIX*>(&RedRenderer::GetCamera()->GetMatrixInverse()));
        vPosition = vView;
    }

    float fSize = _fSize * fDistance * 0.00833f / RedRenderer::GetCamera()->GetZoom();
    float fFlareOutSize = _fFlareOutSize * fDistance * 0.00833f;
    Rect rect;
    if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_UNCOMPRESSED)
    {
        if (!CreateTextures<FlareVertex, 642>(m_sunTex, vPosition, fSize, rect, false))
        {
            return;
        }
        RenderFlareOuts<FlareVertex, 642>(m_sunTex, vPosition, fSize, rect, fFlareOutSize,
                                          _iNumFlareOuts, _initialFlareOutAlpha);
        RenderSunRings<FlareVertex, 642>(vPosition, fSize, 0.0f, 0.0f);
    }
    else
    {
        if (!CreateTextures<FlareCompressedVertex, 37506>(m_sunTex, vPosition, fSize, rect, false))
        {
            return;
        }
        RenderFlareOuts<FlareCompressedVertex, 37506>(m_sunTex, vPosition, fSize, rect,
                                                      fFlareOutSize, _iNumFlareOuts,
                                                      _initialFlareOutAlpha);
        RenderSunRings<FlareCompressedVertex, 37506>(vPosition, fSize, 0.0f, 0.0f);
    }
}

template <class VERTEX, int RVF>
void SunFlare::RenderSunAndHalo(unsigned int uiPass) const
{
    const PblVector3& vAxis = RedRenderer::GetCamera()->GetMatrix().GetZAxis();
    if (DotProduct(_vDirection, vAxis) > 0.0f)
    {
        return;
    }

    float fDistance = GetDistance();
    PblVector3 vPosition = RedRenderer::GetCamera()->GetMatrix().GetTranslation()
        + _vDirection * fDistance;
    vPosition = RedRenderer::GetCamera()->GetMatrixInverse().ApplyTransform(vPosition);

    const float fScale = fDistance * 0.00833f;
    const float fSize = _fSize * fScale / RedRenderer::GetCamera()->GetZoom();
    if (!(uiPass & 0x200000))
    {
        Rect rect;
        CreateTextures<VERTEX, RVF>(m_sunTex, vPosition, fSize, rect, true);
    }

    pcRedVertexBuffer* pBuffer = pcRedVertexBuffer::Create(300, sizeof(VERTEX), false, true);
    CompressedPos::SetBoundingBox(s_boundingBox);
    unsigned int uiStart;
    VERTEX* pBase = (VERTEX*)pBuffer->Lock(300, uiStart);
    VERTEX* pVertices = pBase;
    EmitRing(pVertices, vPosition, 0.0f, _sunHaloSize[0] * fScale, _sunHaloSize[1] * fScale,
             _sunHaloSize[2] * fScale, _sunHaloColor[0], _sunHaloColor[1], _sunHaloColor[2], 30,
             0.0f, 0.0f);
    if (_flareEnable)
    {
        EmitRing(pVertices, vPosition, 0.0f, 0.0f, 0.0f, fSize, _color, _color, _color, 30, 0.0f,
                 0.0f);
    }
    const int iNumVertices = pVertices - pBase;
    pBuffer->Unlock();

    pcRedPrimitive* pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, iNumVertices - 2, RVF,
                                                        iNumVertices, uiStart, pBuffer, 0, 0);
    pPrimitive->m_bbox = s_boundingBox;
    RedRenderer::pcRenderPrimitive(pPrimitive, s_pSunAndHaloShader,
                                   RedRenderer::GetCamera()->GetMatrix(), RedColor::WHITE, 0x200, 0, 0, 0);
    pBuffer->Release();
    pPrimitive->Release();
}

template <class VERTEX, int RVF>
bool CreateTextures(RedTexture* pTexture, const PblVector3& vPosition, float fSize,
                    SunFlare::Rect& rect, bool bSunAndHalo)
{
    if (bSunAndHalo && FLRenderer::GetNearSceneFadeStart() >= FLRenderer::GetFarSceneRange())
    {
        return false;
    }

    PblVector3 corner(vPosition.x - fSize, vPosition.y - fSize, vPosition.z);
    const PblVector3 vMin = RedRenderer::TransformCameraPointToScreenSpace(corner);
    corner.Set(vPosition.x + fSize, vPosition.y + fSize, vPosition.z);
    const PblVector3 vMax = RedRenderer::TransformCameraPointToScreenSpace(corner);
    float viewMinX, viewMinY, viewMaxX, viewMaxY;
    RedRenderer::pcGetViewportExtents(viewMinX, viewMinY, viewMaxX, viewMaxY);
    if (viewMinX >= vMax.x || vMin.x >= viewMaxX || viewMinY >= vMin.y ||
        vMax.y >= viewMaxY)
    {
        return false;
    }

    const float sourceWidth = vMax.x - vMin.x;
    const float sourceHeight = vMin.y - vMax.y;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    if (bSunAndHalo)
    {
        IDirect3DSurface9* pBack;
        IDirect3DSurface9* pSky;
        RedRenderer::pcGetDevice()->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBack);
        ((IDirect3DTexture9*)RedRenderer::pcGetBuffer(PC_BUFFER_SKY)->pcGetD3DTexture())->GetSurfaceLevel(0, &pSky);
        D3DSURFACE_DESC backDesc, skyDesc;
        pBack->GetDesc(&backDesc);
        pSky->GetDesc(&skyDesc);
        pBack->Release();
        pSky->Release();
        if (backDesc.Width != skyDesc.Width)
        {
            scaleX = (float)backDesc.Width / (float)skyDesc.Width;
        }
        if (backDesc.Height != skyDesc.Height)
        {
            scaleY = (float)backDesc.Height / (float)skyDesc.Height;
        }
    }
    if (sourceWidth > (float)pTexture->GetWidth() || sourceHeight > (float)pTexture->GetHeight())
    {
        if (sourceWidth > sourceHeight)
        {
            scaleX *= (float)pTexture->GetWidth() / sourceWidth;
        }
        else
        {
            scaleY *= (float)pTexture->GetHeight() / sourceHeight;
        }
    }
    float destWidth = sourceWidth * scaleX;
    float destHeight = sourceHeight * scaleY;
    float destMinX = 0.0f, destMinY = 0.0f;
    float minX = vMin.x, maxX = vMax.x, minY = vMax.y, maxY = vMin.y;
    if (viewMinX > minX) { destMinX = (viewMinX - minX) * scaleX; minX = viewMinX; }
    if (maxX > viewMaxX) { destWidth -= (maxX - viewMaxX) * scaleX; maxX = viewMaxX; }
    if (viewMinY > minY) { destMinY = (viewMinY - minY) * scaleY; minY = viewMinY; }
    if (maxY > viewMaxY) { destHeight -= (maxY - viewMaxY) * scaleY; maxY = viewMaxY; }
    RECT source = { (int)minX, (int)minY, (int)maxX, (int)maxY };
    RECT dest = { (int)destMinX, (int)destMinY, (int)destWidth, (int)destHeight };
    if (source.left >= source.right || source.top >= source.bottom ||
        dest.left >= dest.right || dest.top >= dest.bottom)
    {
        return false;
    }

    rect.minX = 0.0f; rect.minY = 0.0f;
    rect.maxX = sourceWidth * scaleX / (float)pTexture->GetWidth();
    rect.maxY = sourceHeight * scaleY / (float)pTexture->GetHeight();

    pcRedPrimitive* pClear = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 515, sizeof(SampleVertex), 4, 0, false);
    SampleVertex* pClearV = (SampleVertex*)pClear->BeginVertexData();
    if (!pClearV)
    {
        return false;
    }
    const float x0 = minX - 2.0f, x1 = maxX + 2.0f;
    const float y0 = minY - 2.0f, y1 = maxY + 2.0f;
    pClearV[0].pos.Set(x0, y0, 0.0f, 1.0f);
    pClearV[1].pos.Set(x0, y1, 0.0f, 1.0f);
    pClearV[2].pos.Set(x1, y0, 0.0f, 1.0f);
    pClearV[3].pos.Set(x1, y1, 0.0f, 1.0f);
    pClear->EndVertexData();
    RedColor transparent = { 0, 0, 0, 0 };
    RedRenderer::pcRenderPrimitive(pClear, s_pClearShader,
                                   gMatrixIdentity, transparent, 0x200, 0, 0, 0);
    pClear->Release();

    pcRedPrimitive* pDisc = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, RVF,
                                                   sizeof(VERTEX), 42, 0, false);
    pDisc->SetBoundingBox(s_boundingBox);
    CompressedPos::SetBoundingBox(s_boundingBox);
    VERTEX* pDiscV = (VERTEX*)pDisc->BeginVertexData();
    if (!pDiscV)
    {
        return false;
    }
    for (int i = 0; i <= 20; ++i)
    {
        float s, c;
        PblMath::SinCos(&s, &c, (float)i * 6.2831855f / 20.0f);
        PblVector3 vSegPos = vPosition + PblVector3(c * fSize, s * fSize, 0.0f);
        pDiscV[2 * i].pos.SetPos(vPosition.x, vPosition.y, vPosition.z);
        pDiscV[2 * i].color = RedColor::WHITE;
        pDiscV[2 * i + 1].pos.SetPos(vSegPos.x, vSegPos.y, vSegPos.z);
        pDiscV[2 * i + 1].color = RedColor::WHITE;
    }
    pDisc->EndVertexData();
    RedRenderer::pcRenderPrimitive(pDisc, s_pSunAndHaloShader,
                                   RedRenderer::GetCamera()->GetMatrix(), RedColor(RedColor::BLACK, 255), 0x200, 0, 0, 0);
    pDisc->Release();

    if (!bSunAndHalo && FLRenderer::GetFarSceneRange() > FLRenderer::GetNearSceneFadeStart())
    {
        pcRedPrimitive* pFade = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 515, sizeof(SampleVertex), 4, 0, false);
        SampleVertex* pFadeV = (SampleVertex*)pFade->BeginVertexData();
        if (!pFadeV)
        {
            return false;
        }
        pFadeV[0].pos.Set(vMin.x, vMax.y, 0.0f, 1.0f);
        pFadeV[0].uv.SetUV(rect.minX, rect.minY);
        pFadeV[1].pos.Set(vMin.x, vMin.y, 0.0f, 1.0f);
        pFadeV[1].uv.SetUV(rect.minX, rect.maxY);
        pFadeV[2].pos.Set(vMax.x, vMax.y, 0.0f, 1.0f);
        pFadeV[2].uv.SetUV(rect.maxX, rect.minY);
        pFadeV[3].pos.Set(vMax.x, vMin.y, 0.0f, 1.0f);
        pFadeV[3].uv.SetUV(rect.maxX, rect.maxY);
        pFade->EndVertexData();
        s_pClearShader->SetBlendMode(pcClearShader::BLENDMODE_MODULATE);
        s_pClearShader->m_pTex = pTexture;
        RedRenderer::pcRenderPrimitive(pFade, s_pClearShader,
                                       gMatrixIdentity, RedColor::WHITE, 0x200, 0, 0, 0);
        pFade->Release();
        s_pClearShader->SetBlendMode(pcClearShader::BLENDMODE_NONE);
        s_pClearShader->m_pTex = 0;
    }

    if (bSunAndHalo || FLRenderer::GetNearSceneFadeStart() >= FLRenderer::GetFarSceneRange())
    {
        RedTexture* pOld = RedRenderer::pcGetRenderTarget();
        IDirect3DSurface9* pDepth = RedRenderer::pcGetDepthTarget();
        RedViewport viewport;
        RedRenderer::pcGetViewport(viewport);
        R0SunTexNote(pTexture->pcGetD3DTexture());
        RedRenderer::pcSetRenderTarget(pTexture, pDepth);
        RedColor clearColor(RedColor::BLACK, 0);
        RedRenderer::pcClear(1, clearColor, 1.0f, 0);
        RedRenderer::pcSetRenderTarget(pOld, pDepth);
        RedRenderer::pcSetViewport(viewport);
    }

    IDirect3DSurface9* pSource;
    IDirect3DSurface9* pSun;
    IDirect3DSurface9* pSample;
    RedRenderer::pcGetDevice()->GetRenderTarget(0, &pSource);
    ((IDirect3DTexture9*)pTexture->pcGetD3DTexture())->GetSurfaceLevel(0, &pSun);
    ((IDirect3DTexture9*)s_sampleTex->pcGetD3DTexture())->GetSurfaceLevel(0, &pSample);
    RedRenderer::pcGetDevice()->StretchRect(pSource, &source, pSun, &dest, D3DTEXF_NONE);
    if (!bSunAndHalo)
    {
        RECT sampleDest = { 0, 0, 16, 16 };
        RedRenderer::pcGetDevice()->StretchRect(pSource, &source, pSample, &sampleDest,
                                                D3DTEXF_NONE);
    }
    pSource->Release(); pSun->Release(); pSample->Release();
    if (!bSunAndHalo)
    {
        RedTexture* pOld = RedRenderer::pcGetRenderTarget();
        IDirect3DSurface9* pDepth = RedRenderer::pcGetDepthTarget();
        RedViewport viewport;
        RedRenderer::pcGetViewport(viewport);
        RedRenderer::pcSetRenderTarget(s_intensityTex, 0);
        RedColor clearColor(RedColor::BLACK, 0);
        RedRenderer::pcClear(1, clearColor, 1.0f, 0);
        if (g_r0HaloProbe)
        {
            const PblMatrix& mCam = RedRenderer::GetCamera()->GetMatrix();
            const PblVector3 w = mCam.ApplyTransform(vPosition); const float wp[3] = { w.x, w.y, w.z };
            int iRays = -1; float fHit = 0.0f; const long rc[4] = { source.left, source.top, source.right, source.bottom };
            if (R0FlareFrame() % g_r0HaloProbe == 0)
            {
                iRays = 0; CollisionObject* pHit = 0;
                fHit = CollisionManager::RayHit(mCam.GetTranslation(), w, pHit, 0, 0, 0, COLL_STATIC | COLL_TERRAIN | COLL_RIGID | COLL_ASTEROID | COLL_ATTACHED, false);
                for (int r = 0; r < 25; ++r)
                    if (!CollisionManager::RayTest(mCam.GetTranslation(), mCam.ApplyTransform(PblVector3(vPosition.x + fSize * ((r % 5) - 2) * 0.35f, vPosition.y + fSize * ((r / 5) - 2) * 0.35f, vPosition.z)), 0, 0, COLL_STATIC | COLL_TERRAIN | COLL_RIGID | COLL_ASTEROID | COLL_ATTACHED)) ++iRays;
            }
            R0HaloPush(s_intensityTex->m_pTexture, -1, 0, iRays, 0xFF000000, wp, vPosition.z, fSize, fHit, rc);
        }
        R0FlareSample(s_sampleTex->m_pTexture, s_intensityTex->m_pTexture, 0, 0, 0, 0);
        RedRenderer::pcSetRenderTarget(pOld, pDepth);
        RedRenderer::pcSetViewport(viewport);
    }
    return true;
}

template bool CreateTextures<FlareVertex, 642>(RedTexture*, const PblVector3&, float,
                                                SunFlare::Rect&, bool);
template bool CreateTextures<FlareCompressedVertex, 37506>(RedTexture*, const PblVector3&,
                                                             float, SunFlare::Rect&, bool);

template <class VERTEX, int RVF>
void RenderFlareOuts(RedTexture* pTexture, const PblVector3& vPosition, float fSize,
                     const SunFlare::Rect& rect, float fFlareOutSize, int iNumFlareOuts,
                     unsigned char initialAlpha)
{
    pcRedVertexBuffer* pBuffer = pcRedVertexBuffer::Create(6 * iNumFlareOuts,
                                                            sizeof(VERTEX), false, true);
    CompressedPos::SetBoundingBox(s_boundingBox);
    unsigned int startVertex;
    VERTEX* pBase = (VERTEX*)pBuffer->Lock(6 * iNumFlareOuts, startVertex);
    VERTEX* pVertex = pBase;
    float size = fSize;
    float step = (fFlareOutSize - fSize) / (float)iNumFlareOuts;
    RedColor color(RedColor::WHITE, initialAlpha);
    for (int i = 0; i < iNumFlareOuts; ++i)
    {
        size += step;
        float fade = 1.0f - (float)i / (float)iNumFlareOuts;
        color.a = (unsigned char)(int)((float)initialAlpha * fade * fade * fade);
        if (color.a < 3)
        {
            break;
        }
        pVertex[0].pos.SetPos(vPosition.x - size, vPosition.y - size, vPosition.z);
        pVertex[0].uv.SetUV(rect.minX, rect.maxY);
        pVertex[0].color = color;
        pVertex[1].pos.SetPos(vPosition.x + size, vPosition.y - size, vPosition.z);
        pVertex[1].uv.SetUV(rect.maxX, rect.maxY);
        pVertex[1].color = color;
        pVertex[2].pos.SetPos(vPosition.x + size, vPosition.y + size, vPosition.z);
        pVertex[2].uv.SetUV(rect.maxX, rect.minY);
        pVertex[2].color = color;
        pVertex[3].pos.SetPos(vPosition.x - size, vPosition.y - size, vPosition.z);
        pVertex[3].uv.SetUV(rect.minX, rect.maxY);
        pVertex[3].color = color;
        pVertex[4].pos.SetPos(vPosition.x + size, vPosition.y + size, vPosition.z);
        pVertex[4].uv.SetUV(rect.maxX, rect.minY);
        pVertex[4].color = color;
        pVertex[5].pos.SetPos(vPosition.x - size, vPosition.y + size, vPosition.z);
        pVertex[5].uv.SetUV(rect.minX, rect.minY);
        pVertex[5].color = color;
        pVertex += 6;
    }
    const unsigned int vertexCount = pVertex - pBase;
    pBuffer->Unlock();
    pcRedPrimitive* pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLELIST,
                                                         vertexCount / 3, RVF, vertexCount,
                                                         startVertex, pBuffer, 0, 0);
    pPrimitive->m_bbox = s_boundingBox;
    s_pFlareOutShader->SetTexture(pTexture);
    RedRenderer::pcRenderPrimitive(pPrimitive, s_pFlareOutShader,
                                   RedRenderer::GetCamera()->GetMatrix(), RedColor::WHITE, 0x200, 0, 0, 0);
    pBuffer->Release();
    pPrimitive->Release();
}

template void RenderFlareOuts<FlareVertex, 642>(RedTexture*, const PblVector3&, float,
                                                const SunFlare::Rect&, float, int, unsigned char);
template void RenderFlareOuts<FlareCompressedVertex, 37506>(RedTexture*, const PblVector3&,
                                                             float, const SunFlare::Rect&, float,
                                                             int, unsigned char);

template <class VERTEX, int RVF>
void SunFlare::RenderSunRings(const PblVector3& vPosition, float fSize, float fTexU,
                             float fTexV) const
{
    pcRedVertexBuffer* pBuffer = pcRedVertexBuffer::Create(700, sizeof(VERTEX), false, true);
    CompressedPos::SetBoundingBox(s_boundingBox);
    unsigned int uiStart;
    VERTEX* pBase = (VERTEX*)pBuffer->Lock(700, uiStart);
    VERTEX* pVertices = pBase;
    EmitSunRings(pVertices, vPosition, fSize, fTexU, fTexV);
    const int iNumVertices = pVertices - pBase;
    pBuffer->Unlock();
    pcRedPrimitive* pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP,
        iNumVertices - 2, RVF, iNumVertices, uiStart, pBuffer, 0, 0);
    pPrimitive->m_bbox = s_boundingBox;
    RedRenderer::pcRenderPrimitive(pPrimitive, s_pRingShader,
                                   RedRenderer::GetCamera()->GetMatrix(), RedColor::WHITE, 0x200, 0, 0, 0);
    pBuffer->Release();
    pPrimitive->Release();
}

template void SunFlare::RenderSunRings<FlareVertex, 642>(const PblVector3&, float, float, float) const;
template void SunFlare::RenderSunRings<FlareCompressedVertex, 37506>(const PblVector3&, float, float, float) const;

template <class VERTEX>
void EmitRing(VERTEX*& pVertices, const PblVector3& vPosition, float fAngle,
              float fInnerRadius, float fMiddleRadius, float fOuterRadius,
              const RedColor& innerColor, const RedColor& middleColor,
              const RedColor& outerColor, int iSegments, float fU, float fV)
{
    float fSin, fCos;
    PblMath::SinCos(&fSin, &fCos, fAngle);
    PblVector3 tempPos = vPosition + PblVector3(fCos * fInnerRadius, fSin * fInnerRadius, 0.0f);
    pVertices->pos.SetPos(tempPos.x, tempPos.y, tempPos.z);
    ++pVertices;
    for (int i = 0; i <= iSegments; ++i)
    {
        PblMath::SinCos(&fSin, &fCos, (float)i * 6.2831855f / (float)iSegments + fAngle);
        PblVector3 vSegPos[3] = {
            vPosition + PblVector3(fCos * fInnerRadius, fSin * fInnerRadius, 0.0f),
            vPosition + PblVector3(fCos * fMiddleRadius, fSin * fMiddleRadius, 0.0f),
            vPosition + PblVector3(fCos * fOuterRadius, fSin * fOuterRadius, 0.0f)
        };
        pVertices[0].pos.SetPos(vSegPos[0].x, vSegPos[0].y, vSegPos[0].z);
        pVertices[0].uv.SetUV(fU, fV);
        pVertices[0].color = innerColor;
        pVertices[1].pos.SetPos(vSegPos[1].x, vSegPos[1].y, vSegPos[1].z);
        pVertices[1].uv.SetUV(fU, fV);
        pVertices[1].color = middleColor;
        if (i == 0)
        {
            pVertices[2 * iSegments + 2].pos.SetPos(vSegPos[1].x, vSegPos[1].y, vSegPos[1].z);
            pVertices[2 * iSegments + 2].uv.SetUV(fU, fV);
            pVertices[2 * iSegments + 2].color = middleColor;
        }
        pVertices[2 * iSegments + 3].pos.SetPos(vSegPos[1].x, vSegPos[1].y, vSegPos[1].z);
        pVertices[2 * iSegments + 3].uv.SetUV(fU, fV);
        pVertices[2 * iSegments + 3].color = middleColor;
        pVertices[2 * iSegments + 4].pos.SetPos(vSegPos[2].x, vSegPos[2].y, vSegPos[2].z);
        pVertices[2 * iSegments + 4].uv.SetUV(fU, fV);
        pVertices[2 * iSegments + 4].color = outerColor;
        pVertices += 2;
    }
    pVertices += 2 * iSegments + 3;
    PblMath::SinCos(&fSin, &fCos, fAngle);
    tempPos = vPosition + PblVector3(fCos * fOuterRadius, fSin * fOuterRadius, 0.0f);
    pVertices->pos.SetPos(tempPos.x, tempPos.y, tempPos.z);
    ++pVertices;
}

template void EmitRing<FlareVertex>(FlareVertex*&, const PblVector3&, float,
                        float, float, float, const RedColor&, const RedColor&,
                        const RedColor&, int, float, float);

template void EmitRing<FlareCompressedVertex>(FlareCompressedVertex*&, const PblVector3&, float,
                        float, float, float, const RedColor&, const RedColor&,
                        const RedColor&, int, float, float);

template <class VERTEX>
void SunFlare::EmitSunRings(VERTEX*& pVertices, const PblVector3& vPosition,
                             float radius, float fTexU, float fTexV) const
{
    const PblMatrix& projection = RedRenderer::GetProjectionMatrix();
    radius = GetDistance();
    const float fScale = radius * 0.0037f;
    unsigned char maxColor = (unsigned char)Max((int)_color.g, (int)_color.r);
    maxColor = (unsigned char)Max((int)_color.b, (int)maxColor);
    const float fDepthInv = 1.0f / vPosition.z;
    const float fProjX = projection.m[0][0] * vPosition.x * fDepthInv;
    const float fProjY = projection.m[1][1] * vPosition.y * fDepthInv;
    float fForeshorten = 1.0f - (fProjX * fProjX + fProjY * fProjY) * 0.5f;
    if (fForeshorten < 0.0f)
    {
        fForeshorten = 0.0f;
    }

    const unsigned char alpha = (unsigned char)PblMath::Round((float)maxColor * fForeshorten);
    const float fSpikeScale = _spikeSize * fScale;
    const float fAngle = (vPosition.y * 6.2831855f + vPosition.x * 3.1415927f)
                         / vPosition.z + fSpikeScale * 3.1415927f * 0.33333001f;
    float fSin[2], fCos[2];
    PblMath::SinCos(&fSin[0], &fCos[0], fAngle);
    PblMath::SinCos(&fSin[1], &fCos[1], 1.0471871f - fAngle);
    const float r = ((fForeshorten + 1.0f) * (float)maxColor * 0.5f * 0.05f * 0.1f)
                    * fSpikeScale;
    PblVector3 vVert[6] = {
        vPosition + PblVector3(fCos[0] * r, fSin[0] * (r * 2.0f), 0.0f),
        vPosition + PblVector3((fCos[0] * -0.5f - fSin[0] * 0.866f) * r,
                                     (fCos[0] * 0.866f - fSin[0] * 0.5f) * (r * 2.0f), 0.0f),
        vPosition + PblVector3((fCos[0] * -0.5f - fSin[0] * -0.866f) * r,
                                     (fSin[0] * -0.5f - fCos[0] * 0.866f) * (r * 2.0f), 0.0f),
        vPosition + PblVector3(fCos[1] * (r * 2.5f), fSin[1] * r, 0.0f),
        vPosition + PblVector3((fCos[1] * -0.5f - fSin[1] * 0.866f) * (r * 2.5f),
                                     (fCos[1] * 0.866f - fSin[1] * 0.5f) * r, 0.0f),
        vPosition + PblVector3((fCos[1] * -0.5f - fSin[1] * -0.866f) * (r * 2.5f),
                                     (fSin[1] * -0.5f - fCos[1] * 0.866f) * r, 0.0f)
    };

    const RedColor clear(0, 0, 0, 0);
    const RedColor& spike = _spikeColor;
    pVertices[0].pos.SetPos(vVert[0].x, vVert[0].y, vVert[0].z);
    pVertices[0].uv.SetUV(fTexU, fTexV);
    pVertices[0].color = clear;
    pVertices[1].pos.SetPos(vVert[1].x, vVert[1].y, vVert[1].z);
    pVertices[1].uv.SetUV(fTexU, fTexV);
    pVertices[1].color = clear;
    pVertices[2].pos.SetPos(vPosition.x, vPosition.y, vPosition.z);
    pVertices[2].uv.SetUV(fTexU, fTexV);
    pVertices[2].color = spike;
    pVertices[3].pos.SetPos(vVert[2].x, vVert[2].y, vVert[2].z);
    pVertices[3].uv.SetUV(fTexU, fTexV);
    pVertices[3].color = clear;
    pVertices[4].pos.SetPos(vVert[0].x, vVert[0].y, vVert[0].z);
    pVertices[4].uv.SetUV(fTexU, fTexV);
    pVertices[4].color = clear;
    pVertices[5] = pVertices[4];
    pVertices[6].pos.SetPos(vVert[3].x, vVert[3].y, vVert[3].z);
    pVertices[6].uv.SetUV(fTexU, fTexV);
    pVertices[6].color = clear;
    pVertices[7] = pVertices[6];
    pVertices[8].pos.SetPos(vVert[4].x, vVert[4].y, vVert[4].z);
    pVertices[8].uv.SetUV(fTexU, fTexV);
    pVertices[8].color = clear;
    pVertices[9].pos.SetPos(vPosition.x, vPosition.y, vPosition.z);
    pVertices[9].uv.SetUV(fTexU, fTexV);
    pVertices[9].color = spike;
    pVertices[10].pos.SetPos(vVert[5].x, vVert[5].y, vVert[5].z);
    pVertices[10].uv.SetUV(fTexU, fTexV);
    pVertices[10].color = clear;
    pVertices[11].pos.SetPos(vVert[3].x, vVert[3].y, vVert[3].z);
    pVertices[11].uv.SetUV(fTexU, fTexV);
    pVertices[11].color = clear;
    pVertices[12] = pVertices[11];
    pVertices += 13;

    const RedCamera* pCamera = RedRenderer::GetCamera();
    const float fThreshold = PblMath::Cos(pCamera->GetFOV() * 0.5f);
    const PblVector3& cameraAxis = pCamera->GetMatrix().GetZAxis();
    float facing = -DotProduct(cameraAxis, _vDirection);
    if (facing < 0.0f)
    {
        facing = fThreshold;
    }
    float fade = (facing - fThreshold) / (1.0f - fThreshold);
    if (fade < 0.0f)
    {
        fade = 0.0f;
    }

    static float factor = fScale * 35.0f;
    static unsigned char a1;
    const RedColor whiteInner = RedColor(255, 255, 255,
        (unsigned char)(int)((float)a1 * fade));
    const RedColor whiteMiddle = RedColor(255, 255, 255,
        (unsigned char)(int)(fade * 72.0f));
    const RedColor whiteOuter = RedColor(255, 255, 255, 0);
    EmitRing(pVertices, vPosition, 0.0f, 0.0f, fade * factor,
             fade * 3.0f * factor, whiteInner, whiteMiddle, whiteOuter,
             30, fTexU, fTexV);

    vVert[0].x = vPosition.x * -0.30000001f;
    vVert[0].y = vPosition.y * -0.30000001f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.015f, vPosition.z * 0.02f,
             RedColor(27, 54, 13, alpha),
             RedColor(13, 27, 13, alpha),
             RedColor(13, 27, 27, 0),
             6, fTexU, fTexV);

    vVert[0].x = vPosition.x * -0.34f;
    vVert[0].y = vPosition.y * -0.34f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.0049999999f, vPosition.z * 0.0099999998f,
             RedColor(108, 54, 54, alpha),
             RedColor(54, 54, 54, alpha),
             RedColor(54, 54, 108, 0),
             5, fTexU, fTexV);

    vVert[0].x = vPosition.x * -0.5f;
    vVert[0].y = vPosition.y * -0.5f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, vPosition.z * fForeshorten * 0.059999999f,
             vPosition.z * (fForeshorten + 1.0f) * 0.082500003f, vPosition.z * (fForeshorten + 1.0f) * 0.1f,
             RedColor(27, 13, 54, 0),
             RedColor(20, 27, 10, alpha),
             RedColor(54, 13, 0, 0),
             20, fTexU, fTexV);

    vVert[0].x = vPosition.x * -0.77499998f;
    vVert[0].y = vPosition.y * -0.77499998f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.0099999998f, vPosition.z * 0.02f,
             RedColor(13, 20, 13, alpha),
             RedColor(13, 20, 13, alpha),
             RedColor(13, 20, 13, 0),
             6, fTexU, fTexV);

    vVert[0].x = vPosition.x * -0.82499999f;
    vVert[0].y = vPosition.y * -0.82499999f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.02f, vPosition.z * 0.039999999f,
             RedColor(20, 34, 20, alpha),
             RedColor(20, 34, 20, alpha),
             RedColor(20, 34, 20, 0),
             8, fTexU, fTexV);

    vVert[0].x = vPosition.x * -0.89499998f;
    vVert[0].y = vPosition.y * -0.89499998f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.01825f, vPosition.z * 0.037500001f,
             RedColor(20, 34, 20, alpha),
             RedColor(20, 34, 20, alpha),
             RedColor(27, 40, 27, 0),
             8, fTexU, fTexV);

    vVert[0].x = vPosition.x * -0.94999999f;
    vVert[0].y = vPosition.y * -0.94999999f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.015f, vPosition.z * 0.029999999f,
             RedColor(13, 20, 13, alpha),
             RedColor(13, 20, 13, alpha),
             RedColor(13, 20, 13, 0),
             7, fTexU, fTexV);

    vVert[0].x = vPosition.x * 0.30000001f;
    vVert[0].y = vPosition.y * 0.30000001f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.0040000002f, vPosition.z * 0.0080000004f,
             RedColor(136, 68, 27, alpha),
             RedColor(108, 68, 13, alpha),
             RedColor(0, 0, 0, alpha),
             5, fTexU, fTexV);

    vVert[0].x = vPosition.x * 0.2f;
    vVert[0].y = vPosition.y * 0.2f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.025f, vPosition.z * 0.039999999f,
             RedColor(68, 0, 0, alpha),
             RedColor(54, 13, 0, alpha),
             RedColor(0, 0, 0, alpha),
             6, fTexU, fTexV);

    vVert[0].x = vPosition.x * 0.125f;
    vVert[0].y = vPosition.y * 0.125f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.015f, vPosition.z * 0.025f,
             RedColor(61, 54, 0, alpha),
             RedColor(27, 54, 0, alpha),
             RedColor(0, 0, 0, alpha),
             6, fTexU, fTexV);

    vVert[0].x = vPosition.x * 1.7f;
    vVert[0].y = vPosition.y * 1.7f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.015f, vPosition.z * 0.02f,
             RedColor(0, 13, 81, alpha),
             RedColor(0, 0, 68, alpha),
             RedColor(0, 0, 68, 0),
             6, fTexU, fTexV);

    vVert[0].x = vPosition.x * 1.53f;
    vVert[0].y = vPosition.y * 1.53f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.0145f, vPosition.z * 0.0175f,
             RedColor(34, 0, 81, alpha),
             RedColor(0, 0, 68, alpha),
             RedColor(0, 0, 68, 0),
             5, fTexU, fTexV);

    vVert[0].x = vPosition.x * 1.62f;
    vVert[0].y = vPosition.y * 1.62f;
    vVert[0].z = vPosition.z;
    EmitRing(pVertices, vVert[0], 0.0f, 0.0f,
             vPosition.z * 0.02f, vPosition.z * 0.022500001f,
             RedColor(20, 27, 68, alpha),
             RedColor(13, 20, 54, alpha),
             RedColor(0, 0, 0, 0),
             7, fTexU, fTexV);
}

template void SunFlare::EmitSunRings<FlareVertex>(FlareVertex*&, const PblVector3&,
                                                     float, float, float) const;

template void SunFlare::EmitSunRings<FlareCompressedVertex>(FlareCompressedVertex*&,
                                                               const PblVector3&, float,
                                                               float, float) const;

extern "C" { int g_r0NoSunOrder = 0; }
extern "C" int R0SunCopyOnScreen(void)
{
    if (g_r0NoSunOrder) return 0;
    if (!SunFlareEffect::s_pInstance || !RedRenderer::GetCamera()) return 0;
    const RedCamera* pCam = RedRenderer::GetCamera();
    float x0, y0, x1, y1;
    RedRenderer::pcGetViewportExtents(x0, y0, x1, y1);
    for (PblList<SunFlare>::Itor it = SunFlareEffect::s_pInstance->_List.Begin();
         it != SunFlareEffect::s_pInstance->_List.End(); ++it)
    {
        if (DotProduct(it->_vDirection, pCam->GetMatrix().GetZAxis()) > 0.0f) continue;
        const float fDistance = 100.0f;
        PblVector3 vPosition = pCam->GetMatrix().GetTranslation() + it->_vDirection * fDistance;
        vPosition = pCam->GetMatrixInverse().ApplyTransform(vPosition);
        const float fSize = it->_fSize * fDistance * 0.00833f / pCam->GetZoom();
        PblVector3 corner(vPosition.x - fSize, vPosition.y - fSize, vPosition.z);
        const PblVector3 vMin = RedRenderer::TransformCameraPointToScreenSpace(corner);
        corner.Set(vPosition.x + fSize, vPosition.y + fSize, vPosition.z);
        const PblVector3 vMax = RedRenderer::TransformCameraPointToScreenSpace(corner);
        if (x0 >= vMax.x || vMin.x >= x1 || y0 >= vMin.y || vMax.y >= y1) continue;
        return 1;
    }
    return 0;
}
