#include <d3dx9math.h>
#include <math.h>
#include <stdio.h>

#include "Trackable.h"
#include "CameraManager.h"
#include "ChaseCamera.h"
#include "DeathCamera.h"
#include "CollisionManager.h"
#include "Controllable.h"
#include "FirstPerson.h"
#include "NetGame.h"
#include "PlayerProfile.h"
#include "Tracker.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblQuaternion.h"
#include "RedEngineFL/Graphics/RedCamera.h"

GameObject* Trackable::GetGameObject() { return 0; }

Controllable* Trackable::GetControllable() { return 0; }

const GameObject* Trackable::GetGameObject() const { return 0; }

const Controllable* Trackable::GetControllable() const { return 0; }

void Trackable::TrackDeath(int iPlayer, Character* pKiller)
{
    Tracker::SetDeathTrackable(this, iPlayer, pKiller);
}

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

extern PblVector3 gVectorZero;

namespace FLRenderer
{
    unsigned int GetCurrentViewport();
}

class EntityFlyer
{
public:
    static PblHash rttiHashEntityFlyer;
};

namespace
{

    inline void* const* VTable(const void* pThis)
    {
        return *reinterpret_cast<void* const* const*>(pThis);
    }

    inline bool GameObject_IsRtti(const GameObject* pObject, unsigned int uRtti)
    {
        typedef bool(__thiscall * Fn)(const GameObject*, unsigned int);
        return reinterpret_cast<Fn>(VTable(pObject)[0])(pObject, uRtti);
    }

    inline GameObject* GameObject_GetGameObject(GameObject* pObject)
    {
        typedef GameObject*(__thiscall * Fn)(GameObject*);
        return reinterpret_cast<Fn>(VTable(pObject)[9])(pObject);
    }

    inline const PblMatrix& GameObject_GetSmoothedMatrix(GameObject* pObject)
    {
        typedef const PblMatrix&(__thiscall * Fn)(GameObject*);
        return reinterpret_cast<Fn>(VTable(pObject)[68])(pObject);
    }

}

static const float Sign(float f)
{
    return f < 0.0f ? -1.0f : 1.0f;
}

bool Trackable::IsFirstPersonAvailablePS2() const
{
    return true;
}

bool Trackable::IsForcedFirstPerson() const
{
    return false;
}

CameraTrackSetting* Trackable::GetCameraTrackSettings()
{
    return 0;
}

bool Trackable::IsForcedThirdPerson() const
{
    return false;
}

Trackable::~Trackable()
{
    Tracker::RemoveTrackable(this);
    for (unsigned int i = 0; i < CameraManager::sInstance->m_iNumCam; ++i)
    {
        CameraManager* pManager = CameraManager::sInstance;
        if (pManager->mChaseCamera[i]->GetOwner() == this)
        {
            pManager->mChaseCamera[i]->SetOwner(0);
        }
        if (pManager->mDeathCamera[i]->mOwner == this)
        {
            pManager->mDeathCamera[i]->SetInfo(0, 0, pManager->mChaseCamera[i]->GetMatrix());
        }
    }
}

void Trackable::Track(int iPlayer)
{
    Tracker::SetTrackable(this, iPlayer);
}

void Trackable::SetTracker(Tracker* pTracker)
{
    mTracker = pTracker;
}

void Trackable::SetupCameraTrackMatrixHUDTargeting(PblMatrix& rMatrix)
{
    GameObject* pObject = GetGameObject();
    Controllable* pControllable = GetControllable();
    if (pObject)
    {
        PblMatrix mObject = GameObject_GetSmoothedMatrix(GameObject_GetGameObject(pObject));
        PblVector3 vDir(-pControllable->mEyeDir.x, -pControllable->mEyeDir.y, -pControllable->mEyeDir.z);
        rMatrix = DirectionMatrix(vDir, mObject[1], pControllable->mEyePoint);
    }
}

void Trackable::SetupCameraTrackMatrix(PblMatrix& rMatrix, float fDeltaTime)
{
}

void Trackable::SetupInterpolatedCameraTrackMatrix(PblMatrix& rMatrix)
{
}

void Trackable::SetupCameraZoomFactor(float& rZoom)
{
}

void Trackable::SetupCameraFOV(float& rFOV)
{
}

void Trackable::SetupCameraIconVisibility(unsigned int& rMask)
{
}

void Trackable::SetFirstPersonView(int iPlayer, bool bFirstPerson)
{
    if (!NetGame::IsEnabled() || NetGame::IsClient() || (NetGame::IsOneWorld() && NetGame::IsHost()))
    {
        int iLocal = NetGame::GetJoystickIndex(iPlayer);
        if (iLocal >= 0)
        {
            FirstPerson::Activate(iLocal, bFirstPerson);
        }
    }
}

bool Trackable::CheckFirstPerson(int iPlayer) const
{
    Controllable* pControllable = const_cast<Controllable*>(GetControllable());
    if (!pControllable || pControllable->GetControllableClass()->mForceMode != 1)
    {
        if (pControllable && pControllable->GetControllableClass()->mForceMode == 2)
        {
            return true;
        }
        if (!IsForcedThirdPerson())
        {
            if (IsForcedFirstPerson())
            {
                return true;
            }
            if (iPlayer >= 0)
            {
                if (NetGame::IsEnabled() && !(netEnabledNext && netClientActive) &&
                    !(NetGame::IsHost() && NetGame::IsOneWorld() && !NetGame::IsDedicated()))
                {
                    return NetGame::IsCockpitCam(iPlayer);
                }

                int iLocal = NetGame::GetJoystickIndex(iPlayer);
                if (iLocal < 0)
                {
                    if (NetGame::IsEnabled() && NetGame::IsHost())
                    {
                        return NetGame::IsCockpitCam(iPlayer);
                    }
                }
                else if (iLocal < 1 && PlayerPrefs::mAllUserPrefs[iLocal].mJoystick >= 0)
                {
                    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PlayerPrefs::mAllUserPrefs[iLocal].mJoystick);
                    if (pProfile)
                    {
                        if (GetGameObject() && GameObject_IsRtti(GetGameObject(), EntityFlyer::rttiHashEntityFlyer))
                        {
                            return pProfile->mGameOptions.mCockpitCamFlyer;
                        }
                        return pProfile->mGameOptions.mCockpitCam;
                    }
                }
            }
        }
    }
    return false;
}

void Trackable::UpdateFirstThirdPerson(int iPlayer)
{
    if (mTracker)
    {
        bool bFirstPerson = CheckFirstPerson(iPlayer);
        if (mTracker->IsFirstPersonView() != bFirstPerson)
        {
            mTracker->SetFirstPersonView(iPlayer, bFirstPerson);
        }
    }
}

bool Trackable::RenderTrackable(unsigned int uView) const
{
    int iLocal = NetGame::GetJoystickIndex(uView);
    bool bThisViewport = FLRenderer::GetCurrentViewport() == (unsigned int)iLocal;
    return !(mTracker && mTracker->IsFirstPersonView() && bThisViewport);
}

void Trackable::SwitchControlView(int iPlayer)
{
    int iLocal = NetGame::GetJoystickIndex(iPlayer);
    if (iLocal >= 0 && iLocal < 1 && PlayerPrefs::mAllUserPrefs[iLocal].mJoystick >= 0)
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PlayerPrefs::mAllUserPrefs[iLocal].mJoystick);
        if (pProfile)
        {
            if (GetGameObject() && GameObject_IsRtti(GetGameObject(), EntityFlyer::rttiHashEntityFlyer))
            {
                pProfile->mGameOptions.mCockpitCamFlyer = !pProfile->mGameOptions.mCockpitCamFlyer;
            }
            else
            {
                pProfile->mGameOptions.mCockpitCam = !pProfile->mGameOptions.mCockpitCam;
            }
        }
    }
}

CameraTrackSetting::CameraTrackSetting()
{
    mCameraEyePointOffset.x = 0.0f;
    mCameraEyePointOffset.y = 0.0f;
    mCameraEyePointOffset.z = 0.0f;
    mCameraTrackCenter.x = 0.0f;
    mCameraTrackCenter.y = 0.0f;
    mCameraTrackCenter.z = 0.0f;
    mCameraTrackOffset.x = 0.0f;
    mCameraTrackOffset.y = 0.0f;
    mCameraTrackOffset.z = 0.0f;
    mCameraTiltValue = 0.0f;
    mCameraMoveTensionL = 30.0f;
    mCameraMoveTensionR = 30.0f;
    mCameraMoveTensionU = 30.0f;
    mCameraMoveTensionD = 30.0f;
    mCameraMoveTensionF = 30.0f;
    mCameraMoveTensionB = 30.0f;
    mCameraAimTension = 1000.0f;
    mCameraSafePoint.x = 0.0f;
    mCameraSafePoint.y = 1.5f;
    mCameraSafePoint.z = 0.0f;
}

PblVector3 CameraTrackSetting::CalcEyePoint(const PblMatrix& rMatrix)
{
    PblVector3 vPoint;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vPoint), reinterpret_cast<const D3DXVECTOR3*>(&mCameraEyePointOffset), reinterpret_cast<const D3DXMATRIX*>(&rMatrix));
    return vPoint;
}

PblVector3 CameraTrackSetting::CalcCenterPoint(const PblMatrix& rMatrix)
{
    PblVector3 vPoint;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vPoint), reinterpret_cast<const D3DXVECTOR3*>(&mCameraTrackCenter), reinterpret_cast<const D3DXMATRIX*>(&rMatrix));
    return vPoint;
}

PblVector3 CameraTrackSetting::CalcCameraSafePoint(const PblMatrix& rMatrix)
{
    PblVector3 vPoint;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vPoint), reinterpret_cast<const D3DXVECTOR3*>(&mCameraSafePoint), reinterpret_cast<const D3DXMATRIX*>(&rMatrix));
    return vPoint;
}

PblVector3 CameraTrackSetting::CalcCameraPoint(const PblMatrix& rMatrix, const PblMatrix& rRotation)
{
    PblVector3 vOffset = rRotation.ApplyRotation(mCameraTrackOffset);
    PblVector3 vCenter = rMatrix.ApplyTransform(mCameraTrackCenter);
    PblVector3 vPoint;
    vPoint.x = vOffset.x + vCenter.x;
    vPoint.y = vCenter.y + vOffset.y;
    vPoint.z = vOffset.z + vCenter.z;
    return vPoint;
}

float CameraTrackSetting::GetCameraTiltValue()
{
    float fTilt = mCameraTiltValue;
    if (CameraManager::sInstance->GetNumCameras() > 1)
    {
        fTilt *= 0.4f;
    }
    return fTilt;
}

void CameraTrackSetting::SetupCameraTrackMatrixHUDTargeting(PblMatrix& rMatrix, const PblMatrix& rTarget,
                                                            const PblVector3& vAimDir)
{
    PblVector3 vDir(-vAimDir.x, -vAimDir.y, -vAimDir.z);
    PblQuaternion qCamera = PblQuaternion(DirectionMatrix(vDir, rTarget[1], gVectorZero));
    qCamera *= PblQuaternion(PblVector3(1.0f, 0.0f, 0.0f), -GetCameraTiltValue());

    D3DXQUATERNION qUnit;
    PblMatrix mCamera;
    D3DXMatrixRotationQuaternion(reinterpret_cast<D3DXMATRIX*>(&mCamera), D3DXQuaternionNormalize(&qUnit, reinterpret_cast<const D3DXQUATERNION*>(&qCamera)));
    mCamera.m[3][0] = gVectorZero.x;
    mCamera.m[3][1] = gVectorZero.y;
    mCamera.m[3][2] = gVectorZero.z;
    mCamera.m[3][3] = 1.0f;

    PblVector3 vPoint = CalcCameraPoint(rTarget, mCamera);
    mCamera.SetTranslation(vPoint);
    rMatrix = mCamera;
}

void CameraTrackSetting::SetupCameraTrackMatrixHUDTargeting(const CameraTrackSetting& rOther, float fBlend,
                                                            PblMatrix& rMatrix, const PblMatrix& rTarget,
                                                            const PblVector3& vAimDir)
{
    PblVector3 vTrackCenter = Interpolate(rOther.mCameraTrackCenter, mCameraTrackCenter, fBlend);
    PblVector3 vTrackOffset = Interpolate(rOther.mCameraTrackOffset, mCameraTrackOffset, fBlend);
    float fTilt = (mCameraTiltValue - rOther.mCameraTiltValue) * fBlend + rOther.mCameraTiltValue;
    if (CameraManager::sInstance->GetNumCameras() > 1)
    {
        fTilt *= 0.4f;
    }

    PblVector3 vCenter;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vCenter), reinterpret_cast<const D3DXVECTOR3*>(&vTrackCenter), reinterpret_cast<const D3DXMATRIX*>(&rTarget));

    PblQuaternion qCamera(DirectionMatrix(-vAimDir, rTarget[1], gVectorZero));
    qCamera *= PblQuaternion(PblVector3(1.0f, 0.0f, 0.0f), -fTilt);

    PblMatrix mCamera;
    {
        D3DXQUATERNION qUnit;
        D3DXMatrixRotationQuaternion(reinterpret_cast<D3DXMATRIX*>(&mCamera), D3DXQuaternionNormalize(&qUnit, reinterpret_cast<const D3DXQUATERNION*>(&qCamera)));
    }
    mCamera.m[3][0] = gVectorZero.x;
    mCamera.m[3][1] = gVectorZero.y;
    mCamera.m[3][2] = gVectorZero.z;
    mCamera.m[3][3] = 1.0f;

    {
        PblVector3 vOffset;
        D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3*>(&vOffset), reinterpret_cast<const D3DXVECTOR3*>(&vTrackOffset), reinterpret_cast<const D3DXMATRIX*>(&mCamera));
        PblVector3 vPoint;
        D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vPoint), reinterpret_cast<const D3DXVECTOR3*>(&vTrackCenter), reinterpret_cast<const D3DXMATRIX*>(&rTarget));
        mCamera.SetTranslation(vOffset + vPoint);
    }
    rMatrix = mCamera;
}

void CameraTrackSetting::SetupCameraTrackMatrix(Trackable* pTrackable, PblMatrix& rMatrix, float fDeltaTime,
                                                const PblMatrix& rTarget, const PblVector3& vAimDir,
                                                float fMoveTensionScale, float fAimTensionScale,
                                                const GameObject* pIgnore)
{
    PblQuaternion qCurrent = PblQuaternion(rMatrix);
    PblVector3 vCurrent = rMatrix[3];

    PblVector3 vCenter = CalcCenterPoint(rTarget);
    PblVector3 vToCenter = vCenter - vCurrent;
    bool bSnap = vToCenter.x * vToCenter.x + vToCenter.y * vToCenter.y + vToCenter.z * vToCenter.z > 62500.0f;

    PblVector3 vDir = -vAimDir;
    PblQuaternion qTarget = PblQuaternion(DirectionMatrix(vDir, rTarget[1], gVectorZero));

    PblQuaternion qTilt(PblVector3(1.0f, 0.0f, 0.0f), -GetCameraTiltValue());
    qTarget = qTarget * qTilt;

    PblQuaternion q = bSnap ? qTarget : Interpolate(qTarget, qCurrent, expf(-(mCameraAimTension * fAimTensionScale * fDeltaTime)));

    D3DXQUATERNION qUnit;
    PblMatrix mCamera;
    D3DXMatrixRotationQuaternion(reinterpret_cast<D3DXMATRIX*>(&mCamera), D3DXQuaternionNormalize(&qUnit, reinterpret_cast<const D3DXQUATERNION*>(&q)));
    mCamera.m[3][0] = gVectorZero.x;
    mCamera.m[3][1] = gVectorZero.y;
    mCamera.m[3][2] = gVectorZero.z;
    mCamera.m[3][3] = 1.0f;

    PblVector3 vCamera = CalcCameraPoint(rTarget, mCamera);
    PblVector3 vSafe = CalcCameraSafePoint(rTarget);
    PblVector3 vRay = vCamera - vSafe;
    if (vRay.x * vRay.x + vRay.y * vRay.y + vRay.z * vRay.z > 0.0001f)
    {
        vRay = Normalize(vRay);

        float fNear = 0.0f;
        float fFar = 0.0f;
        float fWidth = 0.0f;
        float fHeight = 0.0f;
        unsigned int uCamera = CameraManager::sInstance->mUpdatedCameraId;
        CameraManager::sInstance->GetCamera(uCamera)->GetFrustum(fNear, fFar, fWidth, fHeight);

        PblVector3 vNear = vCamera - vRay * fNear;
        const GameObject* apIgnore[1] = { pIgnore };
        float fDistance = 1.0f;

        const PblVector3& vRight = mCamera[0];
        const PblVector3& vUp = mCamera[1];
        PblVector3 vCorner;
        switch (pTrackable->whichCornerToCastForCamera)
        {
        case 0:
            vCorner.z = 0.0f;
            vCorner.y = 0.0f;
            vCorner.x = 0.0f;
            break;
        case 1:
            vCorner = vUp * 0.4f + vRight * 0.4f;
            break;
        case 2:
            vCorner = vUp * 0.4f + vRight * -0.4f;
            break;
        case 3:
            vCorner = vUp * -0.4f + vRight * 0.4f;
            break;
        case 4:
            vCorner = vUp * -0.4f + vRight * -0.4f;
            break;
        }

        CollisionObject* pHitObject;
        pTrackable->minCameraCastDist[pTrackable->whichCornerToCastForCamera] =
            CollisionManager::RayHit(vSafe + vCorner, vNear + vCorner, pHitObject, 0, apIgnore, pIgnore != 0, 0x98, true);

        for (int i = 0; i < 5; ++i)
        {
            if (pTrackable->minCameraCastDist[i] < fDistance)
            {
                fDistance = pTrackable->minCameraCastDist[i];
            }
        }
        fDistance = CameraManager::sInstance->UpdateTrackDistance(uCamera, fDistance, fDeltaTime);

        vCamera = (vNear - vSafe) * fDistance + vSafe + vRay * fNear;

        if (++pTrackable->whichCornerToCastForCamera > 4)
        {
            pTrackable->whichCornerToCastForCamera = 0;
        }
    }

    if (!bSnap)
    {
        PblVector3 vMove = vCamera - vCurrent;
        PblMatrix mInverse = mCamera.GetInverse();
        PblVector3 vLocal;
        D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3*>(&vLocal), reinterpret_cast<const D3DXVECTOR3*>(&vMove), reinterpret_cast<const D3DXMATRIX*>(&mInverse));

        float fTension = vLocal.x > 0.0f ? mCameraMoveTensionL : mCameraMoveTensionR;
        vLocal.x = (1.0f - expf(-(fTension * fMoveTensionScale * fDeltaTime))) * vLocal.x;
        fTension = vLocal.y > 0.0f ? mCameraMoveTensionU : mCameraMoveTensionD;
        vLocal.y = (1.0f - expf(-(fTension * fMoveTensionScale * fDeltaTime))) * vLocal.y;
        fTension = vLocal.z > 0.0f ? mCameraMoveTensionF : mCameraMoveTensionB;
        vLocal.z = (1.0f - expf(-(fTension * fMoveTensionScale * fDeltaTime))) * vLocal.z;

        PblVector3 vWorld;
        D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3*>(&vWorld), reinterpret_cast<const D3DXVECTOR3*>(&vLocal), reinterpret_cast<const D3DXMATRIX*>(&mCamera));
        vCamera = vCurrent + vWorld;
    }

    mCamera.SetTranslation(vCamera);
    rMatrix = mCamera;
}

void CameraTrackSetting::SetupCameraTrackMatrix(Trackable* pTrackable, const CameraTrackSetting& rOther,
                                                float fBlend, PblMatrix& rMatrix, float fDeltaTime,
                                                const PblMatrix& rTarget, const PblVector3& vAimDir,
                                                float fMoveTensionScale, float fAimTensionScale,
                                                const GameObject* pIgnore)
{
    PblQuaternion qCurrent = PblQuaternion(rMatrix);
    PblVector3 vCurrent = rMatrix[3];

    PblVector3 vTrackCenter = Interpolate(rOther.mCameraTrackCenter, mCameraTrackCenter, fBlend);
    PblVector3 vTrackOffset = Interpolate(rOther.mCameraTrackOffset, mCameraTrackOffset, fBlend);
    PblVector3 vSafePoint = Interpolate(rOther.mCameraSafePoint, mCameraSafePoint, fBlend);
    float fTilt = (mCameraTiltValue - rOther.mCameraTiltValue) * fBlend + rOther.mCameraTiltValue;
    if (CameraManager::sInstance->GetNumCameras() > 1)
    {
        fTilt *= 0.4f;
    }

    PblVector3 vCenter;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vCenter), reinterpret_cast<const D3DXVECTOR3*>(&vTrackCenter), reinterpret_cast<const D3DXMATRIX*>(&rTarget));
    PblVector3 vToCenter(vCenter.x - vCurrent.x, vCenter.y - vCurrent.y, vCenter.z - vCurrent.z);
    bool bSnap = vToCenter.y * vToCenter.y + vToCenter.x * vToCenter.x + vToCenter.z * vToCenter.z > 22500.0f;

    PblVector3 vDir(-vAimDir.x, -vAimDir.y, -vAimDir.z);
    PblQuaternion qTarget = PblQuaternion(DirectionMatrix(vDir, rTarget[1], gVectorZero));

    float fSin, fCos;
    PblMath::SinCos(&fSin, &fCos, fTilt * -0.5f);
    PblQuaternion qTilt(fCos, fSin, fSin * 0.0f, fSin * 0.0f);
    qTarget = qTarget * qTilt;

    PblQuaternion q = bSnap ? qTarget : Interpolate(qTarget, qCurrent, expf(-(mCameraAimTension * fAimTensionScale * fDeltaTime)));

    D3DXQUATERNION qUnit;
    PblMatrix mCamera;
    D3DXMatrixRotationQuaternion(reinterpret_cast<D3DXMATRIX*>(&mCamera), D3DXQuaternionNormalize(&qUnit, reinterpret_cast<const D3DXQUATERNION*>(&q)));
    mCamera.SetTranslation(gVectorZero);

    PblVector3 vOffset;
    D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3*>(&vOffset), reinterpret_cast<const D3DXVECTOR3*>(&vTrackOffset), reinterpret_cast<const D3DXMATRIX*>(&mCamera));
    PblVector3 vPoint;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vPoint), reinterpret_cast<const D3DXVECTOR3*>(&vTrackCenter), reinterpret_cast<const D3DXMATRIX*>(&rTarget));
    PblVector3 vCamera(vOffset.x + vPoint.x, vOffset.y + vPoint.y, vOffset.z + vPoint.z);
    PblVector3 vSafe;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vSafe), reinterpret_cast<const D3DXVECTOR3*>(&vSafePoint), reinterpret_cast<const D3DXMATRIX*>(&rTarget));

    PblVector3 vDelta(vCamera.x - vSafe.x, vCamera.y - vSafe.y, vCamera.z - vSafe.z);
    if (vDelta.x * vDelta.x + vDelta.y * vDelta.y + vDelta.z * vDelta.z > 0.0001f)
    {
        PblVector3 vRay;
        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vRay), reinterpret_cast<const D3DXVECTOR3*>(&vDelta));

        float fNear = 0.0f;
        float fFar = 0.0f;
        float fWidth = 0.0f;
        float fHeight = 0.0f;
        unsigned int uCamera = CameraManager::sInstance->mUpdatedCameraId;
        CameraManager::sInstance->GetCamera(uCamera)->GetFrustum(fNear, fFar, fWidth, fHeight);

        PblVector3 vNear(vCamera.x - vRay.x * fNear, vCamera.y - vRay.y * fNear, vCamera.z - vRay.z * fNear);
        const GameObject* apIgnore[1] = { pIgnore };
        bool bIgnore = pIgnore != 0;
        CollisionObject* pHitObject;

        float fDistance = CollisionManager::RayHit(vSafe, vNear, pHitObject, 0, apIgnore, bIgnore, 0x90, true);

        const PblVector3& vRight = mCamera[0];
        const PblVector3& vUp = mCamera[1];
        PblVector3 avCorner[4] = {
            PblVector3(vUp.x * 0.4f + vRight.x * 0.4f, vUp.y * 0.4f + vRight.y * 0.4f,
                       vUp.z * 0.4f + vRight.z * 0.4f),
            PblVector3(vUp.x * 0.4f - vRight.x * 0.4f, vUp.y * 0.4f - vRight.y * 0.4f,
                       vUp.z * 0.4f - vRight.z * 0.4f),
            PblVector3(-vUp.x * 0.4f + vRight.x * 0.4f, -vUp.y * 0.4f + vRight.y * 0.4f,
                       -vUp.z * 0.4f + vRight.z * 0.4f),
            PblVector3(-vUp.x * 0.4f - vRight.x * 0.4f, -vUp.y * 0.4f - vRight.y * 0.4f,
                       -vUp.z * 0.4f - vRight.z * 0.4f),
        };
        for (int i = 0; i < 4; ++i)
        {
            PblVector3 vCastStart(vSafe.x + avCorner[i].x, vSafe.y + avCorner[i].y, vSafe.z + avCorner[i].z);
            PblVector3 vCastEnd(vNear.x + avCorner[i].x, vNear.y + avCorner[i].y, vNear.z + avCorner[i].z);
            float fHit = CollisionManager::RayHit(vCastStart, vCastEnd, pHitObject, 0, apIgnore, bIgnore, 0x90, true);
            if (fDistance > fHit)
            {
                fDistance = fHit;
            }
        }
        fDistance = CameraManager::sInstance->UpdateTrackDistance(uCamera, fDistance, fDeltaTime);

        vCamera.x = (vNear.x - vSafe.x) * fDistance + vSafe.x + vRay.x * fNear;
        vCamera.y = (vNear.y - vSafe.y) * fDistance + vSafe.y + vRay.y * fNear;
        vCamera.z = (vNear.z - vSafe.z) * fDistance + vSafe.z + vRay.z * fNear;
    }

    if (!bSnap)
    {
        PblVector3 vMove(vCamera.x - vCurrent.x, vCamera.y - vCurrent.y, vCamera.z - vCurrent.z);
        PblMatrix mInverse = mCamera.GetInverse();
        PblVector3 vLocal;
        D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3*>(&vLocal), reinterpret_cast<const D3DXVECTOR3*>(&vMove), reinterpret_cast<const D3DXMATRIX*>(&mInverse));

        float fTension = vLocal.x > 0.0f ? mCameraMoveTensionL : mCameraMoveTensionR;
        vLocal.x = (1.0f - expf(-(fTension * fMoveTensionScale * fDeltaTime))) * vLocal.x;
        fTension = vLocal.y > 0.0f ? mCameraMoveTensionU : mCameraMoveTensionD;
        vLocal.y = (1.0f - expf(-(fTension * fMoveTensionScale * fDeltaTime))) * vLocal.y;
        fTension = vLocal.z > 0.0f ? mCameraMoveTensionF : mCameraMoveTensionB;
        vLocal.z = (1.0f - expf(-(fTension * fMoveTensionScale * fDeltaTime))) * vLocal.z;

        PblVector3 vWorld;
        D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3*>(&vWorld), reinterpret_cast<const D3DXVECTOR3*>(&vLocal), reinterpret_cast<const D3DXMATRIX*>(&mCamera));
        vCamera.x = vCurrent.x + vWorld.x;
        vCamera.y = vWorld.y + vCurrent.y;
        vCamera.z = vWorld.z + vCurrent.z;
    }

    mCamera.SetTranslation(vCamera);
    rMatrix = mCamera;
}

void CameraTrackSetting::SetupAmbientShift(PblMatrix& rMatrix, PblVector3& vShift, PblVector3& vTarget,
                                           PblVector3& vSpeed, float fMaxSpeed, float fDeltaTime) const
{
    for (int i = 0; i < 3; ++i)
    {
        SetupAmbientShiftComponent((&vShift.x)[i], (&vTarget.x)[i], (&vSpeed.x)[i], fMaxSpeed, fDeltaTime);
    }

    PblVector3 vWorld;
    D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3*>(&vWorld), reinterpret_cast<const D3DXVECTOR3*>(&vShift), reinterpret_cast<const D3DXMATRIX*>(&rMatrix));
    rMatrix[3] = rMatrix[3] + vWorld;
    rMatrix.m[3][3] = 1.0f;
}

void CameraTrackSetting::SetupAmbientShiftComponent(float& rShift, float& rTarget, float& rSpeed, float fMaxSpeed,
                                                    float fDeltaTime) const
{
    float fTarget = rTarget;
    if ((fTarget > 0.0f && rShift > fTarget) || (fTarget < 0.0f && fTarget > rShift))
    {
        if (rSpeed == 0.0f)
        {
            rTarget = -fTarget;
        }
        else
        {
            rSpeed -= fMaxSpeed * 2.0f * fDeltaTime;
            if (rSpeed < 0.0f)
            {
                rSpeed = 0.0f;
            }
        }
    }
    else
    {
        rSpeed += fMaxSpeed * 2.0f * fDeltaTime;
        if (rSpeed > fMaxSpeed)
        {
            rSpeed = fMaxSpeed;
        }
    }

    if (fabsf(rTarget) > 0.0001f)
    {
        rShift += rSpeed * (rTarget < 0.0f ? -1.0f : 1.0f) * fDeltaTime;
    }
    else
    {
        rShift = 0.0f;
    }
}

bool CameraTrackSetting::SetProperty(unsigned int uProperty, const char* pszValue)
{
    float* pA;
    float* pB;
    switch (uProperty)
    {
    case 0x41568C97:
    {
        float fX, fY, fZ;
        sscanf(pszValue, "%f %f %f", &fX, &fY, &fZ);
        mCameraEyePointOffset.x = fX;
        mCameraEyePointOffset.y = fY;
        mCameraEyePointOffset.z = fZ;
        mCameraTrackCenter.x = fX;
        mCameraTrackCenter.y = fY;
        mCameraTrackCenter.z = fZ;
        return true;
    }
    case 0xE85D5895:
    {
        float fX, fY, fZ;
        sscanf(pszValue, "%f %f %f", &fX, &fY, &fZ);
        mCameraTrackCenter.x = fX;
        mCameraTrackCenter.y = fY;
        mCameraTrackCenter.z = fZ;
        return true;
    }
    case 0xFD3D9507:
    {
        float fX, fY, fZ;
        sscanf(pszValue, "%f %f %f", &fX, &fY, &fZ);
        mCameraTrackOffset.x = fX;
        mCameraTrackOffset.y = fY;
        mCameraTrackOffset.z = fZ;
        return true;
    }
    case 0x21050BF6:
    {
        float fX;
        if (sscanf(pszValue, "%f", &fX))
        {
            mCameraMoveTensionL = fX;
            mCameraMoveTensionR = fX;
            mCameraMoveTensionU = fX;
            mCameraMoveTensionD = fX;
            mCameraMoveTensionF = fX;
            mCameraMoveTensionB = fX;
        }
        return true;
    }
    case 0x88F1308A:
        pB = &mCameraMoveTensionR;
        pA = &mCameraMoveTensionL;
        break;
    case 0x89F1321D:
        pB = &mCameraMoveTensionD;
        pA = &mCameraMoveTensionU;
        break;
    case 0x86F12D64:
        pB = &mCameraMoveTensionB;
        pA = &mCameraMoveTensionF;
        break;
    case 0x5E3171CC:
        sscanf(pszValue, "%f", &mCameraAimTension);
        return true;
    case 0x359D5227:
        sscanf(pszValue, "%f", &mCameraTiltValue);
        mCameraTiltValue *= 0.017453292f;
        return true;
    default:
        return false;
    }
    if (sscanf(pszValue, "%f %f", pA, pB) == 1)
    {
        *pB = *pA;
    }
    return true;
}
