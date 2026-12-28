#pragma once

#include <stddef.h>

#include "PebbleFL/Common/PblVector.h"

class CameraManager;
class PblMatrix;
class RedCamera;

extern PblVector3 gVectorZero;

class GameCamera
{
public:
    GameCamera(CameraManager* pManager, int iView) : mManager(pManager), mView(iView) {}

    virtual ~GameCamera() {}

    virtual void Update(float) {}

    virtual void SetupCamera(RedCamera*, float) {}

    virtual void SetupInterpolatedCamera(RedCamera*) {}

    virtual void SetupIconVisibility(int) {}

    virtual void SetMatrix(const PblMatrix&) {}

    virtual PblVector3 GetVelocity() { return gVectorZero; }

    CameraManager* mManager;
    int mView;
};
