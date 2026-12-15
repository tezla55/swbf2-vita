#pragma once

struct CampHeroRules
{
    bool enabled = false;
    int  unlockRule = 1;
    int  respawnRule = 1;
    int  respawnVal = -1;
    bool unlocked[8] = {};
    bool firstUnlocked[8] = {};
};
static CampHeroRules g_campHeroRules;

static void CampUnlockTeamHero(int team);

static int g_campAcceptHeroHandle = -1;
static bool CampAcceptHeroOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "scriptacceptold")) s = 1; } }
    return s == 1;
}

static bool g_commandPostVoEnabled = true;

struct CampMusicCue
{
    std::string name;
    uint32_t nameHash = 0;
    std::string stream;
    std::vector<std::string> segments;
    bool looping = true;
    bool cycle = false;
};
static std::vector<CampMusicCue> g_campMusicCues;
static std::string g_campMusicConfigPath;
static bool g_campMusicLoaded = false;
static std::string g_campMusicNow;
static float g_campMusicDelay = 15.0f;

static bool g_musicPickOldDbg = false;
struct CampAmbientMusic
{
    std::string name;
    int threshold = 0;
    bool set = false;
};
static CampAmbientMusic g_campAmbientByTeam[2][3];
static std::string CampFindMusicConfig()
{
    const std::string worlds = std::string("ux0:data/swbf2/BF2_ModTools/data/Sound/worlds/") + g_map.code.substr(0, 3) + "/";
    auto exists = [](const std::string& p) { FILE* f = fopen(p.c_str(), "rb"); if (f) fclose(f); return f != nullptr; };
    auto readText = [](const std::string& p) {
        std::string out; FILE* f = fopen(p.c_str(), "rb");
        if (!f) return out;
        char buf[4096]; size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
        fclose(f); return out;
    };
    auto lower = [](std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; };
    std::vector<std::string> cands;
    auto add = [&](const std::string& p) { if (exists(p) && std::find(cands.begin(), cands.end(), p) == cands.end()) cands.push_back(p); };
    for (const DataFileRequest& req : g_audioManifest)
    {
        if (lower(req.lvlFile.c_str()).find("sound/") == std::string::npos) continue;
        for (const std::string& sub : req.subResources)
        {
            const std::string reqPath = worlds + lower(sub) + ".req";
            if (!exists(reqPath)) continue;
            const std::string text = readText(reqPath);
            size_t p = 0;
            while ((p = text.find("music_config", p)) != std::string::npos)
            {
                size_t s = p; while (s > 0 && (isalnum((unsigned char)text[s - 1]) || text[s - 1] == '_')) --s;
                size_t e = p + strlen("music_config");
                add(worlds + text.substr(s, e - s) + ".snd");
                p = e;
            }
        }
    }
    const bool firstOnly = g_musicPickOldDbg && !cands.empty();
    if (firstOnly) return cands[0];
    const char era = (g_map.mission.size() > 4) ? (char)tolower((unsigned char)g_map.mission[4]) : 0;
    for (const char* suffix : { "cw_music_config", "gcw_music_config", "_music_config" })
        add(worlds + g_map.code.substr(0, 3) + suffix + ".snd");
    if (cands.empty()) return std::string();
    for (const std::string& c : cands)
    {
        const std::string text = lower(readText(c));
        for (int t = 0; t < 2; ++t)
            for (int st = 0; st < 3; ++st)
            {
                const std::string& nm = g_campAmbientByTeam[t][st].name;
                if (!g_campAmbientByTeam[t][st].set || nm.empty()) continue;
                const size_t at = text.find("\"" + lower(nm) + "\"");
                if (at != std::string::npos)
                {
                    const size_t sp = text.find("stream(\"", at);
                    const size_t se = (sp == std::string::npos) ? sp : text.find('"', sp + 8);
                    const std::string cueStream = (se == std::string::npos) ? std::string() : text.substr(sp + 8, se - sp - 8);
                    bool opened = cueStream.empty(), anyMusic = false;
                    for (const DataFileRequest& r : g_audioManifest)
                        for (const std::string& sub : r.subResources)
                        {
                            const std::string ls = lower(sub);
                            if (ls.find("_music") != std::string::npos) anyMusic = true;
                            if (ls == cueStream) opened = true;
                        }
                    if (anyMusic && !opened)
                    {
                        checkpointf("MUSICPICK: %s defines \"%s\" on stream \"%s\", which this mission never opens - skipped", c.c_str(), nm.c_str(), cueStream.c_str());
                        continue;
                    }
                    checkpointf("MUSICPICK: %s defines the mission's cue \"%s\" (%u candidate file(s))", c.c_str(), nm.c_str(), (unsigned)cands.size());
                    return c;
                }
            }
    }
    for (const std::string& c : cands)
    {
        const std::string l = lower(c);
        const bool gcw = l.find("gcw_music_config") != std::string::npos;
        const bool cw = !gcw && l.find("cw_music_config") != std::string::npos;
        if ((era == 'g' && gcw) || (era == 'c' && cw)) { checkpointf("MUSICPICK: %s by the mission's era '%c'", c.c_str(), era); return c; }
    }
    return cands[0];
}

static bool g_musicLvlOldDbg = false;
static uint32_t MusicHash(const std::string& s) { return LibSWBF2::FNV::Hash(String(s.c_str())); }
static std::string MusicHashName(uint32_t h)
{
    for (const char* n : { "cw_music", "gcw_music", "ingamemusic" }) if (MusicHash(n) == h) return n;
    char b[16]; snprintf(b, sizeof(b), "#%08x", h); return b;
}
struct CompiledSndRec { uint32_t name = 0, stream = 0, streamRef = 0; bool looping = true, cycle = false; std::vector<uint32_t> segs; };
static void ParseSndScop(const uint8_t* p, size_t n, CompiledSndRec& rec, int depth)
{
    static const uint32_t H_NAME = MusicHash("Name"), H_STREAM = MusicHash("Stream"), H_SS = MusicHash("SoundStream"),
                          H_SEG = MusicHash("Segment"), H_LOOP = MusicHash("Looping"), H_CYCLE = MusicHash("CyclePlayback");
    size_t o = 0;
    while (o + 8 <= n)
    {
        uint32_t sz; memcpy(&sz, p + o + 4, 4);
        if (o + 8 + sz > n) break;
        const uint8_t* b = p + o + 8;
        if (memcmp(p + o, "DATA", 4) == 0 && sz >= 5)
        {
            uint32_t tag; memcpy(&tag, b, 4); const uint8_t cnt = b[4];
            uint32_t v0 = 0; float f0 = 0.0f; if (cnt >= 1 && sz >= 9) { memcpy(&v0, b + 5, 4); memcpy(&f0, b + 5, 4); }
            if (tag == H_NAME && cnt >= 1) rec.name = v0;
            else if (tag == H_STREAM && cnt >= 1) rec.stream = v0;
            else if (tag == H_SS && cnt >= 1) rec.streamRef = v0;
            else if (tag == H_SEG && cnt >= 1) rec.segs.push_back(v0);
            else if (tag == H_LOOP && cnt >= 1) rec.looping = f0 != 0.0f;
            else if (tag == H_CYCLE && cnt >= 1) rec.cycle = f0 > 0.0f;
        }
        else if (memcmp(p + o, "SCOP", 4) == 0 && depth < 4) ParseSndScop(b, sz, rec, depth + 1);
        o += 8 + sz; o = (o + 3) & ~(size_t)3;
    }
}
static void ParseSndBody(const uint8_t* p, size_t n, std::vector<CompiledSndRec>& out)
{
    size_t o = 0;
    while (o + 8 <= n)
    {
        uint32_t sz; memcpy(&sz, p + o + 4, 4);
        if (o + 8 + sz > n) break;
        if (memcmp(p + o, "DATA", 4) == 0 && sz >= 5 && p[o + 8 + 4] == 0)
        {
            size_t q = o + 8 + sz; q = (q + 3) & ~(size_t)3;
            uint32_t s2 = 0; if (q + 8 <= n) memcpy(&s2, p + q + 4, 4);
            if (q + 8 <= n && memcmp(p + q, "SCOP", 4) == 0 && q + 8 + s2 <= n)
            {
                CompiledSndRec r; ParseSndScop(p + q + 8, s2, r, 0);
                if (r.name != 0 && (!r.segs.empty() || r.streamRef != 0)) out.push_back(r);
                o = q + 8 + s2; o = (o + 3) & ~(size_t)3; continue;
            }
        }
        o += 8 + sz; o = (o + 3) & ~(size_t)3;
    }
}
static int LoadCompiledSoundConfigs(const std::string& path, const std::vector<uint32_t>& subHashes, std::vector<CompiledSndRec>& out)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return -1;
    int lvls = 0;
    uint8_t hd[8];
    if (fread(hd, 1, 8, f) != 8 || memcmp(hd, "ucfb", 4) != 0) { fclose(f); return -1; }
    uint32_t total; memcpy(&total, hd + 4, 4);
    long pos = 8; const long end = 8 + (long)total;
    while (pos + 8 <= end)
    {
        fseek(f, pos, SEEK_SET);
        if (fread(hd, 1, 8, f) != 8) break;
        uint32_t sz; memcpy(&sz, hd + 4, 4);
        if (memcmp(hd, "lvl_", 4) == 0)
        {
            uint8_t lh[8]; if (fread(lh, 1, 8, f) != 8) break;
            uint32_t h; memcpy(&h, lh, 4);
            if (std::find(subHashes.begin(), subHashes.end(), h) != subHashes.end())
            {
                ++lvls;
                long p2 = pos + 16; const long e2 = pos + 8 + (long)sz;
                while (p2 + 8 <= e2)
                {
                    fseek(f, p2, SEEK_SET);
                    uint8_t ch[8]; if (fread(ch, 1, 8, f) != 8) break;
                    uint32_t cs; memcpy(&cs, ch + 4, 4);
                    if ((memcmp(ch, "snd_", 4) == 0 || memcmp(ch, "mus_", 4) == 0) && cs < (4u << 20))
                    {
                        std::vector<uint8_t> body(cs);
                        if (fread(body.data(), 1, cs, f) == cs)
                        {
                            size_t o = 0;
                            if (cs >= 8 && memcmp(body.data(), "NAME", 4) == 0) { uint32_t ns; memcpy(&ns, body.data() + 4, 4); o = (8 + ns + 3) & ~(size_t)3; }
                            if (o < cs) ParseSndBody(body.data() + o, cs - o, out);
                        }
                    }
                    p2 += 8 + (long)cs; p2 = (p2 + 3) & ~3L;
                }
            }
        }
        pos += 8 + (long)sz; pos = (pos + 3) & ~3L;
    }
    fclose(f);
    return lvls;
}
static bool CampLoadMusicCuesCompiled()
{
    if (g_musicLvlOldDbg) return false;
    std::vector<CompiledSndRec> recs; std::string used;
    for (const DataFileRequest& req : g_dataFileManifest)
    {
        std::string lf = req.lvlFile.c_str(); for (char& c : lf) { c = (char)tolower((unsigned char)c); if (c == '\\') c = '/'; }
        if (lf.compare(0, 6, "sound/") != 0 || req.subResources.empty()) continue;
        std::vector<uint32_t> subs; for (const std::string& sr : req.subResources) subs.push_back(MusicHash(sr));
        const int n = LoadCompiledSoundConfigs(std::string(GAME_DATA_ROOT) + lf, subs, recs);
        if (n > 0) used += (used.empty() ? "" : ", ") + lf;
    }
    if (recs.empty()) return false;
    std::map<uint32_t, const CompiledSndRec*> byName;
    for (const CompiledSndRec& r : recs) if (!r.segs.empty()) byName[r.name] = &r;
    int cues = 0;
    for (const CompiledSndRec& r : recs)
    {
        const CompiledSndRec* s = !r.segs.empty() ? &r : nullptr;
        if (s == nullptr) { auto it = byName.find(r.streamRef); if (it != byName.end()) s = it->second; }
        if (s == nullptr) continue;
        CampMusicCue c; c.nameHash = r.name; c.name = MusicHashName(r.name);
        c.stream = MusicHashName(s->stream); c.looping = s->looping; c.cycle = s->cycle;
        for (uint32_t sh : s->segs) { char b[16]; snprintf(b, sizeof(b), "#%08x", sh); c.segments.push_back(b); }
        g_campMusicCues.push_back(c); ++cues;
    }
    g_campMusicConfigPath = "compiled " + used;
    checkpointf("MUSICLVL: %d music cue(s) from the shipped %s (%u record(s))", cues, used.c_str(), (unsigned)recs.size());
    return cues > 0;
}

static void CampLoadMusicCues()
{
    if (g_campMusicLoaded) return;
    g_campMusicLoaded = true;
    if (CampLoadMusicCuesCompiled()) return;
    g_campMusicConfigPath = CampFindMusicConfig();
    if (g_campMusicConfigPath.empty())
    {
        checkpointf("CAMP4 music: no music config for map \"%s\" (sound/<map>.lvl not parsed either) - nothing to resolve",
                    g_map.code.c_str());
        return;
    }
    FILE* f = fopen(g_campMusicConfigPath.c_str(), "rb");
    if (!f) return;
    std::string t; char buf[8192]; size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) t.append(buf, n);
    fclose(f);
    auto unquote = [](const std::string& a) { size_t q1 = a.find('"'), q2 = (q1 == std::string::npos) ? q1 : a.find('"', q1 + 1);
        return (q1 == std::string::npos || q2 == std::string::npos) ? std::string() : a.substr(q1 + 1, q2 - q1 - 1); };
    CampMusicCue cur; bool in = false; int depth = 0;
    for (size_t i = 0; i < t.size();)
    {
        const char c = t[i];
        if (c == '/' && i + 1 < t.size() && t[i + 1] == '/') { while (i < t.size() && t[i] != '\n') ++i; continue; }
        if (c == '{') { ++depth; ++i; continue; }
        if (c == '}')
        {
            if (in && depth == 1 && !cur.name.empty() && !cur.segments.empty()) g_campMusicCues.push_back(cur);
            if (in && depth == 1) { cur = CampMusicCue(); in = false; }
            --depth; if (depth < 0) depth = 0;
            ++i; continue;
        }
        if (isalpha((unsigned char)c) || c == '_')
        {
            const size_t s = i;
            while (i < t.size() && (isalnum((unsigned char)t[i]) || t[i] == '_')) ++i;
            const std::string key = t.substr(s, i - s);
            if (key == "SoundStream" && depth == 0) { in = true; cur = CampMusicCue(); continue; }
            if (!in) continue;
            while (i < t.size() && isspace((unsigned char)t[i])) ++i;
            if (i >= t.size() || t[i] != '(') continue;
            const size_t close = t.find(')', i);
            if (close == std::string::npos) break;
            const std::string arg = t.substr(i + 1, close - i - 1);
            if (key == "Name") cur.name = unquote(arg);
            else if (key == "Stream") cur.stream = unquote(arg);
            else if (key == "Segment") { const std::string seg = unquote(arg); if (!seg.empty()) cur.segments.push_back(seg); }
            else if (key == "Looping") cur.looping = atoi(arg.c_str()) != 0;
            else if (key == "CyclePlayback") cur.cycle = atoi(arg.c_str()) > 0;
            i = close + 1;
            continue;
        }
        ++i;
    }
    checkpointf("CAMP4 music: %u cue(s) from %s", (unsigned)g_campMusicCues.size(), g_campMusicConfigPath.c_str());
}

static const CampMusicCue* CampFindMusicCue(const char* name)
{
    if (name == nullptr) return nullptr;
    auto lower = [](std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; };
    const std::string want = lower(name);
    const uint32_t wantH = LibSWBF2::FNV::Hash(String(name));
    for (const CampMusicCue& c : g_campMusicCues) if ((c.nameHash != 0 && c.nameHash == wantH) || lower(c.name) == want) return &c;
    return nullptr;
}
static bool g_spaMusicOldDbg = false;
static const CampMusicCue* CampFindAmbientCueOrSibling(const char* name)
{
    if (const CampMusicCue* c = CampFindMusicCue(name)) return c;
    if (name == nullptr || g_spaMusicOldDbg) return nullptr;
    std::string w = name; for (char& ch : w) ch = (char)tolower((unsigned char)ch);
    const size_t us = w.find('_'), am = w.find("_amb_");
    if (us == std::string::npos || am == std::string::npos) return nullptr;
    const std::string side = w.substr(0, us + 1), suffix = w.substr(am);
    for (const CampMusicCue& c : g_campMusicCues)
    {
        std::string n = c.name; for (char& ch : n) ch = (char)tolower((unsigned char)ch);
        if (n.compare(0, side.size(), side) == 0 && n.size() >= suffix.size() && n.compare(n.size() - suffix.size(), suffix.size(), suffix) == 0)
        {
            checkpointf("SPAMUSIC: cue \"%s\" not in %s - its sibling \"%s\" (same side, same stage)", name, g_campMusicConfigPath.c_str(), c.name.c_str());
            return &c;
        }
    }
    return nullptr;
}

static bool CampPlayMusicCue(const char* name, float delaySec, const char* why)
{
    CampLoadMusicCues();
    if (name == nullptr || *name == '\0') return false;
    const CampMusicCue* c = CampFindMusicCue(name);
    if (c == nullptr)
    {
        checkpointf("CAMP4 music %s: \"%s\" is not a cue in %s - nothing played", why, name,
                    g_campMusicConfigPath.empty() ? "(no music config for this map)" : g_campMusicConfigPath.c_str());
        return false;
    }
    if (!g_music.valid || g_music.stream == nullptr)
    {
        checkpointf("CAMP4 music %s: cue \"%s\" resolved (%u segment(s), stream \"%s\") but the music stream is off this session",
                    why, name, (unsigned)c->segments.size(), c->stream.c_str());
        return false;
    }
    g_musicActionPool = c->segments;
    g_musicCycle = c->cycle;
    g_musicCueStopped = false;
    g_music.stingerActive = false;
    const bool ok = PickNewActionSegment(nullptr);
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    g_music.ringHead = g_music.ringTail = g_music.ringFilled = 0;
    sceKernelUnlockMutex(g_audioMutex, 1);
    g_campMusicNow = name;
    g_campMusicDelay = delaySec;
    checkpointf("CAMP4 music %s: cue \"%s\" -> stream \"%s\", %u segment(s) first \"%s\", looping %d, cycle %d, delay %.1f s, SetSegment %d",
                why, name, c->stream.c_str(), (unsigned)c->segments.size(), c->segments[0].c_str(),
                (int)c->looping, (int)c->cycle, delaySec, (int)ok);
    return ok;
}

static bool g_campAmbientAny = false;
static int  g_campAmbientStage = -1;
static int  g_campAmbientTeam = 0;
bool g_campMusicOldDbg = false;

static std::string CampAmbientStreamFromCues()
{
    CampLoadMusicCues();
    for (int t = 0; t < 2; ++t)
        for (int s = 0; s < 3; ++s)
            if (g_campAmbientByTeam[t][s].set)
            {
                const CampMusicCue* c = CampFindAmbientCueOrSibling(g_campAmbientByTeam[t][s].name.c_str());
                if (c != nullptr && !c->stream.empty()) return c->stream;
            }
    return std::string();
}

static int CampAmbientStage()
{
    int stage = 3;
    for (int t = 0; t < 2; ++t)
    {
        const int reins = (int)((t + 1 < (int)g_teams.size()) ? g_teams[t + 1].reinforcementCount : -1);
        if (reins < 0) continue;
        for (int i = 3; i > 0; --i)
            if (reins <= g_campAmbientByTeam[t][i - 1].threshold)
            {
                if (i - 1 < stage) stage = i - 1;
                break;
            }
    }
    if (stage == 3) stage = 0;
    return stage;
}

static void CampAmbientApply(int team, int stage)
{
    const CampAmbientMusic& m = g_campAmbientByTeam[team - 1][stage];
    if (!m.set) return;
    const CampMusicCue* c = CampFindAmbientCueOrSibling(m.name.c_str());
    if (c == nullptr || c->segments.empty())
    {
        checkpointf("MUSICERA: team %d stage %d cue \"%s\" did NOT resolve in %s - keeping the current pool",
                    team, stage, m.name.c_str(),
                    g_campMusicConfigPath.empty() ? "(no music config for this map)" : g_campMusicConfigPath.c_str());
        return;
    }
    if (!g_musicStreamName.empty() && !c->stream.empty() && c->stream != g_musicStreamName)
    {
        checkpointf("MUSICERA: team %d stage %d cue \"%s\" streams \"%s\" but \"%s\" is open - not swapped mid-match",
                    team, stage, m.name.c_str(), c->stream.c_str(), g_musicStreamName.c_str());
        return;
    }
    if (!g_music.valid || g_music.stream == nullptr)
    {
        checkpointf("MUSICERA: team %d stage %d cue \"%s\" resolved (%u segment(s), stream \"%s\") but the music stream is off",
                    team, stage, m.name.c_str(), (unsigned)c->segments.size(), c->stream.c_str());
        return;
    }
    g_musicActionPool = c->segments;
    g_musicCycle = c->cycle;
    g_musicCueStopped = false;
    g_music.stingerActive = false;
    const bool ok = PickNewActionSegment(nullptr);
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    g_music.ringHead = g_music.ringTail = g_music.ringFilled = 0;
    sceKernelUnlockMutex(g_audioMutex, 1);
    g_campMusicNow = m.name;
    std::string segs;
    for (size_t i = 0; i < c->segments.size() && i < 8; ++i) segs += (i ? ", " : "") + c->segments[i];
    checkpointf("MUSICERA: playing team %d stage %d cue \"%s\" -> stream \"%s\", %u segment(s) [%s%s], cycle %d, SetSegment %d",
                team, stage, m.name.c_str(), c->stream.c_str(), (unsigned)c->segments.size(), segs.c_str(),
                c->segments.size() > 8 ? ", ..." : "", (int)c->cycle, (int)ok);
}

static void CampAmbientMusicTick(int playerTeam)
{
    if (g_campMusicOldDbg || !g_campAmbientAny) return;
    if (playerTeam < 1 || playerTeam > 2) return;
    const int stage = CampAmbientStage();
    if (stage == g_campAmbientStage && playerTeam == g_campAmbientTeam) return;
    g_campAmbientStage = stage;
    g_campAmbientTeam = playerTeam;
    if (!g_campAmbientByTeam[playerTeam - 1][stage].set)
    {
        checkpointf("MUSICERA: team %d stage %d has no ambient cue - keeping the current pool", playerTeam, stage);
        return;
    }
    CampAmbientApply(playerTeam, stage);
}

static int Lua_CampSetAmbientMusic(lua_State* L)
{
    const int nargs = lua_gettop(L);
    const int team = (int)lua_tonumber(L, 1);
    const std::string name = (lua_type(L, 3) == LUA_TSTRING) ? lua_tostring(L, 3) : std::string();
    int stage = (int)lua_tonumber(L, 4);
    if (team < 1 || team > 2 || name.empty()) { checkpointf("MUSICERA: SetAmbientMusic(team %d, \"%s\") ignored (team/name)", team, name.c_str()); return 0; }
    if (stage < 0 || stage > 2) stage = 0;
    int count = (int)lua_tonumber(L, 2);
    const bool isFraction = (nargs >= 5) && (lua_tonumber(L, 5) != 0.0);
    const float frac = (float)lua_tonumber(L, 2);
    if (isFraction)
    {
        const int reins = (team < (int)g_teams.size()) ? g_teams[team].reinforcementCount : -1;
        count = (reins >= 0) ? (int)(reins * frac) : -1;
    }
    CampAmbientMusic& m = g_campAmbientByTeam[team - 1][stage];
    m.name = name; m.threshold = (count < 0) ? 0 : count; m.set = true;
    g_campAmbientAny = true;
    checkpointf("MUSICERA asked: team %d stage %d cue \"%s\" threshold %d (%s %.2f of reinforcements %d)",
                team, stage, name.c_str(), m.threshold, isFraction ? "fraction" : "count", frac,
                (team < (int)g_teams.size()) ? g_teams[team].reinforcementCount : -1);
    return 0;
}

struct CampMovieCue
{
    std::string mvs;
    std::string name;
    bool found = false;
    uint64_t offset = 0, length = 0;
};
static CampMovieCue g_campIntroMovie;
static CampMovieCue g_campEndMovie;

static void CampResolveMovie(CampMovieCue& out, const std::string& mvs, const std::string& name)
{
    out = CampMovieCue(); out.mvs = mvs; out.name = name;
    const std::string path = std::string(GAME_DATA_ROOT) + "movies/" + mvs;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { checkpointf("CAMP4 movie \"%s\" in %s: file not found", name.c_str(), path.c_str()); return; }
    uint8_t hdr[0x800]; const size_t n = fread(hdr, 1, sizeof(hdr), f);
    fclose(f);
    if (n < 0x40 || memcmp(hdr, "ucfb", 4) != 0) { checkpointf("CAMP4 movie \"%s\": %s is not a ucft movie file", name.c_str(), path.c_str()); return; }
    uint32_t dirSize = 0; memcpy(&dirSize, hdr + 0x1c, 4);
    if (0x20 + dirSize > n) return;
    const uint32_t H_NAME = 0x8d39bde6u, H_LENGTH = 0x83d03615u;
    const uint32_t want = LibSWBF2::FNV::Hash(String(name.c_str()));
    uint32_t curHash = 0; uint64_t curLen = 0; bool have = false;
    std::vector<std::pair<uint32_t, uint64_t>> entries;
    for (uint32_t o = 0x20; o + 8 <= 0x20 + dirSize; o += 8)
    {
        uint32_t k, v; memcpy(&k, hdr + o, 4); memcpy(&v, hdr + o + 4, 4);
        if (k == H_NAME) { if (have && curLen) entries.push_back({ curHash, curLen }); curHash = v; curLen = 0; have = true; }
        else if (k == H_LENGTH && have) curLen = v;
    }
    if (have && curLen) entries.push_back({ curHash, curLen });
    uint64_t off = 0x800;
    for (const auto& e : entries)
    {
        if (e.first == want) { out.found = true; out.offset = off; out.length = e.second; break; }
        off = (off + e.second + 0x7ff) & ~(uint64_t)0x7ff;
    }
    checkpointf("CAMP4 movie \"%s\" in %s: %s%s%llu byte(s) at 0x%llx of %u entr(ies)%s",
                name.c_str(), path.c_str(), out.found ? "FOUND, " : "NOT FOUND",
                out.found ? "" : "", (unsigned long long)out.length, (unsigned long long)out.offset,
                (unsigned)entries.size(),
                out.found ? "" : " - the entry name is not in the movie's directory");
}

static int Lua_CampEnableSPHeroRules(lua_State* L)
{
    (void)L;
    checkpoint("CAMP4 EnableSPHeroRules(): retail's own body is empty - nothing to do");
    return 0;
}

static int Lua_CampEnableSPScriptedHeroes(lua_State* L)
{
    (void)L;
    g_campHeroRules.enabled = true;
    g_campHeroRules.unlockRule = 7;
    g_campHeroRules.respawnRule = 1;
    g_campHeroRules.respawnVal = -1;
    checkpointf("CAMP4 EnableSPScriptedHeroes: enabled 1, unlock rule %d (script only), respawn rule %d val %d",
                g_campHeroRules.unlockRule, g_campHeroRules.respawnRule, g_campHeroRules.respawnVal);
    return 0;
}

static int Lua_CampUnlockHeroForTeam(lua_State* L)
{
    const int team = (lua_type(L, 1) <= LUA_TNIL) ? -1 : (int)lua_tonumber(L, 1);
    if (team < 0 || team >= 8)
    {
        checkpointf("CAMP4 UnlockHeroForTeam(%d): team out of range - refused", team);
        return 0;
    }
    g_campHeroRules.unlocked[team] = true;
    g_campHeroRules.firstUnlocked[team] = true;
    CampUnlockTeamHero(team);
    checkpointf("CAMP4 UnlockHeroForTeam(%d): unlocked %d / first %d%s", team,
                (int)g_campHeroRules.unlocked[team], (int)g_campHeroRules.firstUnlocked[team],
                " (the unlock sound's ID is not in the decomp text - no sample invented)");
    return 0;
}

static int Lua_CampAcceptHero(lua_State* L)
{
    const int handle = (lua_type(L, 1) <= LUA_TNIL) ? -1 : (int)lua_tonumber(L, 1);
    if (handle != 0)
    {
        checkpointf("CAMP4 AcceptHero(%d): not the player's character handle - retail's Character::GetPtr address only", handle);
        return 0;
    }
    if (CampAcceptHeroOldToken())
    {
        checkpointf("CAMP4 AcceptHero(%d): accepted by the hero system (see HEROES offer) [scriptacceptold: log only] t=%.2f", handle, MissionClockSec());
        return 0;
    }
    g_campAcceptHeroHandle = handle;
    checkpointf("CAMP4 AcceptHero(%d): requested - main's hero block makes the player the hero owner and vanishes his unit (T1d NetGame::AcceptHero + InstantVanish) t=%.2f", handle, MissionClockSec());
    return 0;
}

static int Lua_CampEnableCommandPostVO(lua_State* L)
{
    const int on = (lua_type(L, 1) <= LUA_TNIL) ? 1 : (int)lua_tonumber(L, 1);
    g_commandPostVoEnabled = on == 1;
    checkpointf("CAMP4 ScriptCB_EnableCommandPostVO(%d) -> officer VO %s", on, g_commandPostVoEnabled ? "ON" : "OFF");
    return 0;
}

static int Lua_CampPlayInGameMusic(lua_State* L)
{
    const char* name = (lua_type(L, 1) == LUA_TSTRING) ? lua_tostring(L, 1) : nullptr;
    float delay = 15.0f;
    if (lua_type(L, 2) > LUA_TNIL) delay = (float)lua_tonumber(L, 2);
    if (name == nullptr) { checkpoint("CAMP4 ScriptCB_PlayInGameMusic: no name - ignored"); return 0; }
    CampPlayMusicCue(name, delay, "ScriptCB_PlayInGameMusic");
    return 0;
}

static int Lua_CampStopInGameMusic(lua_State* L)
{
    (void)L;
    g_musicCueStopped = true;
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    g_music.ringHead = g_music.ringTail = g_music.ringFilled = 0;
    sceKernelUnlockMutex(g_audioMutex, 1);
    checkpointf("CAMP4 ScriptCB_StopInGameMusic: stopped \"%s\"", g_campMusicNow.empty() ? "(none)" : g_campMusicNow.c_str());
    g_campMusicNow.clear();
    return 0;
}

static void CampSetEndMusic(int team, const char* name, bool victory)
{
    CampLoadMusicCues();
    const CampMusicCue* c = CampFindMusicCue(name);
    if (team < 1 || team > 2) { checkpointf("CAMP4 Set%sMusic(%d, \"%s\"): team out of range - stored for no side",
                                            victory ? "Victory" : "Defeat", team, name ? name : ""); return; }
    std::string& slot = victory ? g_musicVictoryByTeam[team] : g_musicDefeatByTeam[team];
    if (c == nullptr || c->segments.empty())
    {
        checkpointf("CAMP4 Set%sMusic(%d, \"%s\"): not a cue in %s - the default stinger stays",
                    victory ? "Victory" : "Defeat", team, name ? name : "",
                    g_campMusicConfigPath.empty() ? "(no music config for this map)" : g_campMusicConfigPath.c_str());
        return;
    }
    slot = c->segments[0];
    checkpointf("CAMP4 Set%sMusic(%d, \"%s\") -> condition %d stinger segment \"%s\"",
                victory ? "Victory" : "Defeat", team, name, team, slot.c_str());
}

static int Lua_CampSetVictoryMusic(lua_State* L)
{
    const int team = (int)lua_tonumber(L, 1);
    CampSetEndMusic(team, (lua_type(L, 2) == LUA_TSTRING) ? lua_tostring(L, 2) : nullptr, true);
    return 0;
}

static int Lua_CampSetDefeatMusic(lua_State* L)
{
    const int team = (int)lua_tonumber(L, 1);
    CampSetEndMusic(team, (lua_type(L, 2) == LUA_TSTRING) ? lua_tostring(L, 2) : nullptr, false);
    return 0;
}

static int Lua_CampSndPlaySound(lua_State* L)
{
    const char* name = (lua_type(L, 1) == LUA_TSTRING) ? lua_tostring(L, 1) : nullptr;
    const float vol = (lua_type(L, 2) > LUA_TNIL) ? (float)lua_tonumber(L, 2) : 1.0f;
    if (name == nullptr) return 0;
    auto it = g_soundClipIndexByName.find(name);
    if (it == g_soundClipIndexByName.end() && VoGenFind(name) >= 0)
    {
        const bool q = RequestVoiceOver(name, vol);
        checkpointf("CAMPVO ScriptCB_SndPlaySound(\"%s\"): a streamed VO cue - %s", name, q ? "queued" : "queue full / VO off");
        return 0;
    }
    if (it == g_soundClipIndexByName.end())
    {
        checkpointf("CAMP4 ScriptCB_SndPlaySound(\"%s\"): not in the loaded sound bank (the mission's sound "
                    "level %s is %s in this install, so its samples are not resident) - nothing played",
                    name, g_map.soundLvl.empty() ? "(unnamed)" : g_map.soundLvl.c_str(),
                    (!g_map.soundLvl.empty() && FileExists(g_map.soundLvl.c_str())) ? "present but not decoded" : "missing");
        return 0;
    }
    PlaySoundClip(it->second, vol, SOUND_OWNER_NONE, 1.0f);
    checkpointf("CAMP4 ScriptCB_SndPlaySound(\"%s\") played at %.2f", name, vol);
    return 0;
}

static std::vector<std::string> g_igmQueue;
static std::string g_igmFile = "ingame.mvs";
static int g_igmShown = 0;
static void IgmQueue(const char* file, const char* name)
{
    if (name == nullptr || !*name || g_igmQueue.size() >= 12) return;
    if (file != nullptr && *file) g_igmFile = file;
    g_igmQueue.push_back(name);
    checkpointf("INGAMEMOVIE queued \"%s\" from %s (%u queued)", name, g_igmFile.c_str(), (unsigned)g_igmQueue.size());
}
static int Lua_CampPlayInGameMovie(lua_State* L)
{
    const char* mvs = (lua_type(L, 1) == LUA_TSTRING) ? lua_tostring(L, 1) : "ingame.mvs";
    const char* name = (lua_type(L, 2) == LUA_TSTRING) ? lua_tostring(L, 2) : nullptr;
    if (name == nullptr) { checkpoint("CAMP4 ScriptCB_PlayInGameMovie: no movie name - ignored"); return 0; }
    CampResolveMovie(g_campIntroMovie, mvs, name);
    g_musicCueStopped = true;
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    g_music.ringHead = g_music.ringTail = g_music.ringFilled = 0;
    sceKernelUnlockMutex(g_audioMutex, 1);
    IgmQueue(mvs, name);
    return 0;
}

static int Lua_CampSetMissionEndMovie(lua_State* L)
{
    const char* mvs = (lua_type(L, 1) == LUA_TSTRING) ? lua_tostring(L, 1) : "ingame.mvs";
    const char* name = (lua_type(L, 2) == LUA_TSTRING) ? lua_tostring(L, 2) : nullptr;
    if (name == nullptr) { checkpoint("CAMP4 SetMissionEndMovie: no movie name - ignored"); return 0; }
    CampResolveMovie(g_campEndMovie, mvs, name);
    checkpointf("CAMP4 SetMissionEndMovie(\"%s\", \"%s\"): stored as the end movie (played after a campaign victory, INGAMEMOVIE)",
                mvs, name);
    return 0;
}

static void CampInstallAudioVisual(lua_State* L)
{
    g_igmQueue.clear(); g_igmShown = 0;
    g_campHeroRules = CampHeroRules();
    g_commandPostVoEnabled = true;
    g_campMusicCues.clear(); g_campMusicConfigPath.clear(); g_campMusicLoaded = false;
    g_campMusicNow.clear(); g_campMusicDelay = 15.0f;
    for (int t = 0; t < 2; ++t) for (int s = 0; s < 3; ++s) g_campAmbientByTeam[t][s] = CampAmbientMusic();
    g_campAmbientAny = false; g_campAmbientStage = -1; g_campAmbientTeam = 0;
    g_campIntroMovie = CampMovieCue(); g_campEndMovie = CampMovieCue();
    lua_register(L, "EnableSPHeroRules", Lua_CampEnableSPHeroRules);
    lua_register(L, "EnableSPScriptedHeroes", Lua_CampEnableSPScriptedHeroes);
    lua_register(L, "UnlockHeroForTeam", Lua_CampUnlockHeroForTeam);
    lua_register(L, "AcceptHero", Lua_CampAcceptHero);
    lua_register(L, "ScriptCB_EnableCommandPostVO", Lua_CampEnableCommandPostVO);
    lua_register(L, "ScriptCB_PlayInGameMusic", Lua_CampPlayInGameMusic);
    lua_register(L, "ScriptCB_StopInGameMusic", Lua_CampStopInGameMusic);
    lua_register(L, "SetAmbientMusic", Lua_CampSetAmbientMusic);
    lua_register(L, "SetVictoryMusic", Lua_CampSetVictoryMusic);
    lua_register(L, "SetDefeatMusic", Lua_CampSetDefeatMusic);
    lua_register(L, "ScriptCB_SndPlaySound", Lua_CampSndPlaySound);
    lua_register(L, "ScriptCB_PlayInGameMovie", Lua_CampPlayInGameMovie);
    lua_register(L, "SetMissionEndMovie", Lua_CampSetMissionEndMovie);
}
