#pragma once

class RedConsole
{
public:

    static RedConsole* Instance() { return sInstance; }

    void PrintMsg(char const* pcText);

    void PrintfMsg(char const* pcFormat, ...);
    void SetMode(unsigned int uiMode);

    static RedConsole* sInstance;
};
