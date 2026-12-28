#include "sndsourcetransport.h"

namespace Snd
{

SourceTransport::PlayState SourceTransport::GetCurrentPlayState() const
{

    const unsigned int uiFlags = mFlags;

    if (uiFlags & flags_playing)
    {
        return playState_playing;
    }

    if (uiFlags & flags_paused)
    {
        return playState_paused;
    }

    if (uiFlags & flags_pausing)
    {
        return playState_pausing;
    }

    return (PlayState)(((unsigned char)uiFlags & flags_stopped) >> 4);
}

SourceTransport::PlayState SourceTransport::GetPlayState() const
{

    const unsigned int uiFlags = mFlags;

    PlayState eState;
    if (uiFlags & flags_playing)
    {
        eState = playState_playing;
    }
    else if (uiFlags & flags_paused)
    {
        eState = playState_paused;
    }
    else if (uiFlags & flags_pausing)
    {
        eState = playState_pausing;
    }
    else
    {
        eState = (PlayState)(((unsigned char)uiFlags & flags_stopped) >> 4);
    }

    PlayState eDesired;
    if (uiFlags & flags_updatePlay)
    {
        eDesired = playState_playing;
    }
    else if (uiFlags & flags_updatePause)
    {
        eDesired = playState_paused;
    }
    else
    {
        eDesired = (PlayState)(((unsigned char)uiFlags & flags_updateStop) * 2);
    }

    if (uiFlags & flags_returnCurrentPlayState)
    {
        return eState;
    }

    if (eDesired != playState_invalid)
    {
        eState = eDesired;
    }

    return eState;
}

SourceTransport::PlayState SourceTransport::QueryDesiredPlayState() const
{

    const unsigned int uiFlags = mFlags;

    if (uiFlags & flags_updatePlay)
    {
        return playState_playing;
    }

    if (uiFlags & flags_updatePause)
    {
        return playState_paused;
    }

    return (PlayState)(((unsigned char)uiFlags & flags_updateStop) * 2);
}

void SourceTransport::SetDesiredPlayState(PlayState ePlayState)
{

    mFlags = (unsigned short)(mFlags & ~(unsigned int)flags_updateTransport);

    switch (ePlayState)
    {
    case playState_playing:
        mFlags = (unsigned short)(mFlags | (unsigned int)flags_updatePlay);
        break;

    case playState_pausing:
    case playState_paused:
        mFlags = (unsigned short)(mFlags | (unsigned int)flags_updatePause);
        break;

    case playState_stopped:
        mFlags = (unsigned short)(mFlags | (unsigned int)flags_updateStop);
        break;

    default:

        break;
    }
}

void SourceTransport::SetPlayState(PlayState ePlayState)
{

    mFlags = (unsigned short)(mFlags & ~(unsigned int)flags_transport);

    switch (ePlayState)
    {
    case playState_playing:
        mFlags = (unsigned short)(mFlags | (unsigned int)flags_playing);
        break;

    case playState_paused:
        mFlags = (unsigned short)(mFlags | (unsigned int)flags_paused);
        break;

    case playState_pausing:
        mFlags = (unsigned short)(mFlags | (unsigned int)flags_pausing);
        break;

    case playState_stopped:
        mFlags = (unsigned short)(mFlags | (unsigned int)flags_stopped);
        break;

    default:
        break;
    }
}

}
