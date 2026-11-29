
#pragma once
#include "../sound_spaces_gen.h"

struct SoundSpaceRegionRT { Vector3 pos; Vector4 rot; Vector3 size; std::string type; int def = -1; };
static std::vector<SoundSpaceRegionRT> g_soundSpaceRegions;
static int g_listenerSoundSpace = -1;
static bool g_soundSpaceOld = false;

static int SoundSpaceDefFor(const std::string& bank, const std::string& name)
{
    for (size_t i = 0; i < sizeof(kSoundSpaces) / sizeof(kSoundSpaces[0]); ++i)
        if (strcasecmp(kSoundSpaces[i].bank, bank.c_str()) == 0 && strcasecmp(kSoundSpaces[i].name, name.c_str()) == 0) return (int)i;
    return -1;
}
static int SoundSpaceAt(const Vector3& p)
{
    for (const SoundSpaceRegionRT& r : g_soundSpaceRegions)
        if (r.def >= 0 && PointInRegion(r.pos, r.rot, r.size, r.type, p)) return r.def;
    return -1;
}
static void UpdateListenerSoundSpace(const Vector3& listener)
{
    const int prev = g_listenerSoundSpace;
    g_listenerSoundSpace = (g_soundSpaceOld || g_soundSpaceRegions.empty()) ? -1 : SoundSpaceAt(listener);
    if (prev != g_listenerSoundSpace)
        checkpointf("SOUNDSPACE listener now in \"%s\"", g_listenerSoundSpace >= 0 ? kSoundSpaces[(size_t)g_listenerSoundSpace].name : "(none)");
}
static float SoundSpaceConnection(int from, int to)
{
    if (from < 0 || to < 0) return -1.0f;
    const char* c = kSoundSpaces[(size_t)from].connected;
    const std::string want = kSoundSpaces[(size_t)to].name;
    while (c && *c)
    {
        const char* eq = strchr(c, '='); if (!eq) break;
        const std::string nm(c, (size_t)(eq - c));
        const float f = (float)atof(eq + 1);
        if (strcasecmp(nm.c_str(), want.c_str()) == 0) return f;
        c = strchr(eq, ';'); if (c) ++c;
    }
    return -1.0f;
}

static float SoundSpaceGain(const Vector3& src)
{
    if (g_soundSpaceOld || g_listenerSoundSpace < 0) return 1.0f;
    const SoundSpaceDef& ls = kSoundSpaces[(size_t)g_listenerSoundSpace];
    const int ss = SoundSpaceAt(src);
    if (ss >= 0 && strcasecmp(kSoundSpaces[(size_t)ss].name, ls.name) == 0) return ls.directGain;
    float conn = SoundSpaceConnection(g_listenerSoundSpace, ss);
    if (conn < 0.0f) conn = SoundSpaceConnection(ss, g_listenerSoundSpace);
    if (conn >= 0.0f) return conn * ls.directGain;
    return powf(fmaxf(0.0f, ls.occHF), fmaxf(0.0f, ls.occLF)) * ls.directGain;
}
