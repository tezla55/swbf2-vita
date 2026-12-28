#pragma once
#include "PebbleFL/Common/PblHandle.h"

#include <stddef.h>
#include "GamePath.h"

class AIPath;
class GameObject;
class PblVector3;

namespace AI
{

class PatrolPath : public GamePath
{
public:

    class NodeProperties
    {
    public:

        NodeProperties();

        static bool ReadPropertyScope(PblConfig& config, PblConfig::Data& data,
                                      RedPath::PathObject object,
                                      RedPath::PathObjectType type, void* pUserData);

        float mWaitMin;
        float mWaitMax;
    };

    PatrolPath();
    virtual ~PatrolPath();

    virtual bool Read(PblConfig& config);

    const PblVector3* GetPointPosition(int iIndex) const;
    const NodeProperties& GetNodeProperties(unsigned int uIndex) const;
    void SetReservingObject(const GameObject* pObj);
    const GameObject* GetReservingObject();
    AIPath* GetAIPath();

    static int RequestPatrolPaths(const PblVector3& pos, float fRadius, int iMax,
                                  PatrolPath** ppPaths);

protected:

    static bool ReadPropertyScope(PblConfig& config, PblConfig::Data& data,
                                  RedPath::PathObject object,
                                  RedPath::PathObjectType type, void* pUserData);

public:

    static PblList<PatrolPath> sList;
    static void DestroyAll();

    NodeProperties* mNodeProps;
    PblHandle<const GameObject> mReservingObject;
    float mReservingTime;
};
}

namespace AI
{

class PatrolPathFactory : public GamePathFactory
{
public:
    PatrolPathFactory() : GamePathFactory(0xD4966D93  ) {}

    virtual GamePath* CreatePath() const;
};
}
