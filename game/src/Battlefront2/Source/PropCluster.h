#pragma once

#include <stddef.h>

#include "PropModel.h"
#include "RedEngineFL/Util/RedSceneObject.h"

struct PropClusterLayer
{
    bool mCreateObjectsFlag;
    PblList<PropObject> mObjects;
};

class PropCluster : public RedSceneObject
{
public:
    static const int kMaxLayers = 4;
    PropCluster();
    virtual ~PropCluster();

    void Init(unsigned char id, float fSize);
    void DeleteObjects();
    void UncreateObjects(int iLayer);

    void Setup(int iMapIndex, float fX, float fZ);

    virtual void Render(unsigned char ucViewport, float fDist, unsigned int uiFlags);

    const PropObject* FindPropObject(const PblVector3& vPos, bool bParam) const;

    PropClusterLayer mLayers[kMaxLayers];
    unsigned char mId;
    int mMapIndex;
    unsigned int mWasRenderedFlag;
    float mSize;
};

extern float sGrassDistanceScale;

void SetPropDistanceScale(float fValue);
