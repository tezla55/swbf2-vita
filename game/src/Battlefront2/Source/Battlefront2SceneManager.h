#pragma once

#include "RedEngineFL/Util/RedSceneManager.h"

class FrontlineSceneManager : public RedSceneManager
{
public:

    FrontlineSceneManager();

protected:
    virtual void BeginSceneRender();
    virtual void EndSceneRender();
};
