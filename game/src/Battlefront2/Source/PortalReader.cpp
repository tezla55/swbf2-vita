#include <d3dx9math.h>
#include "PortalReader.h"

#include "Entity.h"
#include "EntityProp.h"
#include "PebbleFL/Common/PblConfig.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Util/ext/hashtable.h"
#include "RedEngineFL/Util/ext/BaseString.h"
#include "PebbleFL/Common/PblQuaternion.h"
#include <math.h>

namespace pvs
{

PortalReader::PortalReader(IManager& manager)
    : manager_(manager)
{
}

void PortalReader::FindRegisterStatics(ISector& sector)
{
    for (unsigned int* it = sector.GetStaticNames().Begin(); it != sector.GetStaticNames().End(); ++it)
    {
        EntityEx* pEntity = EntityEx::Find(*it);
        if (pEntity && pEntity->IsRtti(EntityProp::rttiHashEntityProp))
        {
            IDisplayable& displayable = *(EntityProp*)pEntity;
            displayable.SetPortalActive(true);
            sector.RegisterStatic(displayable);
        }
    }
}

void PortalReader::Read(ISector& sector, PblConfig& config, const char* pcName)
{

    namedSectors_[pcName] = &sector;
    geo::ExtrudedPoly3D& bound = sector.GetBound();

    float fHeight = 0.0f;
    util::Vector<geo::Vector2<float> > points;
    util::Vector<util::BaseString> objects;
    util::BaseString object;

    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();

        static PblConfigSR base(data, "Base");
        if (base.GetNode(data))
        {
            bound.min_ = data.GetFloatArg(0);
            continue;
        }
        static PblConfigSR height(data, "Height");
        if (height.GetNode(data))
        {
            fHeight = data.GetFloatArg(0);
            continue;
        }
        static PblConfigSR point(data, "Point");
        if (point.GetNode(data))
        {
            geo::Vector2<float> v;
            v.x = data.GetFloatArg(0);
            v.y = data.GetFloatArg(1);
            points.Add(v);
            continue;
        }
        static PblConfigSR objectNode(data, "Object");
        if (!objectNode.GetNode(data))
        {
            break;
        }
        object.Set(data.GetStringArg(0));
        objects.Add(object);
    }

    sector.GetStaticNames().SetSize(objects.GetSize());
    util::BaseString* pName = objects.Begin();
    for (int i = 0; pName != objects.End(); ++pName, ++i)
    {
        const char* pcName = *pName;
        unsigned int uiHash = PblHash(pcName);
        sector.GetStaticNames()[i] = uiHash;
    }

    FindRegisterStatics(sector);

    bound.max_ = bound.min_ + fHeight;
    bound.points_.SetSize(points.GetSize());
    const geo::Vector2<float>* pPoint = points.Begin();
    for (geo::Vector2<float>* it = bound.points_.Begin(); it != bound.points_.End(); ++it, ++pPoint)
    {
        geo::Vector2<float> v;
        v.x = pPoint->x;
        v.y = -pPoint->y;
        *it = v;
    }

}

}

namespace pvs
{

void PortalReader::Read(IPortal& portal, PblConfig& config, IManager& manager, const char* pcName)
{
    geo::Vector3<float> lower;
    geo::Vector3<float> upper;
    PblVector3 position(0.0f, 0.0f, 0.0f);
    PblQuaternion rotation;
    rotation._fX = 0.0f;
    rotation._fY = 0.0f;
    rotation._fZ = 0.0f;
    rotation._fS = 1.0f;
    float fWidth = 0.0f;
    float fHeight = 0.0f;
    util::BaseString sector1;
    util::BaseString sector2;

    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();

        static PblConfigSR lowerCorner(data, "LowerCorner");
        if (lowerCorner.GetNode(data))
        {
            lower = geo::Vector3<float>(data.GetFloatArg(0), data.GetFloatArg(1), data.GetFloatArg(2));
            continue;
        }
        static PblConfigSR upperCorner(data, "UpperCorner");
        if (upperCorner.GetNode(data))
        {
            upper = geo::Vector3<float>(data.GetFloatArg(0), data.GetFloatArg(1), data.GetFloatArg(2));
            continue;
        }
        static PblConfigSR positionNode(data, "Position");
        if (positionNode.GetNode(data))
        {
            position = PblVector3(data.GetFloatArg(0), data.GetFloatArg(1), data.GetFloatArg(2));
            continue;
        }
        static PblConfigSR rotationNode(data, "Rotation");
        if (rotationNode.GetNode(data))
        {
            rotation._fX = -data.GetFloatArg(3);
            rotation._fY = data.GetFloatArg(0);
            rotation._fZ = -data.GetFloatArg(1);
            rotation._fS = data.GetFloatArg(2);
            continue;
        }
        static PblConfigSR widthNode(data, "width");
        if (widthNode.GetNode(data))
        {
            fWidth = data.GetFloatArg(0);
            continue;
        }
        static PblConfigSR heightNode(data, "height");
        if (heightNode.GetNode(data))
        {
            fHeight = data.GetFloatArg(0);
            continue;
        }
        static PblConfigSR sector1Node(data, "Sector1");
        if (sector1Node.GetNode(data))
        {
            sector1.Set(data.GetStringArg(0));
            continue;
        }
        static PblConfigSR sector2Node(data, "Sector2");
        if (!sector2Node.GetNode(data))
        {
            break;
        }
        sector2.Set(data.GetStringArg(0));
    }

    const char* pcLeft = sector1;
    portal.SetLeft(namedSectors_[pcLeft]);
    const char* pcRight = sector2;
    portal.SetRight(namedSectors_[pcRight]);

    ISector* pRoot = &manager.GetRootSector();
    if (!portal.GetLeft())
    {
        portal.SetLeft(pRoot);
    }
    if (!portal.GetRight())
    {
        portal.SetRight(pRoot);
    }

    geo::Poly3D quad;

    geo::Vector3<float> d(upper.x - lower.x, upper.y - lower.y, upper.z - lower.z);
    if ((float)sqrt((double)(d.x * d.x + d.y * d.y + d.z * d.z)) > 0.0f)
    {
        geo::Poly3D& poly = portal.GetPoly();
        poly.points_.SetSize(4);
        poly.points_[0] = geo::Vector3<float>(upper.x, upper.z, upper.y);
        poly.points_[1] = geo::Vector3<float>(lower.x + 0.0f, lower.z + d.z, lower.y + 0.0f);
        poly.points_[2] = geo::Vector3<float>(lower.x, lower.z, lower.y);
        poly.points_[3] = geo::Vector3<float>(upper.x - 0.0f, upper.z - d.z, upper.y - 0.0f);
    }
    else
    {
        float fHalfWidth = fWidth * 0.5f;
        float fHalfHeight = fHeight * 0.5f;
        geo::Vector3<float> corners[4] = {
            geo::Vector3<float>(fHalfWidth, -fHalfHeight, 0.0f),
            geo::Vector3<float>(fHalfWidth, fHalfHeight, 0.0f),
            geo::Vector3<float>(-fHalfWidth, fHalfHeight, 0.0f),
            geo::Vector3<float>(-fHalfWidth, -fHalfHeight, 0.0f),
        };
        position.z = -position.z;

        PblMatrix transform(rotation, position);

        portal.GetPoly().points_.SetSize(4);
        const geo::Vector3<float>* pCorner = corners;
        for (geo::Vector3<float>* it = portal.GetPoly().points_.Begin(); it != portal.GetPoly().points_.End(); ++it, ++pCorner)
        {
            geo::Vector3<float> v;
            D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&v), reinterpret_cast<const D3DXVECTOR3*>(pCorner), reinterpret_cast<const D3DXMATRIX*>(&transform));
            *it = v;
        }
    }

    portal.InitBound();
}

void PortalReader::Read(IManager& manager, PblConfig& config)
{
    int iNumPortals = 0;
    PblConfig cfg(config, true);

    while (!cfg.IsDone())
    {
        PblConfig::Data data = cfg.ReadNextData();

        static PblConfigSR sector(data, "Sector");
        if (sector.GetNode(data))
        {
            const char* pcName = data.GetStringArg(0);
            PblConfig scope(cfg.ReadNextScope(), true);
            Read(*manager.NewSector(), scope, pcName);
        }
        else
        {
            static PblConfigSR portal(data, "Portal");
            if (!portal.GetNode(data))
            {
                break;
            }
            PblConfig scope(cfg.ReadNextScope(), true);
            Read(*manager.NewPortal(), scope, manager, data.GetStringArg(0));
            ++iNumPortals;
        }
    }

    ISector& root = manager_.GetRootSector();
    for (int i = 0; i < iNumPortals; ++i)
    {
        IPortal* pPortal = manager.GetPortal(i);
        ISector* pLeft = pPortal->GetLeft();
        ISector* pRight = pPortal->GetRight();
        pLeft->AddPortal(pPortal);
        pRight->AddPortal(pPortal);
    }

    PblHashTable<EntityEx, 1024>& map = EntityEx::GetEntityMap();
    for (PblHashTable<EntityEx, 1024>::Itor it = map.Begin(); it != map.End(); ++it)
    {
        EntityEx* pEntity = it;
        if (pEntity && pEntity->IsRtti(EntityProp::rttiHashEntityProp))
        {
            IDisplayable& displayable = *(EntityProp*)pEntity;
            if (!displayable.GetSector())
            {
                displayable.SetPortalActive(true);
                root.RegisterStatic(displayable);
            }
        }
    }
}

}

typedef util::HashTable<pvs::ISector*, char const*, util::TNewArrayAlloc<pvs::ISector*> > PortalReaderSectorTable_;
typedef util::HashTable_<pvs::ISector*, char const*, PortalReaderSectorTable_::ElemVecT,
                         PortalReaderSectorTable_::KeyVecT, PortalReaderSectorTable_::HashVecT>
    PortalReaderSectorTableBase_;

template PortalReaderSectorTableBase_::HashTable_();

template pvs::ISector*& PortalReaderSectorTableBase_::Get(char const* const&);

template unsigned int PortalReaderSectorTableBase_::FindIndex_(unsigned int) const;

template void PortalReaderSectorTable_::Reallocate(int);

template bool util::Vector<pvs::ISector*, util::BaseArray<pvs::ISector*, util::TypedArrayAllocator<pvs::ISector*, util::TNewArrayAlloc<pvs::ISector*> > > >::SetSize_(int, bool);

template bool util::BaseArray<pvs::ISector*, util::TypedArrayAllocator<pvs::ISector*, util::TNewArrayAlloc<pvs::ISector*> > >::Reserve_(int, bool);

template bool util::Vector<char const*, util::BaseArray<char const*, util::TypedArrayAllocator<char const*, util::TNewArrayAlloc<pvs::ISector*> > > >::SetSize_(int, bool);

template bool util::BaseArray<char const*, util::TypedArrayAllocator<char const*, util::TNewArrayAlloc<pvs::ISector*> > >::Reserve_(int, bool);

template bool util::Vector<unsigned int, util::BaseArray<unsigned int, util::TypedArrayAllocator<unsigned int, util::TNewArrayAlloc<pvs::ISector*> > > >::SetSize_(int, bool);

template bool util::BaseArray<unsigned int, util::TypedArrayAllocator<unsigned int, util::TNewArrayAlloc<pvs::ISector*> > >::Reserve_(int, bool);

template PblHashTable<EntityEx, 1024>::Itor PblHashTable<EntityEx, 1024>::Begin() const;

template const PblHashTable<EntityEx, 1024>::Itor& PblHashTable<EntityEx, 1024>::Itor::operator++();

template bool util::Vector<util::BaseString>::Add(util::BaseString const&);

template util::BaseArray<util::BaseString>::~BaseArray();

template bool util::BaseArray<util::BaseString>::Reserve_(int, bool);

template util::BaseString* util::TypedArrayAllocator<util::BaseString, util::NewAllocator>::Allocate_(int&);

template bool util::Vector<char>::SetSize_(int, bool);

template bool util::BaseArray<char>::Reserve_(int, bool);

template bool util::Vector<unsigned int>::SetSize_(int, bool);

template bool util::BaseArray<unsigned int>::Reserve_(int, bool);

template pvs::ISector** util::TypedArrayAllocator<pvs::ISector*, util::TNewArrayAlloc<pvs::ISector*> >::Allocate_(int&);

template bool util::Vector<geo::Vector2<float> >::Add(geo::Vector2<float> const&);

template bool util::Vector<geo::Vector2<float> >::SetSize_(int, bool);

template bool util::BaseArray<geo::Vector2<float> >::Reserve_(int, bool);

template geo::Vector2<float>* util::TypedArrayAllocator<geo::Vector2<float>, util::NewAllocator>::Allocate_(int&);

template bool util::Vector<geo::Vector3<float> >::SetSize_(int, bool);

template bool util::BaseArray<geo::Vector3<float> >::Reserve_(int, bool);

template geo::Vector3<float>* util::TypedArrayAllocator<geo::Vector3<float>, util::NewAllocator>::Allocate_(int&);

template char const** util::TypedArrayAllocator<char const*, util::TNewArrayAlloc<pvs::ISector*> >::Allocate_(int&);

template unsigned int* util::TypedArrayAllocator<unsigned int, util::TNewArrayAlloc<pvs::ISector*> >::Allocate_(int&);
