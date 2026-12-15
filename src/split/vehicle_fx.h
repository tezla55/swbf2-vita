
struct VehicleHurtProp { const char* prop; int first, count; float gain; float intervalSec; };
static const VehicleHurtProp kVehicleHurtProps[] = {
    { "r2_damage", 0, 2, 0.6f, 0.5f },
};
static const struct { const char* name; float weight; } kVehicleHurtSamples[] = {
    { "droid_r2_damage", 0.7f },
    { "droid_r2_death",  0.3f },
};
static uint32_t s_hurtSoundRand = 0x2545F491u;
float MissionClockSec();
static float VehicleHurtRand01()
{
    s_hurtSoundRand = s_hurtSoundRand * 1664525u + 1013904223u;
    return (float)((s_hurtSoundRand >> 8) & 0x00FFFFFFu) / 16777216.0f;
}
static bool FlyerHitOldToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "flyerhitold")) s_read = 1; }
    }
    return s_read == 1;
}
static void StopHullHurtVoice()
{
    if (g_audioMutex < 0) return;
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    for (int i = 0; i < MAX_VOICES; ++i)
        if (g_voices[i].active && g_voices[i].ownerId == SOUND_OWNER_PLAYER_HULL) g_voices[i].active = false;
    sceKernelUnlockMutex(g_audioMutex, 1);
}
static bool PlayHurtExplosionLayer(int def)
{
    if (def < 0) return false;
    const bool s_old = FlyerHitOldToken();
    if (!s_old) StopHullHurtVoice();
    const ExpSoundDef& d = kExpSoundDefs[def];
    bool any = false;
    for (int li = d.firstLayer; li < d.firstLayer + d.layerCount; ++li)
    {
        const ExpSoundLayer& L = kExpLayers[li];
        float total = 0.0f;
        for (int si = L.first; si < L.first + L.count; ++si) if (g_expSampleClip[si] >= 0) total += kExpSamples[si].weight;
        if (total <= 0.0f) continue;
        float r = VehicleHurtRand01() * total; int clip = -1;
        for (int si = L.first; si < L.first + L.count; ++si)
        {
            if (g_expSampleClip[si] < 0) continue;
            clip = g_expSampleClip[si];
            r -= kExpSamples[si].weight; if (r <= 0.0f) break;
        }
        if (clip >= 0) { PlaySoundClip(clip, s_old ? 1.0f : L.gain, s_old ? SOUND_OWNER_NONE : SOUND_OWNER_PLAYER_HULL); any = true; }
        break;
    }
    return any;
}
void PlayVehicleHurtSound(const std::string& prop, const Vector3& at)
{
    (void)at;
    if (prop.empty()) return;
    const bool s_old = FlyerHitOldToken();
    const int exp = FindExpSoundDef(prop);
    if (exp >= 0 && PlayHurtExplosionLayer(exp)) return;
    for (const VehicleHurtProp& p : kVehicleHurtProps)
        if (prop == p.prop)
        {
            const float now = MissionClockSec();
            static float s_lastPlay[8] = { -1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f };
            const int slot = (int)(&p - &kVehicleHurtProps[0]);
            if (!s_old && p.intervalSec > 0.0f && slot >= 0 && slot < 8 &&
                now - s_lastPlay[slot] < p.intervalSec)
            {
                checkpointf("FLYERHIT HurtSound \"%s\": retrigger %.2f s after the last play < PlayInterval %.2f - SKIPPED (T1 PlayInterval)",
                            prop.c_str(), now - s_lastPlay[slot], p.intervalSec);
                return;
            }
            if (slot >= 0 && slot < 8) s_lastPlay[slot] = now;
            if (!s_old) StopHullHurtVoice();
            float total = 0.0f;
            for (int i = 0; i < p.count; ++i) total += kVehicleHurtSamples[p.first + i].weight;
            float r = VehicleHurtRand01() * total;
            const char* pick = kVehicleHurtSamples[p.first].name;
            for (int i = 0; i < p.count; ++i)
            {
                const auto& s = kVehicleHurtSamples[p.first + i];
                if (r <= s.weight) { pick = s.name; break; }
                r -= s.weight;
            }
            if (!s_old && strcmp(pick, "droid_r2_death") == 0) pick = "droid_r2_damage";
            auto it = g_soundClipIndexByName.find(pick);
            if (it != g_soundClipIndexByName.end())
            {
                const float gain = s_old ? 1.0f : p.gain;
                PlaySoundClip(it->second, gain, s_old ? SOUND_OWNER_NONE : SOUND_OWNER_PLAYER_HULL);
                checkpointf("FLYERHIT HurtSound \"%s\" -> clip \"%s\" gain %.2f owner %s t=%.2f (T1 global_world.snd; Gain from ambientemt_static_template)",
                            prop.c_str(), pick, gain, s_old ? "none (old)" : "player-hull (one attached voice)", now);
            }
            else checkpointf("SPACEHITFX HurtSound \"%s\": sample \"%s\" not decoded", prop.c_str(), pick);
            return;
        }
    static std::set<std::string> s_missing;
    if (s_missing.insert(prop).second)
        checkpointf("SPACEHITFX HurtSound \"%s\" has no resolved sample table (silent)", prop.c_str());
}

static void TriggerDistanceFootstep(float& distAccum, bool& nextIsLeft, float travel, bool active, bool running,
    int archetype, const Vector3& pos, int ownerId, float volume)
{
    if (!active || UiPausesGame())
    {
        distAccum = 0.0f;
        return;
    }
    distAccum += travel;
    const float stride = running ? FOOTSTEP_STRIDE_RUN : FOOTSTEP_STRIDE_WALK;
    while (distAccum >= stride)
    {
        distAccum -= stride;
        const int surface = DetermineFootSurfaceAt(pos);
        const int variant = rand() % 4 + 1;
        const int clip = ResolveFootstepClip(archetype, surface, running, nextIsLeft, variant);
        if (clip >= 0) PlaySoundClip(clip, volume, ownerId);
        nextIsLeft = !nextIsLeft;
    }
}

struct AmbienceState
{
    Level* lvl = nullptr;
    SoundStream* stream = nullptr;
    MemoryMappedReader reader;
    std::vector<uint8_t> encodedBuf;
    std::vector<int16_t> ring;
    size_t ringHead = 0, ringTail = 0, ringFilled = 0;
    int currentSegment = -1;
    bool valid = false;
    std::vector<Vector3> stonespirePositions;
    int desiredSegment = 0;
};
static AmbienceState g_ambience;
static const char* const g_ambienceSegmentNames[2] = { "geo_amb_desert", "geo_amb_spire" };
static LibSWBF2::FNVHash g_ambienceSegmentHash[2] = { 0, 0 };
struct AmbienceSegmentGain { const char* name; float gain; };
static const AmbienceSegmentGain kAmbienceGains[] = { { "geo_amb_desert", 0.4f }, { "geo_amb_spire", 0.4f }, { "myg_amb_wind", 0.3f },
    { "tat_amb_desert", 0.30f }, { "tat_amb_cantina", 0.85f } };
struct SoundStreamRegion { Vector3 pos; Vector4 rot; Vector3 size; std::string type, segment; float volume = 0.0f; int slot = -1; };
static std::vector<SoundStreamRegion> g_soundStreamRegions;
static float g_ambienceSlotGain[2] = { 0.4f, 0.4f };
static float AMBIENCE_GAIN = 0.4f;
static const float AMBIENCE_SPIRE_RADIUS = 50.0f;

static int DetermineFootSurfaceAt(const Vector3& pos)
{
    float nearestDistSq = 1e18f;
    for (const Vector3& sp : g_ambience.stonespirePositions)
    {
        const float dx = sp.m_X - pos.m_X, dz = sp.m_Z - pos.m_Z;
        const float d2 = dx * dx + dz * dz;
        if (d2 < nearestDistSq) nearestDistSq = d2;
    }
    if (!g_ambience.stonespirePositions.empty() && nearestDistSq < (AMBIENCE_SPIRE_RADIUS * AMBIENCE_SPIRE_RADIUS))
        return SURFACE_STONE;
    return SURFACE_DIRT;
}

static bool SwitchAmbienceSegment(int idx)
{
    if (!g_ambience.valid || idx == g_ambience.currentSegment) return g_ambience.currentSegment == idx;
    if (!g_ambience.stream->SetSegment(g_ambienceSegmentHash[idx]))
    {
        checkpointf("MILESTONE 255: real ambience segment \"%s\" SetSegment FAILED", g_ambienceSegmentNames[idx]);
        return false;
    }
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    g_ambience.ringHead = g_ambience.ringTail = g_ambience.ringFilled = 0;
    sceKernelUnlockMutex(g_audioMutex, 1);
    g_ambience.currentSegment = idx;
    AMBIENCE_GAIN = g_ambienceSlotGain[idx];
    if (!g_soundStreamRegions.empty()) checkpointf("M485 ambience: now slot %d (gain %.2f)", idx, AMBIENCE_GAIN);
    return true;
}

static void InitAmbience(const std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels)
{
    if (g_map.soundLvl.empty())
    {
        checkpointf("M479: the mission opened no map sound stream - ambience off");
        return;
    }
    const std::string& GEO_SOUND_LVL_PATH = g_map.soundLvl;
    if (!FileExists(GEO_SOUND_LVL_PATH.c_str()))
    {
        checkpointf("MILESTONE 255: %s not found - real ambience disabled this session", GEO_SOUND_LVL_PATH.c_str());
        return;
    }
    g_ambience.lvl = TimedLevelFromFile(GEO_SOUND_LVL_PATH.c_str());
    if (g_ambience.lvl == nullptr)
    {
        checkpointf("MILESTONE 255: Level::FromFile FAILED for %s - real ambience disabled this session", GEO_SOUND_LVL_PATH.c_str());
        return;
    }
    g_ambience.stream = g_ambience.lvl->GetSoundStreamMutable(String(g_map.soundStream.c_str()));
    if (g_ambience.stream == nullptr)
    {
        checkpointf("MILESTONE 255: real stream \"%s\" not found in %s - real ambience disabled this session", g_map.soundStream.c_str(), GEO_SOUND_LVL_PATH.c_str());
        ReleaseLevel(g_ambience.lvl); g_ambience.lvl = nullptr;
        return;
    }
    if (!g_ambience.reader.Open(GEO_SOUND_LVL_PATH.c_str()))
    {
        checkpointf("MILESTONE 255: second reader Open FAILED for %s - real ambience disabled this session", GEO_SOUND_LVL_PATH.c_str());
        ReleaseLevel(g_ambience.lvl); g_ambience.lvl = nullptr; g_ambience.stream = nullptr;
        return;
    }
    const size_t adpcmBlockSize = (size_t)g_ambience.stream->GetNumChannels() * 36;
    g_ambience.encodedBuf.resize((64 * 1024 / adpcmBlockSize) * adpcmBlockSize);
    g_ambience.stream->SetFileReader(&g_ambience.reader);
    g_ambience.stream->SetFileStreamBuffer(g_ambience.encodedBuf.data(), g_ambience.encodedBuf.size());
    g_ambience.ring.assign((size_t)AUDIO_OUT_RATE * 2 * 3 / 2, 0);
    g_ambience.valid = true;
    {
        const char* found = nullptr;
        for (const AmbienceSegmentGain& ag : kAmbienceGains)
            if (g_ambience.stream->HasSegment(LibSWBF2::FNV::Hash(String(ag.name)))) { found = ag.name; AMBIENCE_GAIN = ag.gain; break; }
        for (int k = 0; k < 2; ++k)
        {
            const LibSWBF2::FNVHash h = LibSWBF2::FNV::Hash(String(g_ambienceSegmentNames[k]));
            g_ambienceSegmentHash[k] = g_ambience.stream->HasSegment(h) ? h : 0;
        }
        if (g_ambienceSegmentHash[0] == 0)
        {
            LibSWBF2::FNVHash h = found ? LibSWBF2::FNV::Hash(String(found)) : 0;
            if (h == 0 && g_ambience.stream->GetSounds().Size() > 0) h = g_ambience.stream->GetSounds()[0].GetHashedName();
            g_ambienceSegmentHash[0] = h;
        }
        if (g_ambienceSegmentHash[1] == 0) g_ambienceSegmentHash[1] = g_ambienceSegmentHash[0];
        g_ambienceSlotGain[0] = g_ambienceSlotGain[1] = AMBIENCE_GAIN;
        {
            std::vector<SoundStreamRegion*> rs;
            for (SoundStreamRegion& r : g_soundStreamRegions)
                if (g_ambience.stream->HasSegment(LibSWBF2::FNV::Hash(String(r.segment.c_str())))) rs.push_back(&r);
            std::stable_sort(rs.begin(), rs.end(), [](const SoundStreamRegion* a, const SoundStreamRegion* b) { return a->volume > b->volume; });
            std::vector<std::string> segs;
            for (SoundStreamRegion* r : rs)
                if (std::find(segs.begin(), segs.end(), r->segment) == segs.end() && segs.size() < 2) segs.push_back(r->segment);
            for (size_t k = 0; k < segs.size(); ++k)
            {
                g_ambienceSegmentHash[k] = LibSWBF2::FNV::Hash(String(segs[k].c_str()));
                for (const AmbienceSegmentGain& ag : kAmbienceGains) if (segs[k] == ag.name) g_ambienceSlotGain[k] = ag.gain;
            }
            if (segs.size() == 1) { g_ambienceSegmentHash[1] = g_ambienceSegmentHash[0]; g_ambienceSlotGain[1] = g_ambienceSlotGain[0]; }
            for (SoundStreamRegion* r : rs)
                for (size_t k = 0; k < segs.size(); ++k) if (r->segment == segs[k]) r->slot = (int)k;
            for (size_t k = 0; k < segs.size(); ++k)
                checkpointf("M485 ambience: slot %u = soundstream region segment \"%s\" (gain %.2f)", (unsigned)k, segs[k].c_str(), g_ambienceSlotGain[k]);
            if (!segs.empty()) AMBIENCE_GAIN = g_ambienceSlotGain[0];
        }
        checkpointf("M480 ambience: stream \"%s\" segment %s (gain %.2f), %u segment(s) in the stream", g_map.soundStream.c_str(),
                    found ? found : "(first in stream)", AMBIENCE_GAIN, (unsigned)g_ambience.stream->GetSounds().Size());
    }
    SwitchAmbienceSegment(0);

    for (const PlacedInstance& pi : placedRef)
    {
        if (pi.modelIndex >= uniqueModels.size()) continue;
        if (uniqueModels[pi.modelIndex].debugName.find("stonespire") != std::string::npos)
            g_ambience.stonespirePositions.push_back(pi.position);
    }

    checkpointf("MILESTONE 255: real ambience streaming initialized (%s, %u stonespire instance(s))", g_map.soundStream.c_str(),
        (unsigned)g_ambience.stonespirePositions.size());
}

static void UpdateAmbienceDecision(const Vector3& playerPos)
{
    if (!g_ambience.valid) return;

    float nearestDistSq = 1e18f;
    for (const Vector3& sp : g_ambience.stonespirePositions)
    {
        const float dx = sp.m_X - playerPos.m_X, dz = sp.m_Z - playerPos.m_Z;
        const float d2 = dx * dx + dz * dz;
        if (d2 < nearestDistSq) nearestDistSq = d2;
    }
    const bool nearSpire = !g_ambience.stonespirePositions.empty() && nearestDistSq < (AMBIENCE_SPIRE_RADIUS * AMBIENCE_SPIRE_RADIUS);
    int desired = nearSpire ? 1 : 0;
    {
        float best = 1e30f;
        for (const SoundStreamRegion& r : g_soundStreamRegions)
            if (r.slot >= 0 && r.volume < best && PointInRegion(r.pos, r.rot, r.size, r.type, playerPos)) { best = r.volume; desired = r.slot; }
    }

    sceKernelLockMutex(g_streamingMutex, 1, nullptr);
    g_ambience.desiredSegment = desired;
    sceKernelUnlockMutex(g_streamingMutex, 1);
}

static void StreamAmbience()
{
    if (!g_ambience.valid) return;

    sceKernelLockMutex(g_streamingMutex, 1, nullptr);
    const int desired = g_ambience.desiredSegment;
    sceKernelUnlockMutex(g_streamingMutex, 1);
    SwitchAmbienceSegment(desired);

    const size_t capacityFrames = g_ambience.ring.size() / 2;
    int16_t scratch[4096];
    const size_t wantSamples = 4096;
    const size_t wantFrames = wantSamples / 2;
    while (g_ambience.ringFilled + wantFrames <= capacityFrames)
    {
        if (g_ambience.stream->BytesLeftInSegment() <= 0)
        {
            if (!g_ambience.stream->SetSegment(g_ambienceSegmentHash[g_ambience.currentSegment]))
                break;
            if (g_ambience.stream->BytesLeftInSegment() <= 0) break;
        }
        int32_t got = g_ambience.stream->ReadSamples(scratch, wantSamples, wantSamples, ESoundFormat::PCM16);
        if (got <= 0) break;
        const size_t framesGot = (size_t)got / 2;
        sceKernelLockMutex(g_audioMutex, 1, nullptr);
        for (size_t f = 0; f < framesGot; ++f)
        {
            g_ambience.ring[g_ambience.ringTail * 2 + 0] = scratch[f * 2 + 0];
            g_ambience.ring[g_ambience.ringTail * 2 + 1] = scratch[f * 2 + 1];
            g_ambience.ringTail = (g_ambience.ringTail + 1) % capacityFrames;
        }
        g_ambience.ringFilled += framesGot;
        sceKernelUnlockMutex(g_audioMutex, 1);
    }
}

struct MusicState
{
    Level* lvl = nullptr;
    SoundStream* stream = nullptr;
    MemoryMappedReader reader;
    std::vector<uint8_t> encodedBuf;
    std::vector<int16_t> ring;
    size_t ringHead = 0, ringTail = 0, ringFilled = 0;
    std::string currentSegment;
    bool stingerActive = false;
    bool valid = false;
    bool desiredMissionOver = false;
    int desiredWinningTeam = 0;
    int desiredPlayerTeam = 0;
};
static MusicState g_music;
static std::string g_musicStreamName;
static std::vector<std::string> g_musicActionPool = {
    "CISGeo01_Act01_lp", "RepUta01_Act03_lp", "RepFel01_Act01_lp",
    "CISGeo01_Amb01_lp", "CISGeo01_Amb02_lp", "RepKam01_Amb01_lp",
};
static bool g_musicCycle = false;
static size_t g_musicCycleIdx = 0;
static bool g_musicReaderOpen = false;
static std::string g_musicVictoryByTeam[3] = { std::string(), "rep_victory", "cis_victory" };
static std::string g_musicDefeatByTeam[3]  = { std::string(), "rep_defeat",  "cis_defeat"  };
static bool g_musicCueStopped = false;
static float MUSIC_GAIN = 0.5f;

static uint32_t MusicSegHash(const char* seg)
{
    if (seg != nullptr && seg[0] == '#') return (uint32_t)strtoul(seg + 1, nullptr, 16);
    return LibSWBF2::FNV::Hash(String(seg));
}
static bool PickNewActionSegment(const char* avoidName)
{
    if (g_musicActionPool.empty()) return false;
    const char* pick = nullptr;
    if (g_musicCycle) pick = g_musicActionPool[g_musicCycleIdx++ % g_musicActionPool.size()].c_str();
    else if (g_musicActionPool.size() <= 1) pick = g_musicActionPool[0].c_str();
    else
        for (int tries = 0; tries < 8; ++tries)
        {
            pick = g_musicActionPool[(size_t)rand() % g_musicActionPool.size()].c_str();
            if (avoidName == nullptr || strcmp(pick, avoidName) != 0) break;
        }
    if (!g_music.stream->SetSegment(MusicSegHash(pick))) return false;
    g_music.currentSegment = pick;
    return true;
}

static void InitMusic(const std::string& GLOBAL_LVL_PATH = ::GLOBAL_LVL_PATH, const char* streamName = "cw_music")
{
    if (!FileExists(GLOBAL_LVL_PATH.c_str()))
    {
        checkpointf("MILESTONE 259: %s not found - real dynamic music disabled this session", GLOBAL_LVL_PATH.c_str());
        return;
    }
    logMallinfo("before opening global.lvl for real music");
    g_music.lvl = TimedLevelFromFile(GLOBAL_LVL_PATH.c_str());
    logMallinfo("after opening global.lvl for real music");
    if (g_music.lvl == nullptr)
    {
        checkpointf("MILESTONE 259: Level::FromFile FAILED for %s - real dynamic music disabled this session", GLOBAL_LVL_PATH.c_str());
        return;
    }
    g_music.stream = g_music.lvl->GetSoundStreamMutable(String(streamName));
    if (g_music.stream == nullptr)
    {
        checkpointf("MILESTONE 259: real stream \"cw_music\" not found in %s - real dynamic music disabled this session", GLOBAL_LVL_PATH.c_str());
        ReleaseLevel(g_music.lvl); g_music.lvl = nullptr;
        return;
    }
    if (!g_music.reader.Open(GLOBAL_LVL_PATH.c_str()))
    {
        checkpointf("MILESTONE 259: second reader Open FAILED for %s - real dynamic music disabled this session", GLOBAL_LVL_PATH.c_str());
        ReleaseLevel(g_music.lvl); g_music.lvl = nullptr; g_music.stream = nullptr;
        return;
    }
    g_musicReaderOpen = true;
    const size_t adpcmBlockSize = (size_t)g_music.stream->GetNumChannels() * 36;
    g_music.encodedBuf.resize((64 * 1024 / adpcmBlockSize) * adpcmBlockSize);
    g_music.stream->SetFileReader(&g_music.reader);
    g_music.stream->SetFileStreamBuffer(g_music.encodedBuf.data(), g_music.encodedBuf.size());
    g_music.ring.assign((size_t)AUDIO_OUT_RATE * 2 * 3 / 2, 0);
    g_music.valid = true;
    g_musicStreamName = streamName;
    PickNewActionSegment(nullptr);
    checkpointf("MILESTONE 259: real dynamic music initialized (%s, %d-track real pool%s)", streamName, (int)g_musicActionPool.size(), g_musicCycle ? ", cycled" : "");
}

static const char* const kShellMusicPool[4] = { "shell_closing", "shell_ep5_imperial_march", "shell_ep3_battle_of_heroes", "shell_ep1_duel_of_the_fates" };
static int StreamingThreadMain(SceSize args, void* argp);
static bool g_musicThreadPaused = false;
static void MusicStopAndRelease(const char* why)
{
    if (g_streamingThreadId >= 0)
    {
        g_streamingThreadRunning = false;
        sceKernelWaitThreadEnd(g_streamingThreadId, nullptr, nullptr);
        sceKernelDeleteThread(g_streamingThreadId);
        g_streamingThreadId = -1;
        g_musicThreadPaused = true;
    }
    if (g_music.valid || g_music.stream != nullptr)
    {
        sceKernelLockMutex(g_audioMutex, 1, nullptr);
        g_music.ringHead = g_music.ringTail = g_music.ringFilled = 0;
        sceKernelUnlockMutex(g_audioMutex, 1);
        checkpointf("GCLOADSCR: music stopped (%s): \"%s\" (%s)", why, g_music.currentSegment.c_str(), g_musicStreamName.c_str());
    }
    g_music.valid = false;
    g_music.stream = nullptr;
    g_music.stingerActive = false;
    g_music.currentSegment.clear();
    g_musicCueStopped = false;
    if (g_musicReaderOpen) { g_music.reader.Close(); g_musicReaderOpen = false; }
    if (g_music.lvl) { ReleaseLevel(g_music.lvl); g_music.lvl = nullptr; }
    g_musicStreamName.clear();
}
static bool MusicSwitchTo(const std::string& lvlPath, const char* streamName, const std::vector<std::string>& pool, bool cycle, float gain, const char* why)
{
    MusicStopAndRelease(why);
    g_musicActionPool = pool;
    g_musicCycle = cycle;
    g_musicCycleIdx = 0;
    MUSIC_GAIN = gain;
    InitMusic(lvlPath, streamName);
    if (g_musicThreadPaused)
    {
        g_musicThreadPaused = false;
        g_streamingThreadRunning = true;
        g_streamingThreadId = sceKernelCreateThread("audio_streaming_thread", StreamingThreadMain, 0x10000100, 0x10000, 0, 0, nullptr);
        if (g_streamingThreadId >= 0) sceKernelStartThread(g_streamingThreadId, 0, nullptr);
    }
    return g_music.valid;
}

static void UpdateMusicDecision(bool missionOver, int missionWinningTeam, int playerTeam)
{
    if (!g_music.valid) return;
    sceKernelLockMutex(g_streamingMutex, 1, nullptr);
    g_music.desiredMissionOver = missionOver;
    g_music.desiredWinningTeam = missionWinningTeam;
    g_music.desiredPlayerTeam = playerTeam;
    sceKernelUnlockMutex(g_streamingMutex, 1);
}

static void StreamMusic()
{
    if (!g_music.valid) return;
    if (g_musicCueStopped) return;

    sceKernelLockMutex(g_streamingMutex, 1, nullptr);
    const bool missionOver = g_music.desiredMissionOver;
    const int missionWinningTeam = g_music.desiredWinningTeam;
    const int playerTeam = g_music.desiredPlayerTeam;
    const bool stingerAlready = g_music.stingerActive;
    sceKernelUnlockMutex(g_streamingMutex, 1);

    if (missionOver && !stingerAlready)
    {
        const bool won = (missionWinningTeam == playerTeam);
        const std::string* cue = nullptr;
        if (playerTeam >= 1 && playerTeam <= 2)
            cue = won ? &g_musicVictoryByTeam[playerTeam] : &g_musicDefeatByTeam[playerTeam];
        const char* stinger = (cue != nullptr && !cue->empty()) ? cue->c_str() : nullptr;
        if (stinger != nullptr && g_music.stream->SetSegment(MusicSegHash(stinger)))
        {
            sceKernelLockMutex(g_audioMutex, 1, nullptr);
            g_music.ringHead = g_music.ringTail = g_music.ringFilled = 0;
            sceKernelUnlockMutex(g_audioMutex, 1);
            g_music.currentSegment = stinger;
            g_music.stingerActive = true;
            checkpointf("MILESTONE 259: real music stinger \"%s\" (won=%d)", stinger, (int)won);
        }
    }

    const size_t capacityFrames = g_music.ring.size() / 2;
    int16_t scratch[4096];
    const size_t wantSamples = 4096;
    const size_t wantFrames = wantSamples / 2;
    while (g_music.ringFilled + wantFrames <= capacityFrames)
    {
        if (g_music.stream->BytesLeftInSegment() <= 0)
        {
            if (g_music.stingerActive) break;
            if (!PickNewActionSegment(g_music.currentSegment.c_str())) break;
            if (g_music.stream->BytesLeftInSegment() <= 0) break;
        }
        int32_t got = g_music.stream->ReadSamples(scratch, wantSamples, wantSamples, ESoundFormat::PCM16);
        if (got <= 0) break;
        const size_t framesGot = (size_t)got / 2;
        sceKernelLockMutex(g_audioMutex, 1, nullptr);
        for (size_t f = 0; f < framesGot; ++f)
        {
            g_music.ring[g_music.ringTail * 2 + 0] = scratch[f * 2 + 0];
            g_music.ring[g_music.ringTail * 2 + 1] = scratch[f * 2 + 1];
            g_music.ringTail = (g_music.ringTail + 1) % capacityFrames;
        }
        g_music.ringFilled += framesGot;
        sceKernelUnlockMutex(g_audioMutex, 1);
    }
}

struct DeathRegionInfo
{
    std::string name;
    Vector3 pos;
    Vector4 rot;
    Vector3 size;
    std::string type;
};
static std::vector<std::string> g_deathRegionNames;
static std::vector<DeathRegionInfo> g_deathRegions;
static std::vector<DeathRegionInfo> g_allRegionsByName;

static float RegionIntersectionFactor(const LandingRegionInfo& r, const Vector3& centre, float radius)
{
    const float fR = radius > 0.01f ? radius : 0.01f;
    const Vector4 inv(-r.rot.m_X, -r.rot.m_Y, -r.rot.m_Z, r.rot.m_W);
    const Vector3 loc = QuatRotateVector(inv, Vector3(centre.m_X - r.pos.m_X, centre.m_Y - r.pos.m_Y, centre.m_Z - r.pos.m_Z));
    if (r.type == "sphere")
    {
        const float outer = r.size.m_X + fR;
        const float d2 = loc.m_X * loc.m_X + loc.m_Y * loc.m_Y + loc.m_Z * loc.m_Z;
        if (d2 >= outer * outer) return 0.0f;
        const float inner = r.size.m_X - fR;
        if (inner > 0.0f && inner * inner >= d2) return 1.0f;
        const float span = outer - inner;
        return (span > 1e-5f) ? (outer - sqrtf(d2)) / span : 1.0f;
    }
    if (r.type == "cylinder")
    {
        const float ay = fabsf(loc.m_Y), d = sqrtf(loc.m_X * loc.m_X + loc.m_Z * loc.m_Z);
        const float outerH = r.size.m_Y + fR, outerR = r.size.m_X + fR;
        if (ay >= outerH || d >= outerR) return 0.0f;
        const float innerH = r.size.m_Y - fR, innerR = r.size.m_X - fR;
        if (innerR >= 0.0f && innerR * innerR >= d * d)
            return (innerH >= 0.0f && innerH >= ay) ? 1.0f : (outerH - ay) * 0.5f / fR;
        if (innerH > 0.0f && innerH > ay) return (outerR - d) * 0.5f / fR;
        if (r.size.m_X >= d)
        {
            if (r.size.m_Y >= ay)
            {
                const float depth = fminf(r.size.m_Y - ay, r.size.m_X - d);
                return (depth + fR) * 0.5f / fR;
            }
            return (outerH - ay) * 0.5f / fR;
        }
        if (r.size.m_Y >= ay) return (outerR - d) * 0.5f / fR;
        const float ex = ay - r.size.m_Y, ez = d - r.size.m_X;
        return (fR - sqrtf(ex * ex + ez * ez)) * 0.5f / fR;
    }
    const float ax = fabsf(loc.m_X), ay = fabsf(loc.m_Y), az = fabsf(loc.m_Z);
    const float outX = ax > r.size.m_X ? ax - r.size.m_X : 0.0f;
    const float outY = ay > r.size.m_Y ? ay - r.size.m_Y : 0.0f;
    const float outZ = az > r.size.m_Z ? az - r.size.m_Z : 0.0f;
    const float d2 = outX * outX + outY * outY + outZ * outZ;
    if (d2 >= fR * fR) return 0.0f;
    if (d2 > 0.0f) return (fR - sqrtf(d2)) * 0.5f / fR;
    float depth = r.size.m_X - ax;
    if (depth > r.size.m_Y - ay) depth = r.size.m_Y - ay;
    if (depth > r.size.m_Z - az) depth = r.size.m_Z - az;
    if (depth >= fR) return 1.0f;
    return (depth + fR) * 0.5f / fR;
}
static float LandingRegionFactor(const Vector3& centre, float radius, int* whichRegion)
{
    float factor = 0.0f;
    if (whichRegion != nullptr) *whichRegion = -1;
    for (size_t i = 0; i < g_landingRegions.size(); ++i)
    {
        const float f = RegionIntersectionFactor(g_landingRegions[i], centre, radius);
        if (f != 0.0f) { factor = f; if (whichRegion != nullptr) *whichRegion = (int)i; }
    }
    return factor;
}
static void ResolveLandingRegionsFromNames()
{
    for (const std::string& want : g_landingRegionNames)
    {
        bool have = false;
        for (const LandingRegionInfo& r : g_landingRegions) if (strcasecmp(r.name.c_str(), want.c_str()) == 0) have = true;
        for (const DeathRegionInfo& r : g_allRegionsByName)
            if (!have && strcasecmp(r.name.c_str(), want.c_str()) == 0)
            {
                LandingRegionInfo l; l.name = want; l.pos = r.pos; l.rot = r.rot; l.size = r.size; l.type = r.type;
                g_landingRegions.push_back(l); have = true;
            }
    }
    g_landingRegionsExist = !g_landingRegions.empty();
}

struct DamageRegionInfo
{
    std::string name;
    Vector3 pos;
    Vector4 rot;
    Vector3 size;
    std::string type;
    float rate = 0.0f;
    float scale[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};
static std::vector<DamageRegionInfo> g_damageRegions;
static bool g_noDamageRegionDbg = getenv("SWBF2_NODMGREGION") != nullptr;

static bool ParseDamageRegionName(const std::string& name, DamageRegionInfo& out)
{
    size_t i = 0;
    auto quoteEnd = name.size();
    auto nextToken = [&](std::string& t) -> bool
    {
        while (i < quoteEnd && name[i] == ' ') ++i;
        const size_t b = i;
        while (i < quoteEnd && name[i] != ' ') ++i;
        t.assign(name, b, i - b);
        return !t.empty();
    };
    std::string tok;
    if (!nextToken(tok) || strcasecmp(tok.c_str(), "damageregion") != 0) return false;
    while (nextToken(tok))
    {
        const size_t eq = tok.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = tok.substr(0, eq);
        const float v = (float)atof(tok.c_str() + eq + 1);
        if (strcasecmp(key.c_str(), "damagerate") == 0) out.rate = v;
        else if (strcasecmp(key.c_str(), "personscale") == 0) out.scale[0] = v;
        else if (strcasecmp(key.c_str(), "animalscale") == 0) out.scale[1] = v;
        else if (strcasecmp(key.c_str(), "droidscale") == 0) out.scale[2] = v;
        else if (strcasecmp(key.c_str(), "vehiclescale") == 0) out.scale[3] = v;
    }
    return true;
}
static float DamageRegionDamageAt(const Vector3& p, float dt, int kind, const DamageRegionInfo** outRegion)
{
    if (g_noDamageRegionDbg || dt <= 0.0f) return 0.0f;
    float best = 0.0f;
    for (const DamageRegionInfo& r : g_damageRegions)
    {
        const float d = dt * r.rate * r.scale[kind & 3];
        if (d <= best || d <= 0.0f) continue;
        if (!PointInRegion(r.pos, r.rot, r.size, r.type, p)) continue;
        best = d;
        if (outRegion) *outRegion = &r;
    }
    return best;
}
static std::vector<DeathRegionInfo> g_scriptRegions;
static std::map<std::string, int> g_scriptRegionsByName;
std::set<std::string> g_killedObjectNames;
std::map<size_t, size_t> g_killedPlacedModel;
static void KillPlacedVehicleObject(const std::string& name);
std::map<std::string, int> g_scriptObjectTeam;
static bool IsKilledObjectName(const std::string& n)
{
    std::string l = n; for (char& c : l) c = (char)tolower((unsigned char)c);
    return g_killedObjectNames.count(l) != 0;
}

static std::vector<std::vector<Vector3>> g_boundaryShapes;
static std::vector<std::vector<Vector3>> g_boundaryShapesLast;
static bool g_boundsLastWinsDbg = false;
static const float BOUNDS_TIMER_SEC = 6.5f;
static float g_boundsWarnT = -1.0f;
static unsigned g_boundsKillsPlayer = 0, g_boundsKillsAi = 0;

static bool IsOutsideBattlefield(float x, float z)
{
    const std::vector<std::vector<Vector3>>& shapes =
        (g_boundsLastWinsDbg && !g_boundaryShapesLast.empty()) ? g_boundaryShapesLast : g_boundaryShapes;
    if (shapes.empty()) return false;
    for (const std::vector<Vector3>& shape : shapes)
    {
        if (shape.size() < 3) continue;
        bool inside = true;
        for (size_t i = 0; i < shape.size(); ++i)
        {
            const Vector3& a = shape[i];
            const Vector3& b = shape[(i + 1) % shape.size()];
            const float d = (x - a.m_X) * (a.m_Z - b.m_Z) + (z - a.m_Z) * (b.m_X - a.m_X);
            if (!(d <= 0.0f)) { inside = false; break; }
        }
        if (inside) return false;
    }
    return true;
}

static bool BoundsTimerTick(float& timer, float dt, bool outside)
{
    if (!outside) { timer = -1.0f; return false; }
    if (timer < 0.0f) timer = BOUNDS_TIMER_SEC;
    timer -= dt;
    return timer < 0.0f;
}

static std::vector<int16_t> ResampleMonoPCM16Linear(const std::vector<int16_t>& src, uint32_t srcRate, uint32_t dstRate)
{
    if (srcRate == dstRate || src.empty() || srcRate == 0) return src;
    const size_t dstCount = (size_t)((double)src.size() * (double)dstRate / (double)srcRate);
    std::vector<int16_t> dst(dstCount);
    for (size_t i = 0; i < dstCount; ++i)
    {
        const double srcPos = (double)i * (double)srcRate / (double)dstRate;
        const size_t i0 = (size_t)srcPos;
        const size_t i1 = (i0 + 1 < src.size()) ? i0 + 1 : i0;
        const double frac = srcPos - (double)i0;
        dst[i] = (int16_t)((double)src[i0] * (1.0 - frac) + (double)src[i1] * frac);
    }
    return dst;
}

struct VoCueData
{
    const char* stream;
    std::vector<const char*> segments;
};
static const std::map<std::string, VoCueData> g_voCueData = {
    { "rep_off_com_report_us_overwhelmed", { "rep_unit_vo_slow", { "RO1COM017", "RO1COM018", "RO1COM019" } } },
    { "rep_off_com_report_enemy_losing",   { "rep_unit_vo_slow", { "RO1COM095", "RO1COM096", "RO1COM097" } } },
    { "cis_off_com_report_enemy_losing",   { "cis_unit_vo_slow", { "CO1COM089", "CO1COM090", "CO1COM091" } } },
    { "cis_off_com_report_us_overwhelmed", { "cis_unit_vo_slow", { "CO1COM017" } } },
    { "rep_off_defeat_im",  { "rep_unit_vo_slow", { "RO1COM020", "RO1COM021", "RO1COM022", "RO1COM023", "RO1COM025" } } },
    { "rep_off_victory_im", { "rep_unit_vo_slow", { "RO1COM026", "RO1COM027", "RO1COM028", "RO1COM029", "RO1COM030" } } },
    { "cis_off_defeat_im",  { "cis_unit_vo_slow", { "CO1COM018", "CO1COM019", "CO1COM020" } } },
    { "cis_off_victory_im", { "cis_unit_vo_slow", { "CO1COM021", "CO1COM022", "CO1COM023" } } },
    { "repleaving", { "rep_unit_vo_slow", { "RO1COM001", "RO1COM002", "RO1COM003" } } },
    { "cisleaving", { "cis_unit_vo_slow", { "CO1COM001", "CO1COM002", "CO1COM003" } } },
};

struct VoiceOverState
{
    SoundStream* repStream = nullptr;
    SoundStream* cisStream = nullptr;
    MemoryMappedReader repReader, cisReader;
    std::vector<uint8_t> repEncodedBuf, cisEncodedBuf;
    bool valid = false;

    std::vector<std::pair<std::string, float>> pendingQueue;
    struct GenStream { SoundStream* s = nullptr; std::unique_ptr<MemoryMappedReader> rd; std::vector<uint8_t> buf; bool tried = false; };
    std::map<std::string, GenStream> genStreams;

    int clipIndex = -1;

    uint64_t playStartUs = 0;
    double expectedDurationSec = 0.0;
    bool wasPlayingLastPoll = false;

    std::string nowStream;
};
static VoiceOverState g_vo;

static void BuildVoGenIndex();
static void InitVoiceOver()
{
    if (!g_music.valid)
    {
        checkpointf("MILESTONE 267: real dynamic music unavailable - VO disabled this session (shares its already-open global.lvl)");
        return;
    }
    g_vo.repStream = g_music.lvl->GetSoundStreamMutable(String("rep_unit_vo_slow"));
    g_vo.cisStream = g_music.lvl->GetSoundStreamMutable(String("cis_unit_vo_slow"));
    if (g_vo.repStream == nullptr || g_vo.cisStream == nullptr)
    {
        checkpointf("MILESTONE 267: real stream(s) not found in global.lvl (rep=%p cis=%p) - VO disabled this session",
            (void*)g_vo.repStream, (void*)g_vo.cisStream);
        return;
    }
    if (!g_vo.repReader.Open(GLOBAL_LVL_PATH.c_str()) || !g_vo.cisReader.Open(GLOBAL_LVL_PATH.c_str()))
    {
        checkpointf("MILESTONE 267: real second reader Open FAILED for %s - VO disabled this session", GLOBAL_LVL_PATH.c_str());
        return;
    }
    const size_t repBlk = (size_t)g_vo.repStream->GetNumChannels() * 36;
    const size_t cisBlk = (size_t)g_vo.cisStream->GetNumChannels() * 36;
    g_vo.repEncodedBuf.resize((64 * 1024 / repBlk) * repBlk);
    g_vo.cisEncodedBuf.resize((64 * 1024 / cisBlk) * cisBlk);
    g_vo.repStream->SetFileReader(&g_vo.repReader);
    g_vo.repStream->SetFileStreamBuffer(g_vo.repEncodedBuf.data(), g_vo.repEncodedBuf.size());
    g_vo.cisStream->SetFileReader(&g_vo.cisReader);
    g_vo.cisStream->SetFileStreamBuffer(g_vo.cisEncodedBuf.data(), g_vo.cisEncodedBuf.size());
    g_vo.valid = true;
    BuildVoGenIndex();
    checkpointf("MILESTONE 267: real VO initialized (rep_unit_vo_slow/cis_unit_vo_slow, %u real cue(s) known)",
        (unsigned)g_voCueData.size());
}

bool RequestVoiceOver(const std::string& cueName, float gain)
{
    if (!g_vo.valid) return false;
    bool queued = false;
    sceKernelLockMutex(g_streamingMutex, 1, nullptr);
    if (g_vo.pendingQueue.size() < 4) { g_vo.pendingQueue.push_back({ cueName, gain }); queued = true; }
    sceKernelUnlockMutex(g_streamingMutex, 1);
    return queued;
}
bool VoiceOverQueueIdle()
{
    if (!g_vo.valid) return false;
    sceKernelLockMutex(g_streamingMutex, 1, nullptr);
    const bool idle = g_vo.pendingQueue.empty();
    sceKernelUnlockMutex(g_streamingMutex, 1);
    return idle;
}
#include "vo_cues_gen.h"
static std::unordered_map<std::string, int> g_voGenIndex;
static void BuildVoGenIndex()
{
    if (!g_voGenIndex.empty()) return;
    for (int i = 0; i < (int)(sizeof(kVoGenCues) / sizeof(kVoGenCues[0])); ++i) g_voGenIndex.emplace(kVoGenCues[i].name, i);
}
int VoGenFind(const std::string& n)
{
    auto it = g_voGenIndex.find(n);
    return (it == g_voGenIndex.end()) ? -1 : it->second;
}
static SoundStream* VoGenStream(const char* name)
{
    if (strcmp(name, "rep_unit_vo_slow") == 0) return g_vo.repStream;
    if (strcmp(name, "cis_unit_vo_slow") == 0) return g_vo.cisStream;
    VoiceOverState::GenStream& gs = g_vo.genStreams[name];
    if (gs.tried) return gs.s;
    gs.tried = true;
    SoundStream* st = g_music.lvl->GetSoundStreamMutable(String(name));
    if (st == nullptr) { checkpointf("M491 VO stream \"%s\" not in global.lvl", name); return nullptr; }
    gs.rd.reset(new MemoryMappedReader());
    if (!gs.rd->Open(GLOBAL_LVL_PATH.c_str())) { checkpointf("M491 VO stream \"%s\": reader open failed", name); return nullptr; }
    const size_t blk = (size_t)st->GetNumChannels() * 36;
    gs.buf.resize((64 * 1024 / blk) * blk);
    st->SetFileReader(gs.rd.get());
    st->SetFileStreamBuffer(gs.buf.data(), gs.buf.size());
    gs.s = st;
    checkpointf("M491 VO stream \"%s\" opened", name);
    return st;
}

static void StreamVoiceOver()
{
    if (!g_vo.valid) return;

    if (g_audioMutex >= 0)
    {
        bool stillPlaying;
        sceKernelLockMutex(g_audioMutex, 1, nullptr);
        stillPlaying = g_voices[VO_VOICE_SLOT].active;
        sceKernelUnlockMutex(g_audioMutex, 1);
        if (!stillPlaying && g_vo.wasPlayingLastPoll)
        {
            const double elapsedSec = (double)(sceKernelGetProcessTimeWide() - g_vo.playStartUs) / 1000000.0;
            checkpointf("MILESTONE 271: real VO playback stopped after %.3fs (expected %.3fs, delta %.3fs)",
                elapsedSec, g_vo.expectedDurationSec, elapsedSec - g_vo.expectedDurationSec);
        }
        g_vo.wasPlayingLastPoll = stillPlaying;
        if (stillPlaying) return;
    }

    std::string cue; float cueGain = 1.0f;
    sceKernelLockMutex(g_streamingMutex, 1, nullptr);
    if (!g_vo.pendingQueue.empty())
    {
        cue = g_vo.pendingQueue.front().first;
        cueGain = g_vo.pendingQueue.front().second;
        g_vo.pendingQueue.erase(g_vo.pendingQueue.begin());
    }
    sceKernelUnlockMutex(g_streamingMutex, 1);
    if (cue.empty()) return;

    SoundStream* stream = nullptr;
    const char* seg = nullptr;
    std::string cueStream;
    auto it = g_voCueData.find(cue);
    if (it != g_voCueData.end())
    {
        const VoCueData& data = it->second;
        cueStream = data.stream;
        stream = (strcmp(data.stream, "rep_unit_vo_slow") == 0) ? g_vo.repStream : g_vo.cisStream;
        if (stream == nullptr || data.segments.empty()) return;
        seg = data.segments[(size_t)rand() % data.segments.size()];
    }
    else
    {
        const int ci = VoGenFind(cue);
        if (ci < 0) { checkpointf("MILESTONE 267: real VO cue \"%s\" has no known real segment data - skipped", cue.c_str()); return; }
        const VoGenCue& c = kVoGenCues[ci];
        cueStream = c.stream;
        stream = VoGenStream(c.stream);
        if (stream == nullptr) return;
        float total = 0.0f;
        for (int k = 0; k < c.count; ++k)
            if (stream->HasSegment(LibSWBF2::FNV::Hash(String(kVoGenSegs[c.first + k].name)))) total += kVoGenSegs[c.first + k].weight;
        if (total <= 0.0f) return;
        float r = (float)rand() / (float)RAND_MAX * total;
        const char* lastHeld = nullptr;
        for (int k = 0; k < c.count && seg == nullptr; ++k)
        {
            const VoGenSeg& sg = kVoGenSegs[c.first + k];
            if (!stream->HasSegment(LibSWBF2::FNV::Hash(String(sg.name)))) continue;
            lastHeld = sg.name;
            r -= sg.weight;
            if (r <= 0.0f) seg = sg.name;
        }
        if (seg == nullptr) seg = lastHeld;
        if (seg == nullptr) return;
    }
    const Sound* segSound = stream->GetSound(String(seg));
    const uint32_t segRate = (segSound != nullptr) ? segSound->GetSampleRate() : AUDIO_OUT_RATE;
    if (!stream->SetSegment(LibSWBF2::FNV::Hash(String(seg))))
    {
        checkpointf("MILESTONE 267: real VO segment \"%s\" (cue \"%s\") SetSegment FAILED", seg, cue.c_str());
        return;
    }

    std::vector<int16_t> pcm;
    int16_t scratch[4096];
    const char* exitReason = "unknown";
    for (;;)
    {
        static int s_vo6 = -1;
        if (s_vo6 < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_vo6 = strstr(ab, "vocap6old") ? 1 : 0; }
        if (pcm.size() >= (size_t)segRate * (s_vo6 ? 6 : 30)) { exitReason = s_vo6 ? "6s-safety-cap" : "30s-safety-cap"; break; }
        int32_t got = stream->ReadSamples(scratch, 4096, 4096, ESoundFormat::PCM16);
        if (got <= 0) { exitReason = "ReadSamples<=0"; break; }
        pcm.insert(pcm.end(), scratch, scratch + got);
    }
    if (pcm.empty())
    {
        checkpointf("MILESTONE 267: real VO segment \"%s\" (cue \"%s\") decoded 0 samples", seg, cue.c_str());
        return;
    }
    checkpointf("MILESTONE 272: real VO segment \"%s\" decode loop exited via \"%s\", %u real source sample(s) (%.3fs @ %uHz)",
        seg, exitReason, (unsigned)pcm.size(), (double)pcm.size() / (double)segRate, (unsigned)segRate);
    pcm = ResampleMonoPCM16Linear(pcm, segRate, (uint32_t)AUDIO_OUT_RATE);

    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    if (g_vo.clipIndex < 0)
    {
        LoadedSoundClip clip;
        clip.sampleRate = AUDIO_OUT_RATE;
        clip.pcm = std::move(pcm);
        g_vo.clipIndex = (int)g_soundClips.size();
        g_soundClips.push_back(std::move(clip));
    }
    else
    {
        g_soundClips[(size_t)g_vo.clipIndex].pcm = std::move(pcm);
    }
    const int idx = g_vo.clipIndex;
    const unsigned playedSamples = (unsigned)g_soundClips[(size_t)idx].pcm.size();
    g_vo.nowStream = cueStream;
    sceKernelUnlockMutex(g_audioMutex, 1);
    g_vo.playStartUs = sceKernelGetProcessTimeWide();
    g_vo.expectedDurationSec = (double)playedSamples / (double)AUDIO_OUT_RATE;
    g_vo.wasPlayingLastPoll = true;
    PlaySoundClip(idx, cueGain, SOUND_OWNER_VO);
    checkpointf("MILESTONE 267: real VO \"%s\" -> segment \"%s\" playing (%u samples, resampled %uHz->%uHz)",
        cue.c_str(), seg, playedSamples, (unsigned)segRate, (unsigned)AUDIO_OUT_RATE);
}

bool VoiceStreamComplete(const std::string& streamName, bool& known)
{
    static std::vector<std::string> s_streams;
    if (s_streams.empty())
    {
        for (const auto& kv : g_voCueData) s_streams.push_back(kv.second.stream);
        for (int i = 0; i < (int)(sizeof(kVoGenCues) / sizeof(kVoGenCues[0])); ++i) s_streams.push_back(kVoGenCues[i].stream);
    }
    known = std::find(s_streams.begin(), s_streams.end(), streamName) != s_streams.end();
    if (!known) return false;
    bool playing = false;
    if (g_audioMutex >= 0)
    {
        sceKernelLockMutex(g_audioMutex, 1, nullptr);
        playing = g_voices[VO_VOICE_SLOT].active && g_vo.nowStream == streamName;
        sceKernelUnlockMutex(g_audioMutex, 1);
    }
    return !playing;
}

static float g_bleedingRepeatTime = 30.0f;

struct BleedingVoReg
{
    int listenTeam = -1, bleedTeam = -1;
    std::string cue;
    bool started = true;
    bool wasBleeding = false;
    float repeatTimer = 0.0f;
};
static std::vector<BleedingVoReg> g_bleedingVoRegs;

struct LowReinfVoReg
{
    int listenTeam = -1, condTeam = -1;
    std::string cue;
    float threshold = 0.0f;
    bool isPercentage = false;
    bool fired = false;
};
static std::vector<LowReinfVoReg> g_lowReinfVoRegs;

struct OobVoReg
{
    int team = -1;
    std::string cue;
    bool wasOutside = false;
};
static std::vector<OobVoReg> g_oobVoRegs;

static int Lua_SetBleedingVoiceOver(lua_State* L)
{
    int nargs = lua_gettop(L);
    int listenTeam = (nargs >= 1) ? (int)lua_tonumber(L, 1) : -1;
    int bleedTeam  = (nargs >= 2) ? (int)lua_tonumber(L, 2) : -1;
    const char* cue = (nargs >= 3) ? lua_tostring(L, 3) : nullptr;
    bool started = (nargs >= 4) ? (lua_tonumber(L, 4) != 0) : true;
    g_bleedingVoRegs.push_back({ listenTeam, bleedTeam, cue ? cue : "", started, false, 0.0f });
    checkpointf("MILESTONE 267: real SetBleedingVoiceOver(listen=%d, bleed=%d, \"%s\", started=%d)",
        listenTeam, bleedTeam, cue ? cue : "", (int)started);
    return 0;
}

static int Lua_SetBleedingRepeatTime(lua_State* L)
{
    if (lua_gettop(L) >= 1) g_bleedingRepeatTime = (float)lua_tonumber(L, 1);
    checkpointf("MILESTONE 267: real SetBleedingRepeatTime(%.1f)", g_bleedingRepeatTime);
    return 0;
}

static int Lua_SetLowReinforcementsVoiceOver(lua_State* L)
{
    int nargs = lua_gettop(L);
    int listenTeam = (nargs >= 1) ? (int)lua_tonumber(L, 1) : -1;
    int condTeam   = (nargs >= 2) ? (int)lua_tonumber(L, 2) : -1;
    const char* cue = (nargs >= 3) ? lua_tostring(L, 3) : nullptr;
    float threshold = (nargs >= 4) ? (float)lua_tonumber(L, 4) : 0.0f;
    bool isPct = (nargs >= 5) ? (lua_tonumber(L, 5) != 0) : false;
    g_lowReinfVoRegs.push_back({ listenTeam, condTeam, cue ? cue : "", threshold, isPct, false });
    checkpointf("MILESTONE 267: real SetLowReinforcementsVoiceOver(listen=%d, cond=%d, \"%s\", thresh=%.3f, pct=%d)",
        listenTeam, condTeam, cue ? cue : "", threshold, (int)isPct);
    return 0;
}

static int Lua_SetOutOfBoundsVoiceOver(lua_State* L)
{
    int nargs = lua_gettop(L);
    int team = (nargs >= 1) ? (int)lua_tonumber(L, 1) : -1;
    const char* cue = (nargs >= 2) ? lua_tostring(L, 2) : nullptr;
    g_oobVoRegs.push_back({ team, cue ? cue : "", false });
    checkpointf("MILESTONE 267: real SetOutOfBoundsVoiceOver(team=%d, \"%s\")", team, cue ? cue : "");
    return 0;
}

static int Lua_AddDeathRegion(lua_State* L)
{
    const char* name = (lua_gettop(L) >= 1) ? lua_tostring(L, 1) : nullptr;
    if (name != nullptr) g_deathRegionNames.push_back(name);
    if (name != nullptr && !g_allRegionsByName.empty())
    {
        bool have = false;
        for (const DeathRegionInfo& d : g_deathRegions) if (strcasecmp(d.name.c_str(), name) == 0) have = true;
        for (const DeathRegionInfo& r : g_allRegionsByName)
            if (!have && strcasecmp(r.name.c_str(), name) == 0) { g_deathRegions.push_back(r); have = true; }
    }
    checkpointf("MILESTONE 267: real AddDeathRegion(\"%s\")", name ? name : "");
    return 0;
}

static int Lua_AddLandingRegion(lua_State* L)
{
    const char* name = (lua_gettop(L) >= 1) ? lua_tostring(L, 1) : nullptr;
    if (name == nullptr) return 0;
    g_landingRegionNames.push_back(name);
    ResolveLandingRegionsFromNames();
    checkpointf("SPACESPEED: real AddLandingRegion(\"%s\") - %u region(s) resolved", name, (unsigned)g_landingRegions.size());
    return 0;
}

