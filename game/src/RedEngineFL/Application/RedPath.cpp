#include "RedPath.h"
#include "PebbleFL/Common/PblHashTable.h"
#include <new>

RedPath::List RedPath::sPathList;

int RedPath::sAllocExtraPathNodes;

RedPath::NodeArray::NodeArray() : mNodes(0), mNumNodes(0)
{
}

RedPath::RedPath() : mName(0), mType(Bad)
{
}

RedPath::NodeArray::~NodeArray()
{
    if (mNodes)
    {
        FreeNodes();
    }
}

RedPath::~RedPath()
{
    sPathList.Clear();
}

template void PblList<RedPath>::Clear();

void RedPath::List::Add(RedPath* const pPath)
{
    PblList<RedPath>::Add(&pPath->mNode, pPath);
}

void RedPath::AddToPathList(RedPath* const pPath)
{
    sPathList.Add(pPath);
}

bool RedPath::NodeArray::AllocNodes(unsigned int uNumNodes)
{
    if (uNumNodes)
    {
        mNodes = new Node[uNumNodes];
        if (mNodes)
        {
            mNumNodes = uNumNodes;
            return true;
        }
    }
    return false;
}

void RedPath::ClearPaths()
{
    sPathList.Clear();
}

const RedPath* RedPath::List::Find(unsigned int uName) const
{
    for (PblList<RedPath>::Itor it(*this); it; ++it)
    {
        if (it->GetName() == uName)
        {
            return it;
        }
    }
    return 0;
}

void RedPath::NodeArray::FreeNodes()
{
    if (mNodes)
    {
        delete[] mNodes;
        mNumNodes = 0;
    }
}

unsigned int RedPath::GetName() const
{
    return mName;
}

void RedPath::SetName(unsigned int uName)
{
    mName = uName;
}

RedPath::Node& RedPath::NodeArray::GetNode(unsigned int i)
{
    return mNodes[i];
}

const RedPath::Node& RedPath::NodeArray::GetNode(unsigned int i) const
{
    return mNodes[i];
}

const RedPath::Node& RedPath::GetNode(int i) const
{
    return mNodeArray.GetNode(i);
}

unsigned int RedPath::NodeArray::GetNumNodes() const
{
    return mNumNodes;
}

int RedPath::GetNumPoints() const
{
    return mNodeArray.GetNumNodes();
}

const PblVector3& RedPath::GetPointPosition(int i) const
{
    return GetNode(i).mPosition;
}

const PblQuaternion& RedPath::GetPointRotation(int i) const
{
    return GetNode(i).mRotation;
}

RedPath::SplineType RedPath::GetSplineType() const
{
    return mSplineType;
}

bool RedPath::Read(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        if (data.GetId() == 0x84874D36u  )
        {
            if (data.GetNumArgs())
            {
                mName = PblHash(data.GetStringArg(0));
            }
            else
            {
                mName = 0;
            }

            PblConfig scope(config.ReadNextScope(), true);
            while (!scope.IsDone())
            {
                PblConfig::Data child = scope.ReadNextData();
                ReadScope(scope, child, ReadPropertyScope, 0,
                          Node::ReadPropertyScope, 0);
            }
            break;
        }
    }
    return true;
}

bool RedPath::Node::ReadPropertyScope(PblConfig& config, PblConfig::Data& data,
                                      PathObject object, PathObjectType type, void* pUserData)
{
    return true;
}

bool RedPath::ReadPropertyScope(PblConfig& config, PblConfig::Data& data,
                                PathObject object, PathObjectType type, void* pUserData)
{
    return true;
}

bool RedPath::Node::ReadScope(PblConfig& config, PblConfig::Data& data,
                              bool (__cdecl* pPropFn)(PblConfig&, PblConfig::Data&, PathObject, PathObjectType, void*),
                              void* pUserData)
{
    switch (data.GetId())
    {
    case 0x11DE6CDCu:
        {
            PblConfig scope(config.ReadNextScope(), true);
            while (!scope.IsDone())
            {
                PblConfig::Data child = scope.ReadNextData();
                if (pPropFn)
                {
                    PathObject object;
                    object.node = this;
                    pPropFn(scope, child, object, pathObjectType_PathNode, pUserData);
                }
            }
        }
        return true;
    case 0x21AC415Fu:
        mRotation._fS = data.GetFloatArg(0);
        mRotation._fX = data.GetFloatArg(1);
        mRotation._fY = data.GetFloatArg(2);
        mRotation._fZ = data.GetFloatArg(3);
        return true;
    case 0x934F4E0Au:
        mPosition.x = data.GetFloatArg(0);
        mPosition.y = data.GetFloatArg(1);
        mPosition.z = -data.GetFloatArg(2);
        return true;
    }
    return false;
}

bool RedPath::NodeArray::ReadScope(PblConfig& config, PblConfig::Data& data,
                                   bool (__cdecl* pPropFn)(PblConfig&, PblConfig::Data&, PathObject, PathObjectType, void*),
                                   void* pUserData)
{
    if (data.GetId() != 0x514E905Au  )
    {
        return false;
    }

    AllocNodes(data.GetUint32Arg(0) + sAllocExtraPathNodes);

    PblConfig scopeData = config.ReadNextScope();
    PblConfig scope(scopeData, true);
    unsigned int i = 0;
    while (!scope.IsDone())
    {
        PblConfig::Data child = scope.ReadNextData();
        if (child.GetId() == 0xB1C14E0Du  )
        {
            PblConfig nodeScope(scope.ReadNextScope(), true);
            while (!nodeScope.IsDone())
            {
                PblConfig::Data prop = nodeScope.ReadNextData();
                mNodes[i].ReadScope(nodeScope, prop, pPropFn, pUserData);
            }
            ++i;
        }
    }
    return true;
}

bool RedPath::ReadScope(PblConfig& config, PblConfig::Data& data,
                        bool (__cdecl* pPathPropFn)(PblConfig&, PblConfig::Data&, PathObject, PathObjectType, void*),
                        void* pPathUserData,
                        bool (__cdecl* pNodePropFn)(PblConfig&, PblConfig::Data&, PathObject, PathObjectType, void*),
                        void* pNodeUserData)
{
    switch (data.GetId())
    {
    case 0x89348E46u:
        mType = (Type)data.GetUint32Arg(0);
        return true;
    case 0x11DE6CDCu:
        {
            PblConfig scope(config.ReadNextScope(), true);
            while (!scope.IsDone())
            {
                PblConfig::Data child = scope.ReadNextData();
                if (pPathPropFn)
                {
                    PathObject object;
                    object.path = this;
                    pPathPropFn(scope, child, object, pathObjectType_Path, pPathUserData);
                }
            }
        }
        return true;
    case 0x8134A814u:
        {
            unsigned int uSpline = PblHash(data.GetStringArg(0));
            switch (uSpline)
            {
            case 0x002DBEBEu:
                mSplineType = CatmullRom;
                break;
            case 0x9C265311u:
                mSplineType = Hermite;
                break;
            default:
                mSplineType = uSpline == 0xD00594C0u   ? Linear : None;
                break;
            }
        }
        break;
    case 0x67F79061u:
    case 0x9259CD79u:
    case 0xD7BDF66Fu:
    case 0xD872E2A5u:
        break;
    default:
        if (mNodeArray.ReadScope(config, data, pNodePropFn, pNodeUserData))
        {
            return true;
        }
        break;
    }
    return false;
}
