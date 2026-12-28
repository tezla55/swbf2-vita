#include "GameSoundStream.h"

GameSoundStream::GameSoundStream()
{
}

const Snd::SoundStream::Properties* GameSoundStream::GetProperties(bool)
{
    if (GetPropertiesType() == type_soundStream)
    {
        return (const Snd::SoundStream::Properties*)GameSound::GetProperties();
    }
    return 0;
}
