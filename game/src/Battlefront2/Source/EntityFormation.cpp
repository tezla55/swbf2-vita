#include <string.h>
#include <d3dx9math.h>
#include <new>
#include "EntityFormation.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMatrix.h"

PblList<EntityFormation> EntityFormation::sList;

EntityFormation::EntityFormation()
    : mRootIndex(0), mNodeMembers(0)
{
    mRootIsSlot = true;
    sList.Add((PblList<EntityFormation>::Node*)&mNode, this);
}

EntityFormation::~EntityFormation()
{
    sList.Remove((PblList<EntityFormation>::Node*)&mNode);
    if (mNodeMembers)
    {
        delete[] mNodeMembers;
        mNodeMembers = 0;
    }
}

void EntityFormation::CalculatePoint(int i, const PblMatrix& matrix, PblVector3& point) const
{
    point = matrix.ApplyRotation(GetPointPosition(i));
}

int EntityFormation::GetNumSlots() const
{
    int iNumSlots = GetNumPoints();
    if (!mRootIsSlot)
    {
        --iNumSlots;
    }
    return iNumSlots;
}

bool EntityFormation::RootIsSlot() const
{
    return mRootIsSlot;
}

int EntityFormation::GetRootIndex() const
{
    return mRootIndex;
}

bool EntityFormation::MemberIsSupported(unsigned int uMember, int iSlot) const
{
    if (mNodeMembers)
    {
        unsigned int uSlotMember = mNodeMembers[iSlot];
        if (uSlotMember && uSlotMember != uMember)
        {
            return false;
        }
    }
    return true;
}

bool EntityFormation::Read(PblConfig& config)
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
                          ReadNodePropertyScope, this);
            }

            unsigned int uNumNodes = GetNumPoints();
            if (uNumNodes)
            {
                Node& root = mNodeArray.GetNode(mRootIndex);
                PblVector3 vRootPos = root.mPosition;
                PblQuaternion qInverse = root.mRotation.Inverse();
                for (unsigned int i = 0; i < uNumNodes; ++i)
                {
                    PblVector3& vPos = mNodeArray.GetNode(i).mPosition;
                    vPos.x -= vRootPos.x;
                    vPos.y -= vRootPos.y;
                    vPos.z -= vRootPos.z;
                    qInverse.RotateVector(vPos);
                }
            }
            break;
        }
    }
    return false;
}

const EntityFormation* EntityFormation::Find(unsigned int uName)
{
    for (PblList<EntityFormation>::Itor it(sList); it; ++it)
    {
        if (it->GetName() == uName)
        {
            return it;
        }
    }
    return 0;
}

void EntityFormation::DestroyAll()
{
    PblList<EntityFormation>::Itor it(sList);
    while (it)
    {
        EntityFormation* pFormation = it;
        ++it;
        delete pFormation;
    }
}

bool EntityFormation::ReadPropertyScope(PblConfig& config, PblConfig::Data& data,
                                        PathObject object, PathObjectType type, void* pUserData)
{
    if (data.GetId() != 0xC1E3FA81u  )
    {
        return RedPath::ReadPropertyScope(config, data, object, type, pUserData);
    }
    ((EntityFormation*)object.path)->mRootIsSlot = data.GetFloatArg(0) > 0.0f;
    return true;
}

bool EntityFormation::ReadNodePropertyScope(PblConfig& config, PblConfig::Data& data,
                                            PathObject object, PathObjectType type, void* pUserData)
{
    EntityFormation* pFormation = (EntityFormation*)pUserData;
    switch (data.GetId())
    {
    case 0x20FD0E45u:
        if (data.GetFloatArg(0) > 0.0f)
        {
            pFormation->mRootIndex = (unsigned int)((char*)object.node - (char*)&pFormation->mNodeArray.GetNode(0)) / sizeof(Node);
        }
        return true;

    case 0x8129238Eu:
        if (!pFormation->mNodeMembers)
        {
            unsigned int uNumNodes = pFormation->GetNumPoints();
            pFormation->mNodeMembers = new unsigned int[uNumNodes];
            memset(pFormation->mNodeMembers, 0, uNumNodes * sizeof(unsigned int));
        }
        {
            unsigned int uMember = PblHash(data.GetStringArg(0));
            pFormation->mNodeMembers[(unsigned int)((char*)object.node - (char*)&pFormation->mNodeArray.GetNode(0)) / sizeof(Node)] = uMember;
        }
        return true;
    }
    return Node::ReadPropertyScope(config, data, object, type, pUserData);
}
