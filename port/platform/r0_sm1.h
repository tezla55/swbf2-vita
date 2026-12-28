
#pragma once
#include <string>

struct R0Sm1VsInfo
{

    int inUsage[16];
    int inIndex[16];
    int maxConst;
    bool relative;
    bool writesFog;
    int unsupported;
};

struct R0Sm1PsInfo
{
    unsigned samplers;
    unsigned cubeSamplers;
    int maxConst;
    bool bem;
    int unsupported;
    unsigned useMask;
};
extern int g_r0Sm1Trim;
extern unsigned g_r0Sm1OutMask;

std::string R0Sm1TranslateVS(const unsigned* code, const int vtype[16], R0Sm1VsInfo* info);

void R0Sm1ScanVS(const unsigned* code, R0Sm1VsInfo* info);
std::string R0Sm1TranslatePS(const unsigned* code, R0Sm1PsInfo* info);

extern int g_r0Sm1IndexSelect;
