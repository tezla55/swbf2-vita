#pragma once

#include "Thread.h"

class ChangeClassDisplay : public Thread
{
public:

    ChangeClassDisplay();

    virtual ~ChangeClassDisplay();

    virtual bool Update(float fDeltaTime);

    static void Create();

    static void Destroy();

    static ChangeClassDisplay* sInstance[1];
};
