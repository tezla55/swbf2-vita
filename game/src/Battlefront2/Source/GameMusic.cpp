#include "GameMusic.h"

#include "GameLoop.h"
#include "GameState.h"
#include "Music.h"

GameMusic::GameMusic()
{
    mMusic = 0;
    mPlayState = 0;
}

GameMusic::~GameMusic()
{
}

void GameMusic::Play()
{
    if (GameLoop::IsGameOver() && GameState::GetState() == 0x11E1FC01  )
    {
        return;
    }
    if (mMusic && (mPlayState == playState_stopped ||
                   mMusic->GetCurrentPlayState() == Music::playState_stopped))
    {
        mMusic->Play();
        mPlayState = playState_playing;
    }
}

void GameMusic::Stop()
{
    if (mMusic && mPlayState == playState_playing)
    {
        mMusic->Stop();
        mPlayState = playState_stopped;
    }
}

GameMusic::PlayState GameMusic::GetCurrentPlayState() const
{
    PlayState state = (PlayState)mPlayState;
    if (mMusic)
    {
        switch (mMusic->GetCurrentPlayState())
        {
        case Music::playState_stopping:
        case Music::playState_stopped:
        case Music::playState_pausing:
        case Music::playState_paused:
            state = playState_stopped;
            break;
        case Music::playState_starting:
        case Music::playState_playing:
            state = playState_playing;
            break;
        }
    }
    return state;
}

void GameMusic::SetID(const char* pcID)
{
    Stop();
    mMusic = Music::FindByID(pcID);
    mPlayState = mMusic ? playState_stopped : playState_invalid;
}

bool GameMusic::ReadyToPlay() const
{
    return mMusic && !(mMusic->GetInactiveTimeLeft() > 0.0f);
}

GameMusic& GameMusic::operator=(const GameMusic& rhs)
{
    mMusic = rhs.mMusic;
    mPlayState = rhs.mPlayState;
    return *this;
}
