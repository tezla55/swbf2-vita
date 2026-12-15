
static const char* const kShellBuiltMissions[] = {
    "geo1c_con",
    "myg1c_con",
    "tat2c_con",
    "tat2g_con",
    "tat2g_eli",
    "myg1g_con",
    "cor1c_con",
    "cor1g_con",
    "dea1c_con", "dea1g_con",
    "hot1g_con",
    "mus1c_con", "mus1g_con",
    "nab2c_con", "nab2g_con",
    "tan1c_con", "tan1g_con",
    "dag1c_con", "dag1g_con",
    "end1g_con",
    "fel1c_con", "fel1g_con",
    "kam1c_con", "kam1g_con",
    "yav1c_con", "yav1g_con",
    "kas2c_con", "kas2g_con",
    "pol1c_con", "pol1g_con",
    "uta1c_con", "uta1g_con",
    "tat3c_con", "tat3g_con",
    "geo1c_hunt", "kas2c_hunt", "nab2c_hunt", "tat2g_hunt", "hot1g_hunt", "end1g_hunt",
    "geo1c_ctf", "tat2c_ctf", "tat2g_ctf", "mus1c_ctf", "mus1g_ctf", "dag1c_ctf", "dag1g_ctf",
    "kas2c_ctf", "tan1c_1flag", "tan1g_1flag", "tat3c_1flag", "fel1g_1flag",
    "cor1c_ctf", "cor1g_ctf", "uta1c_1flag", "uta1g_1flag", "dea1c_1flag", "dea1g_1flag", "end1g_1flag",
    "fel1c_1flag", "hot1g_1flag", "kam1c_1flag", "kam1g_1flag", "tat3g_1flag", "yav1c_1flag", "yav1g_1flag",
    "spa1g_ass", "spa3c_ass", "spa6c_ass", "spa7c_ass", "spa8g_ass", "spa9g_ass",
    "spa1g_1flag", "spa3c_1flag", "spa6c_1flag", "spa7c_1flag", "spa8g_1flag", "spa9g_1flag",
};
static bool g_heroAssaultAlways = false;
static bool ShellMissionIsHeroMode(const std::string& m)
{
    return m.size() > 4 && m.compare(m.size() - 4, 4, "_eli") == 0;
}
static bool ShellMissionBuiltWith(const std::string& m, bool heroesOn)
{
    bool built = false;
    for (const char* b : kShellBuiltMissions) if (m == b) { built = true; break; }
    if (!built) return false;
    if (ShellMissionIsHeroMode(m) && !heroesOn && !g_heroAssaultAlways) return false;
    return true;
}
static bool ShellMissionBuilt(const std::string& m) { return ShellMissionBuiltWith(m, g_heroesEnabled); }

struct ShellMapRow { std::string luafile, name; std::set<std::string> flags; };
struct ShellModeRow { std::string key, showstr, descstr, subst, icon; bool wildcard = false; };
struct ShellEraRow { std::string key, showstr, subst, icon1; bool wildcard = false; };
static std::vector<ShellMapRow> g_shellMaps;
static std::vector<ShellModeRow> g_shellModeDefs;
static std::vector<ShellEraRow> g_shellEraDefs;

struct ShellCampaignRow { std::string luafile, showstr, descr; int side = 0; };
static std::vector<ShellCampaignRow> g_shellCampaign;
static const char* const SHELL_CAMPAIGN_SAVE = "ux0:data/swbf2/campaign.txt";
static int g_shellCampaignLast = -1;
static void ShellCampaignLoad()
{
    FILE* f = fopen(ProfileFile("campaign.txt", SHELL_CAMPAIGN_SAVE).c_str(), "rb");
    if (f == nullptr) return;
    int idx = -1; char name[64] = { 0 };
    if (fscanf(f, "lastmission %d %63s", &idx, name) == 2) g_shellCampaignLast = idx;
    fclose(f);
}
static void ShellCampaignSave(int idx)
{
    g_shellCampaignLast = idx;
    FILE* f = fopen(ProfileFile("campaign.txt", SHELL_CAMPAIGN_SAVE).c_str(), "wb");
    if (f == nullptr) { checkpointf("CAMP5 campaign progress: cannot write %s", SHELL_CAMPAIGN_SAVE); return; }
    const char* name = (idx >= 0 && (size_t)idx < g_shellCampaign.size()) ? g_shellCampaign[(size_t)idx].luafile.c_str() : "-";
    fprintf(f, "lastmission %d %s\n", idx, name);
    fclose(f);
    checkpointf("CAMP5 campaign progress: saved last mission %d \"%s\"", idx, name);
}

static std::string ShellMissionName(const std::string& luafile, const std::string& era, const std::string& mode)
{
    std::string out; int arg = 0;
    for (size_t i = 0; i < luafile.size(); ++i)
    {
        if (luafile[i] == '%' && i + 1 < luafile.size() && luafile[i + 1] == 's') { out += (arg++ == 0) ? era : mode; ++i; }
        else out += luafile[i];
    }
    return out;
}

static std::string ShellLuaField(lua_State* L, int t, const char* k)
{
    lua_pushstring(L, k); lua_gettable(L, t);
    std::string v = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
    lua_pop(L, 1);
    return v;
}

static bool LoadShellMissionList(Level* shellLvl)
{
    const Script* script = shellLvl ? shellLvl->GetScript(String("missionlist")) : nullptr;
    const uint8_t* data = nullptr; size_t size = 0;
    if (script == nullptr || !script->GetData(data, size) || data == nullptr || size == 0) { checkpoint("M480 shell: no missionlist script in shell.lvl"); return false; }
    lua_State* L = lua_open();
    if (L == nullptr) return false;
    luaopen_base(L); luaopen_table(L); luaopen_string(L); luaopen_math(L);
    lua_pushstring(L, "gPlatformStr"); lua_pushstring(L, "XBox"); lua_settable(L, LUA_GLOBALSINDEX);
    if (luaL_loadbuffer(L, (const char*)data, size, "missionlist") != 0 || lua_pcall(L, 0, 0, 0) != 0)
    {
        checkpointf("M480 shell: missionlist failed: %s", lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
        lua_close(L);
        return false;
    }
    lua_pushstring(L, "sp_missionselect_listbox_contents"); lua_gettable(L, LUA_GLOBALSINDEX);
    if (lua_istable(L, -1))
    {
        const int t = lua_gettop(L);
        for (int i = 1; ; ++i)
        {
            lua_rawgeti(L, t, i);
            if (!lua_istable(L, -1)) { lua_pop(L, 1); break; }
            const int e = lua_gettop(L);
            ShellMapRow row;
            lua_pushnil(L);
            while (lua_next(L, e) != 0)
            {
                if (lua_type(L, -2) == LUA_TSTRING)
                {
                    const std::string k = lua_tostring(L, -2);
                    if (k == "mapluafile" && lua_isstring(L, -1)) row.luafile = lua_tostring(L, -1);
                    else if (!lua_isnil(L, -1) && lua_type(L, -1) != LUA_TBOOLEAN) row.flags.insert(k);
                    else if (lua_type(L, -1) == LUA_TBOOLEAN && lua_toboolean(L, -1)) row.flags.insert(k);
                }
                lua_pop(L, 1);
            }
            if (!row.luafile.empty()) g_shellMaps.push_back(row);
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    lua_pushstring(L, "gMapModes"); lua_gettable(L, LUA_GLOBALSINDEX);
    if (lua_istable(L, -1))
        for (int i = 1; ; ++i)
        {
            lua_rawgeti(L, -1, i);
            if (!lua_istable(L, -1)) { lua_pop(L, 1); break; }
            const int e = lua_gettop(L);
            ShellModeRow m; m.key = ShellLuaField(L, e, "key"); m.showstr = ShellLuaField(L, e, "showstr");
            m.descstr = ShellLuaField(L, e, "descstr"); m.subst = ShellLuaField(L, e, "subst"); m.icon = ShellLuaField(L, e, "icon");
            g_shellModeDefs.push_back(m);
            lua_pop(L, 1);
        }
    lua_pop(L, 1);
    lua_pushstring(L, "gMapEras"); lua_gettable(L, LUA_GLOBALSINDEX);
    if (lua_istable(L, -1))
        for (int i = 1; ; ++i)
        {
            lua_rawgeti(L, -1, i);
            if (!lua_istable(L, -1)) { lua_pop(L, 1); break; }
            const int e = lua_gettop(L);
            ShellEraRow r; r.key = ShellLuaField(L, e, "key"); r.showstr = ShellLuaField(L, e, "showstr");
            r.subst = ShellLuaField(L, e, "subst"); r.icon1 = ShellLuaField(L, e, "icon1");
            g_shellEraDefs.push_back(r);
            lua_pop(L, 1);
        }
    lua_pop(L, 1);
    lua_pushstring(L, "SPCampaign1"); lua_gettable(L, LUA_GLOBALSINDEX);
    if (lua_istable(L, -1))
        for (int i = 1; ; ++i)
        {
            lua_rawgeti(L, -1, i);
            if (!lua_istable(L, -1)) { lua_pop(L, 1); break; }
            const int e = lua_gettop(L);
            ShellCampaignRow c; c.luafile = ShellLuaField(L, e, "mapluafile"); c.showstr = ShellLuaField(L, e, "showstr");
            c.descr = ShellLuaField(L, e, "description");
            lua_pushstring(L, "side"); lua_gettable(L, e);
            if (lua_isnumber(L, -1)) c.side = (int)lua_tonumber(L, -1);
            lua_pop(L, 1);
            if (!c.luafile.empty()) g_shellCampaign.push_back(c);
            lua_pop(L, 1);
        }
    lua_pop(L, 1);
    lua_close(L);
    checkpointf("M480 shell: missionlist -> %u maps, %u modes, %u eras", (unsigned)g_shellMaps.size(),
                (unsigned)g_shellModeDefs.size(), (unsigned)g_shellEraDefs.size());
    checkpointf("CAMP5 campaign: %u mission(s) from missionlist SPCampaign1", (unsigned)g_shellCampaign.size());
    return !g_shellMaps.empty();
}

static std::vector<std::string> ShellMapKeyCandidates(const std::string& abbrev, const char* what)
{
    std::vector<std::string> keys;
    size_t l2 = abbrev.size();
    for (size_t i = 0; i + 1 < abbrev.size(); ++i) if (abbrev[i] == '_') l2 = i + 1;
    for (size_t i = 0; i < l2; ++i) keys.push_back(std::string("mapname.") + what + "." + abbrev.substr(0, l2 - i));
    return keys;
}
static std::string ShellMapText(const std::string& abbrev, const char* what)
{
    for (const std::string& k : ShellMapKeyCandidates(abbrev, what))
    {
        const std::string v = LocString(k, "");
        if (!v.empty()) return v;
    }
    return abbrev;
}

enum ShellScreenId { SHELL_START, SHELL_MAIN, SHELL_SP, SHELL_CAMPAIGN, SHELL_MISSION, SHELL_LAUNCHING };
enum ShellMsState { MS_MAP, MS_MODE, MS_ERA, MS_COMMAND, MS_PLAYLIST };
struct ShellButton { std::string tag, label; bool dimmed = false; };
struct ShellListbox { int sel = 0, first = 0; };
struct ShellState
{
    ShellScreenId screen = SHELL_START;
    float anim = 0.0f, pulse = 1.0f, pulseDir = -1.0f;
    int mainCur = 0, spCur = 0, cmdCur = 0;
    ShellListbox campaignList;
    ShellMsState ms = MS_COMMAND;
    ShellListbox mapList, modeList, eraList, playList;
    std::vector<ShellModeRow> modes;
    std::vector<ShellEraRow> eras;
    std::vector<std::string> playlist;
    float launchSec = 0.0f;
};
static ShellState g_shell;
static GLuint g_shellLogo = 0, g_shellCursor = 0;
static std::map<std::string, GLuint> g_shellIcons;
static const float SHELL_FONT_LARGE = 22.0f, SHELL_FONT_MEDIUM = 18.0f, SHELL_FONT_TINY = 13.0f;
static const int SHELL_PLAYLIST_MAX = 10;

static float ShellU() { return (float)SCREEN_H / 480.0f; }
static float ShellTextScale(float units) { return 0.82f * units / SHELL_FONT_LARGE; }

static std::string ShellTitleCase(std::string t)
{
    for (char c : t) if (c >= 'a' && c <= 'z') return t;
    bool start = true;
    for (char& c : t)
    {
        if (c >= 'A' && c <= 'Z' && !start) c = (char)(c - 'A' + 'a');
        start = (c == ' ' || c == '-');
    }
    return t;
}
static std::vector<ShellButton> ShellMainButtons()
{
    return {
        { "sp", LocString("ifs.main.sp", "Singleplayer"), false },
        { "mp", LocString("ifs.main.mp", "Multiplayer"), true },
        { "split", LocString("ifs.main.split", "Splitscreen"), true },
        { "opts", LocString("ifs.main.options", "Options"), false },
    };
}
static std::vector<ShellButton> ShellSpButtons()
{
    return {
        { "training", LocString("ifs.sp.training", "Training"), g_shellCampaign.empty() || !g_roteEnabled },
        { "spacetraining", LocString("ifs.sp.spacetraining", "Space Overview"), true },
        { "riseempire", LocString("ifs.sp.riseempire", "Rise of the Empire"), g_shellCampaign.empty() || !g_roteEnabled },
        { "meta", LocString("ifs.sp.meta", "Galactic Conquest"), !g_gcTemplatesBuilt },
        { "ia", LocString("ifs.sp.ia", "Instant Action"), false },
    };
}
static std::vector<ShellButton> ShellCommandButtons(const ShellState& st)
{
    const bool notCmd = (st.ms != MS_COMMAND);
    return {
        { "launch", LocString("ifs.missionselect.buttons.text.launch", "Launch"), notCmd || st.playlist.size() < 2 },
        { "add", LocString("ifs.missionselect.buttons.text.add", "Add"), notCmd },
        { "remove", LocString("ifs.missionselect.buttons.text.remove", "Remove"), notCmd },
        { "options", LocString("ifs.missionselect.buttons.text.options", "Options"), true },
    };
}
static int ShellFirstEnabled(const std::vector<ShellButton>& b)
{
    for (size_t i = 0; i < b.size(); ++i) if (!b[i].dimmed) return (int)i;
    return 0;
}
static int ShellStep(const std::vector<ShellButton>& b, int cur, int dir)
{
    for (int n = 1; n <= (int)b.size(); ++n)
    {
        const int i = cur + dir * n;
        if (i < 0 || i >= (int)b.size()) return cur;
        if (!b[(size_t)i].dimmed) return i;
    }
    return cur;
}

static bool ShellModeBuilt(const ShellMapRow& m, const ShellModeRow& mode)
{
    for (const ShellModeRow& md : g_shellModeDefs)
    {
        if (!mode.wildcard && md.key != mode.key) continue;
        for (const ShellEraRow& e : g_shellEraDefs)
            if (m.flags.count(md.key + "_" + e.subst) && ShellMissionBuilt(ShellMissionName(m.luafile, e.subst, md.subst))) return true;
    }
    return false;
}
static bool ShellMapBuilt(const ShellMapRow& m) { ShellModeRow any; any.wildcard = true; return ShellModeBuilt(m, any); }
static bool ShellEraBuilt(const ShellMapRow& m, const ShellModeRow& mode, const ShellEraRow& era)
{
    for (const ShellModeRow& md : g_shellModeDefs)
    {
        if (!mode.wildcard && md.key != mode.key) continue;
        for (const ShellEraRow& e : g_shellEraDefs)
        {
            if (!era.wildcard && e.key != era.key) continue;
            if (m.flags.count(md.key + "_" + e.subst) && ShellMissionBuilt(ShellMissionName(m.luafile, e.subst, md.subst))) return true;
        }
    }
    return false;
}

static void ShellExpandModes(ShellState& st)
{
    st.modes.clear();
    if (g_shellMaps.empty()) return;
    const ShellMapRow& m = g_shellMaps[(size_t)st.mapList.sel];
    for (const ShellModeRow& md : g_shellModeDefs)
        for (const ShellEraRow& e : g_shellEraDefs)
            if (m.flags.count(md.key + "_" + e.subst)) { st.modes.push_back(md); break; }
    {
        static std::set<std::string> s_logged;
        if (s_logged.insert(m.luafile).second)
        {
            std::string subs;
            for (const ShellModeRow& md : st.modes) subs += (subs.empty() ? "" : ",") + md.subst;
            checkpointf("M480 shell: map \"%s\" modes [%s]", m.luafile.c_str(), subs.c_str());
        }
    }
    if (st.modes.size() > 1)
    {
        ShellModeRow all; all.wildcard = true; all.showstr = "modename.name._all_modes_"; all.descstr = "modename.description._all_modes_";
        st.modes.push_back(all);
    }
    if (st.modeList.sel >= (int)st.modes.size()) st.modeList = ShellListbox{};
}
static void ShellExpandEras(ShellState& st)
{
    st.eras.clear();
    if (g_shellMaps.empty() || st.modes.empty()) return;
    const ShellMapRow& m = g_shellMaps[(size_t)st.mapList.sel];
    const ShellModeRow& mode = st.modes[(size_t)st.modeList.sel];
    for (const ShellEraRow& e : g_shellEraDefs)
    {
        bool has = false;
        if (mode.wildcard) has = m.flags.count(e.key) > 0;
        else has = m.flags.count(mode.key + "_" + e.subst) > 0;
        if (has) st.eras.push_back(e);
    }
    if (st.eras.size() > 1) { ShellEraRow all; all.wildcard = true; all.showstr = "common.era._all_eras_"; st.eras.push_back(all); }
    if (st.eraList.sel >= (int)st.eras.size()) st.eraList = ShellListbox{};
}
static void ShellAddSelection(ShellState& st)
{
    const ShellMapRow& m = g_shellMaps[(size_t)st.mapList.sel];
    const ShellModeRow& mode = st.modes[(size_t)st.modeList.sel];
    const ShellEraRow& era = st.eras[(size_t)st.eraList.sel];
    for (const ShellEraRow& e : g_shellEraDefs)
    {
        if (!era.wildcard && e.key != era.key) continue;
        for (const ShellModeRow& md : g_shellModeDefs)
        {
            if (!mode.wildcard && md.key != mode.key) continue;
            if (!m.flags.count(md.key + "_" + e.subst)) continue;
            const std::string mission = ShellMissionName(m.luafile, e.subst, md.subst);
            if (!ShellMissionBuilt(mission)) continue;
            if ((int)st.playlist.size() > SHELL_PLAYLIST_MAX) { PlayUiSoundEffect(UI_SFX_ERROR); return; }
            checkpointf("M480 shell: playlist += \"%s\" (mode \"%s\", era \"%s\")", mission.c_str(), md.key.c_str(), e.key.c_str());
            st.playlist.push_back(mission);
            st.playList.sel = (int)st.playlist.size() - 1;
        }
    }
}

static void ShellLogEntries(const std::string& autotest)
{
    if (autotest.find("shelllist") == std::string::npos || g_shellMaps.empty()) return;
    size_t nOff = 0, nOn = 0, nShown = 0;
    checkpointf("HEROGATE shelllist: Heroes row %s, `heroalways` %s (%u maps)", g_heroesEnabled ? "On" : "Off",
                g_heroAssaultAlways ? "set - old rule" : "clear", (unsigned)g_shellMaps.size());
    for (const ShellMapRow& m : g_shellMaps)
    {
        std::string modes;
        for (const ShellModeRow& md : g_shellModeDefs)
            for (const ShellEraRow& e : g_shellEraDefs)
                if (m.flags.count(md.key + "_" + e.subst))
                {
                    modes += (modes.empty() ? "" : ",") + md.key + (ShellModeBuilt(m, md) ? "=built" : "=dim");
                    break;
                }
        std::vector<std::string> off, on;
        for (const ShellEraRow& e : g_shellEraDefs)
            for (const ShellModeRow& md : g_shellModeDefs)
            {
                if (!m.flags.count(md.key + "_" + e.subst)) continue;
                const std::string mission = ShellMissionName(m.luafile, e.subst, md.subst);
                if (ShellMissionBuiltWith(mission, false)) off.push_back(mission);
                if (ShellMissionBuiltWith(mission, true)) on.push_back(mission);
                if (ShellMissionBuilt(mission)) ++nShown;
            }
        nOff += off.size(); nOn += on.size();
        std::string so, sn;
        for (const std::string& s : off) so += (so.empty() ? "" : " ") + s;
        for (const std::string& s : on) sn += (sn.empty() ? "" : " ") + s;
        checkpointf("HEROGATE map \"%s\" modes [%s] entries off [%s] on [%s]", m.luafile.c_str(), modes.c_str(), so.c_str(), sn.c_str());
    }
    checkpointf("HEROGATE shelllist: %u entries with the row Off, %u with it On, %u listed now", (unsigned)nOff, (unsigned)nOn, (unsigned)nShown);
}

static void ShellText(const std::string& t, float x, float baseline, float units, float r, float g, float b, float a)
{
    DrawRealText(g_uiFont, t.c_str(), x, baseline, ShellTextScale(units), r, g, b, a, "shell");
}
static float ShellTextW(const std::string& t, float units) { return RealTextWidth(g_uiFont, t.c_str(), ShellTextScale(units)); }

static void ShellDrawVButtons(const std::string& titleIn, const std::vector<ShellButton>& buttonsIn, int cur, float cx, float cy,
                              float fontUnits, bool square, bool focused, float anim)
{
    const float u = ShellU(), yH = (fontUnits + 6.0f) * u, gut = 4.0f * u;
    std::vector<ShellButton> buttons = buttonsIn;
    for (ShellButton& b : buttons) b.label = ShellTitleCase(b.label);
    const std::string title = ShellTitleCase(titleIn);
    float maxW = 0.0f;
    for (const ShellButton& b : buttons) maxW = fmaxf(maxW, ShellTextW(b.label, fontUnits));
    if (!title.empty()) maxW = fmaxf(maxW, ShellTextW(title, fontUnits));
    float w = maxW + 136.0f * u;
    if (square) w = fminf(w, 80.0f * u);
    const int n = (int)buttons.size();
    float y = title.empty() ? cy - n * (yH + gut) * 0.5f : cy - (n + 1) * (yH + gut) * 0.5f - yH * 0.5f;
    const float x0 = cx - w * 0.5f;
    if (!title.empty())
    {
        UiDrawRowStrip(g_uiChrome.topL, g_uiChrome.titleC, g_uiChrome.topR, x0, y, w, yH, 0.95f * anim);
        ShellText(title, cx - ShellTextW(title, fontUnits) * 0.5f, y + yH * 0.76f, fontUnits, UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, anim);
        y += yH + gut;
    }
    for (int i = 0; i < n; ++i)
    {
        const ShellButton& b = buttons[(size_t)i];
        const bool top = !square && title.empty() && i == 0 && n > 1, bot = !square && i == n - 1;
        const bool sel = focused && i == cur && !b.dimmed;
        UiDrawRowStrip(top ? g_uiChrome.upL : (bot ? g_uiChrome.botL : g_uiChrome.midL), g_uiChrome.itemsC,
                       top ? g_uiChrome.upR : (bot ? g_uiChrome.botR : g_uiChrome.midR), x0, y, w, yH, (sel ? 1.0f : 0.75f) * anim);
        float r = UI_UNSEL_R, g = UI_UNSEL_G, bl = UI_UNSEL_B;
        if (b.dimmed) r = g = bl = UI_DIM;
        else if (sel) { r = UI_SEL_R; g = UI_SEL_G; bl = UI_SEL_B; }
        ShellText(b.label, cx - ShellTextW(b.label, fontUnits) * 0.5f, y + yH * 0.76f, fontUnits, r, g, bl, anim);
        y += yH + gut;
    }
}

static void ShellDrawWindow(float cx, float cy, float w, float h, const std::string& title, float anim)
{
    const float u = ShellU();
    UiBorder9(g_uiChrome.border3, cx - w * 0.5f, cy - h * 0.5f, w, h, 16.0f * u, 0.9f * anim);
    if (!title.empty())
    {
        const float th = (SHELL_FONT_LARGE + 6.0f) * u;
        UiDrawRowStrip(g_uiChrome.topL, g_uiChrome.titleC, g_uiChrome.topR, cx - w * 0.5f, cy - h * 0.5f - th - 2.0f * u, w, th, 0.95f * anim);
        ShellText(title, cx - ShellTextW(title, SHELL_FONT_LARGE) * 0.5f, cy - h * 0.5f - th - 2.0f * u + th * 0.76f, SHELL_FONT_LARGE,
                  UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, anim);
    }
}

struct ShellListItem { std::string text; bool dimmed = false; GLuint icon = 0, icon2 = 0; };
static void ShellDrawList(const std::vector<ShellListItem>& items, ShellListbox& lb, bool focused, float left, float top, float width,
                          int showcount, float rowUnits, float anim)
{
    const float u = ShellU(), rowH = rowUnits * u;
    if (lb.sel < lb.first) lb.first = lb.sel;
    if (lb.sel >= lb.first + showcount) lb.first = lb.sel - showcount + 1;
    for (int k = 0; k < showcount; ++k)
    {
        const int i = lb.first + k;
        if (i >= (int)items.size()) break;
        const ShellListItem& it = items[(size_t)i];
        const float y = top + k * rowH;
        const bool sel = focused && i == lb.sel;
        if (sel && g_shellCursor != 0) UiBorder9(g_shellCursor, left, y - 5.0f * u * 0.5f, width, rowH + 5.0f * u, 8.0f * u, anim);
        float r = UI_UNSEL_R, g = UI_UNSEL_G, b = UI_UNSEL_B;
        if (it.dimmed) r = g = b = UI_DIM;
        else if (sel) { r = UI_SEL_R; g = UI_SEL_G; b = UI_SEL_B; }
        ShellText(it.text, left + 8.0f * u, y + rowH * 0.78f, SHELL_FONT_MEDIUM, r, g, b, anim);
        const float ih = rowH * 0.9f;
        if (it.icon) UiBlit(it.icon, left + width - 5.0f * u - ih, y + (rowH - ih) * 0.5f, ih, ih, r, g, b, anim);
        if (it.icon2) UiBlit(it.icon2, left + width - 10.0f * u - 2.0f * ih, y + (rowH - ih) * 0.5f, ih, ih, r, g, b, anim);
    }
}

static GLuint ShellIcon(const std::string& name)
{
    auto it = g_shellIcons.find(name);
    return it != g_shellIcons.end() ? it->second : LvlTex(name.c_str());
}

static void ShellDrawFooter(bool back, const char* acceptKey, float anim)
{
    const float sc = 0.62f, base = 0.957f * SCREEN_H;
    if (back)
        DrawRealText(g_uiFont, LocString("common.back", "Back").c_str(), 0.069f * SCREEN_W, base, sc, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.8f * anim, "shell");
    if (acceptKey)
    {
        const std::string t = LocString(acceptKey, "Accept");
        DrawRealText(g_uiFont, t.c_str(), 0.930f * SCREEN_W - RealTextWidth(g_uiFont, t.c_str(), sc), base, sc, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.8f * anim, "shell");
    }
}

static void ShellDrawLogo(float anim)
{
    {
        const UiScreenState* pt = UiTop();
        if (pt != nullptr && pt->id == UI_SCREEN_GC && (pt->tag == "profiles" || pt->tag == "vkey" || pt->tag == "difficulty" || pt->tag == "profdup" || pt->tag == "profdelask")) return;
    }
    const float u = ShellU(), w = 512.0f * u, h = 256.0f * u;
    UiBlit(g_shellLogo, SCREEN_W * 0.5f - w * 0.5f, -38.0f * u, w, h, 1, 1, 1, anim);
}

static void ShellDrawMission(ShellState& st, float anim)
{
    const float u = ShellU(), W = (float)SCREEN_W;
    const float w = 0.9f * W, cx = W * 0.5f - 2.0f * u;
    const float colL = w * 0.375f, colC = w * 0.25f, colR = w * 0.375f;
    const int showcount = 11;
    const float listH = (showcount * 20.0f + 30.0f) * u;
    const float topBox = 78.0f * u;
    const float lcx = cx - (colR + colC) * 0.5f, rcx = cx + (colR + colC) * 0.5f, cy = topBox + listH * 0.5f + 6.0f * u;
    const float listW = colL - 35.0f * u;
    GLuint bg = LvlTex("iface_instant_action_wide");
    if (bg == 0) bg = LvlTex("iface_instant_action");
    if (bg == 0) bg = LvlTex("iface_bgmeta_space");
    UiBlit(bg, 0.0f, 0.0f, W, (float)SCREEN_H, 1, 1, 1, anim);

    std::vector<ShellListItem> items;
    std::string title;
    ShellListbox* lb = &st.mapList;
    if (st.ms == MS_MODE)
    {
        title = LocString("ifs.missionselect.selectmode", "Mode"); lb = &st.modeList;
        const ShellMapRow& m = g_shellMaps[(size_t)st.mapList.sel];
        for (const ShellModeRow& md : st.modes) items.push_back({ LocString(md.showstr, md.showstr), !ShellModeBuilt(m, md), md.wildcard ? 0u : ShellIcon(md.icon), 0 });
    }
    else if (st.ms == MS_ERA)
    {
        title = LocString("ifs.missionselect.selectera", "Era"); lb = &st.eraList;
        const ShellMapRow& m = g_shellMaps[(size_t)st.mapList.sel];
        for (const ShellEraRow& e : st.eras)
            items.push_back({ LocString(e.showstr, e.showstr), !ShellEraBuilt(m, st.modes[(size_t)st.modeList.sel], e), e.wildcard ? 0u : ShellIcon(e.icon1), 0 });
    }
    else
    {
        title = LocString("ifs.missionselect.selectplanet", "Planet");
        for (const ShellMapRow& m : g_shellMaps) items.push_back({ m.name, !ShellMapBuilt(m), 0, 0 });
    }
    ShellDrawWindow(lcx, cy, colL, listH, title, anim);
    const bool listFocus = (st.ms == MS_MAP || st.ms == MS_MODE || st.ms == MS_ERA);
    ShellDrawList(items, *lb, listFocus, lcx - listW * 0.5f, cy - listH * 0.5f + 15.0f * u, listW, showcount, 20.0f, anim);

    ShellDrawWindow(rcx, cy, colR, listH, LocString("ifs.missionselect.playlist", "Playlist"), anim);
    std::vector<ShellListItem> pl;
    for (size_t i = 0; i < st.playlist.size(); ++i)
    {
        if (i == 0) { pl.push_back({ LocString("mapname.name._remove_all_", "Remove All"), false, 0, 0 }); continue; }
        const std::string& mis = st.playlist[i];
        const size_t us = mis.find('_');
        GLuint modeIcon = 0, eraIcon = 0;
        for (const ShellModeRow& md : g_shellModeDefs) if (us != std::string::npos && mis.substr(us + 1) == md.subst) modeIcon = ShellIcon(md.icon);
        for (const ShellEraRow& e : g_shellEraDefs) if (us != std::string::npos && us >= 1 && mis.substr(us - 1, 1) == e.subst) eraIcon = ShellIcon(e.icon1);
        pl.push_back({ ShellMapText(mis, "name"), false, modeIcon, eraIcon });
    }
    ShellDrawList(pl, st.playList, st.ms == MS_PLAYLIST, rcx - (colR - 35.0f * u) * 0.5f, cy - listH * 0.5f + 15.0f * u, colR - 35.0f * u,
                  showcount, 20.0f, anim);

    const std::vector<ShellButton> cmds = ShellCommandButtons(st);
    {
        const float yH = (SHELL_FONT_TINY + 6.0f) * u, gut = 4.0f * u;
        const float top = SCREEN_H * 0.6f - 130.0f * u;
        ShellDrawVButtons("", cmds, st.cmdCur, cx, top + cmds.size() * (yH + gut) * 0.5f, SHELL_FONT_TINY, true, st.ms == MS_COMMAND, anim);
    }

    const float boxH = 76.0f * u, boxCy = topBox + listH + boxH * 0.5f + 10.0f * u;
    UiBorder9(g_uiChrome.border3, cx - w * 0.5f, boxCy - boxH * 0.5f, w, boxH, 16.0f * u, 0.9f * anim);
    std::string info;
    if (st.ms == MS_MAP && !g_shellMaps.empty()) info = ShellMapText(g_shellMaps[(size_t)st.mapList.sel].luafile, "description");
    else if (st.ms == MS_MODE && !st.modes.empty()) info = LocString(st.modes[(size_t)st.modeList.sel].descstr, "");
    else if (st.ms == MS_ERA && !st.eras.empty()) info = LocString(st.eras[(size_t)st.eraList.sel].showstr, "");
    else if (st.ms == MS_COMMAND) info = LocString("ifs.missionselect.buttons.help." + cmds[(size_t)st.cmdCur].tag, "");
    else if (st.ms == MS_PLAYLIST && st.playList.sel > 0) info = ShellMapText(st.playlist[(size_t)st.playList.sel], "name");
    float ty = boxCy - boxH * 0.5f + 4.0f * u + SHELL_FONT_TINY * u;
    size_t p = 0;
    while (p <= info.size())
    {
        size_t e = info.find('\n', p);
        if (e == std::string::npos) e = info.size();
        std::string line = info.substr(p, e - p);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        ShellText(line, cx - w * 0.5f + 15.0f * u, ty, SHELL_FONT_TINY, UI_SEL_R, UI_SEL_G, UI_SEL_B, anim);
        ty += (SHELL_FONT_TINY + 3.0f) * u;
        p = e + 1;
    }
    ShellDrawFooter(true, "common.select", anim);
}

static void ShellDrawCampaign(ShellState& st, float anim)
{
    const float u = ShellU(), W = (float)SCREEN_W;
    GLuint bg = LvlTex("single_player_campaign");
    if (bg != 0) UiBlit(bg, 0.0f, 0.0f, W, (float)SCREEN_H, 1, 1, 1, anim);
    const float rowH = 30.0f * u, showcount = 8.0f, innerW = 400.0f * u;
    const float w = innerW + 35.0f * u, listH = showcount * rowH + 30.0f * u;
    const float cx = W * 0.5f, cy = SCREEN_H * 0.48f;
    const std::string title = LocString("ifs.sp.campaign1.title", "Campaign");
    ShellText(title, cx - ShellTextW(title, SHELL_FONT_LARGE) * 0.5f, SHELL_FONT_LARGE * u * 1.1f, SHELL_FONT_LARGE,
              UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, anim);
    ShellDrawWindow(cx, cy, w, listH, "", anim);
    std::vector<ShellListItem> items;
    for (const ShellCampaignRow& c : g_shellCampaign)
        items.push_back({ LocString(c.showstr, c.luafile), false, 0, 0 });
    ShellDrawList(items, st.campaignList, true, cx - innerW * 0.5f, cy - listH * 0.5f + 15.0f * u, innerW,
                  (int)showcount, 30.0f, anim);
    ShellDrawFooter(true, "common.select", anim);
}

static void ShellDraw(ShellState& st)
{
    glViewport(0, 0, SCREEN_W, SCREEN_H);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if ((st.screen == SHELL_START || st.screen == SHELL_MAIN || st.screen == SHELL_SP) && !g_shellNoMovieDbg) ShellMovieDraw();
    UiBeginOverlay();
    const float anim = fminf(1.0f, st.anim / 0.4f);
    const float u = ShellU();
    switch (st.screen)
    {
        case SHELL_START:
        {
            ShellDrawLogo(anim);
            if (UiIsActive()) break;
            const std::string t = LocString("ifs.start.press_start", "Press START Button To Begin");
            ShellText(t, SCREEN_W * 0.5f - ShellTextW(t, SHELL_FONT_LARGE) * 0.5f, SCREEN_H - 110.0f * u, SHELL_FONT_LARGE,
                      UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, st.pulse * anim);
            break;
        }
        case SHELL_MAIN:
            ShellDrawLogo(anim);
            if (UiIsActive()) break;
            ShellDrawVButtons(LocString("ifs.main.title", "Main Menu"), ShellMainButtons(), st.mainCur, SCREEN_W * 0.5f,
                              SCREEN_H * 0.6f + 10.0f * u, SHELL_FONT_LARGE, false, true, anim);
            ShellDrawFooter(true, "common.accept", anim);
            break;
        case SHELL_SP:
            if (UiIsActive()) break;
            ShellDrawVButtons(LocString("ifs.main.sp", "Singleplayer"), ShellSpButtons(), st.spCur, SCREEN_W * 0.5f,
                              SCREEN_H * 0.6f, SHELL_FONT_LARGE, false, true, anim);
            ShellDrawFooter(true, "common.accept", anim);
            break;
        case SHELL_MISSION:
            ShellDrawMission(st, anim);
            break;
        case SHELL_CAMPAIGN:
            ShellDrawCampaign(st, anim);
            break;
        case SHELL_LAUNCHING:
        {
            const std::string t = LocString("common.launching", "Prepare for Battle...");
            ShellText(t, SCREEN_W * 0.5f - ShellTextW(t, SHELL_FONT_LARGE) * 0.5f, SCREEN_H * 0.5f, SHELL_FONT_LARGE,
                      UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 1.0f);
            break;
        }
    }
    UiEndOverlay();
}

static void ShellEnter(ShellState& st, ShellScreenId s, bool fwd, bool cue = true)
{
    st.screen = s; st.anim = 0.0f;
    if (cue || g_menuSndOld) PlayUiSoundEffect(fwd ? UI_SFX_CONFIRM : UI_SFX_CANCEL);
    if (s == SHELL_MISSION && fwd)
    {
        st.ms = MS_COMMAND;
        if (st.playlist.empty()) st.playlist.push_back("_remove_all_");
        st.cmdCur = ShellFirstEnabled(ShellCommandButtons(st));
    }
    if (s == SHELL_CAMPAIGN && fwd)
    {
        st.campaignList.sel = (g_shellCampaignLast >= 0 && (size_t)g_shellCampaignLast < g_shellCampaign.size()) ? g_shellCampaignLast : 0;
        st.campaignList.first = 0;
        g_shellGameRules = 2;
        checkpointf("CAMP5 campaign screen: %u mission(s), cursor on #%d, rules \"campaign\"",
                    (unsigned)g_shellCampaign.size(), st.campaignList.sel);
    }
    if (s == SHELL_SP && !fwd) g_shellGameRules = 0;
}
static void ShellListMove(ShellListbox& lb, int count, int d)
{
    if (count <= 0) return;
    const int n = std::max(0, std::min(count - 1, lb.sel + d));
    if (n != lb.sel) { lb.sel = n; PlayUiSoundEffect(UI_SFX_NAVIGATE); }
}
static void ShellInput(ShellState& st, int press)
{
    enum { P_UP = 1, P_DOWN = 2, P_ACCEPT = 4, P_BACK = 8, P_START = 16, P_PGUP = 32, P_PGDN = 64 };
    switch (st.screen)
    {
        case SHELL_START:
            if (press & P_START)
            {
                PlayUiSoundEffect(UI_SFX_CONFIRM);
                if (g_profileNoIme)
                {
                    ProfilesLoad();
                    if (g_prof.list.empty()) ProfileAdd(ProfileUniqueDefaultName(), 2);
                    ProfileSelect(g_prof.current >= 0 ? g_prof.current : 0);
                    ShellEnter(st, SHELL_MAIN, true, false); st.mainCur = ShellFirstEnabled(ShellMainButtons());
                }
                else UiPush(GcBuildProfiles());
            }
            break;
        case SHELL_MAIN:
        case SHELL_SP:
        {
            const bool isMain = (st.screen == SHELL_MAIN);
            const std::vector<ShellButton> b = isMain ? ShellMainButtons() : ShellSpButtons();
            int& cur = isMain ? st.mainCur : st.spCur;
            if (press & (P_UP | P_DOWN)) { const int n = ShellStep(b, cur, (press & P_UP) ? -1 : 1); if (n != cur) { cur = n; PlayUiSoundEffect(UI_SFX_NAVIGATE); } }
            else if (press & P_BACK) ShellEnter(st, isMain ? SHELL_START : SHELL_MAIN, false);
            else if (press & P_ACCEPT)
            {
                if (b[(size_t)cur].dimmed) PlayUiSoundEffect(UI_SFX_ERROR);
                else if (isMain && b[(size_t)cur].tag == "sp") { ShellEnter(st, SHELL_SP, true); st.spCur = ShellFirstEnabled(ShellSpButtons()); }
                else if (!isMain && b[(size_t)cur].tag == "ia") ShellEnter(st, SHELL_MISSION, true);
                else if (!isMain && b[(size_t)cur].tag == "riseempire")
                {
                    const ProfileEntry* pe = ProfileCurrent();
                    if (pe && !pe->trainingDone) UiPush(GcBuildYesNo("asktraining", LocString("ifs.sp.asktraining", "Do you want to play the training mission first?"), "rote:train", "rote:skip"));
                    else ShellEnter(st, SHELL_CAMPAIGN, true);
                }
                else if (!isMain && b[(size_t)cur].tag == "training")
                {
                    ProfileSetTrainingDone();
                    st.playlist.assign(1, std::string("_remove_all_")); st.playlist.push_back("geo1c_c");
                    checkpoint("ROTE: training mission geo1c_c");
                    st.screen = SHELL_LAUNCHING; st.launchSec = 0.0f; PlayUiSoundEffect(UI_SFX_CONFIRM);
                }
                else if (!isMain && b[(size_t)cur].tag == "meta") { PlayUiSoundEffect(UI_SFX_CONFIRM); UiPush(GcBuildRoot()); checkpoint("GALCON4: Galactic Conquest opened"); }
                else if (isMain && b[(size_t)cur].tag == "opts") { PlayUiSoundEffect(UI_SFX_CONFIRM); UiPush(UiBuildOptionsTop(true)); checkpoint("SETTINGS main menu: Options opened"); }
            }
            break;
        }
        case SHELL_CAMPAIGN:
        {
            const int dir = (press & P_UP) ? -1 : ((press & P_DOWN) ? 1 : ((press & P_PGUP) ? -8 : ((press & P_PGDN) ? 8 : 0)));
            if (dir) ShellListMove(st.campaignList, (int)g_shellCampaign.size(), dir);
            else if (press & P_BACK) ShellEnter(st, SHELL_SP, false);
            else if (press & P_ACCEPT)
            {
                if (g_shellCampaign.empty()) { PlayUiSoundEffect(UI_SFX_ERROR); break; }
                const ShellCampaignRow& row = g_shellCampaign[(size_t)st.campaignList.sel];
                st.playlist.assign(1, std::string("_remove_all_"));
                st.playlist.push_back(row.luafile);
                ShellCampaignSave(st.campaignList.sel);
                checkpointf("CAMP5 campaign: launch \"%s\" (#%d of %u, side %d), rules \"campaign\"",
                            row.luafile.c_str(), st.campaignList.sel, (unsigned)g_shellCampaign.size(), row.side);
                st.screen = SHELL_LAUNCHING; st.launchSec = 0.0f; PlayUiSoundEffect(UI_SFX_CONFIRM);
            }
            break;
        }
        case SHELL_MISSION:
        {
            const int dir = (press & P_UP) ? -1 : ((press & P_DOWN) ? 1 : ((press & P_PGUP) ? -5 : ((press & P_PGDN) ? 5 : 0)));
            if (st.ms == MS_MAP)
            {
                if (dir) { ShellListMove(st.mapList, (int)g_shellMaps.size(), dir); ShellExpandModes(st); }
                else if (press & P_BACK) { st.ms = MS_COMMAND; PlayUiSoundEffect(UI_SFX_CANCEL); }
                else if (press & P_ACCEPT)
                {
                    if (!ShellMapBuilt(g_shellMaps[(size_t)st.mapList.sel])) PlayUiSoundEffect(UI_SFX_ERROR);
                    else { ShellExpandModes(st); st.modeList = ShellListbox{}; st.ms = MS_MODE; PlayUiSoundEffect(UI_SFX_CONFIRM); }
                }
            }
            else if (st.ms == MS_MODE)
            {
                if (dir) ShellListMove(st.modeList, (int)st.modes.size(), dir);
                else if (press & P_BACK) { st.ms = MS_MAP; PlayUiSoundEffect(UI_SFX_CANCEL); }
                else if (press & P_ACCEPT)
                {
                    if (!ShellModeBuilt(g_shellMaps[(size_t)st.mapList.sel], st.modes[(size_t)st.modeList.sel])) PlayUiSoundEffect(UI_SFX_ERROR);
                    else { st.eraList = ShellListbox{}; ShellExpandEras(st); st.ms = MS_ERA; PlayUiSoundEffect(UI_SFX_CONFIRM); }
                }
            }
            else if (st.ms == MS_ERA)
            {
                if (dir) ShellListMove(st.eraList, (int)st.eras.size(), dir);
                else if (press & P_BACK) { st.ms = MS_MODE; PlayUiSoundEffect(UI_SFX_CANCEL); }
                else if (press & P_ACCEPT)
                {
                    if (!ShellEraBuilt(g_shellMaps[(size_t)st.mapList.sel], st.modes[(size_t)st.modeList.sel], st.eras[(size_t)st.eraList.sel])) PlayUiSoundEffect(UI_SFX_ERROR);
                    else { ShellAddSelection(st); st.ms = MS_COMMAND; st.cmdCur = 0; PlayUiSoundEffect(UI_SFX_CONFIRM); }
                }
            }
            else if (st.ms == MS_PLAYLIST)
            {
                if (dir) ShellListMove(st.playList, (int)st.playlist.size(), dir);
                else if (press & P_BACK) { st.ms = MS_COMMAND; PlayUiSoundEffect(UI_SFX_CANCEL); }
                else if (press & P_ACCEPT)
                {
                    if (st.playList.sel == 0) { st.playlist.resize(1); PlayUiSoundEffect(UI_SFX_ERROR); }
                    else
                    {
                        st.playlist.erase(st.playlist.begin() + st.playList.sel);
                        st.playList.sel = std::min(st.playList.sel, (int)st.playlist.size() - 1);
                        PlayUiSoundEffect(UI_SFX_CONFIRM);
                    }
                    st.ms = MS_COMMAND;
                    st.cmdCur = (st.playlist.size() < 2) ? 1 : 0;
                }
            }
            else
            {
                const std::vector<ShellButton> b = ShellCommandButtons(st);
                if (press & (P_UP | P_DOWN)) { const int n = ShellStep(b, st.cmdCur, (press & P_UP) ? -1 : 1); if (n != st.cmdCur) { st.cmdCur = n; PlayUiSoundEffect(UI_SFX_NAVIGATE); } }
                else if (press & P_BACK) ShellEnter(st, SHELL_SP, false);
                else if (press & P_ACCEPT)
                {
                    const std::string& tag = b[(size_t)st.cmdCur].tag;
                    if (b[(size_t)st.cmdCur].dimmed) PlayUiSoundEffect(UI_SFX_ERROR);
                    else if (tag == "launch") { st.screen = SHELL_LAUNCHING; st.launchSec = 0.0f; PlayUiSoundEffect(UI_SFX_CONFIRM); }
                    else if (tag == "add") { st.ms = MS_MAP; ShellExpandModes(st); PlayUiSoundEffect(UI_SFX_CONFIRM); }
                    else if (tag == "remove") { st.ms = MS_PLAYLIST; st.playList.sel = std::min(st.playList.sel, (int)st.playlist.size() - 1); PlayUiSoundEffect(UI_SFX_CONFIRM); }
                }
            }
            break;
        }
        case SHELL_LAUNCHING: break;
    }
}

static int ShellAutotestPress(ShellState& st, const std::string& script, float t, std::string& shot)
{
    static int step = 0; static float next = 2.0f;
    if (script.find("profui") != std::string::npos && UiIsActive()) { next = t + 0.8f; return 0; }
    enum { P_UP = 1, P_DOWN = 2, P_ACCEPT = 4, P_BACK = 8, P_START = 16 };
    if (script.find("menusnd") != std::string::npos)
    {
        if (UiIsActive() || st.screen != SHELL_START) return 0;
        static bool s_shot = false;
        if (!s_shot) { s_shot = true; shot = "shell_menusnd_start"; return 0; }
        return P_START;
    }
    if (t < next) return 0;
    next = t + 0.8f;
    if (script.find("gcloadscr2") != std::string::npos)
    {
        if (st.screen == SHELL_START) return P_START;
        if (st.screen == SHELL_MAIN)
        {
            const std::vector<ShellButton>& b = ShellMainButtons();
            int want = -1; for (size_t i = 0; i < b.size(); ++i) if (b[i].tag == "sp") want = (int)i;
            if (want >= 0 && st.mainCur != want) { next = t + 0.15f; return st.mainCur < want ? P_DOWN : P_UP; }
            return P_ACCEPT;
        }
        if (st.screen == SHELL_SP)
        {
            const std::vector<ShellButton>& b = ShellSpButtons();
            int want = -1; for (size_t i = 0; i < b.size(); ++i) if (b[i].tag == "meta") want = (int)i;
            if (want >= 0 && st.spCur != want) { next = t + 0.15f; return st.spCur < want ? P_DOWN : P_UP; }
            return P_ACCEPT;
        }
        return 0;
    }
    static int cstep = 0;
    if (script.find("shell_campaign") != std::string::npos)
    {
        if (st.screen == SHELL_START)
        {
            if (cstep++ == 0) { shot = "shell_campaign_start"; return 0; }
            return P_START;
        }
        if (st.screen == SHELL_MAIN) { if (st.mainCur != 0) { next = t + 0.15f; return P_UP; } return P_ACCEPT; }
        if (st.screen == SHELL_SP)
        {
            const int campaignRow = (int)ShellSpButtons().size() - 1;
            if (st.spCur != campaignRow) { next = t + 0.15f; return P_DOWN; }
            return P_ACCEPT;
        }
        if (st.screen == SHELL_CAMPAIGN)
        {
            static bool campaignShot = false;
            if (!campaignShot) { campaignShot = true; shot = "shell_campaign"; return 0; }
            return P_ACCEPT;
        }
        return 0;
    }
    switch (step++)
    {
        case 0: shot = "shell_start"; return 0;
        case 1: return P_START;
        case 2: shot = "shell_main"; return 0;
        case 3: return 0;
        case 4: shot = "shell_main_down"; return 0;
        case 5: return P_ACCEPT;
        case 6: shot = "shell_sp"; return 0;
        case 7:
            if (st.screen == SHELL_SP && ShellSpButtons()[(size_t)st.spCur].tag != "ia") { --step; next = t + 0.15f; return P_DOWN; }
            return P_ACCEPT;
        case 8: shot = "shell_ms_command"; return 0;
        case 9: return P_ACCEPT;
        case 10: shot = "shell_ms_maps_top"; return 0;
        default: break;
    }
    if (st.ms == MS_MAP)
    {
        if (g_shellMaps[(size_t)st.mapList.sel].luafile.compare(0, 4, "geo1") != 0) { next = t + 0.15f; return P_DOWN; }
        if (step < 100) { shot = "shell_ms_map_geo1"; step = 100; return 0; }
        return P_ACCEPT;
    }
    if (st.ms == MS_MODE) { if (step < 200) { shot = "shell_ms_mode"; step = 200; return 0; } return P_ACCEPT; }
    if (st.ms == MS_ERA) { if (step < 300) { shot = "shell_ms_era"; step = 300; return 0; } return P_ACCEPT; }
    if (st.ms == MS_COMMAND && step < 400) { shot = "shell_ms_playlist"; step = 400; return 0; }
    if (st.ms == MS_COMMAND && script.find("shell_launch") != std::string::npos) return P_ACCEPT;
    return 0;
}

static const int SHELL_LAUNCH_IN_PROCESS = 1;
static const bool kShellLaunchInProcess = false;
static std::vector<std::string> g_missionMusicPool;
static void ShellTeardownForMission()
{
    ShellMovieStop();
    if (g_streamingThreadId >= 0) { g_streamingThreadRunning = false; sceKernelWaitThreadEnd(g_streamingThreadId, nullptr, nullptr); sceKernelDeleteThread(g_streamingThreadId); g_streamingThreadId = -1; }
    if (g_audioThreadId >= 0) { g_audioThreadRunning = false; sceKernelWaitThreadEnd(g_audioThreadId, nullptr, nullptr); sceKernelDeleteThread(g_audioThreadId); g_audioThreadId = -1; }
    if (g_audioMutex >= 0) { sceKernelDeleteMutex(g_audioMutex); g_audioMutex = -1; }
    if (g_streamingMutex >= 0) { sceKernelDeleteMutex(g_streamingMutex); g_streamingMutex = -1; }
    if (g_musicReaderOpen) { g_music.reader.Close(); g_musicReaderOpen = false; }
    if (g_music.lvl) { ReleaseLevel(g_music.lvl); g_music.lvl = nullptr; }
    g_music.stream = nullptr;
    std::vector<uint8_t>().swap(g_music.encodedBuf); std::vector<int16_t>().swap(g_music.ring);
    g_music.ringHead = g_music.ringTail = g_music.ringFilled = 0;
    g_music.currentSegment.clear(); g_music.stingerActive = false; g_music.valid = false;
    g_music.desiredMissionOver = false; g_music.desiredWinningTeam = 0; g_music.desiredPlayerTeam = 0;
    g_musicActionPool = g_missionMusicPool; g_musicCycle = false; g_musicCycleIdx = 0; MUSIC_GAIN = 0.5f;
    for (ActiveVoice& v : g_voices) v.active = false;
    std::vector<LoadedSoundClip>().swap(g_soundClips); g_soundClipIndexByName.clear();
    g_soundUiOnly = false;
    std::set<GLuint> tex;
    for (const auto& kv : g_lvlTex) tex.insert(kv.second);
    for (const auto& kv : g_shellIcons) tex.insert(kv.second);
    for (GLuint t : { g_shellLogo, g_shellCursor, g_uiFont.texId, g_uiChrome.topL, g_uiChrome.topR, g_uiChrome.upL, g_uiChrome.upR,
                      g_uiChrome.midL, g_uiChrome.midR, g_uiChrome.botL, g_uiChrome.botR, g_uiChrome.itemsC, g_uiChrome.titleC,
                      g_uiChrome.border3, g_uiChrome.flash, g_uiChrome.flag, g_uiChrome.north, g_uiChrome.troop, g_uiChrome.mask, g_uiChrome.atte })
        tex.insert(t);
#ifndef SWBF2_HEADLESS
    for (auto& set : g_sm.tex) for (GLuint& t : set) { tex.insert(t); t = 0; }
    for (auto& set : g_sm.texMem) for (uint8_t*& m : set) m = nullptr;
#endif
    tex.erase(0);
    for (GLuint t : tex) glDeleteTextures(1, &t);
#ifndef SWBF2_HEADLESS
    if (g_sm.prog) { glDeleteProgram(g_sm.prog); g_sm.prog = 0; }
    if (g_sm.vbo) { glDeleteBuffers(1, &g_sm.vbo); g_sm.vbo = 0; }
#endif
    g_lvlTex.clear(); g_shellIcons.clear(); g_shellLogo = g_shellCursor = 0;
    g_uiChrome = UiChrome(); g_uiFont = RealFont();
    glFinish();
    checkpointf("M483 shell: torn down for the mission (%u texture(s) freed)", (unsigned)tex.size());
}

static void RunShellLuaProbe(bool bSkipEntryPoints);
static void IfUiBoot(bool scripted, bool profileWalk = false, bool profileOld = false, bool imeWalk = false);
static void IfUiFrame(float dt, uint32_t buttons);
static void Iface0SetConsoleScripts(bool on);

static int RunShell(const std::string& autotest)
{
    g_profileNoIme = !autotest.empty() && autotest.find("profshot") == std::string::npos && autotest.find("profui") == std::string::npos && autotest.find("menusnd") == std::string::npos;
    checkpoint("M480 shell: start");
    {
        std::vector<std::string> keys = { "ifs.start.press_start", "ifs.main.title", "ifs.main.sp", "ifs.main.mp", "ifs.main.split",
            "ifs.main.options", "ifs.sp.training", "ifs.sp.spacetraining", "ifs.sp.riseempire", "ifs.sp.meta", "ifs.sp.ia",
            "ifs.missionselect.selectplanet", "ifs.missionselect.selectmode", "ifs.missionselect.selectera", "ifs.missionselect.playlist",
            "ifs.missionselect.buttons.text.launch", "ifs.missionselect.buttons.text.add", "ifs.missionselect.buttons.text.remove",
            "ifs.missionselect.buttons.text.options", "ifs.missionselect.buttons.help.launch", "ifs.missionselect.buttons.help.add",
            "ifs.missionselect.buttons.help.remove", "ifs.missionselect.buttons.help.options", "mapname.name._remove_all_",
            "modename.name._all_modes_", "modename.description._all_modes_", "common.era._all_eras_", "common.back",
            "common.accept", "common.select", "common.launching", "ifs.sp.campaign", "ifs.sp.campaign1.title" };
        Level* shellLvl = nullptr;
        try { shellLvl = Level::FromFile(String((std::string(GAME_DATA_ROOT) + "shell.lvl").c_str())); } catch (...) { shellLvl = nullptr; }
        if (shellLvl == nullptr) FailForever("shell.lvl could not be opened - the menus need it (GameData/data/_lvl_pc/shell.lvl)");
        LoadShellMissionList(shellLvl);
        GcShellPrepare(shellLvl, keys, (unsigned)sceKernelGetProcessTimeWide());
        GrabLvlTexture(shellLvl, "logo");
        for (const char* n : { "iface_instant_action_wide", "iface_instant_action", "iface_bgmeta_space", "single_player_campaign" }) GrabLvlTexture(shellLvl, n);
        for (const ShellCampaignRow& c : g_shellCampaign) keys.push_back(c.showstr);
        for (const ShellModeRow& m : g_shellModeDefs)
        {
            GrabLvlTexture(shellLvl, m.icon.c_str());
            keys.push_back(m.showstr); keys.push_back(m.descstr);
        }
        for (const ShellEraRow& e : g_shellEraDefs) keys.push_back(e.showstr);
        for (const ShellMapRow& m : g_shellMaps)
        {
            for (const std::string& k : ShellMapKeyCandidates(m.luafile, "name")) keys.push_back(k);
            for (const std::string& k : ShellMapKeyCandidates(m.luafile, "description")) keys.push_back(k);
        }
        Level::Destroy(shellLvl);
        std::sort(keys.begin(), keys.end()); keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
        LoadLocalizedStrings(keys);
        for (ShellMapRow& m : g_shellMaps) m.name = ShellMapText(m.luafile, "name");
        std::stable_sort(g_shellMaps.begin(), g_shellMaps.end(), [](const ShellMapRow& a, const ShellMapRow& b) { return a.name < b.name; });
    }
    ShellLogEntries(autotest);
    ShellCampaignLoad();
    checkpointf("CAMP5 campaign progress: last mission %d \"%s\"", g_shellCampaignLast,
                (g_shellCampaignLast >= 0 && (size_t)g_shellCampaignLast < g_shellCampaign.size())
                    ? g_shellCampaign[(size_t)g_shellCampaignLast].luafile.c_str() : "-");
    g_soundUiOnly = true;
    LoadRealSoundClips();
    g_missionMusicPool = g_musicActionPool;
    g_musicActionPool.assign(kShellMusicPool, kShellMusicPool + 4);
    g_musicCycle = true;
    MUSIC_GAIN = 1.0f;
    InitMusic(std::string(GAME_DATA_ROOT) + "sound/shell.lvl", "shell_music");
    g_streamingThreadRunning = true;
    g_streamingThreadId = sceKernelCreateThread("audio_streaming_thread", StreamingThreadMain, 0x10000100, 0x10000, 0, 0, nullptr);
    bool musicStarted = false;

    InitGraphicsOnce();
    LoadRealFont("app0:ZeroesThree.ttf", 26, g_uiFont);
    UploadLvlTextures();
    LoadUiChrome();
    g_shellLogo = LvlTex("logo");
    ShellMovieInit();
    const std::string mt = "ux0:data/swbf2/BF2_ModTools/data/Common/interface/";
    g_shellCursor = LoadTGATexture((mt + "listbox_cursor.tga").c_str());
    for (const ShellEraRow& e : g_shellEraDefs)
        if (!e.icon1.empty()) { const GLuint t = LoadTGATexture((mt + e.icon1 + ".tga").c_str()); if (t) g_shellIcons[e.icon1] = t; }
    checkpointf("M480 shell: ready - logo %u cursor %u, %u maps (%u built)", (unsigned)g_shellLogo, (unsigned)g_shellCursor,
                (unsigned)g_shellMaps.size(), (unsigned)std::count_if(g_shellMaps.begin(), g_shellMaps.end(), ShellMapBuilt));

    bool retailMenus = g_optRetailMenus;
    const bool menuConsoleSrc = autotest.find("iface2") != std::string::npos;
    const bool profileWalk = autotest.find("ifaceprofile") != std::string::npos;
    const bool menuScript = menuConsoleSrc || autotest.find("ifacepc") != std::string::npos || profileWalk;
    if (retailMenus || menuScript)
    {
        retailMenus = true;
        checkpointf("MENUSHOW shell: retail Lua menus (%s; Lua = %s); the port's own shell is the default",
                    menuScript ? (menuConsoleSrc ? "autotest token iface2" : (profileWalk ? "autotest token ifaceprofile"
                                                                                            : "autotest token ifacepc"))
                               : "Debug Options > Menus = Retail (preview)",
                    menuConsoleSrc ? "mod-tools console sources (the old arm)" : "SHELL.LVL's own chunks");
        Iface0SetConsoleScripts(menuConsoleSrc);
        RunShellLuaProbe(true);
        IfUiBoot(menuScript, profileWalk, autotest.find("profileold") != std::string::npos,
                 autotest.find("ifaceime") != std::string::npos);
    }
    else checkpoint("MENUSHOW shell: the port's own menus (Debug Options > Menus = Retail (preview) draws the retail ones)");

    ShellState& st = g_shell;
    if (!g_shellMaps.empty()) ShellExpandModes(st);
    if (FileExists(SHELL_RETURN_PATH))
    {
        sceIoRemove(SHELL_RETURN_PATH);
        ProfilesLoad();
        if (g_prof.current >= 0 && (size_t)g_prof.current < g_prof.list.size())
        {
            ProfileSelect(g_prof.current);
            ShellEnter(st, SHELL_MAIN, true); st.mainCur = ShellFirstEnabled(ShellMainButtons());
            checkpointf("QUITTOMAIN: back from a match - \"%s\" still logged in, Main menu", g_prof.list[(size_t)g_prof.current].name.c_str());
        }
    }
    {
        const size_t ga = autotest.find("gcauto");
        const bool resumed = GcShellResume();
        if (ga != std::string::npos) g_gcAutoAccept = true;
        if (resumed || ga != std::string::npos)
        {
            ShellEnter(st, SHELL_SP, true);
            for (size_t i = 0; i < ShellSpButtons().size(); ++i) if (ShellSpButtons()[i].tag == "meta") st.spCur = (int)i;
            if (resumed) GcStartGame(g_gc);
            else
            {
                std::string sc = "rep";
                if (autotest.compare(ga + 6, 1, "=") == 0) sc = autotest.substr(ga + 7, 3);
                if (g_gcTemplates.count(sc)) GcStartGame(g_gcTemplates[sc]);
                if (autotest.find("gcresulttest") != std::string::npos)
                {
                    g_gcResult = GcResultView{}; g_gcResult.planet = "geo"; g_gcResult.winner = g_gc.humanTeam;
                    for (int t = 1; t <= 2; ++t) { g_gcResult.battle[t] = t == g_gc.humanTeam ? 100 : 40; g_gcResult.planetRes[t] = t == g_gc.humanTeam ? 60 : 30; }
                    GcPopAll(); UiPush(GcBuildResult()); checkpointf("GCRESULTUI test: result screen pushed");
                }
                if (autotest.find("gccards") != std::string::npos) { for (int k = 0; k < 3 && k < (int)g_gcCatalog.techs.size(); ++k) g_gc.techUsing[g_gc.humanTeam][k] = k + 1; checkpointf("GCBONUSUI test: 3 cards slotted for team %d at the start", g_gc.humanTeam); }
                if (autotest.find("gcsupplies") != std::string::npos)
                {
                    int idx = 0;
                    for (size_t ti = 0; ti < g_gcCatalog.techs.size(); ++ti) if (g_gcCatalog.techs[ti].bonus == "supplies") { idx = (int)ti + 1; break; }
                    g_gc.techUsing[g_gc.humanTeam][0] = idx;
                    checkpointf("GCSUPPLIES test: card slot 0 = tech %d \"%s\" bonus \"%s\" for team %d", idx,
                                idx > 0 ? g_gcCatalog.techs[(size_t)(idx - 1)].name.c_str() : "-",
                                idx > 0 ? g_gcCatalog.techs[(size_t)(idx - 1)].bonus.c_str() : "-", g_gc.humanTeam);
                }
                if (autotest.find("gcscreens") != std::string::npos) { GcLogKeys(); GcLogAllScreens(); }
                if (autotest.find("gcend") != std::string::npos) { g_gc.winner = g_gc.humanTeam; GcOpenTurnOrBattle(); }
                if (autotest.find("gcaitest") != std::string::npos)
                {
                    g_gc.activeTeam = 3 - g_gc.humanTeam;
                    checkpointf("GCAITEST: opening the AI turn display for team %d (human %d) at turn %d", g_gc.activeTeam, g_gc.humanTeam, g_gc.turn);
                    GcOpenTurnOrBattle();
                }
                checkpointf("GALCON4 autotest: new game \"%s\"", sc.c_str());
            }
        }
    }
    uint32_t prevButtons = 0;
    float holdSec = 0.0f, repeatSec = 0.0f, clock = 0.0f;
    uint64_t lastUs = sceKernelGetProcessTimeWide();
    while (true)
    {
        const uint64_t nowUs = sceKernelGetProcessTimeWide();
        const float dt = fminf(0.1f, (float)(nowUs - lastUs) / 1e6f);
        lastUs = nowUs; clock += dt; st.anim += dt;
        st.pulse += st.pulseDir * dt * 0.5f;
        if (st.pulse < 0.4f) { st.pulse = 0.4f; st.pulseDir = 1.0f; }
        if (st.pulse > 1.0f) { st.pulse = 1.0f; st.pulseDir = -1.0f; }

        SceCtrlData pad; sceCtrlPeekBufferPositive(0, &pad, 1); KeepAwakeForTests();
        uint32_t buttons = pad.buttons;
        if (pad.ly < 40) buttons |= SCE_CTRL_UP;
        if (pad.ly > 215) buttons |= SCE_CTRL_DOWN;
        const uint32_t pressed = buttons & ~prevButtons;
        int press = 0;
        if (pressed & SCE_CTRL_UP) press |= 1;
        if (pressed & SCE_CTRL_DOWN) press |= 2;
        if (pressed & SCE_CTRL_CROSS) press |= 4;
        if (pressed & SCE_CTRL_CIRCLE) press |= 8;
        if (pressed & SCE_CTRL_START) press |= 16;
        if (pressed & SCE_CTRL_LTRIGGER) press |= 32;
        if (pressed & SCE_CTRL_RTRIGGER) press |= 64;
        if (buttons & (SCE_CTRL_UP | SCE_CTRL_DOWN))
        {
            holdSec += dt;
            if (holdSec > 0.4f && (repeatSec += dt) >= 0.1f) { repeatSec = 0.0f; press |= (buttons & SCE_CTRL_UP) ? 1 : 2; }
        }
        else { holdSec = 0.0f; repeatSec = 0.0f; }
        prevButtons = buttons;
        std::string shot;
        if (!autotest.empty() && !retailMenus && autotest.find("shellopts") == std::string::npos && autotest.find("gcauto") == std::string::npos) press |= ShellAutotestPress(st, autotest, clock, shot);
        if (autotest.find("gcauto") != std::string::npos && UiIsActive() && st.screen != SHELL_LAUNCHING)
        {
            static float s_next = 1.5f; static int s_shots = 0;
            static int s_walk = 0;
            const bool walking = autotest.find("gcshots") != std::string::npos && s_walk < 15;
            if (clock > s_next)
            {
                s_next = clock + 0.5f;
                UiScreenState* top = UiTop();
                static bool s_cardsIn = false;
                if (!s_cardsIn && autotest.find("gccards") != std::string::npos && top && top->id == UI_SCREEN_GC && top->tag == "battle")
                {
                    s_cardsIn = true;
                    for (int k = 0; k < 3 && k < (int)g_gcCatalog.techs.size(); ++k) g_gc.techUsing[g_gc.humanTeam][k] = k + 1;
                    UiPop(); UiPush(GcBuildBattle()); s_next = clock + 1.0f;
                    checkpointf("GCBONUSUI test: 3 cards slotted for team %d", g_gc.humanTeam);
                    top = nullptr;
                }
                if (top && top->id == UI_SCREEN_GC && s_shots < 8 && !walking && (top->tag == "turn" || top->tag == "galaxy" || top->tag == "ai" || top->tag == "battle" || top->tag == "end" || top->tag == "result") && !IgmActive())
                {
                    shot = "gc_" + top->tag + std::to_string(s_shots++);
                    std::string rows; for (const UiRow& r : top->rows) rows += " [" + r.label + (r.detail.empty() ? "" : " | " + r.detail) + (r.selectable ? "" : " (dim)") + "]";
                    checkpointf("GALCON4 screen %s: \"%s\" / \"%s\"%s", shot.c_str(), top->title.c_str(), top->prompt.c_str(), rows.c_str());
                }
                bool walked = false;
                if (autotest.find("gcshots") != std::string::npos && s_walk < 15 && top && (top->tag == "turn" || top->tag == "galaxy"))
                {
                    const int w = s_walk++;
                    if (w % 2 == 0)
                    {
                        if (w == 0) UiPush(GcBuildUnits()); else if (w == 2) UiPush(GcBuildTech()); else if (w == 4) UiPush(GcBuildOverview());
                        else if (w == 6) UiPush(GcBuildBuild()); else if (w == 8) UiPush(GcBuildMoveFrom());
                        else if (w == 10) { for (const auto& f : g_gc.planetFleet) if (f.second == g_gc.humanTeam) { UiPush(GcBuildMoveTo(f.first)); break; } }
                        else if (w == 12) GcShowSummary();
                        else if (w == 14) UiPush(GcBuildMenu());
                    }
                    walked = true;
                }
                else if (autotest.find("gcshots") != std::string::npos && s_walk <= 15 && top && top->tag != "turn" && top->tag != "galaxy" && top->tag != "battle" && top->tag != "result")
                {
                    static std::string s_shotTag;
                    if (s_shotTag != top->tag) { s_shotTag = top->tag; shot = "gc_" + top->tag.substr(0, top->tag.find(':')); }
                    else UiPop();
                    walked = true;
                }
                static int s_gtick = -1;
                if (!walked && autotest.find("gcshots") != std::string::npos && s_walk >= 12 && s_gtick < 20 && top && top->tag == "galaxy")
                {
                    ++s_gtick; walked = true;
                    if (s_gtick == 0) { GalSetZoom(0); }
                    else if (s_gtick == 5) { shot = "gc_gal_wide"; }
                    else if (s_gtick == 6) { GalSetZoom(1); }
                    else if (s_gtick == 11) { shot = "gc_gal_normal"; GcGalaxyHudShotNote(); }
                    else if (s_gtick == 12) { GalSetZoom(2); GalMoveCameraTo(g_gal.selected + "_camera"); }
                    else if (s_gtick == 17) { shot = "gc_gal_focus"; }
                    else if (s_gtick == 18) { GalSetZoom(1); GalMoveCameraTo(g_gal.selected); }
                }
                const std::string key = (walked || GcCancelProofOn()) ? std::string() : GcAutotestPick();
                top = UiTop();
                if (!key.empty() && top)
                    for (size_t i = 0; i < top->rows.size(); ++i)
                        if (top->rows[i].key == key) { g_uiPendingAction = UI_ACT_GC; g_uiPendingRow = (int)i; break; }
            }
        }
        if (autotest.find("shellopts") != std::string::npos)
        {
            static int s_so = 0;
            if (s_so == 0 && clock > 2.0f) { ShellEnter(st, SHELL_MAIN, true); s_so = 1; }
            else if (s_so == 1 && clock > 3.0f) { UiPush(UiBuildOptionsTop(true)); s_so = 2; }
            else if (s_so == 2 && clock > 4.0f) { shot = "shellopts_top"; s_so = 3; }
            else if (s_so == 3 && clock > 5.0f) { UiPush(UiBuildDebugOptions(false, false, false)); s_so = 4; }
            else if (s_so == 4 && clock > 6.0f) { shot = "shellopts_debug"; s_so = 5; checkpoint("SETTINGS proof: both shots taken"); }
        }
        if (IgmFrame(buttons)) {}
        else if (retailMenus)
        {
            glViewport(0, 0, SCREEN_W, SCREEN_H);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            IfUiFrame(dt, buttons);
            if (pressed & SCE_CTRL_SELECT) { retailMenus = false; g_optRetailMenus = false; SaveDebugOptions();   checkpoint("MENUSHOW shell: SELECT - back to the port's own menus (dev tooling, not retail)"); }
        }
        else if (UiIsActive())
        {
            g_uiOpenAnimSec += dt;
            const UiScreenState* top0 = UiTop();
            const bool galaxyTop = top0 && top0->id == UI_SCREEN_GC && top0->tag == "galaxy";
            const bool aiTop = top0 && top0->id == UI_SCREEN_GC && top0->tag == "ai";
            const bool buyTop = GcBuyFrameTop();
            uint32_t uiPressed = pressed, uiButtons = buttons;
            if (autotest.find("profui") != std::string::npos) { const uint32_t inj = ProfileUiAutotest(clock, shot); uiPressed |= inj; uiButtons |= inj; }
            { const uint32_t inj = GcCancelProofFrame(clock); uiPressed |= inj; uiButtons |= inj; }
            if (autotest.find("menusnd") != std::string::npos && top0 && top0->id == UI_SCREEN_GC && top0->tag == "profiles")
            {
                static float s_profSec = 0.0f; static bool s_picked = false;
                s_profSec += dt;
                if (!s_picked && s_profSec > 1.0f)
                {
                    s_picked = true;
                    uiPressed |= SCE_CTRL_CROSS; uiButtons |= SCE_CTRL_CROSS;
                    checkpointf("MENUSND rig: CROSS on the profile list (row %d of %u)", g_profUi.listCur, (unsigned)g_prof.list.size());
                }
            }
            if (autotest.find("gcloadscr2") != std::string::npos && !g_lsPressUs && top0 && top0->id == UI_SCREEN_GC && top0->tag == "root")
            {
                static float s_rootSec = 0.0f; s_rootSec += dt;
                if (s_rootSec > 1.0f)
                {
                    UiScreenState* gr = UiTop();
                    int row = -1;
                    for (size_t i = 0; gr && i < gr->rows.size(); ++i) if (gr->rows[i].key == "new:rep") row = (int)i;
                    if (row >= 0)
                    {
                        gr->cursor = row;
                        g_lsPressUs = PerfRealUs();
                        uiPressed |= SCE_CTRL_CROSS; uiButtons |= SCE_CTRL_CROSS;
                        checkpointf("GCLOADSCR: scenario row %d \"%s\" accepted (CROSS through UiHandleInput)", row, gr->rows[(size_t)row].label.c_str());
                    }
                }
            }
            if (buyTop) GcBuyInput(pad, pressed);
            else if (galaxyTop) GcGalaxyInput(pad, uiPressed);
            else if (aiTop) GcAiShowTick(dt, pressed);
            else if (GcBattleAnnounceShown()) GcBattleAnnounceInput(uiPressed);
            else if (top0 && top0->id == UI_SCREEN_GC && top0->tag == "battle" && g_gcBattleStage == 1 && !GcCardOld() && GcBattleNoCards(top0) && !GcCardHoldActive())
            {
                for (size_t i = 0; i < top0->rows.size(); ++i) if (top0->rows[i].key == "card:-1") { g_uiPendingAction = UI_ACT_GC; g_uiPendingRow = (int)i; break; }
                checkpointf("GCBONUSUI no usable card - the card screen auto-skips (retail Next())");
            }
            else if (GcCardShown()) GcCardInput(uiPressed);
            else if (ProfileUiShown()) ProfileUiInput(uiPressed);
            else UiHandleInput(uiButtons, uiButtons & ~uiPressed);
            if (g_uiPendingAction != UI_ACT_NONE)
            {
                if (g_uiPendingAction == UI_ACT_OPEN_DEBUG) UiPush(UiBuildDebugOptions(false, false, false));
                else if (g_uiPendingAction == UI_ACT_GC)
                {
                    const std::string m = GcShellAction(g_uiPendingRow);
                    if (!m.empty()) { st.playlist.assign(1, std::string("_remove_all_")); st.playlist.push_back(m); st.screen = SHELL_LAUNCHING; st.launchSec = 0.0f; }
                }
                else HandleSettingsAction(g_uiPendingAction);
                g_uiPendingAction = UI_ACT_NONE;
            }
            if (GcCardHoldActive())
            {
                std::string m;
                if (GcCardHoldTick(dt, m) && !m.empty()) { st.playlist.assign(1, std::string("_remove_all_")); st.playlist.push_back(m); st.screen = SHELL_LAUNCHING; st.launchSec = 0.0f; }
            }
            if (g_shellRequest != 0)
            {
                if (g_shellRequest == 1) { ShellEnter(st, SHELL_MAIN, true, false); st.mainCur = ShellFirstEnabled(ShellMainButtons()); }
                else if (g_shellRequest == 2) ShellEnter(st, SHELL_CAMPAIGN, true, false);
                g_shellRequest = 0;
            }
            const UiScreenState* topD = UiTop();
            const bool buyShown = topD && topD->id == UI_SCREEN_GC && (topD->tag == "units" || topD->tag == "tech" || topD->tag == "techreplace");
            if (buyShown) { GcBuyFrameTop(); GcBuyDraw(dt); }
            else if (GcCardShown()) { GcCardDraw(dt); GcCardHud(); }
            else if (GcGalaxyShown()) { GalDraw(dt); if (UiTop() && UiTop()->tag == "galaxy") GcGalaxyHud(); else if (UiTop() && UiTop()->tag == "ai") GcAiHud(); else if (GcResultShown()) GcResultDraw(); else if (GcBattleAnnounceShown()) GcBattleAnnounceHud(); else if (GcSummaryShown()) GcSummaryDraw(); }
            else ShellDraw(st);
            if (ProfileUiShown()) ProfileUiDraw();
            else if (!GcCardShown() && !GcResultShown() && !GcBattleAnnounceShown() && !GcSummaryShown() && !(topD && topD->id == UI_SCREEN_GC && (topD->tag == "galaxy" || topD->tag == "ai" || topD->tag == "units" || topD->tag == "tech"))) UiDraw((float)SCREEN_W, (float)SCREEN_H);
        }
        else
        {
            ShellInput(st, press);
            ShellDraw(st);
        }
        if (!shot.empty()) SaveScreenshotTGA(shot);
        if (!g_shotRequest.empty()) { SaveScreenshotTGA(g_shotRequest); g_shotRequest.clear(); }
        if (g_lsMem) LoadScreenStop();
        vglSwapBuffers(GL_FALSE);
        if (g_lsMem) LoadScreenFree();
        if (!musicStarted) { musicStarted = true; if (g_streamingThreadId >= 0) sceKernelStartThread(g_streamingThreadId, 0, nullptr); }

        if (st.screen == SHELL_LAUNCHING && (st.launchSec += dt) > 0.3f)
        {
            std::vector<std::string> missions(st.playlist.begin() + 1, st.playlist.end());
            WriteLaunchFile(missions);
            checkpointf("M480 shell: launching %s (%u in the playlist)", missions.empty() ? "?" : missions[0].c_str(), (unsigned)missions.size());
            if (kShellLaunchInProcess)
            {
                ShellTeardownForMission();
                return SHELL_LAUNCH_IN_PROCESS;
            }
            RelaunchApp("shell -> mission (clean heap)");
        }
    }
    return 0;
}

struct SoldierCamSection {
    const char* name;
    float trackCenterY;
    float offLateral;
    float offHeight;
    float offBack;
    float tiltDeg;
    float blendTime;
};
static const SoldierCamSection kSoldierCam[] = {
    { "STAND",         1.8f,  0.0f,  0.00f, 3.2f, 10.0f, 0.00f },
    { "STANDZOOM",     1.8f,  0.4f,  0.05f, 2.8f,  3.5f, 0.00f },
    { "CROUCH",        1.3f,  0.0f,  0.15f, 3.0f, 10.0f, 0.75f },
    { "CROUCHZOOM",    1.3f,  0.4f,  0.20f, 2.8f,  3.5f, 0.00f },
    { "PRONE",         0.5f,  0.0f,  0.00f, 3.0f,  5.0f, 1.00f },
    { "PRONEZOOM",     0.5f,  0.4f,  0.20f, 2.8f,  3.5f, 0.00f },
    { "SPRINT",        1.8f,  0.0f,  0.00f, 4.0f, 10.0f, 0.75f },
};
enum { CAMSEC_STAND = 0, CAMSEC_STANDZOOM, CAMSEC_CROUCH, CAMSEC_CROUCHZOOM,
       CAMSEC_PRONE, CAMSEC_PRONEZOOM, CAMSEC_SPRINT };

