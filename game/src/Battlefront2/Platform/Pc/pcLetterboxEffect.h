#pragma once

#include "RedEngineFL/Application/Renderable.h"

class LetterboxEffectRenderable : public Renderable
{
public:

    LetterboxEffectRenderable()
        : Renderable(9)
    {
    }

    virtual void Render(int value);
};

class LetterboxEffect
{
public:
    static void Init();
};
