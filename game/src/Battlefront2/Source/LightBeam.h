#pragma once

#include <stddef.h>
#include <math.h>
#include "FLEffect.h"
#include "Battlefront2Lod.h"
#include "LensFlare.h"
#include "RedEngineFL/Util/RedSceneObject.h"

class LightBeam;
class pcRedShader;

class LightBeamEffect : public FLEffect
{
public:

    LightBeamEffect()
        : FLEffect(0xE8651328u  , 3)
    {
        m_pShader = 0;
    }

    virtual ~LightBeamEffect();
    virtual void Render(int value);
    virtual void Init();
    virtual void Cleanup();
    virtual void ReadConfig(PblConfig& config);
    virtual FLEffectClass* BuildClass(PblConfig& config) const;

    static void Create();

    static void Destroy();

    static LightBeamEffect* s_pInstance;

    static LightBeamEffect* Instance() { return s_pInstance; }

    void RenderLightBeam(const LightBeam* pBeam, unsigned int uiFlags) const;

    pcRedShader* m_pShader;

private:

    void _PlatformInit();

    void _PlatformCleanup();
};

 class LightBeam : public FLEffectClass, public FLEffectObject
{
public:
    LightBeam();
    LightBeam(const LightBeam& that);
    virtual ~LightBeam();
    virtual FLEffectObject* BuildEffect();
    virtual void SetHeadPosition(const PblVector3& vPos);
    virtual void SetDirection(const PblVector3& vDir);
    virtual void SetLength(float fLength);
    virtual void SetHeadTailPosition(const PblVector3& vHead, const PblVector3& vTail);
    virtual void SetPositionOmni(const PblVector3& vPos);

    virtual void SetInitialWidth(float fWidth)
    {
        _fHeadSizeX = _fHeadSizeZ = fWidth * 0.5f;
        _Flare._fSize = fWidth;
    }

    virtual void SetInitialWidth(float fWidthX, float fWidthZ)
    {
        _fHeadSizeX = fWidthX * 0.5f;
        _fHeadSizeZ = fWidthZ * 0.5f;
        _Flare._fSize = _fHeadSizeX + _fHeadSizeZ;
    }

    virtual void SetFinalWidth(float fWidth);
    virtual void SetFinalWidth(float fWidthX, float fWidthZ);
    virtual void SetFadeLength(float fLength);
    virtual void Unhide();
    virtual void HideInView(unsigned int uiView, bool bHide);
    virtual bool IsHiddenInView(unsigned int uiView);
    virtual void AddToRenderList();
    virtual void RemoveFromRenderList();

    void SetColor(const RedColor& color);

    void Render(unsigned int uiFlags) const { LightBeamEffect::Instance()->RenderLightBeam(this, uiFlags); }
    void SetDrawDistance(float fDistance)
    {
        _fSquaredDrawDistance = fDistance * fDistance;
        _Flare.SetDrawDistance(fDistance);
    }
    void SetFadeFactor(float fFactor) { _fFadeAmount = fFactor; }
    void SetFlareIntensity(float fIntensity)
    {
        _fFlareIntensity = fIntensity;
        unsigned char ucAlpha = (unsigned char)(int)(_color.a * _fFlareIntensity);
        RedColor flareColor = _color;
        flareColor.a = ucAlpha;
        _Flare.SetColor(flareColor);
    }

    virtual bool IsEffectActive() const;
    virtual void ActivateEffect();
    virtual void DeactivateEffect();
protected:
    virtual void UpdatedWorldMatrix();
public:

    void GetLocalBoundingSphere(PblVector3& vCenter, float& fRadius) const;

    void SetBeamIntensity(float fIntensity) { _fBeamIntensity = fIntensity; }

    LensFlare _Flare;
    PblVector3 _vHeadPosition;
    PblVector3 _vDirection;
    RedColor _color;
    float _fLength;
    float _fHeadSizeX;
    float _fHeadSizeZ;
    float _fTailSizeX;
    float _fTailSizeZ;
    float _fFadeLength;
    float _fFadeAmount;
    float _fSquaredDrawDistance;
    float _fFlareIntensity;
    float _fBeamIntensity;
    float _fFlareCosAngle;
};

 class ManagedLightBeam : public RedSceneObject, public LightBeam
{
public:

    ManagedLightBeam();

    ManagedLightBeam(const LightBeam& beam);

    virtual void Render(unsigned char ucViewport, float fDist, unsigned int uiFlags);
    virtual void SetHeadPosition(const PblVector3& vPos);
    virtual void SetDirection(const PblVector3& vDir);
    virtual void SetLength(float fLength);
    virtual void SetHeadTailPosition(const PblVector3& vHead, const PblVector3& vTail);
    virtual void SetPositionOmni(const PblVector3& vPos);
    virtual void SetInitialWidth(float fWidth);
    virtual void SetInitialWidth(float fWidthX, float fWidthZ);
    virtual void SetFinalWidth(float fWidth);
    virtual void SetFinalWidth(float fWidthX, float fWidthZ);
    virtual void SetFadeLength(float fLength);
    virtual void Unhide();
    virtual void HideInView(unsigned int uiView, bool bHide);
    virtual bool IsHiddenInView(unsigned int uiView);
    virtual void AddToRenderList();
    virtual void RemoveFromRenderList();
protected:
    virtual void UpdatedWorldMatrix();
private:

    inline void _UpdateBoundingSphere();
public:
    unsigned int _uiHideInView;
};

inline void ManagedLightBeam::SetHeadTailPosition(const PblVector3& vHead, const PblVector3& vTail)
{
    LightBeam::SetHeadTailPosition(vHead, vTail);
    if (_bActive)
    {
        _UpdateBoundingSphere();
    }
}

inline void LightBeam::SetHeadTailPosition(const PblVector3& vHead, const PblVector3& vTail)
{
    PblVector3 vDelta = vTail - vHead;
    SetHeadPosition(vHead);
    SetLength(PblMath::Sqrt(vDelta.x * vDelta.x + vDelta.y * vDelta.y + vDelta.z * vDelta.z));
    if (_fLength > 0.0f)
    {
        float fInv = 1.0f / _fLength;
        SetDirection((vDelta * fInv));
    }
    else
    {
        SetDirection(PblVector3(0.0f, 0.0f, 1.0f));
    }
}

inline void ManagedLightBeam::SetHeadPosition(const PblVector3& vPos)
{
    LightBeam::SetHeadPosition(vPos);
    if (_bActive)
    {
        _UpdateBoundingSphere();
    }
}

inline void ManagedLightBeam::SetPositionOmni(const PblVector3& vPos)
{
    LightBeam::SetPositionOmni(vPos);
    if (_bActive)
    {
        _UpdateBoundingSphere();
    }
}

inline void ManagedLightBeam::AddToRenderList()
{
    if (!_bActive)
    {
        _UpdateBoundingSphere();
        Activate();
    }
}

inline void ManagedLightBeam::SetDirection(const PblVector3& vDir)
{
    LightBeam::SetDirection(vDir);
    if (_bActive)
    {
        _UpdateBoundingSphere();
    }
}

inline void ManagedLightBeam::SetFadeLength(float fLength)
{
    LightBeam::SetFadeLength(fLength);
    if (_bActive)
    {
        _UpdateBoundingSphere();
    }
}

inline void ManagedLightBeam::UpdatedWorldMatrix()
{
    LightBeam::UpdatedWorldMatrix();
    if (_bActive)
    {
        _UpdateBoundingSphere();
    }
}

inline void ManagedLightBeam::HideInView(unsigned int uiView, bool bHide)
{
    const unsigned int mask = 1u << uiView;
    if (bHide)
    {
        _uiHideInView |= mask;
        _Flare._uiHideInView |= mask;
    }
    else
    {
        _uiHideInView &= ~mask;
        _Flare._uiHideInView &= ~mask;
    }
}

inline void ManagedLightBeam::SetLength(float fLength)
{
    LightBeam::SetLength(fLength);
    if (_bActive)
    {
        _UpdateBoundingSphere();
    }
}

inline LightBeam::~LightBeam()
{
    DeactivateEffect();
}

inline LightBeamEffect::~LightBeamEffect()
{
}

inline void LightBeam::SetColor(const RedColor& color)
{
    _color = color;
    RedColor flareColor = _color;
    flareColor.a = (unsigned char)(int)(_color.a * _fFlareIntensity);
    _Flare.SetColor(flareColor);
}

inline void LightBeam::SetHeadPosition(const PblVector3& vPos)
{
    _vHeadPosition = vPos;
    PblVector3 vWorld;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vWorld), reinterpret_cast<const D3DXVECTOR3*>(&_vHeadPosition), reinterpret_cast<const D3DXMATRIX*>(&m_mWorldMatrix));
    _Flare.SetPosition(vWorld);
}

inline void LightBeam::SetDirection(const PblVector3& vDir)
{
    _vDirection = vDir;
}

inline void LightBeam::SetPositionOmni(const PblVector3& vPos)
{
    SetPosition(vPos);
    SetLength(0.0f);
    SetDirection(PblVector3(0.0f, 1.0f, 0.0f));
}

inline void LightBeam::SetFadeLength(float fLength)
{
    _fFadeLength = fLength;
}

inline void LightBeam::Unhide()
{
    _Flare._uiHideInView = 0;
}

inline void LightBeam::HideInView(unsigned int uiView, bool bHide)
{
    if (bHide)
    {
        _Flare._uiHideInView |= 1 << uiView;
    }
    else
    {
        _Flare._uiHideInView &= ~(1 << uiView);
    }
}

inline bool LightBeam::IsHiddenInView(unsigned int uiView)
{
    return (_Flare._uiHideInView & (1 << uiView)) != 0;
}

inline ManagedLightBeam::ManagedLightBeam()
    : RedSceneObject(&largeEffectLodData)
    , LightBeam()
    , _uiHideInView(0)
{
}
