#include "PblTimeBase.h"

#include <windows.h>

int PblTimeBase::TICK_SHIFT = 12;

unsigned __int64 PblTimeBase::_iTicksPerSecond;

unsigned __int64 PblTimeBase::_iTicksPerFrame;

float PblTimeBase::_fSecondsPerTick;

PblTimeBase::PblTimeBase()
{
    _iValue = 0;

    if (_iTicksPerSecond == 0)
    {
        LARGE_INTEGER Frequency;
        QueryPerformanceFrequency(&Frequency);

        _iTicksPerSecond = Frequency.QuadPart;
        TICK_SHIFT = 0;
        while (_iTicksPerSecond > 12000)
        {
            _iTicksPerSecond >>= 1;
            TICK_SHIFT++;
        }

        ComputeConstants();
    }

    SetRate(1.0f);
}

void PblTimeBase::AdvanceTicks(unsigned __int64 iTicks)
{
    if (_fRate == 1.0f)
    {
        _iValue += iTicks;
    }
    else
    {
        _iValue += (unsigned __int64)((float)iTicks * _fRate);
    }
}

void PblTimeBase::AdvanceTime(float fSeconds)
{
    _iValue += (unsigned __int64)((float)(int)(_iTicksPerSecond << TICK_SHIFT) * (_fRate * fSeconds));
}

void PblTimeBase::ComputeConstants()
{
    _iTicksPerFrame = _iTicksPerSecond / FRAMES_PER_SECOND;
    _fSecondsPerTick = 1.0f / (float)_iTicksPerSecond;
}

void PblTimeBase::PblJournal_Record()
{
}

void PblTimeBase::PblJournal_RecordInit()
{
    ComputeConstants();
}

void PblTimeBase::SetRate(float fRate)
{
    _fRate = fRate;
    _iIncrement = (unsigned __int64)((float)_iTicksPerFrame * fRate) << TICK_SHIFT;
}
