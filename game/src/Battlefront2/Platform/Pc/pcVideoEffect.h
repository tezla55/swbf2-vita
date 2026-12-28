#pragma once

#include "RedEngineFL/Application/Renderable.h"

class VideoEffectRenderable : public Renderable
{
public:

    VideoEffectRenderable()
        : Renderable(9)
    {
    }

    virtual void Render(int value);
};

class VideoEffect
{
public:
    static void Init();
};
