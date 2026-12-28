#pragma once

#include "PblVector.h"

class PblRandom
{
public:

    PblRandom() : _uiSeed(GetGlobalInt() ^ 0xC71C2830u) {}
    PblRandom(unsigned int uiSeed) : _uiSeed(uiSeed) {}

    unsigned int GetInt()
    {
        _uiSeed *= 0x19660Du;
        _uiSeed += 0x3C6EF35Fu;
        unsigned int uiReturn = _uiSeed >> 16;
        _uiSeed *= 0x19660Du;
        _uiSeed += 0x3C6EF35Fu;
        uiReturn |= _uiSeed & 0xFFFF0000u;
        return uiReturn;
    }

    static unsigned int GetGlobalInt() { return _Global.GetInt(); }

    static float GetGlobalFloat();

    float GetFloat()
    {
        union
        {
            unsigned int u;
            float f;
        } bits;
        bits.u = (GetInt() >> 9) | 0x3F800000u;
        return bits.f - 1.0f;
    }

    float GetFloatRange(float fMid, float fRange) { return (GetFloat() - 0.5f) * fRange + fMid; }

    static float GetGlobalFloatRange(float fMid, float fRange) { return _Global.GetFloatRange(fMid, fRange); }

    const PblVector3 GetVector3()
    {
        return PblVector3(GetFloat() - 0.5f, GetFloat() - 0.5f, GetFloat() - 0.5f) * 2.0f;
    }

    static const PblVector3 GetGlobalVector3() { return _Global.GetVector3(); }

    void SetSeed(unsigned int uiSeed) { _uiSeed = uiSeed; }

    unsigned int GetSeed() { return _uiSeed; }
    static void SetGlobalSeed(unsigned int uiSeed) { _Global.SetSeed(uiSeed); }

    static PblRandom& GetSim() { return _Sim; }

    float GetNormal();
    float GetNormal(float fMean, float fStdDev) { return GetNormal() * fStdDev + fMean; }

    unsigned int _uiSeed;

    static PblRandom _Global;
    static PblRandom _Sim;
};
