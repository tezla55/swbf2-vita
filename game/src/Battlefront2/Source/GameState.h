#pragma once

#include <stddef.h>
#include "RedEngineFL/Util/RedRegion.h"
#include "PebbleFL/Common/PblTimeBase.h"

class SoundStaticRegionFactory : public RedRegionFactory
{
public:
    SoundStaticRegionFactory() : RedRegionFactory("soundstatic") {}

    virtual void* CreateRegion(RedRegionDesc& desc, const char* pcName) const;
};

class SoundStreamRegionFactory : public RedRegionFactory
{
public:
    SoundStreamRegionFactory() : RedRegionFactory("soundstream") {}

    virtual void* CreateRegion(RedRegionDesc& desc, const char* pcName) const;
};

namespace GameState
{

class State
{
public:

    virtual ~State() {}
    virtual void Enter();
    virtual void Update(float, float);
    virtual void Exit();
};

class MissionState : public State
{
public:

    class State
    {
    public:

        virtual ~State() {}
        virtual void Enter();
        virtual void Update(float, float);
        virtual void Exit();
    };

    class PlayState : public State
    {
    public:

        class State
        {
        public:

            virtual ~State() {}
            virtual void Enter();
            virtual void Update(float, float);
            virtual void Exit();
        };

        class NormalState : public State
        {
        public:

            virtual ~NormalState() {}
            virtual void Enter();
            virtual void Update(float, float);
            virtual void Exit();
        };

        class PausedState : public State
        {
        public:

            virtual ~PausedState() {}
            virtual void Enter();
            virtual void Update(float, float);
            virtual void Exit();
        };

        virtual ~PlayState() {}
        virtual void Enter();
        virtual void Update(float, float);
        virtual void Exit();

        static NormalState _NormalState;
        static PausedState _PausedState;
    };

    static PlayState _PlayState;

    virtual ~MissionState() {}
    virtual void Enter();
    virtual void Update(float, float);
    virtual void Exit();

    static State* _pCurrentState;

    static void SetState(unsigned int uiState);

private:

    static void _SetState(State* pState);
};

class ShellState : public State
{
public:

    virtual ~ShellState() {}
    virtual void Enter();
    virtual void Update(float, float);
    virtual void Exit();
};

void SetState(unsigned int uiState);
unsigned int GetState();
bool Update();

void _SetState(State* pState);

void UpdateTime();

void PostStateCleanup(bool bMission);

void PreStateInit(bool bMission);

void OneTimeInit();

void JournalStartTimes();

void SetIgnoreNextUpdate(bool bIgnore);

bool GetKioskMode();

void OneTimeCleanup();

void CreateBaseExplosionClasses();
void CreateBaseOrdnanceClasses();
void CreateBaseWeaponClasses();
void CreateBaseEntityClasses();

extern PblTimeBase _TimeBase;
extern PblTimeBase _TotalTimeBase;
extern PblTimeBase _SystemTimeBase;

inline PblTimeBase* GetSystemTimeBase() { return &_SystemTimeBase; }
}

extern bool gMemoryPoolErrors;
