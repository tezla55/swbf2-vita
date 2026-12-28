#pragma once

#include "Thread.h"

class StatIconDisplay : public Thread
{
public:

    StatIconDisplay();

    virtual ~StatIconDisplay();

    virtual bool Update(float fDeltaTime);

    static void Create();

    static void Destroy();

    static StatIconDisplay* sInstance[1];
};
