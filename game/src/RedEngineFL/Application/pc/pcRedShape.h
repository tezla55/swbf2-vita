#pragma once

#include <stddef.h>

#include "RedEngineFL/Application/Renderable.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblVector.h"

class RedShape : public Renderable
{
public:

    RedShape();

    virtual ~RedShape() {}

    virtual void Render(int value) = 0;

    void SetColor(RedColor color)
    {
        _color = ((((unsigned int)color.a << 8 | color.r) << 8 | color.g) << 8) | color.b;
    }

    PblMatrix _Matrix;
    PblMatrix* _pMatrix;
    PblVector3 _vMin;
    PblVector3 _vMax;
    unsigned int _color;
};

class RedSphereShape : public RedShape
{
public:

    RedSphereShape();

    virtual ~RedSphereShape() {}

    virtual void Render(int value);
};

class RedTetrahedronShape : public RedShape
{
public:

    RedTetrahedronShape();

    virtual ~RedTetrahedronShape() {}

    virtual void Render(int value);
};
