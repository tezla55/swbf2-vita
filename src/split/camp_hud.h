#pragma once

static bool IsAIUnitHandle(void* handle, size_t& outIndex);
static std::string LocString(const std::string& key, const std::string& fallback);
static std::map<std::string, std::string> LsStrings(const std::vector<std::string>& keys, const std::string& tipsPrefix, bool& fromCache);

struct CampMarker
{
    int kind = 0;
    size_t entityIndex = 0;
    int regionIndex = -1;
    std::string className;
    std::string texture;
    float scale = 1.0f;
    unsigned int teamMask = 0xffffffffu;
    float r = 1.0f, g = 1.0f, b = 0.0f;
    bool showHud = true, flash = true, pulse = true;
    float pulseStartScale = 0.0f;
};
static std::vector<CampMarker> g_campMarkers;
static const size_t CAMP_MAX_MARKERS = 32;

static void CampColourByName(const char* name, float& r, float& g, float& b)
{
    r = 1.0f; g = 1.0f; b = 0.0f;
    if (name == nullptr) return;
    std::string s = name; for (char& c : s) c = (char)toupper((unsigned char)c);
    if (s == "RED")          { r = 1.0f; g = 0.0f; b = 0.0f; }
    else if (s == "GREEN")   { r = 0.0f; g = 1.0f; b = 0.0f; }
    else if (s == "BLUE")    { r = 0.0f; g = 0.0f; b = 1.0f; }
    else if (s == "WHITE")   { r = 1.0f; g = 1.0f; b = 1.0f; }
    else if (s == "ORANGE")  { r = 1.0f; g = 0.5f; b = 0.0f; }
    else if (s == "CYAN")    { r = 0.0f; g = 1.0f; b = 1.0f; }
    else if (s == "PURPLE")  { r = 0.5f; g = 0.0f; b = 1.0f; }
}

static unsigned int CampTeamMaskArg(lua_State* L, int idx)
{
    if (lua_type(L, idx) <= LUA_TNIL) return 0xffffffffu;
    const int t = (int)lua_tonumber(L, idx);
    return t > 0 ? (1u << t) : 0xffffffffu;
}

static int CampMarkerEntityIndex(lua_State* L, int idx)
{
    if (lua_isstring(L, idx))
    {
        std::string lower = lua_tostring(L, idx);
        for (char& c : lower) c = (char)tolower((unsigned char)c);
        auto it = g_scriptEntitiesByName.find(lower);
        if (it != g_scriptEntitiesByName.end()) return (int)it->second;
        checkpointf("CAMP2 marker: object \"%s\" is not a script entity in this level", lua_tostring(L, idx));
        return -1;
    }
    if (lua_type(L, idx) != LUA_TLIGHTUSERDATA) return -1;
    void* h = lua_touserdata(L, idx);
    if (h == nullptr) return -1;
    if (h == g_playerSoldierForScripts) return -2;
    size_t ai = 0;
    if (IsAIUnitHandle(h, ai)) return -3 - (int)ai;
    const size_t n = (size_t)(uintptr_t)h;
    if (n >= 1 && n <= g_scriptEntities.size()) return (int)(n - 1);
    return -1;
}

static void CampAddMarkerCommon(CampMarker m, const char* what)
{
    if (m.scale <= 0.0f) return;
    for (CampMarker& e : g_campMarkers)
    {
        if (e.kind != m.kind || e.texture != m.texture || e.scale != m.scale) continue;
        const bool sameTarget = (m.kind == 0) ? (e.entityIndex == m.entityIndex)
                              : (m.kind == 1) ? (e.regionIndex == m.regionIndex)
                                              : (e.className == m.className);
        if (!sameTarget) continue;
        e.teamMask |= m.teamMask;
        checkpointf("CAMP2 marker %s: re-add keeps one entry (\"%s\", scale %.2f, team mask 0x%x)",
                    what, m.texture.c_str(), m.scale, e.teamMask);
        return;
    }
    if (g_campMarkers.size() >= CAMP_MAX_MARKERS) g_campMarkers.erase(g_campMarkers.begin());
    g_campMarkers.push_back(m);
    checkpointf("CAMP2 marker %s added (\"%s\", scale %.2f, team mask 0x%x, showHud %d, flash %d, pulse %d)",
                what, m.texture.c_str(), m.scale, m.teamMask, (int)m.showHud, (int)m.flash, (int)m.pulse);
}

static void CampRemoveMarkerCommon(int kind, int entityIndex, int regionIndex, const std::string& cls,
                                   unsigned int teamMask, const char* what)
{
    for (size_t i = 0; i < g_campMarkers.size(); )
    {
        CampMarker& m = g_campMarkers[i];
        const bool match = (m.kind == kind) &&
            ((kind == 0) ? (m.entityIndex == (size_t)entityIndex)
             : (kind == 1) ? (m.regionIndex == regionIndex) : (m.className == cls));
        if (!match) { ++i; continue; }
        m.teamMask &= ~teamMask;
        checkpointf("CAMP2 marker removed for team mask 0x%x: %s (left 0x%x)", teamMask, what, m.teamMask);
        if (m.teamMask == 0) g_campMarkers.erase(g_campMarkers.begin() + (long)i);
        else ++i;
    }
}

static int Lua_CampMapAddEntityMarker(lua_State* L)
{
    const int ei = CampMarkerEntityIndex(L, 1);
    if (ei == -1 || lua_type(L, 2) <= LUA_TNIL) return 0;
    CampMarker m; m.kind = 0; m.entityIndex = (size_t)(ei < 0 ? 0 : ei);
    m.texture = lua_tostring(L, 2) ? lua_tostring(L, 2) : "";
    m.scale = (float)lua_tonumber(L, 3);
    m.teamMask = CampTeamMaskArg(L, 4);
    CampColourByName(lua_isstring(L, 5) ? lua_tostring(L, 5) : nullptr, m.r, m.g, m.b);
    m.showHud = lua_gettop(L) > 5 ? lua_toboolean(L, 6) != 0 : true;
    m.flash = lua_gettop(L) > 6 ? lua_toboolean(L, 7) != 0 : true;
    m.pulse = lua_gettop(L) > 7 ? lua_toboolean(L, 8) != 0 : true;
    m.pulseStartScale = m.scale * 0.3f;
    if (ei < 0) { checkpointf("CAMP2 MapAddEntityMarker: character handle (%s) - not a marker target on the map",
                             ei == -2 ? "the player" : "an AI unit"); return 0; }
    CampAddMarkerCommon(m, "entity");
    return 0;
}

static int Lua_CampMapRemoveEntityMarker(lua_State* L)
{
    const int ei = CampMarkerEntityIndex(L, 1);
    if (ei == -1) return 0;
    CampRemoveMarkerCommon(0, ei, -1, std::string(), CampTeamMaskArg(L, 2), "entity");
    return 0;
}

static int Lua_CampMapAddRegionMarker(lua_State* L)
{
    const int ri = CampRegionIndex(L, 1);
    if (ri < 0 || lua_type(L, 2) <= LUA_TNIL) return 0;
    CampMarker m; m.kind = 1; m.regionIndex = ri;
    m.texture = lua_tostring(L, 2) ? lua_tostring(L, 2) : "";
    m.scale = (float)lua_tonumber(L, 3);
    m.teamMask = CampTeamMaskArg(L, 4);
    CampColourByName(lua_isstring(L, 5) ? lua_tostring(L, 5) : nullptr, m.r, m.g, m.b);
    m.showHud = lua_gettop(L) > 5 ? lua_toboolean(L, 6) != 0 : true;
    m.flash = lua_gettop(L) > 6 ? lua_toboolean(L, 7) != 0 : true;
    m.pulse = lua_gettop(L) > 7 ? lua_toboolean(L, 8) != 0 : true;
    m.pulseStartScale = m.scale * 0.3f;
    CampAddMarkerCommon(m, "region");
    return 0;
}

static int Lua_CampMapRemoveRegionMarker(lua_State* L)
{
    const int ri = CampRegionIndex(L, 1);
    if (ri < 0) return 0;
    CampRemoveMarkerCommon(1, -1, ri, std::string(), CampTeamMaskArg(L, 2), "region");
    return 0;
}

static int Lua_CampMapAddClassMarker(lua_State* L)
{
    if (!lua_isstring(L, 1) || lua_type(L, 2) <= LUA_TNIL) return 0;
    CampMarker m; m.kind = 2;
    m.className = lua_tostring(L, 1);
    for (char& c : m.className) c = (char)tolower((unsigned char)c);
    m.texture = lua_tostring(L, 2) ? lua_tostring(L, 2) : "";
    m.scale = (float)lua_tonumber(L, 3);
    m.teamMask = CampTeamMaskArg(L, 4);
    CampColourByName(lua_isstring(L, 5) ? lua_tostring(L, 5) : nullptr, m.r, m.g, m.b);
    m.showHud = lua_gettop(L) > 5 ? lua_toboolean(L, 6) != 0 : true;
    m.flash = lua_gettop(L) > 6 ? lua_toboolean(L, 7) != 0 : true;
    m.pulse = lua_gettop(L) > 7 ? lua_toboolean(L, 8) != 0 : true;
    m.pulseStartScale = m.scale * 0.3f;
    CampAddMarkerCommon(m, "class");
    return 0;
}

static int Lua_CampMapRemoveClassMarker(lua_State* L)
{
    if (!lua_isstring(L, 1)) return 0;
    std::string cls = lua_tostring(L, 1);
    for (char& c : cls) c = (char)tolower((unsigned char)c);
    CampRemoveMarkerCommon(2, -1, -1, cls, CampTeamMaskArg(L, 2), "class");
    return 0;
}

static void CampMarkerPositions(const CampMarker& m, std::vector<Vector3>& out)
{
    out.clear();
    if (m.kind == 0)
    {
        if (m.entityIndex < g_scriptEntities.size()) out.push_back(g_scriptEntities[m.entityIndex].position);
    }
    else if (m.kind == 1)
    {
        if (m.regionIndex >= 0 && (size_t)m.regionIndex < g_scriptRegions.size())
            out.push_back(g_scriptRegions[(size_t)m.regionIndex].pos);
    }
    else
    {
        for (const ScriptEntityInfo& e : g_scriptEntities)
        {
            std::string c = e.className; for (char& ch : c) ch = (char)tolower((unsigned char)ch);
            if (c == m.className) out.push_back(e.position);
        }
        auto near = [&](const Vector3& p) {
            for (const Vector3& q : out) { const float dx = q.m_X - p.m_X, dy = q.m_Y - p.m_Y, dz = q.m_Z - p.m_Z; if (dx * dx + dy * dy + dz * dz < 0.01f) return true; }
            return false;
        };
        static const bool s_campMarkOld = AutotestHas("campmarkold");
        if (g_placedForScripts != nullptr && !s_campMarkOld)
        {
            for (const VehicleState& v : g_vehicles)
            {
                if (!v.alive || v.placedIndex >= g_placedForScripts->size()) continue;
                std::string c = v.cls; for (char& ch : c) ch = (char)tolower((unsigned char)ch);
                if (c != m.className) continue;
                const Vector3& p = (*g_placedForScripts)[v.placedIndex].position;
                if (!near(p)) out.push_back(p);
            }
            for (const AIUnitState& au : g_aiUnits)
            {
                if (au.life != AI_LIFE_ALIVE || au.placedIndex >= g_placedForScripts->size()) continue;
                std::string c = (*g_placedForScripts)[au.placedIndex].unitClass; for (char& ch : c) ch = (char)tolower((unsigned char)ch);
                if (c != m.className) continue;
                const Vector3& p = (*g_placedForScripts)[au.placedIndex].position;
                if (!near(p)) out.push_back(p);
            }
        }
    }
}

static std::map<std::string, std::string> g_campLocCache;
static std::string g_campLocArena;
static std::unordered_map<uint32_t, uint32_t> g_campLocDb;
static size_t g_campLocResidentBytes = 0;
static bool g_campLocDbReady = false;
static bool g_campLocOld = false;
static int g_campLocReads = 0;
static int g_campLocMisses = 0;
static int g_campLocDbEntries = 0;
static void CampWideText(const uint16_t* ch, uint32_t n, std::string& out)
{
    out.clear();
    for (uint32_t i = 0; i < n && ch[i]; ++i)
    {
        const uint16_t cc = ch[i];
        if (cc == 0xA0) out += ' ';
        else if (cc >= 128) { if (out.empty() || out.back() != '?') out += '?'; }
        else out += (char)cc;
    }
}
static void CampLevelLocRead(const std::string& key, std::string& out)
{
    out.clear();
    Level* lvl = nullptr;
    try { lvl = Level::FromFile(String(CookedLevelPath(g_map.worldLvl.c_str()).c_str())); } catch (...) { lvl = nullptr; }
    ++g_campLocReads;
    checkpointf("CAMPLOC read #%d: level localization for \"%s\" (t=%.2f) - a FILE read", g_campLocReads, key.c_str(), g_aiClock);
    if (lvl == nullptr) return;
    if (const LibSWBF2::Wrappers::Localization* loc = lvl->GetLocalization(String("english")))
    {
        uint16_t* ch = nullptr; uint32_t n = 0;
        if (loc->GetLocalizedWideString(String(key.c_str()), ch, n) && ch != nullptr)
            CampWideText(ch, n, out);
    }
    Level::Destroy(lvl);
}
static void CampLocPreloadDatabase()
{
    if (g_campLocDbReady) return;
    g_campLocOld = false;
    { FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r");
      if (af) { char b[512] = {0}; fread(b, 1, sizeof(b) - 1, af); fclose(af);
                if (strstr(b, "camplocold")) g_campLocOld = true; } }
    if (g_campLocOld) { checkpoint("CAMPLOC camplocold: the per-key read is the rule this run"); g_campLocDbReady = false; return; }
    const uint64_t t0 = PerfRealUs();
    g_campLocArena.clear(); g_campLocArena.reserve(192 * 1024);
    g_campLocDb.clear();
    auto mergeBlock = [](Level* lv, size_t& chars) {
        if (lv == nullptr) return;
        if (const LibSWBF2::Wrappers::Localization* loc = lv->GetLocalization(String("english")))
        {
            const size_t n = loc->GetEntryCount();
            for (size_t i = 0; i < n; ++i)
            {
                uint32_t h = 0; const uint16_t* ch = nullptr; uint32_t cn = 0;
                if (!loc->GetEntry(i, h, ch, cn) || ch == nullptr) continue;
                if (g_campLocDb.count(h)) continue;
                std::string text; CampWideText(ch, cn, text);
                g_campLocDb[h] = (uint32_t)g_campLocArena.size();
                g_campLocArena += text; g_campLocArena += '\0';
                chars += ch[0] ? cn : 0;
            }
        }
    };
    size_t chars = 0;
    uint64_t coreUs = 0, worldUs = 0;
    uint64_t t1 = PerfRealUs();
    Level* core = nullptr;
    try { core = Level::FromFile(String(CORE_LVL_PATH.c_str())); } catch (...) { core = nullptr; }
    mergeBlock(core, chars);
    if (core != nullptr) Level::Destroy(core);
    coreUs = PerfRealUs() - t1; t1 = PerfRealUs();
    Level* world = nullptr;
    try { world = Level::FromFile(String(CookedLevelPath(g_map.worldLvl.c_str()).c_str())); } catch (...) { world = nullptr; }
    mergeBlock(world, chars);
    if (world != nullptr) Level::Destroy(world);
    worldUs = PerfRealUs() - t1;
    g_campLocDbEntries = (int)g_campLocDb.size();
    g_campLocResidentBytes = g_campLocArena.size() + g_campLocDb.size() * (sizeof(uint32_t) * 2 + 8) + g_campLocArena.capacity() - g_campLocArena.size();
    g_campLocDbReady = !g_campLocDb.empty();
    checkpointf("CAMPLOC preload: core.lvl + %s english Locl -> %d key(s) resident (%u wide chars, %u B held, %.1f ms: core %.1f, world %.1f) - every mission message is a hash lookup now",
                g_map.worldLvl.c_str(), g_campLocDbEntries, (unsigned)chars, (unsigned)g_campLocResidentBytes,
                (double)(PerfRealUs() - t0) / 1000.0, (double)coreUs / 1000.0, (double)worldUs / 1000.0);
}
static std::string NormalizeKeyNames(std::string t)
{
    static int s_old = -1;
    if (s_old < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_old = strstr(ab, "keyglyphold") ? 1 : 0; }
    if (s_old) return t;
    static const char* const kMap[][2] = {
        { "[MOUSE BUTTON 1]", "{btnr1}" }, { "[Mouse Button 1]", "{btnr1}" }, { "[MOUSE BUTTON 2]", "{btnl1}" }, { "[Mouse Button 2]", "{btnl1}" },
        { "[CAPS LOCK]", "{btnb}" }, { "[MOUSE WHEEL UP]", "{btnb}" }, { "[MOUSE WHEEL DOWN]", "{btnb}" },
    };
    for (const auto& m : kMap)
        for (size_t at = t.find(m[0]); at != std::string::npos; at = t.find(m[0], at)) { t.replace(at, strlen(m[0]), m[1]); at += strlen(m[1]); }
    return t;
}
static std::string CampLocTextRaw(const std::string& key);
static std::string CampLocText(const std::string& key) { return NormalizeKeyNames(CampLocTextRaw(key)); }
static std::string CampLocTextRaw(const std::string& key)
{
    if (g_campLocDbReady)
    {
        const uint32_t h = LibSWBF2::FNV::Hash(String(key.c_str()));
        auto it = g_campLocDb.find(h);
        if (it != g_campLocDb.end()) return std::string(g_campLocArena.c_str() + it->second);
        ++g_campLocMisses;
        if (g_campLocMisses <= 8) checkpointf("CAMPLOC miss: \"%s\" (hash 0x%08x) is in no resident block - no file read, the key is shown", key.c_str(), (unsigned)h);
        return std::string();
    }
    auto it = g_campLocCache.find(key);
    if (it != g_campLocCache.end()) return it->second;
    std::string text;
    bool cached = false;
    ++g_campLocReads;
    checkpointf("CAMPLOC read #%d: core.lvl strings for \"%s\" (t=%.2f) - a FILE read", g_campLocReads, key.c_str(), g_aiClock);
    const std::map<std::string, std::string> core = LsStrings({ key }, "", cached);
    auto ci = core.find(key);
    if (ci != core.end()) text = ci->second;
    if (text.empty()) CampLevelLocRead(key, text);
    g_campLocCache[key] = text;
    return text;
}

static bool g_msgFreezeOld = false;
static bool g_campCenterOld = false;
static bool g_ticketDashOld = false;
static std::string g_campCenterText;
static float g_campCenterT = 0.0f;
static const float CAMP_MESSAGE_SEC = 4.0f;
static int Lua_CampShowMessageText(lua_State* L)
{
    if (!lua_isstring(L, 1)) return 0;
    const char* key = lua_tostring(L, 1);
    if (g_gameRules != 2 && !g_msgFreezeOld) { checkpointf("MSGFREEZE ShowMessageText(\"%s\") not shown (Instant Action)", key); return 0; }
    const unsigned int mask = CampTeamMaskArg(L, 2);
    if ((mask & (1u << g_playerTeam)) == 0) return 0;
    const std::string text = CampLocText(key);
    g_campCenterText = text.empty() ? key : text;
    g_campCenterT = CAMP_MESSAGE_SEC;
    checkpointf("CAMP2 ShowMessageText(\"%s\") -> \"%s\" (team mask 0x%x, %.1f s, yellow)",
                key, g_campCenterText.c_str(), mask, CAMP_MESSAGE_SEC);
    return 0;
}

static void CampTextLines(const std::string& text, std::vector<std::string>& out)
{
    out.clear();
    std::string line;
    size_t lastSpace = std::string::npos;
    for (size_t i = 0; i < text.size(); ++i)
    {
        const char ch = text[i];
        if (ch == '\n') { out.push_back(line); line.clear(); lastSpace = std::string::npos; continue; }
        line += ch;
        if (ch == ' ') lastSpace = line.size() - 1;
        if (line.size() >= 46 && lastSpace != std::string::npos)
        {
            out.push_back(line.substr(0, lastSpace));
            line = line.substr(lastSpace + 1);
            lastSpace = std::string::npos;
        }
    }
    if (!line.empty()) out.push_back(line);
}
static int g_campPopupKind = 0;
static std::string g_campPopupKey, g_campPopupText;
static unsigned g_campPopupShown = 0;
static void CampShowPopup(int kind, const char* key)
{
    ++g_campPopupShown;
    g_campPopupKind = kind;
    g_campPopupKey = key ? key : "";
    g_campPopupText = CampLocText(g_campPopupKey);
    if (g_campPopupText.empty()) g_campPopupText = g_campPopupKey;
    checkpointf("CAMP2 popup type %d (\"%s\") -> \"%s\" - modal, game paused until Accept",
                kind, g_campPopupKey.c_str(), g_campPopupText.c_str());
    static const char* const kTitle[4] = { "", "Hint", "Objective", "Selection" };
    UiScreenState scr;
    scr.id = UI_SCREEN_OBJECTIVE;
    scr.title = kTitle[(kind >= 0 && kind <= 3) ? kind : 2];
    scr.prompt = "";
    if (!g_campPopupOld)
    {
        scr.title = (kind == 1) ? LocString("game.popup.hintTitle", "-Hint-") : LocString("game.popup.objectiveTitle", "-New Objective-");
        scr.prompt = g_campPopupText;
        UiRow acc; acc.label = LocString("common.accept", "Accept"); acc.action = UI_ACT_BACK;
        scr.rows.push_back(acc);
        scr.pausesGame = true;
        UiPush(scr);
        return;
    }
    scr.pausesGame = true;
    std::vector<std::string> lines;
    CampTextLines(g_campPopupText, lines);
    for (const std::string& ln : lines) { UiRow r; r.label = ln; r.selectable = false; scr.rows.push_back(r); }
    UiRow acc; acc.label = LocString("common.accept", "Accept"); acc.action = UI_ACT_BACK;
    scr.rows.push_back(acc);
    UiPush(scr);
}
static int Lua_CampShowObjectiveTextPopup(lua_State* L)
{
    if (!lua_isstring(L, 1)) return 0;
    CampShowPopup(2, lua_tostring(L, 1));
    return 0;
}
static int Lua_CampShowSelectionTextPopup(lua_State* L)
{
    if (!lua_isstring(L, 1)) return 0;
    CampShowPopup(3, lua_tostring(L, 1));
    return 0;
}
static int Lua_CampShowPopup(lua_State* L)
{
    if (!lua_isstring(L, 2)) return 0;
    CampShowPopup((int)lua_tonumber(L, 1), lua_tostring(L, 2));
    return 0;
}

static void CampHudUpdate(float dt)
{
    if (g_campCenterT > 0.0f) { g_campCenterT -= dt; if (g_campCenterT < 0.0f) g_campCenterT = 0.0f; }
}
static void DrawCampCenterMessage()
{
    if (g_campCenterT <= 0.0f || g_campCenterText.empty()) return;
    const float t = CAMP_MESSAGE_SEC - g_campCenterT;
    const float a = (t < 0.5f) ? t / 0.5f : (g_campCenterT < 0.5f ? g_campCenterT / 0.5f : 1.0f);
    const float sc = 0.85f;
    const float w = RealTextWidth(g_uiFont, g_campCenterText.c_str(), sc);
    const float x = (SCREEN_W - w) * 0.5f, y = 0.34f * SCREEN_H;
    DrawHudText(g_campCenterText.c_str(), x + 1.0f, y + 1.0f, sc, 0.0f, 0.0f, 0.0f, 0.8f * a);
    DrawHudText(g_campCenterText.c_str(), x, y, sc, 1.0f, 1.0f, 0.0f, a);
}

static void CampInstallMessagesAndMarkers(lua_State* L)
{
    lua_register(L, "ShowMessageText", Lua_CampShowMessageText);
    lua_register(L, "ShowObjectiveTextPopup", Lua_CampShowObjectiveTextPopup);
    lua_register(L, "ShowSelectionTextPopup", Lua_CampShowSelectionTextPopup);
    lua_register(L, "ShowPopup", Lua_CampShowPopup);
    lua_register(L, "MapAddEntityMarker", Lua_CampMapAddEntityMarker);
    lua_register(L, "MapRemoveEntityMarker", Lua_CampMapRemoveEntityMarker);
    lua_register(L, "MapAddRegionMarker", Lua_CampMapAddRegionMarker);
    lua_register(L, "MapRemoveRegionMarker", Lua_CampMapRemoveRegionMarker);
    lua_register(L, "MapAddClassMarker", Lua_CampMapAddClassMarker);
    lua_register(L, "MapRemoveClassMarker", Lua_CampMapRemoveClassMarker);
    checkpointf("CAMP2: message + marker API installed (ShowMessageText, ShowObjectiveTextPopup, "
                "ShowSelectionTextPopup, ShowPopup, MapAdd/Remove{Entity,Region,Class}Marker)");
}
static void ResetCampMessages()
{
    g_campMarkers.clear();
    g_campCenterText.clear(); g_campCenterT = 0.0f;
    g_campPopupKind = 0; g_campPopupKey.clear(); g_campPopupText.clear();
}
