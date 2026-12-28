#include "GameSoundParameterized.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "SoundFL/source/sndsoundparameterized.h"

GameSoundParameterized::GameSoundParameterized()
{
    mProps = 0;
}

void GameSoundParameterized::SetID(const char* pName)
{
    if (pName)
    {
        mProps = Snd::SoundParameterized::Properties::FindByHashID(PblHash(pName));
    }
}

GameSoundParameterized& GameSoundParameterized::operator=(const GameSoundParameterized& other)
{
    mProps = other.mProps;
    return *this;
}
