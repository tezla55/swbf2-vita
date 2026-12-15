
struct WAnimKey { float t; Vector3 v; uint8_t type; };
struct WAnim { std::string name; float runTime = 1.0f; bool loop = false, local = false; std::vector<WAnimKey> pos, rot; };
struct WAnimBinding { int anim = -1; size_t placed = 0; Vector3 basePos; Vector4 baseRot; };
struct WAnimGroup { std::string name; bool playing = false; float timer = 0.0f; float endTime = -1.0f;   std::vector<WAnimBinding> b; };
static std::vector<WAnim> g_wAnims;
static std::vector<WAnimGroup> g_wGroups;
static std::vector<PlacedInstance>* g_wAnimPlaced = nullptr;
static std::vector<std::string> g_wPendingPlays;
static WAnimGroup* FindWAnimGroup(const char* name);
static Vector3 WAnimSample(const std::vector<WAnimKey>& k, float t)
{
    if (k.empty()) return Vector3(0, 0, 0);
    if (t <= k[0].t) return k[0].v;
    for (size_t i = 0; i + 1 < k.size(); ++i)
        if (t < k[i + 1].t)
        {
            if (k[i].type == 0) return k[i].v;
            const float f = (t - k[i].t) / fmaxf(1e-4f, k[i + 1].t - k[i].t);
            return Vector3(k[i].v.m_X + (k[i + 1].v.m_X - k[i].v.m_X) * f, k[i].v.m_Y + (k[i + 1].v.m_Y - k[i].v.m_Y) * f, k[i].v.m_Z + (k[i + 1].v.m_Z - k[i].v.m_Z) * f);
        }
    return k.back().v;
}
static Vector4 WAnimQuatAxis(float x, float y, float z, float a) { const float s = sinf(a * 0.5f); return Vector4(x * s, y * s, z * s, cosf(a * 0.5f)); }
static void BuildWorldAnimations(const List<World>& worlds, std::vector<PlacedInstance>& placed)
{
    g_wAnims.clear(); g_wGroups.clear(); g_wAnimPlaced = &placed;
    std::map<std::string, int> animIdx;
    for (size_t w = 0; w < worlds.Size(); ++w)
    {
        const List<LibSWBF2::Wrappers::WorldAnimation>& as = worlds[w].GetAnimations();
        for (size_t i = 0; i < as.Size(); ++i)
        {
            WAnim a; a.name = as[i].GetName().Buffer(); a.runTime = as[i].GetRunTime(); a.loop = as[i].IsLooping(); a.local = as[i].IsTranslationLocal();
            List<LibSWBF2::Types::WorldAnimationKey> pk = as[i].GetPositionKeys(), rk = as[i].GetRotationKeys();
            for (size_t k = 0; k < pk.Size(); ++k) a.pos.push_back({ pk[k].m_Time, pk[k].m_Value, (uint8_t)pk[k].m_TransitionType });
            for (size_t k = 0; k < rk.Size(); ++k) a.rot.push_back({ rk[k].m_Time, rk[k].m_Value, (uint8_t)rk[k].m_TransitionType });
            std::string l = a.name; for (char& c : l) c = (char)tolower((unsigned char)c);
            animIdx[l] = (int)g_wAnims.size(); g_wAnims.push_back(a);
        }
    }
    for (size_t w = 0; w < worlds.Size(); ++w)
    {
        const List<LibSWBF2::Wrappers::WorldAnimationGroup>& gs = worlds[w].GetAnimationGroups();
        for (size_t i = 0; i < gs.Size(); ++i)
        {
            WAnimGroup g; g.name = gs[i].GetName().Buffer(); g.playing = gs[i].IsPlayingAtStart();
            List<String> an, inn; gs[i].GetAnimationInstancePairs(an, inn);
            for (size_t k = 0; k < an.Size() && k < inn.Size(); ++k)
            {
                std::string l = an[k].Buffer(); for (char& c : l) c = (char)tolower((unsigned char)c);
                auto it = animIdx.find(l); if (it == animIdx.end()) continue;
                for (size_t p = 0; p < placed.size(); ++p)
                    if (strcasecmp(placed[p].instName.c_str(), inn[k].Buffer()) == 0)
                        g.b.push_back({ it->second, p, placed[p].position, placed[p].rotation });
            }
            checkpointf("M525 world animation group \"%s\": %u binding(s)%s", g.name.c_str(), (unsigned)g.b.size(), g.playing ? ", plays at start" : "");
            g_wGroups.push_back(g);
        }
    }
    for (const std::string& n : g_wPendingPlays) if (WAnimGroup* g = FindWAnimGroup(n.c_str())) g->playing = true;
    g_wPendingPlays.clear();
}
static WAnimGroup* FindWAnimGroup(const char* name)
{
    for (WAnimGroup& g : g_wGroups) if (strcasecmp(g.name.c_str(), name) == 0) return &g;
    return nullptr;
}
static void UpdateWorldAnimations(float dt)
{
    if (g_wAnimPlaced == nullptr) return;
    std::vector<PlacedInstance>& placed = *g_wAnimPlaced;
    for (WAnimGroup& g : g_wGroups)
    {
        if (!g.playing) continue;
        g.timer += dt;
        if (g.endTime >= 0.0f && g.timer >= g.endTime) { g.timer = g.endTime; g.playing = false; }
        for (const WAnimBinding& bd : g.b)
        {
            if (bd.placed >= placed.size() || bd.anim < 0) continue;
            const WAnim& a = g_wAnims[(size_t)bd.anim];
            float t = g.timer;
            if (a.loop && a.runTime > 0.0f) t = fmodf(t, a.runTime); else t = fminf(t, a.runTime);
            const Vector3 r = WAnimSample(a.rot, t), p = WAnimSample(a.pos, t);
            const Vector4 qR = QuatMultiply(WAnimQuatAxis(0, 0, 1, r.m_Z), QuatMultiply(WAnimQuatAxis(0, 1, 0, r.m_Y), WAnimQuatAxis(1, 0, 0, r.m_X)));
            PlacedInstance& pi = placed[bd.placed];
            pi.rotation = a.rot.empty() ? bd.baseRot : QuatMultiply(bd.baseRot, qR);
            const Vector3 off = QuatRotateVector(bd.baseRot, p);
            pi.position = Vector3(bd.basePos.m_X + off.m_X, bd.basePos.m_Y + off.m_Y, bd.basePos.m_Z + off.m_Z);
            const bool atBase = (off.m_X * off.m_X + off.m_Y * off.m_Y + off.m_Z * off.m_Z) < 0.09f
                             && fabsf(r.m_X) + fabsf(r.m_Y) + fabsf(r.m_Z) < 0.09f;
            g_rscWorld.SetObjectCollision((int32_t)bd.placed, atBase);
        }
    }
}
static int Lua_PlayAnimation(lua_State* L)
{
    if (lua_gettop(L) < 1 || !lua_isstring(L, 1)) return 0;
    WAnimGroup* g = FindWAnimGroup(lua_tostring(L, 1));
    if (g) { g->playing = true; g->endTime = -1.0f; }
    else if (g_wAnimPlaced == nullptr) { g_wPendingPlays.push_back(lua_tostring(L, 1)); return 0; }
    checkpointf("M525 PlayAnimation(\"%s\")%s", lua_tostring(L, 1), g ? "" : " - no such group");
    return 0;
}
static int Lua_PlayAnimationFromTo(lua_State* L)
{
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) return 0;
    const float s = (float)lua_tonumber(L, 2), e = (float)lua_tonumber(L, 3);
    WAnimGroup* g = FindWAnimGroup(lua_tostring(L, 1));
    checkpointf("CAMPANIM PlayAnimationFromTo(\"%s\", %.1f, %.1f)%s", lua_tostring(L, 1), s, e, g ? "" : " - no such group");
    if (g == nullptr || !(e > s) || s < 0.0f) return 0;
    g->timer = s; g->endTime = e; g->playing = true;
    return 0;
}
static int Lua_PauseAnimation(lua_State* L)
{
    if (lua_gettop(L) < 1 || !lua_isstring(L, 1)) return 0;
    if (WAnimGroup* g = FindWAnimGroup(lua_tostring(L, 1))) g->playing = false;
    return 0;
}
static int Lua_RewindAnimation(lua_State* L)
{
    if (lua_gettop(L) < 1 || !lua_isstring(L, 1)) return 0;
    if (WAnimGroup* g = FindWAnimGroup(lua_tostring(L, 1))) g->timer = 0.0f;
    return 0;
}
static int Lua_SetAnimationStartPoint(lua_State* L)
{
    if (lua_gettop(L) < 1 || !lua_isstring(L, 1) || g_wAnimPlaced == nullptr) return 0;
    if (WAnimGroup* g = FindWAnimGroup(lua_tostring(L, 1)))
        for (WAnimBinding& bd : g->b) if (bd.placed < g_wAnimPlaced->size()) { bd.basePos = (*g_wAnimPlaced)[bd.placed].position; bd.baseRot = (*g_wAnimPlaced)[bd.placed].rotation; }
    return 0;
}

static void DestroyStation(size_t si, std::vector<PlacedInstance>& placedRef, const char* why);
static bool g_shieldKillOldDbg = false;
static int Lua_KillObject(lua_State* L)
{
    const char* name = (lua_gettop(L) >= 1) ? lua_tostring(L, 1) : nullptr;
    if (name == nullptr && lua_type(L, 1) == LUA_TLIGHTUSERDATA)
    {
        const size_t idx = (size_t)(uintptr_t)lua_touserdata(L, 1);
        if (idx > 0 && idx <= g_scriptEntities.size()) name = g_scriptEntities[idx - 1].name.c_str();
    }
    if (name == nullptr) return 0;
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    if (CtfFlagState* ctfFlag = CtfFlagByName(name))
    {
        CtfKillFlagObject(*ctfFlag);
        return 0;
    }
    g_killedObjectNames.insert(l);
    if (!g_sysDamageOldDbg)
    {
        const int ci = CriticalSystemByName(l);
        if (ci >= 0)
        {
            const int att = g_sysPtsOldDbg ? ((g_criticalSystems[(size_t)ci].team == 1) ? 2 : 1) : 0;
            KillCriticalSystem((size_t)ci, att, "KillObject");
            checkpointf("M525 KillObject(\"%s\") - registered critical system killed through the system path", name);
            return 0;
        }
    }
    if (g_placedForScripts != nullptr)
    {
        std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
        if (!g_shieldKillOldDbg)
            for (size_t i = 0; i < pl.size(); ++i)
                if (strcasecmp(pl[i].instName.c_str(), name) == 0 && SpaceBuildingDamageHit(i, 1.0e9f, 0, "KillObject", true))
                {
                    checkpointf("M525 KillObject(\"%s\") - placed building killed through the building path", name);
                    return 0;
                }
        unsigned killMatches = 0;
        for (size_t i = 0; i < pl.size(); ++i)
            if (strcasecmp(pl[i].instName.c_str(), name) == 0)
            {
                ++killMatches;
                pl[i].modelIndex = MODEL_LOAD_FAILED;
                g_rscWorld.SetObjectCollision((int32_t)i, false);
            }
        KillPlacedVehicleObject(name);
        for (size_t si = 0; si < g_stations.size(); ++si)
            if (g_stations[si].alive && strcasecmp(g_stations[si].name.c_str(), name) == 0)
            {
                DestroyStation(si, pl, "KillObject");
                checkpointf("CAMPOBJ1 KillObject(\"%s\") - powerup station destroyed through its own path", name);
                break;
            }
        checkpointf("M525 KillObject(\"%s\"): %u placed object(s) removed", name, killMatches);
    }
    checkpointf("M525 KillObject(\"%s\")", name);
    return 0;
}
static int Lua_DeleteEntity(lua_State* L)
{
    const char* name = lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr;
    if (name == nullptr && lua_type(L, 1) == LUA_TLIGHTUSERDATA)
    {
        const size_t idx = (size_t)(uintptr_t)lua_touserdata(L, 1);
        if (idx > 0 && idx <= g_scriptEntities.size()) name = g_scriptEntities[idx - 1].name.c_str();
    }
    if (name == nullptr || g_placedForScripts == nullptr) return 0;
    std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    unsigned n = 0;
    for (size_t i = 0; i < pl.size(); ++i)
        if (strcasecmp(pl[i].instName.c_str(), name) == 0) { pl[i].modelIndex = MODEL_LOAD_FAILED; g_rscWorld.SetObjectCollision((int32_t)i, false); ++n; }
    for (VehicleState& v : g_vehicles)
        if (v.alive && v.placedIndex < pl.size() && strcasecmp(pl[v.placedIndex].instName.c_str(), name) == 0)
        { v.alive = false; v.hitPoints = 0.0f; v.respawnClock = -1.0e9f; }
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    g_killedObjectNames.insert(l);
    checkpointf("CAMPANIM DeleteEntity(\"%s\"): %u placed object(s) removed", name, n);
    return 0;
}
static void ScriptSetPostTeam(const std::string& lowerName, int team);
static float g_mapNorthRad = 0.0f; static bool g_mapNorthSmall = false;
static int Lua_SetMapNorthAngle(lua_State* L)
{
    if (lua_gettop(L) < 1) return 0;
    g_mapNorthRad = (float)lua_tonumber(L, 1) * 0.0174533f;
    g_mapNorthSmall = lua_gettop(L) > 1 && lua_toboolean(L, 2);
    checkpointf("M530 SetMapNorthAngle(%.1f, %d)", (float)lua_tonumber(L, 1), (int)g_mapNorthSmall);
    return 0;
}
static int Lua_SetObjectTeam(lua_State* L)
{
    const char* name = (lua_gettop(L) >= 2) ? lua_tostring(L, 1) : nullptr;
    if (name == nullptr) return 0;
    const int team = (int)lua_tonumber(L, 2);
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    g_scriptObjectTeam[l] = team;
    ScriptSetPostTeam(l, team);
    ScriptSetVehicleTeam(l, team);
    checkpointf("M530 SetObjectTeam(\"%s\", %d)", name, team);
    return 0;
}
static int Lua_SetAIDamageThreshold(lua_State* L)
{
    const char* name = (lua_gettop(L) >= 2) ? lua_tostring(L, 1) : nullptr;
    if (name == nullptr) return 0;
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    g_aiDamageThreshold[l] = (float)lua_tonumber(L, 2);
    checkpointf("AIDMGFLOOR SetAIDamageThreshold(\"%s\", %.2f)", name, g_aiDamageThreshold[l]);
    return 0;
}
static int Lua_BroadcastVoiceOver(lua_State* L)
{
    const char* name = (lua_gettop(L) >= 1) ? lua_tostring(L, 1) : nullptr;
    if (name == nullptr || *name == 0) return 0;
    const bool anyTeam = lua_gettop(L) < 2 || lua_isnil(L, 2);
    const int team = anyTeam ? -1 : (int)lua_tonumber(L, 2);
    const bool hear = anyTeam || team == g_playerTeamForScripts;
    checkpointf("ANNOUNCER BroadcastVoiceOver(\"%s\", %d) - %s", name, team, hear ? "played for the player" : "other team");
    if (hear) RequestVoiceOver(name);
    return 0;
}
static int Lua_GetObjectHealth(lua_State* L) { (void)L; lua_pushnumber(L, 100.0); return 1; }
static int Lua_RemoveRegion(lua_State* L)
{
    const char* name = (lua_gettop(L) >= 1) ? lua_tostring(L, 1) : nullptr;
    if (name == nullptr) return 0;
    for (size_t i = 0; i < g_deathRegions.size(); )
        if (strcasecmp(g_deathRegions[i].name.c_str(), name) == 0) g_deathRegions.erase(g_deathRegions.begin() + (long)i); else ++i;
    for (size_t i = 0; i < g_deathRegionNames.size(); )
        if (strcasecmp(g_deathRegionNames[i].c_str(), name) == 0) g_deathRegionNames.erase(g_deathRegionNames.begin() + (long)i); else ++i;
    return 0;
}

static void UpdateBleedingVO(int playerTeam, float deltaSec)
{
    for (BleedingVoReg& reg : g_bleedingVoRegs)
    {
        if (!reg.started) continue;
        if (reg.listenTeam != playerTeam) continue;
        const bool isBleeding = (reg.bleedTeam >= 0 && reg.bleedTeam < 8) && (g_teamBleedRateDisplay[reg.bleedTeam] > 0.0f);
        if (isBleeding)
        {
            if (!reg.wasBleeding) reg.repeatTimer = 0.0f;
            reg.repeatTimer -= deltaSec;
            if (reg.repeatTimer <= 0.0f)
            {
                RequestVoiceOver(reg.cue);
                reg.repeatTimer = g_bleedingRepeatTime;
            }
        }
        reg.wasBleeding = isBleeding;
    }
}

static void UpdateLowReinforcementsVO(int playerTeam)
{
    for (LowReinfVoReg& reg : g_lowReinfVoRegs)
    {
        if (reg.fired) continue;
        if (reg.listenTeam != playerTeam) continue;
        if (reg.condTeam < 0 || (size_t)reg.condTeam >= g_teams.size()) continue;
        const TeamInfo& t = g_teams[(size_t)reg.condTeam];
        if (t.reinforcementCount < 0 || t.startingReinforcementCount <= 0) continue;
        const float effectiveThreshold = reg.isPercentage
            ? (reg.threshold * (float)t.startingReinforcementCount) : reg.threshold;
        if ((float)t.reinforcementCount <= effectiveThreshold)
        {
            RequestVoiceOver(reg.cue);
            reg.fired = true;
        }
    }
}

static void UpdateOutOfBoundsVO(int playerTeam, bool outsideNow)
{
    for (OobVoReg& reg : g_oobVoRegs)
    {
        if (reg.team != playerTeam) continue;
        if (outsideNow && !reg.wasOutside) RequestVoiceOver(reg.cue);
        reg.wasOutside = outsideNow;
    }
}

static volatile bool g_igmMuteGame = false;
static int AudioThreadMain(SceSize  , void*  )
{
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, AUDIO_OUT_GRAIN, AUDIO_OUT_RATE, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0)
    {
        checkpointf("MILESTONE 249: sceAudioOutOpenPort FAILED (0x%08x) - sound disabled this session", port);
        return 0;
    }
    sceAudioOutSetConfig(port, -1, -1, (SceAudioOutMode)-1);
    static int16_t mixBufs[2][AUDIO_OUT_GRAIN * 2]; static int s_mixCur = 0;
    static int s_dblOld = -1;
    if (s_dblOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_dblOld = strstr(ab, "audiodblold") ? 1 : 0; }
    int16_t* mixBuf = mixBufs[0];
    static int32_t mixAccum[AUDIO_OUT_GRAIN * 2];
    static const float MIX_HEADROOM = 0.6f;
    while (g_audioThreadRunning)
    {
        memset(mixAccum, 0, sizeof(mixAccum));
        sceKernelLockMutex(g_audioMutex, 1, nullptr);
        for (int v = 0; v < MAX_VOICES; ++v)
        {
            if (!g_voices[v].active) continue;
            const LoadedSoundClip& clip = g_soundClips[(size_t)g_voices[v].clipIndex];
            for (int i = 0; i < AUDIO_OUT_GRAIN; ++i)
            {
                const size_t idx = (size_t)g_voices[v].posF;
                if (idx >= clip.pcm.size()) { g_voices[v].active = false; break; }
                const float fr = g_voices[v].posF - (float)idx;
                const float smp = (fr > 0.0f && idx + 1 < clip.pcm.size()) ? (float)clip.pcm[idx] + ((float)clip.pcm[idx + 1] - (float)clip.pcm[idx]) * fr : (float)clip.pcm[idx];
                const int32_t s = (int32_t)(smp * g_voices[v].volume * MIX_HEADROOM);
                mixAccum[i * 2 + 0] += s;
                mixAccum[i * 2 + 1] += s;
                g_voices[v].posF += g_voices[v].rate;
            }
        }
        if (g_ambience.valid)
        {
            const size_t capacityFrames = g_ambience.ring.size() / 2;
            for (int i = 0; i < AUDIO_OUT_GRAIN && g_ambience.ringFilled > 0; ++i)
            {
                const int32_t l = (int32_t)((float)g_ambience.ring[g_ambience.ringHead * 2 + 0] * AMBIENCE_GAIN * MIX_HEADROOM);
                const int32_t r = (int32_t)((float)g_ambience.ring[g_ambience.ringHead * 2 + 1] * AMBIENCE_GAIN * MIX_HEADROOM);
                mixAccum[i * 2 + 0] += l;
                mixAccum[i * 2 + 1] += r;
                g_ambience.ringHead = (g_ambience.ringHead + 1) % capacityFrames;
                g_ambience.ringFilled--;
            }
        }
        if (g_music.valid)
        {
            const size_t capacityFrames = g_music.ring.size() / 2;
            for (int i = 0; i < AUDIO_OUT_GRAIN && g_music.ringFilled > 0; ++i)
            {
                const int32_t l = (int32_t)((float)g_music.ring[g_music.ringHead * 2 + 0] * MUSIC_GAIN * MIX_HEADROOM);
                const int32_t r = (int32_t)((float)g_music.ring[g_music.ringHead * 2 + 1] * MUSIC_GAIN * MIX_HEADROOM);
                mixAccum[i * 2 + 0] += l;
                mixAccum[i * 2 + 1] += r;
                g_music.ringHead = (g_music.ringHead + 1) % capacityFrames;
                g_music.ringFilled--;
            }
        }
        sceKernelUnlockMutex(g_audioMutex, 1);
        for (int idx = 0; idx < AUDIO_OUT_GRAIN * 2; ++idx)
        {
            int32_t sum = mixAccum[idx];
            if (sum > 32767) sum = 32767;
            if (sum < -32768) sum = -32768;
            mixBuf[idx] = (int16_t)sum;
        }
        if (g_igmMuteGame) memset(mixBuf, 0, sizeof(mixBufs[0]));
        sceAudioOutOutput(port, mixBuf);
        if (!s_dblOld) { s_mixCur ^= 1; mixBuf = mixBufs[s_mixCur]; }
    }
    sceAudioOutReleasePort(port);
    return 0;
}

static int StreamingThreadMain(SceSize  , void*  )
{
    while (g_streamingThreadRunning)
    {
        StreamAmbience();
        StreamMusic();
        StreamVoiceOver();
        sceKernelDelayThread(20000);
    }
    return 0;
}

static bool g_soundUiOnly = false;
static bool g_soundClipDedupeOldDbg = false;
static int g_clipDupRequests = 0;
static void CollectClassPainSamples(std::vector<const char*>& out);
static void LoadRealSoundClips()
{
    if (!FileExists(COMMON_BNK_PATH.c_str()))
    {
        checkpointf("MILESTONE 251: %s not found - sound disabled this session (real gameplay unaffected)",
            COMMON_BNK_PATH.c_str());
        return;
    }
    std::unordered_set<LibSWBF2::FNVHash> loadFilter;
    auto fireClipWanted = [](const std::string& weapon) {
        if (g_weaponTable.empty()) return g_fireSoundGenOnly.count(weapon) == 0;
        for (const WeaponStats& ws : g_weaponTable) if (ws.name == weapon) return true;
        return false;
    };
    for (const auto& kv : g_realFireClipByWeapon) if (fireClipWanted(kv.first)) loadFilter.insert(LibSWBF2::FNV::Hash(String(kv.second.c_str())));
    for (const auto& kv : g_realReloadClipByWeapon) loadFilter.insert(LibSWBF2::FNV::Hash(String(kv.second.c_str())));
    for (const char* n : { "com_buff_fire", "buff_poison_fire" }) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    for (const char* n : g_realThrowClips) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    for (const char* n : { "rep_weap_jetpack_turnon", "rep_weap_jetpack_turnoff", "rep_inf_jetpack" }) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    for (const char* n : { "exp_sub01", "exp_sub02", "exp_sub03", "exp_sub05", "exp_sub06" }) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    for (const char* n : { "droid_r2_damage", "droid_r2_death" }) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    for (int ei = 0; ei < kEngineDefCount; ++ei)
    {
        const EngineDef& e = kEngineDefs[ei];
        for (int li = 0; li < e.layerCount; ++li)
            loadFilter.insert(LibSWBF2::FNV::Hash(String(e.layers[li].sample)));
        for (int ci = 0; ci < VEH_CUE_COUNT; ++ci)
            if (e.cues[ci].sample) loadFilter.insert(LibSWBF2::FNV::Hash(String(e.cues[ci].sample)));
        for (int bi = 0; bi < e.boostCount; ++bi)
            loadFilter.insert(LibSWBF2::FNV::Hash(String(e.boosts[bi].sample)));
    }
    loadFilter.insert(LibSWBF2::FNV::Hash(String("wpn_chaingun_fire01")));
    loadFilter.insert(LibSWBF2::FNV::Hash(String("vehicle_chaingun_fire")));
    loadFilter.insert(LibSWBF2::FNV::Hash(String("wpn_powerDispense_pickUp")));
    loadFilter.insert(LibSWBF2::FNV::Hash(String("wpn_fusionCutter_lp")));
    for (const char* n : { "ammo_blaster_lp01", "ammo_blaster_lp04", "ammo_blaster_lp02", "ammo_blaster_lp03" }) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    for (const char* n : { "droid_fx7_recharge_01", "droid_fx7_recharge_02", "droid_fx7_recharge_03", "droid_fx7_recharge_04",
                           "droid_gonk_01", "droid_gonk_02", "droid_gonk_03", "droid_gonk_04",
                           "droid_fx7_chatter_01", "droid_fx7_chatter_02", "droid_fx7_chatter_03", "droid_fx7_chatter_04", "crt_medicalDroid04" })
        loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    for (const char* n : g_realRocketExplosionClips) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    for (const ExpSoundDef& d : kExpSoundDefs)
        if (ExpDefDecoded(d))
            for (int li = d.firstLayer; li < d.firstLayer + d.layerCount; ++li)
                if (ExpLayerDecoded(kExpLayers[li]))
                    for (int si = kExpLayers[li].first; si < kExpLayers[li].first + kExpLayers[li].count; ++si)
                        loadFilter.insert(LibSWBF2::FNV::Hash(String(kExpSamples[si].name)));
    std::vector<std::string> footstepNames;
    for (int a = 0; a < FOOTSTEP_ARCHETYPE_COUNT; ++a)
        for (int s = 0; s < SURFACE_COUNT; ++s)
            for (int running = 0; running < 2; ++running)
                for (int foot = 0; foot < 2; ++foot)
                    for (int variant = 1; variant <= 4; ++variant)
                    {
                        char name[64];
                        snprintf(name, sizeof(name), "mvt_%s_%s_%s_%s%02d",
                            g_footstepArchetypes[a].clipToken, running ? "run" : "walk",
                            g_footstepSurfaceNames[s], foot ? "R" : "L", variant);
                        footstepNames.push_back(name);
                    }
    for (const std::string& n : footstepNames) loadFilter.insert(LibSWBF2::FNV::Hash(String(n.c_str())));
    for (int t = 1; t <= 2; ++t)
    {
        for (const char* n : g_hurtVoiceByTeam[t].clips) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
        for (const char* n : g_deathVoiceByTeam[t].clips) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    }
    std::vector<const char*> classPain;
    CollectClassPainSamples(classPain);
    for (const char* n : classPain) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    for (const char* n : { "ltsaberswing01", "ltsaberswing02", "ltsaberswing03", "ltsaberswing04", "ltsaberswing05", "ltsaberswing06",
                           "ltsaberswingdbl01", "saber_double", "saber_triple", "saber_deflect01", "saber_deflect02", "saber_deflect03", "saber_throw",
                           "saberon", "saberoff", "saber_idle02" })
        loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    if (g_soundUiOnly) loadFilter.clear();
    for (const UiSfxData& sfx : g_uiSfxTable)
        for (const char* n : sfx.clips) loadFilter.insert(LibSWBF2::FNV::Hash(String(n)));
    LibSWBF2::Chunks::LVL::sound::SampleBankData::s_LoadFilter = &loadFilter;
    checkpointf("MILESTONE 251: real load filter built, %u hash(es), e.g. wpn_rep_blaster_fire=0x%08X",
        (unsigned)loadFilter.size(), (unsigned)LibSWBF2::FNV::Hash(String("wpn_rep_blaster_fire")));

    logMallinfo("before loading common_sound.bnk");
    Level* soundLvl = TimedLevelFromFile(COMMON_BNK_PATH.c_str());
    logMallinfo("after loading common_sound.bnk");

    LibSWBF2::Chunks::LVL::sound::SampleBankData::s_LoadFilter = nullptr;

    if (soundLvl == nullptr)
    {
        checkpointf("MILESTONE 251: Level::FromFile FAILED for %s - sound disabled this session", COMMON_BNK_PATH.c_str());
        return;
    }
    logMemory("after loading common_sound.bnk (real shared weapon/explosion sample bank, filtered)");

    auto decodeByName = [&](const char* name) -> int
    {
        if (!g_soundClipDedupeOldDbg)
        {
            const auto known = g_soundClipIndexByName.find(name);
            if (known != g_soundClipIndexByName.end()) { ++g_clipDupRequests; return known->second; }
        }
        const String nm(name);
        const Sound* found = soundLvl->GetSound(nm);
        if (found == nullptr)
        {
            const List<SoundBank>& banks = soundLvl->GetSoundBanks();
            for (size_t i = 0; i < banks.Size() && found == nullptr; ++i)
                found = banks[i].GetSound(nm);
        }
        if (found == nullptr) { checkpointf("MILESTONE 251: real clip \"%s\" NOT FOUND in common_sound.bnk", name); return -1; }
        if (!found->HasData())
        {
            checkpointf("MILESTONE 251: real clip \"%s\" has no data - hash=0x%08X alias=0x%08X rate=%u samples=%u",
                name, (unsigned)found->GetHashedName(), (unsigned)found->GetAlias(),
                found->GetSampleRate(), found->GetNumSamples());
            return -1;
        }

        LoadedSoundClip clip;
        clip.sampleRate = found->GetSampleRate();
        clip.pcm.resize(found->GetNumSamples());
        if (!found->FillDataBuffer(ESoundFormat::PCM16, clip.pcm.data()))
        { checkpointf("MILESTONE 251: real clip \"%s\" FillDataBuffer FAILED", name); return -1; }

        if (clip.sampleRate != (uint32_t)AUDIO_OUT_RATE)
        {
            clip.pcm = ResampleMonoPCM16Linear(clip.pcm, clip.sampleRate, (uint32_t)AUDIO_OUT_RATE);
            clip.sampleRate = AUDIO_OUT_RATE;
        }

        const int idx = (int)g_soundClips.size();
        g_soundClips.push_back(std::move(clip));
        g_soundClipIndexByName[name] = idx;
        return idx;
    };

    for (const auto& kv : g_realFireClipByWeapon) if (fireClipWanted(kv.first)) decodeByName(kv.second.c_str());
    for (const auto& kv : g_realReloadClipByWeapon) decodeByName(kv.second.c_str());
    {
        const int buffClip = decodeByName("com_buff_fire");
        const int poisonClip = decodeByName("buff_poison_fire");
        int n = 0;
        for (WeaponStats& ws : g_weaponTable)
        {
            if (ws.fireSoundClip >= 0) continue;
            if (ws.isBuffWeapon && buffClip >= 0) { ws.fireSoundClip = buffClip; ++n; }
            else if (ws.isDebuffWeapon) { ws.fireSoundClip = poisonClip >= 0 ? poisonClip : buffClip; if (ws.fireSoundClip >= 0) ++n; }
        }
        checkpointf("MILESTONE 409: officer pulse sounds - com_buff_fire=%d buff_poison_fire=%d, assigned to %d weapon(s)", buffClip, poisonClip, n);
    }
    for (const char* n : g_realThrowClips) decodeByName(n);
    {
        int got = 0, want = 0;
        for (const char* n : { "ltsaberswing01", "ltsaberswing02", "ltsaberswing03", "ltsaberswing04", "ltsaberswing05", "ltsaberswing06",
                               "ltsaberswingdbl01", "saber_double", "saber_triple", "saber_deflect01", "saber_deflect02", "saber_deflect03", "saber_throw",
                               "saberon", "saberoff", "saber_idle02" })
        { ++want; if (decodeByName(n) >= 0) ++got; }
        checkpointf("HEROES saber samples: %d of %d decoded", got, want);
    }
    decodeByName("wpn_powerDispense_pickUp");
    checkpointf("M471 fusion cutter loop wpn_fusionCutter_lp=%d", decodeByName("wpn_fusionCutter_lp"));
    for (const char* n : { "droid_fx7_recharge_01", "droid_fx7_recharge_02", "droid_fx7_recharge_03", "droid_fx7_recharge_04",
                           "droid_gonk_01", "droid_gonk_02", "droid_gonk_03", "droid_gonk_04",
                           "droid_fx7_chatter_01", "droid_fx7_chatter_02", "droid_fx7_chatter_03", "droid_fx7_chatter_04", "crt_medicalDroid04" })
        decodeByName(n);
    checkpointf("M432 vehicle death sound: exp_sub01=%d exp_sub06=%d", decodeByName("exp_sub01"), decodeByName("exp_sub06"));
    {
        int got = 0, want = 0;
        for (const auto& s : kVehicleHurtSamples) { ++want; if (decodeByName(s.name) >= 0) ++got; }
        checkpointf("SPACEHITFX vehicle hurt samples: %d of %d decoded", got, want);
    }
    g_ordHumClip[0][0] = decodeByName("ammo_blaster_lp01"); g_ordHumClip[0][1] = decodeByName("ammo_blaster_lp04");
    g_ordHumClip[1][0] = decodeByName("ammo_blaster_lp02"); g_ordHumClip[1][1] = decodeByName("ammo_blaster_lp03");
    checkpointf("M476 bolt fly-by clips: sm %d/%d lg %d/%d (%.2f s)", g_ordHumClip[0][0], g_ordHumClip[0][1], g_ordHumClip[1][0], g_ordHumClip[1][1],
        (g_ordHumClip[0][0] >= 0) ? (float)g_soundClips[(size_t)g_ordHumClip[0][0]].pcm.size() / (float)g_soundClips[(size_t)g_ordHumClip[0][0]].sampleRate : 0.0f);
    for (const char* n : { "exp_sub02", "exp_sub03", "exp_sub05" }) decodeByName(n);
    {
        std::string engLog;
        for (int ei = 0; ei < kEngineDefCount; ++ei)
        {
            const EngineDef& e = kEngineDefs[ei];
            engLog += std::string("\n  FLYSOUND \"") + e.cls + "\" layers";
            for (int li = 0; li < e.layerCount; ++li)
                engLog += std::string(" ") + e.layers[li].sample + "=" + std::to_string(decodeByName(e.layers[li].sample));
            engLog += " cues";
            const char* kn[VEH_CUE_COUNT] = { "takeoff", "land", "turnon", "turningoff", "turnoff", "trick", "flip", "collision" };
            for (int ci = 0; ci < VEH_CUE_COUNT; ++ci)
            {
                const EngineCue& cu = e.cues[ci];
                engLog += std::string(" ") + kn[ci] + "=" +
                          (cu.sample ? (cu.sample + std::string(":") + std::to_string(decodeByName(cu.sample)) +
                                        "/g" + std::to_string(cu.gain) + "/d" + std::to_string(cu.minDist) +
                                        "-" + std::to_string(cu.maxDist))
                                     : std::string("none"));
            }
            engLog += " boost";
            for (int bi = 0; bi < e.boostCount; ++bi)
                engLog += std::string(" ") + e.boosts[bi].sample + "@" + std::to_string(e.boosts[bi].threshold) + (e.boosts[bi].positive ? "+" : "-") + "=" + std::to_string(decodeByName(e.boosts[bi].sample));
        }
        checkpointf("M440 engine samples (%d class(es)):%s", kEngineDefCount, engLog.c_str());
        checkpointf("M444 chaingun loop wpn_chaingun_fire01=%d vehicle_chaingun_fire=%d", decodeByName("wpn_chaingun_fire01"), decodeByName("vehicle_chaingun_fire"));
    }
    checkpointf("M430 jet sounds: turnon=%d turnoff=%d engine=%d", decodeByName("rep_weap_jetpack_turnon"),
                decodeByName("rep_weap_jetpack_turnoff"), decodeByName("rep_inf_jetpack"));
    for (int i = 0; i < 6; ++i) g_rocketExplosionClipIndex[i] = decodeByName(g_realRocketExplosionClips[i]);
    {
        int n = 0, got = 0;
        for (size_t si = 0; si < sizeof(kExpSamples) / sizeof(kExpSamples[0]); ++si) g_expSampleClip[si] = -1;
        for (const ExpSoundDef& d : kExpSoundDefs)
            if (ExpDefDecoded(d))
                for (int li = d.firstLayer; li < d.firstLayer + d.layerCount; ++li)
                    if (ExpLayerDecoded(kExpLayers[li]))
                        for (int si = kExpLayers[li].first; si < kExpLayers[li].first + kExpLayers[li].count; ++si)
                        { g_expSampleClip[si] = decodeByName(kExpSamples[si].name); ++n; if (g_expSampleClip[si] >= 0) ++got; }
        checkpointf("M463 explosion sounds: %d of %d samples decoded", got, n);
    }
    for (const std::string& n : footstepNames) decodeByName(n.c_str());
    for (int t = 1; t <= 2; ++t)
    {
        for (const char* n : g_hurtVoiceByTeam[t].clips) decodeByName(n);
        for (const char* n : g_deathVoiceByTeam[t].clips) decodeByName(n);
    }
    for (const char* n : classPain) decodeByName(n);
    for (const UiSfxData& sfx : g_uiSfxTable)
        for (const char* n : sfx.clips) decodeByName(n);

    logMemory("after decoding real weapon-fire/explosion clips");
    logMallinfo("after decoding real weapon-fire/explosion clips");
    checkpointf("MILESTONE 251: %u real sound clip(s) decoded and resident", (unsigned)g_soundClips.size());
    checkpointf("MUSICMEM: %u clip request(s) answered from the resident set (retail: one Sample per hash - T1d SampleBankBase::FindSampleByHashID)", (unsigned)g_clipDupRequests);

    ReleaseLevel(soundLvl);
    logMemory("after freeing common_sound.bnk's Level object");

    g_audioMutex = sceKernelCreateMutex("audio_mixer_mutex", 0, 0, nullptr);
    g_audioThreadRunning = true;
    g_audioThreadId = sceKernelCreateThread("audio_thread", AudioThreadMain, 0x10000100, 0x10000, 0, 0, nullptr);
    if (g_audioThreadId >= 0) sceKernelStartThread(g_audioThreadId, 0, nullptr);
    else checkpointf("MILESTONE 249: sceKernelCreateThread FAILED (0x%08x) - sound disabled this session", g_audioThreadId);

    g_streamingMutex = sceKernelCreateMutex("audio_streaming_mutex", 0, 0, nullptr);
}

static void ResolveFireSoundClipsForAllWeapons()
{
    int resolved = 0;
    for (WeaponStats& ws : g_weaponTable)
    {
        auto nameIt = g_realFireClipByWeapon.find(ws.name);
        if (nameIt == g_realFireClipByWeapon.end()) continue;
        auto clipIt = g_soundClipIndexByName.find(nameIt->second);
        if (clipIt != g_soundClipIndexByName.end()) { ws.fireSoundClip = clipIt->second; resolved++; }
        else checkpointf("MILESTONE 249: \"%s\" FireSound sample \"%s\" is not in any loaded bank (silent)", ws.name.c_str(), nameIt->second);
    }
    checkpointf("MILESTONE 249: real FireSound resolved for %d/%u weapon(s)", resolved, (unsigned)g_weaponTable.size());
}

static void LogMissingUnitFireSoundClips(const std::vector<PlacedInstance>& placedRef)
{
    std::set<std::string> seenNoClip;
    int checked = 0;
    for (const PlacedInstance& pi : placedRef)
    {
        if (pi.team < 1 || pi.weaponIndex < 0 || (size_t)pi.weaponIndex >= g_weaponTable.size()) continue;
        ++checked;
        const WeaponStats& ws = g_weaponTable[(size_t)pi.weaponIndex];
        if (ws.fireSoundClip >= 0) continue;
        char key[192]; snprintf(key, sizeof(key), "%d|%s", pi.team, ws.name.c_str());
        if (!seenNoClip.insert(key).second) continue;
        checkpointf("M254 fire sound: team %d weapon \"%s\" has NO clip (silent)", pi.team, ws.name.c_str());
    }
    checkpointf("M254 fire sound: %d spawned unit weapon(s) checked, %d (team, weapon) with no clip",
                checked, (int)seenNoClip.size());
}

static void ResolveReloadSoundClipsForAllWeapons()
{
    int resolved = 0;
    for (WeaponStats& ws : g_weaponTable)
    {
        std::string clip;
        auto nameIt = g_realReloadClipByWeapon.find(ws.name);
        if (nameIt != g_realReloadClipByWeapon.end()) clip = nameIt->second;
        else
            for (const auto& g : kReloadSoundGen) if (ws.name == g[0]) { clip = g[1]; break; }
        if (clip.empty()) continue;
        auto clipIt = g_soundClipIndexByName.find(clip);
        if (clipIt != g_soundClipIndexByName.end()) { ws.reloadSoundClip = clipIt->second; resolved++; }
    }
    checkpointf("MILESTONE 277: real ReloadSound resolved for %d/%u weapon(s)", resolved, (unsigned)g_weaponTable.size());
}

static void ResolvePickupSoundClipsForAllWeapons()
{
    int resolved = 0;
    auto clipIt = g_soundClipIndexByName.find("wpn_powerDispense_pickUp");
    const int clip = (clipIt != g_soundClipIndexByName.end()) ? clipIt->second : -1;
    for (WeaponStats& ws : g_weaponTable)
    {
        if (!ws.isPickupType || clip < 0) continue;
        ws.pickupSoundClip = clip;
        resolved++;
    }
    checkpointf("MILESTONE 280: real Powerupsound resolved for %d pickup-type weapon(s) - clip %d, %u samples (M410 check)", resolved,
        clip, clip >= 0 ? (unsigned)g_soundClips[(size_t)clip].pcm.size() : 0u);
    {
        int found = 0;
        for (const char* n : { "droid_fx7_recharge_01", "droid_fx7_recharge_02", "droid_fx7_recharge_03", "droid_fx7_recharge_04",
                               "droid_gonk_01", "droid_gonk_02", "droid_gonk_03", "droid_gonk_04",
                           "droid_fx7_chatter_01", "droid_fx7_chatter_02", "droid_fx7_chatter_03", "droid_fx7_chatter_04", "crt_medicalDroid04" })
            if (g_soundClipIndexByName.count(n)) found++;
        checkpointf("M469/M470 droid Powerupsound + chatter samples resolved: %d of 13", found);
    }
}

