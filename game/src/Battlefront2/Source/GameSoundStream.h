#pragma once

#include "GameSound.h"
#include "SoundFL/source/sndsoundstream.h"

class GameSoundStream : public GameSound
{
public:
    GameSoundStream();

    ~GameSoundStream() {}

    const Snd::SoundStream::Properties* GetProperties(bool);
};
