#pragma once

#include <stddef.h>

#include "GameSound.h"

class PlayableEntitySoundsClass
{
public:

    enum Command
    {
        command_fieldMoveOut = 0,
        command_fieldHold = 1,
        command_fieldFollow = 2,
        command_driverGetIn = 3,
        command_driverGetOut = 4,
        command_passengerMoveOut = 5,
        command_passengerStop = 6,
        command_passengerGetIn = 7,
        command_passengerGetOut = 8,
        command_gunnerAllClear = 9,
        command_gunnerSteady = 10,
        command_gunnerGetIn = 11,
        command_gunnerGetOut = 12,
        command_count = 13
    };

    PlayableEntitySoundsClass();

    bool SetProperty(unsigned int uProperty, const char* pszValue);

    PlayableEntitySoundsClass(const PlayableEntitySoundsClass* pBase);

    GameSound mAICommands[13];
    GameSound mPlayerCommands[13];
    GameSound mSCResponseYessirSound;
    GameSound mSCResponseNosirSound;
};

class PlayableEntitySounds
{
public:

    PlayableEntitySounds(PlayableEntitySoundsClass* pClass);

    virtual ~PlayableEntitySounds();

    virtual const PlayableEntitySoundsClass* GetPlayableEntitySoundsClass() const { return mPESClass; }

    virtual PlayableEntitySoundsClass* GetPlayableEntitySoundsClass() { return mPESClass; }

    PlayableEntitySoundsClass* mPESClass;
};
