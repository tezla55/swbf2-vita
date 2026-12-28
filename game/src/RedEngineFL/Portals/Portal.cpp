#include <d3dx9math.h>
#include "Portal.h"

#include "RedEngineFL/Util/RedCommandConsole.h"
#include "RedEngineFL/Util/ext/SubAllocator.h"
#include "RedEngineFL/Util/ext/types.h"
#include "RedEngineFL/geometry/basics.h"
#include "PebbleFL/Common/PblVector.h"

#include <math.h>
#include <stdlib.h>

geo::ExtrudedPoly3D& geo::ExtrudedPoly3D::operator=(const geo::ExtrudedPoly3D& rOther)
{
    if (points_.Reserve_(rOther.points_._numElements, true))
    {
        points_._numElements = rOther.points_._numElements;
        for (int i = 0; i < points_._numElements; ++i)
        {
            points_._elements[i] = rOther.points_._elements[i];
        }
    }
    min_ = rOther.min_;
    max_ = rOther.max_;
    xaxis_ = rOther.xaxis_;
    yaxis_ = rOther.yaxis_;
    zaxis_ = rOther.zaxis_;
    return *this;
}

int _cframe;

pvs::IManager* _man;
namespace pvs
{

util::StaticSubAlloc<util::SLNode<pvs::IDisplayable*> > displayableSuballoc_;
}

static bool gEnable = true;

static RedCommandConsole g_Enable("vis.Enable", MultiVar(&gEnable));

extern bool gSaveCam;
extern bool gBackFaceCull;
extern bool gProximityTest;

geo::Frustum::Frustum(const Vector3<float>& rCenter, const Vector3<float>& rUp, const Vector3<float>& rFwd,
                      float fWidth, float fHeight, float fNear, float fFar)
    : center_(rCenter), up_(rUp), fwd_(rFwd), width_(fWidth), height_(fHeight), near_(fNear), far_(fFar),
      planes_(), initdone_(false)
{
}

geo::Frustum::Frustum()
    : center_(), up_(), fwd_(), width_(0.0f), height_(0.0f), near_(0.0f), far_(0.0f), planes_(), initdone_(false)
{
}

namespace pvs
{

int GetCurrentFrame_()
{
    return _cframe;
}
}

void pvs::BaseCamera::GetAABound(geo::Box&) const
{
}

template const unsigned int& util::Max_<unsigned int>(const unsigned int&, const unsigned int&);

template const float& geo::Max_<float>(const float&, const float&);

template const float& geo::Min_<float>(const float&, const float&);

template util::List<pvs::IDisplayable*, util::SLNode<pvs::IDisplayable*> >::List(util::IAllocator*);

template bool util::List<pvs::IDisplayable*, util::SLNode<pvs::IDisplayable*> >::FindRemoveSlow(pvs::IDisplayable* const&);

pvs::DynDisplayable::DynDisplayable()
{
    lastCheckPos_ = geo::Vector3<float>(0.0f, 0.0f, 0.0f);
    nextCheckDist_ = 0.0f;
}

pvs::Manager::Manager()
{
    IManager::SetInstance(*this);
    _cframe = 0;
    curCamSector_ = 0;
    lastSaveCam_ = false;
    rootSect_.GetBound().min_ = -1.0e8f;
    rootSect_.GetBound().max_ = 1.0e8f;
    camsectors_.Reserve(32);
    scache_.entries_.Reserve(128);
    dynamics_.Reserve(128);
}

pvs::Sector::Sector()
    : windingMult_(0), tmark_(false), atmark_(false), initdone_(false),
      dynamics_(&pvs::displayableSuballoc_)
{
}

pvs::BaseCamera::~BaseCamera()
{
    if (sector_)
    {
        sector_->UnregisterDynamic(*this);
        sector_ = 0;
    }
}

pvs::DynDisplayable::~DynDisplayable()
{
    if (sector_)
    {
        sector_->UnregisterDynamic(*this);
        sector_ = 0;
    }
}

pvs::Manager::~Manager()
{
    for (pvs::Sector** it = sectors_.Begin(); it != sectors_.End(); ++it)
    {
        delete *it;
    }
    for (pvs::Portal** it = portals_.Begin(); it != portals_.End(); ++it)
    {
        delete *it;
    }
}

pvs::Sector::~Sector()
{
}

void pvs::Sector::AddPortal(pvs::IPortal* pPortal)
{
    portals_.Add((pvs::Portal*)pPortal);
}

void pvs::Manager::Allocate(int iSectors, int iPortals)
{
    sectors_.Reserve(iSectors);
    portals_.Reserve(iPortals);

    for (int i = 0; i < sectors_.GetSize(); i++)
    {
        sectors_[i] = new Sector;
    }

    for (int i = 0; i < portals_.GetSize(); i++)
    {
        portals_[i] = new Portal;
    }
}

void util::IAllocator::AllocateEx(Buffer& rBuf, int&)
{
    Allocate(rBuf);
}

template pvs::IDisplayable** util::TypedArrayAllocator<pvs::IDisplayable*>::Allocate_(int&);

template pvs::Portal** util::TypedArrayAllocator<pvs::Portal*>::Allocate_(int&);

template pvs::Sector** util::TypedArrayAllocator<pvs::Sector*>::Allocate_(int&);

template void** util::TypedArrayAllocator<void*>::Allocate_(int&);

template pvs::SectorCache::Entry* util::TypedArrayAllocator<pvs::SectorCache::Entry>::Allocate_(int&);

void pvs::IManager::ClearInstance()
{
    pvs::displayableSuballoc_.Clear();
    delete _man;
    _man = 0;
}

void util::IAllocator::ClearMemHash()
{
}

bool pvs::Portal::Clip(const pvs::ICamera& rCam, geo::Box& rBox, const geo::Frustum& rFrustum, const pvs::Sector& rSect)
{
    if (clipMark_ == true)
    {
        return false;
    }

    geo::Vector3<float> camPos;
    PblMatrix camTrans;
    pvs::ISector* pRoot = &IManager::GetInstance().GetRootSector();
    if (gSaveCam)
    {
        camPos = ((Manager&)IManager::GetInstance()).saveCamPos_;
        camTrans = ((Manager&)IManager::GetInstance()).saveCamTrans_;
    }
    else
    {
        rCam.GetPos(camPos);
        rCam.GetViewTrans(camTrans);
    }

    geo::Vector3<float> dirToPortal = geo::normalize(sbound_.center_ - camPos);

    bool bRoot = GetLeft() == pRoot || GetRight() == pRoot;

    geo::Vector3<float> norm = norm_;
    if (&rSect != GetLeft())
    {
        norm = norm_ * -1.0f;
    }

    if (gProximityTest)
    {
        if (geo::SepDistance::Op(geo::Sphere(camPos, 3.0f), sbound_) < 0.0f)
        {
            travmark_ = 2;
            return true;
        }
    }

    if (!bRoot && gBackFaceCull)
    {
        if (geo::dot(norm, norm) > 0.1f && geo::dot(norm, dirToPortal) < 0.0f)
        {
            return false;
        }
    }

    if (!geo::Overlap3D::Op(rFrustum, geo::SphereBoundedPoly3D(geo::BasePoly3D(poly_), sbound_)))
    {
        clipMark_ = true;
        travmark_ = 0;
        return false;
    }

    geo::Vector3<float> aPoints[128];
    geo::BasePoly3D camPoly(aPoints, poly_.points_._numElements);
    geo::Transform::Op(geo::BasePoly3D(poly_), camPoly, camTrans);
    geo::ProjClip::Op(camPoly, camPoly);
    geo::Box bound;
    geo::BoundedPoly3D::Bound(camPoly, bound);
    bound.min_.z = 0.0f;
    rBox.min_.z = 0.0f;
    bool bVisible = geo::Intersect3D::Op(rBox, bound, rBox);
    travmark_ = bVisible ? 1 : 0;
    return bVisible;
}

bool pvs::Sector::Contains(const geo::Vector3<float>& rPoint)
{
    return geo::Overlap3D::Op(bound_, rPoint);
}

void pvs::Sector::Create()
{
    if (TestWindingOrder() == true)
    {
        windingMult_ = 1.0f;
    }
    else
    {
        windingMult_ = -1.0f;
    }

    sbound_ = geo::Sphere(bound_);
    initdone_ = true;
}

void util::IAllocator::DeallocateEx(Buffer& rBuf, int&)
{
    Deallocate(rBuf);
}

pvs::IPortal* pvs::Manager::FindNearestPortal(const geo::Sphere& rSphere, float fMaxDist)
{
    pvs::IPortal* pNearest = 0;

    for (Sector** ppSect = sectors_.Begin(); ppSect != sectors_.End(); ++ppSect)
    {
        Sector* pSect = *ppSect;
        if (!pSect || !pSect->Overlap(rSphere))
        {
            continue;
        }

        for (Portal** ppPortal = pSect->portals_.Begin(), **ppEnd = pSect->portals_.End(); ppPortal != ppEnd; ++ppPortal)
        {
            Portal* pPortal = *ppPortal;
            if (!pPortal)
            {
                continue;
            }

            float fX = rSphere.center_.x - pPortal->sbound_.center_.x;
            float fY = rSphere.center_.y - pPortal->sbound_.center_.y;
            float fZ = rSphere.center_.z - pPortal->sbound_.center_.z;
            float fDist = (float)sqrt((double)(fX * fX + fY * fY + fZ * fZ));
            if (fDist < fMaxDist)
            {
                fMaxDist = fDist;
                pNearest = pPortal;
            }
        }
    }

    return pNearest;
}

void pvs::Portal::FindNormal()
{
    geo::BasePoly3D poly(poly_);
    const geo::Vector3<float>& p0 = poly.points_[0];
    const geo::Vector3<float>& p1 = poly.points_[1];
    const geo::Vector3<float>& pn = poly.points_[poly.numPoints_ - 1];

    geo::Vector3<float> edgeA = p1 - p0;
    geo::Vector3<float> edgeB = pn - p0;
    norm_ = geo::normalize(geo::cross(edgeA, edgeB));

    geo::Vector3<float> left = sbound_.center_;
    geo::Vector3<float> right = sbound_.center_;
    pvs::IManager& rMan = pvs::IManager::GetInstance();
    if (left_ && left_ != &rMan.GetRootSector())
    {
        left = left_->GetSphereBound().center_;
    }
    if (right_ && right_ != &rMan.GetRootSector())
    {
        right = right_->GetSphereBound().center_;
    }

    geo::Vector3<float> dir = geo::normalize(right - left);
    if (!(geo::dot(norm_, dir) > 0.0f))
    {
        norm_.x *= -1.0f;
        norm_.y *= -1.0f;
        norm_.z *= -1.0f;
    }
}

bool pvs::Sector::GetActiveTravMark()
{
    return atmark_;
}

geo::ExtrudedPoly3D& pvs::Sector::GetBound()
{
    return bound_;
}

void pvs::Manager::GetCamFrustum(const pvs::ICamera& rCam, geo::Frustum& rFrustum)
{
    geo::Vector3<float> camPos;
    PblMatrix camTrans;
    if (gSaveCam)
    {
        camPos = saveCamPos_;
        camTrans = saveCamTrans_;
    }
    else
    {
        rCam.GetPos(camPos);
        rCam.GetInvViewTrans(camTrans);
    }

    PblVector3 vBack(0.0f, 0.0f, -1.0f);
    PblVector3 vFwd = camTrans.ApplyRotation(vBack);
    geo::Vector3<float> fwd(vFwd.x, vFwd.y, vFwd.z);

    const geo::Vector3<float> yAxis(0.0f, 1.0f, 0.0f);
    geo::Vector3<float> side = geo::normalize(geo::cross(yAxis, fwd));
    geo::Vector3<float> up = geo::normalize(geo::cross(fwd, side));

    rFrustum = geo::Frustum(camPos, up, fwd, 100000.0f, 100000.0f, 0.1f, 100000.0f);
}

pvs::IManager& pvs::IManager::GetInstance()
{
    if (!_man)
    {
        _man = new Manager;
    }
    return *_man;
}

pvs::ISector* pvs::Portal::GetLeft()
{
    return left_;
}

unsigned int util::IAllocator::GetMemHash()
{
    return 0;
}

geo::Poly3D& pvs::Portal::GetPoly()
{
    return poly_;
}

const geo::Poly3D& pvs::Portal::GetPoly() const
{
    return poly_;
}

pvs::IPortal* pvs::Manager::GetPortal(int iIndex)
{
    return portals_[iIndex];
}

pvs::ISector* pvs::Portal::GetRight()
{
    return right_;
}

pvs::ISector& pvs::Manager::GetRootSector()
{
    return rootSect_;
}

pvs::ISector* pvs::Manager::GetSector(int iIndex)
{
    return sectors_[iIndex];
}

void pvs::BaseCamera::GetSphereBound(geo::Sphere& rSphere) const
{
    geo::Vector3<float> pos;
    GetPos(pos);
    rSphere = geo::Sphere(pos, 4.0f);
}

geo::Sphere& pvs::Sector::GetSphereBound()
{
    if (!initdone_)
    {
        Create();
    }
    return sbound_;
}

util::Vector<unsigned int>& pvs::Sector::GetStaticNames()
{
    return staticNames_;
}

bool pvs::Sector::GetTravMark()
{
    return tmark_;
}

void pvs::Portal::Init(pvs::Sector* pLeft, pvs::Sector* pRight)
{
    left_ = pLeft;
    active_ = true;
    right_ = pRight;
}

void pvs::Portal::InitBound()
{
    sbound_ = geo::Sphere(geo::BasePoly3D(poly_));
    FindNormal();
}

template bool util::List<pvs::IDisplayable*, util::SLNode<pvs::IDisplayable*> >::InsertLast(pvs::IDisplayable* const&);

template bool util::Vector<void*>::Add(void* const&);

bool pvs::Manager::IsActive()
{
    return gEnable;
}

bool pvs::Portal::IsActive()
{
    return active_;
}

pvs::IPortal* pvs::Manager::NewPortal()
{
    Portal* pPortal = new Portal;
    portals_.Add(pPortal);
    return pPortal;
}

pvs::ISector* pvs::Manager::NewSector()
{
    Sector* pSector = new Sector;
    sectors_.Add(pSector);
    return pSector;
}

pvs::Sector* pvs::Manager::FindSector(const geo::Sphere& rSphere)
{
    for (Sector** ppSect = sectors_.Begin(); ppSect != sectors_.End(); ++ppSect)
    {
        Sector* pSect = *ppSect;
        if (pSect && pSect->Overlap(rSphere))
        {
            return pSect;
        }
    }
    return &rootSect_;
}

pvs::Sector* pvs::Manager::FindSector(const pvs::IDisplayable& rDisp)
{
    geo::Sphere sphere;
    rDisp.GetSphereBound(sphere);
    return FindSector(sphere);
}

void pvs::Manager::FindSectors(const pvs::BaseCamera& rCam, util::Vector<pvs::Sector*>& rSects, pvs::SectorCache& rCache)
{
    geo::Sphere sbound;
    rCam.GetSphereBound(sbound);
    geo::Sphere center(sbound.center_, 0.0f);

    rSects.SetNumElements(0);
    rCache.entries_.SetSize(sectors_._numElements);

    bool bAddRoot = false;
    for (int i = 0; i < rCache.entries_._numElements; ++i)
    {
        SectorCache::Entry& rEntry = rCache.entries_[i];
        float fDx = sbound.center_.x - rEntry.lastCheckPos_.x;
        float fDy = sbound.center_.y - rEntry.lastCheckPos_.y;
        float fDz = sbound.center_.z - rEntry.lastCheckPos_.z;
        if (fDx * fDx + fDy * fDy + fDz * fDz + sbound.radius_ * sbound.radius_ >=
            rEntry.nextCheckDist_ * rEntry.nextCheckDist_)
        {
            if (!rEntry.sect_)
            {
                rEntry.sect_ = sectors_[i];
            }

            float fDist = geo::SepDistance::Op(sbound, rEntry.sect_->GetSphereBound());
            if (fDist <= 0.0f)
            {
                fDist = 0.0f;
                if (rEntry.sect_->Overlap(sbound))
                {
                    rSects.Add(rEntry.sect_);
                    if (!rEntry.sect_->Overlap(center))
                    {
                        bAddRoot = true;
                    }
                }
            }
            rEntry.nextCheckDist_ = fDist;
            rEntry.lastCheckPos_ = sbound.center_;
        }
    }

    if (bAddRoot || rSects._numElements == 0)
    {
        rSects.Add(&rootSect_);
    }
}

bool pvs::Sector::Overlap(const geo::Sphere& rSphere)
{
    return geo::Overlap3D::Op(bound_, rSphere);
}

pvs::Sector* pvs::Sector::PortalCrossingCheck(const geo::Sphere& rSphere, const geo::Vector3<float>& rLastPos, float& rNextCheckDist)
{
    rNextCheckDist = 1e21f;
    for (Portal** ppPortal = portals_.Begin(); ppPortal != portals_.End(); ++ppPortal)
    {
        Portal* pPortal = *ppPortal;
        Sector* pOther = pPortal->GetOther(this);
        float fDist = geo::SepDistance::Op(rSphere, pPortal->sbound_);
        rNextCheckDist = geo::Min_(geo::Max_(fDist, 0.0f), rNextCheckDist);

        float fTol = geo::Max_(geo::Max_((float)fabs(fDist), (float)fabs(0.0f)), 1.0f) * 9.5367431640625e-07f + 0.0f;
        if (fDist <= fTol)
        {
            geo::BasePoly3D portalPoly(pPortal->GetPoly());
            geo::Vector3<float> vDir(rSphere.center_.x - rLastPos.x, rSphere.center_.y - rLastPos.y,
                                     rSphere.center_.z - rLastPos.z);
            if (geo::Overlap3D::Op(portalPoly, geo::Ray<geo::Vector3<float> >(rLastPos, vDir)))
            {
                return pOther;
            }
        }
    }
    return this;
}

void pvs::Sector::Process(pvs::IDisplayable& rDisp, const pvs::ICamera&, const geo::Box&, pvs::ITraverser*)
{
    int iFrame = GetCurrentFrame_();
    if (!rDisp.IsActive(iFrame))
    {
        rDisp.SetActive(iFrame);
    }
}

void pvs::Manager::RegisterDynamic(pvs::IDisplayable& rDisp)
{
    if (rDisp.PortalActive())
    {
        Sector* pSector = FindSector(rDisp);
        if (!pSector)
        {
            pSector = &rootSect_;
        }
        pSector->RegisterDynamic(rDisp);
    }
}

void pvs::Sector::RegisterDynamic(pvs::IDisplayable& rDisp)
{
    if (rDisp.PortalActive())
    {
        dynamics_.InsertLast(&rDisp);
        rDisp.SetSector(this);
    }
}

void pvs::Manager::RegisterStatic(pvs::IDisplayable&)
{
}

void pvs::Sector::RegisterStatic(pvs::IDisplayable& rDisp)
{
    if (rDisp.PortalActive())
    {
        Sector* pOld = rDisp.GetSector();
        if (pOld)
        {
            pOld->UnregisterDynamic(rDisp);
        }
        statics_.Add(&rDisp);
        rDisp.SetSector(this);
    }
}

template bool util::BaseArray<pvs::IDisplayable*>::Reserve_(int, bool);

template bool util::BaseArray<pvs::Portal*>::Reserve_(int, bool);

template bool util::BaseArray<pvs::Sector*>::Reserve_(int, bool);

template bool util::BaseArray<void*>::Reserve_(int, bool);

template bool util::BaseArray<pvs::SectorCache::Entry>::Reserve_(int, bool);

void pvs::Manager::SetActive(bool bActive)
{
    gEnable = bActive;
}

void pvs::Portal::SetActive(bool bActive)
{
    active_ = bActive;
}

void pvs::Sector::SetActiveTravMark(bool bMark)
{
    atmark_ = bMark;
}

void pvs::Sector::SetBound(const geo::ExtrudedPoly3D& rBound)
{
    bound_ = rBound;
}

void pvs::IManager::SetInstance(IManager& rManager)
{
    _man = &rManager;
}

void pvs::Portal::SetLeft(pvs::ISector* pLeft)
{
    left_ = (pvs::Sector*)pLeft;
}

void util::IAllocator::SetMaxMem(int)
{
}

void pvs::Portal::SetRight(pvs::ISector* pRight)
{
    right_ = (pvs::Sector*)pRight;
}

template <class T>
void pvs::BaseDisplayable<T>::SetSector(pvs::Sector* pSector)
{
    if (!this->PortalActive())
    {
        sector_ = pSector;
        return;
    }
    if (pSector)
    {
        this->SetPortalActive(true);
    }
    sector_ = pSector;
}

template void pvs::BaseDisplayable<pvs::IDisplayable>::SetSector(pvs::Sector*);

void pvs::DynDisplayable::SetSector(pvs::Sector* pSector)
{
    if (!PortalActive())
    {
        sector_ = pSector;
        return;
    }
    if (pSector)
    {
        SetPortalActive(true);
    }
    sector_ = pSector;
}

template bool util::Vector<pvs::SectorCache::Entry>::SetSize_(int, bool);

void pvs::Sector::SetTravMark(bool bMark)
{
    tmark_ = bMark;
}

bool pvs::Sector::TestWindingOrder()
{
    if (bound_.points_._numElements < 2)
    {
        return false;
    }

    const geo::Vector2<float>& rP0 = bound_.points_._elements[0];
    const geo::Vector2<float>& rP1 = bound_.points_._elements[1];
    geo::Vector3<float> p0(rP0.x, rP0.y, 0.0f);
    geo::Vector3<float> p1(rP1.x, rP1.y, 0.0f);
    geo::Vector3<float> edgeDir = geo::normalize(p1 - p0);
    geo::Vector3<float> edgeNormal = geo::cross(edgeDir, geo::Vector3<float>(0.0f, 0.0f, 1.0f));
    geo::Vector3<float> edgeMid = (p0 + p1) * 0.5f;
    geo::Vector3<float> vTest = edgeMid + edgeNormal * -0.00001f;

    bool bResult = Contains(vTest);
    windingMult_ = bResult ? 1.0f : -1.0f;
    return bResult;
}

void pvs::Sector::Traverse(const pvs::ICamera& rCam, const geo::Box& rBox, const geo::Frustum& rFrustum, pvs::ITraverser* pTrav, pvs::Sector*)
{
    if (!GetTravMark())
    {
        for (util::SLNode<pvs::IDisplayable*>* pNode = dynamics_.first_; pNode; pNode = pNode->next_)
        {
            if (pNode->elem_)
            {
                Process(*pNode->elem_, rCam, rBox, pTrav);
            }
        }
        for (pvs::IDisplayable** ppDisp = statics_.Begin(); ppDisp != statics_.End(); ++ppDisp)
        {
            if (*ppDisp)
            {
                Process(**ppDisp, rCam, rBox, pTrav);
            }
        }
    }
    SetTravMark(true);

    geo::Vector3<float> camPos;
    if (gSaveCam)
    {
        camPos = ((Manager&)IManager::GetInstance()).saveCamPos_;
    }
    else
    {
        rCam.GetPos(camPos);
    }

    SetActiveTravMark(true);
    for (Portal** ppPortal = portals_.Begin(); ppPortal != portals_.End(); ++ppPortal)
    {
        Portal* pPortal = *ppPortal;
        if (!pPortal)
        {
            continue;
        }
        Sector* pOther = pPortal->GetOther(this);
        if (pOther->GetActiveTravMark())
        {
            continue;
        }
        geo::Box box = rBox;
        if (pPortal->Clip(rCam, box, rFrustum, *this))
        {
            pOther->Traverse(rCam, box, rFrustum, pTrav, pPortal->IsActive() ? this : 0);
        }
    }
    SetActiveTravMark(false);
}

extern "C" { extern int g_r0PvsTest; void Stage4Log(const char* fmt, ...); unsigned R0FrameNo(void); }

void pvs::Manager::TraversePortals(const pvs::ICamera& rCam, pvs::ITraverser* pTrav)
{
    const BaseCamera* pCam = (const BaseCamera*)(&rCam);
    const geo::Vector3<float> boxMin(-1.0f, -1.0f, 1.0f);
    const geo::Vector3<float> boxMax(1.0f, 1.0f, 1.0f);
    geo::Box box(boxMin, boxMax);
    geo::Frustum frustum;
    ((Manager&)IManager::GetInstance()).GetCamFrustum(*pCam, frustum);
    FindSectors(*pCam, camsectors_, scache_);
    if (g_r0PvsTest && R0FrameNo() % 60 == 0)
    {
        geo::Sphere sb;
        pCam->GetSphereBound(sb);
        Stage4Log("R0PVS f=%u cam=%.2f,%.2f,%.2f r=%.2f sectors=%d in=%d", R0FrameNo(), sb.center_.x, sb.center_.y, sb.center_.z, sb.radius_,
                  sectors_._numElements, camsectors_._numElements);
        for (int i = 0; i < sectors_._numElements; ++i)
        {
            bool bIn = false;
            for (int k = 0; k < camsectors_._numElements; ++k) bIn |= camsectors_[k] == sectors_[i];
            const geo::Sphere& ss = sectors_[i]->GetSphereBound();
            Stage4Log("R0PVS   room %d in=%d dist=%.1f centre=%.0f,%.0f,%.0f r=%.0f portals=%d", i, (int)bIn, geo::SepDistance::Op(sb, ss),
                      ss.center_.x, ss.center_.y, ss.center_.z, ss.radius_, sectors_[i]->portals_._numElements);
        }
    }
    if (g_r0PvsTest == 2)
    {
        camsectors_.SetNumElements(0);
        for (int i = 0; i < sectors_._numElements; ++i) camsectors_.Add(sectors_[i]);
        camsectors_.Add(&rootSect_);
    }
    for (int i = 0; i < camsectors_._numElements; ++i)
    {
        Sector* pSector = camsectors_[i];
        pSector->Traverse(*pCam, box, frustum, pTrav, pSector);
    }
}

void pvs::Manager::UnregisterDynamic(pvs::IDisplayable& rDisp)
{
    Sector* pSector = rDisp.GetSector();
    if (pSector)
    {
        pSector->UnregisterDynamic(rDisp);
    }
}

void pvs::Sector::UnregisterDynamic(pvs::IDisplayable& rDisp)
{
    dynamics_.FindRemoveSlow(&rDisp);
    rDisp.SetSector(0);
}

void pvs::Manager::UnregisterStatic(pvs::IDisplayable& rDisp)
{
    rDisp.GetSector()->UnregisterDynamic(rDisp);
}

void pvs::Sector::UnregisterStatic(pvs::IDisplayable& rDisp)
{
    statics_.FindRemoveLazy(&rDisp);
    rDisp.SetSector(0);
}

template <class T>
void pvs::BaseDisplayable<T>::Update(pvs::Manager&)
{
}

template void pvs::BaseDisplayable<pvs::IDisplayable>::Update(pvs::Manager&);

void pvs::DynDisplayable::Update(pvs::Manager& rMan)
{
    geo::Sphere sphere;
    GetSphereBound(sphere);

    float fDist = geo::length(lastCheckPos_ - sphere.center_);

    bool bInside = true;
    if (rand() % 10 == 3)
    {
        bInside = sector_->Overlap(sphere);
    }

    if (!bInside || !(nextCheckDist_ >= fDist))
    {
        nextCheckDist_ = 10.0f;
        Sector* pNew = sector_->PortalCrossingCheck(sphere, lastCheckPos_, nextCheckDist_);

        if (bInside)
        {
            if (sector_ != &rMan.GetRootSector())
            {
                bInside = sector_->Overlap(sphere);
            }
            if (bInside && pNew != sector_)
            {
                bInside = pNew->Overlap(sphere);
            }
        }

        if (!bInside)
        {
            pNew = rMan.FindSector(sphere);
            nextCheckDist_ = -1.0f;
        }

        if (pNew != sector_)
        {
            if (!pNew)
            {
                pNew = (Sector*)&rMan.GetRootSector();
            }
            sector_->UnregisterDynamic(*this);
            pNew->RegisterDynamic(*this);
        }

        lastCheckPos_ = sphere.center_;
    }
}

bool gSaveCam;

static RedCommandConsole g_SaveCam("vis.SaveCam", MultiVar(&gSaveCam));

void pvs::Manager::Update(const pvs::ICamera& rCam, pvs::ITraverser* pTrav)
{
    if (!gEnable)
    {
        return;
    }

    BaseCamera* pCam = (BaseCamera*)&rCam;

    if (gSaveCam != lastSaveCam_)
    {
        if (gSaveCam == true)
        {
            pCam->GetPos(saveCamPos_);
            pCam->GetInvViewTrans(saveCamTrans_);
            saveCamSect_ = pCam->GetSector();
        }
        lastSaveCam_ = gSaveCam;
    }

    if (gSaveCam)
    {
        return;
    }

    for (Sector** ppSect = sectors_.Begin(); ppSect != sectors_.End(); ++ppSect)
    {
        if (*ppSect)
        {
            (*ppSect)->SetTravMark(false);
        }
    }
    rootSect_.SetTravMark(false);

    for (Portal** ppPortal = portals_.Begin(); ppPortal != portals_.End(); ++ppPortal)
    {
        if (*ppPortal)
        {
            (*ppPortal)->clipMark_ = false;
            (*ppPortal)->travmark_ = 0;
        }
    }

    ++_cframe;
    UpdateDynamics();
    TraversePortals(rCam, pTrav);
}

void pvs::Manager::UpdateDynamics(pvs::Sector& rSect)
{
    for (util::SLNode<pvs::IDisplayable*>* pNode = rSect.dynamics_.first_; pNode; pNode = pNode->next_)
    {
        if (pNode->elem_)
        {
            pNode->elem_->Update(*this);
        }
    }
}

void pvs::Manager::UpdateDynamics()
{
    for (Sector** ppSect = sectors_.Begin(); ppSect != sectors_.End(); ++ppSect)
    {
        UpdateDynamics(**ppSect);
    }
    UpdateDynamics(rootSect_);
}

bool gBackFaceCull = true;

bool gProximityTest = true;

bool gDebugDraw;

static RedCommandConsole g_BackFaceCull("vis.BackFaceCull", MultiVar(&gBackFaceCull));

static RedCommandConsole g_ProximityTest("vis.ProximityTest", MultiVar(&gProximityTest));

static RedCommandConsole g_DebugDraw("vis.DebugDraw", MultiVar(&gDebugDraw));
