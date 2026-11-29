
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "iface_tree_impl.h"

struct Iface0Call
{
    int count = 0;
    std::map<std::string, int> callers;
    std::string firstSite;
};

static std::map<std::string, Iface0Call> g_iface0Calls;
static std::map<std::string, int> g_iface0Loaded;
static std::string g_iface0Chunk;
static Level* g_iface0Lvl = nullptr;
static Level* g_iface0Common = nullptr;
static lua_State* g_iface0L = nullptr;

static std::string Iface0Base(const char* p)
{
    if (p == nullptr) return "?";
    std::string s(p);
    while (!s.empty() && (s[0] == '@' || s[0] == '=')) s.erase(s.begin());
    const size_t slash = s.find_last_of("\\/");
    if (slash != std::string::npos) s = s.substr(slash + 1);
    const size_t dot = s.find_last_of('.');
    if (dot != std::string::npos && dot > 0) s = s.substr(0, dot);
    return s.empty() ? std::string("?") : s;
}

static void Iface0Log(const char* fmt, ...)
{
    char line[512];
    va_list ap; va_start(ap, fmt); vsnprintf(line, sizeof line, fmt, ap); va_end(ap);
    checkpoint(line);
    fprintf(stderr, "%s\n", line);
    fflush(nullptr);
}

static int Iface0AnyIndex(lua_State* L);
static int Iface0AnyIndex(lua_State* L) { lua_pushvalue(L, lua_upvalueindex(1)); return 1; }
static int Iface0AnyOp(lua_State* L) { lua_pushvalue(L, lua_upvalueindex(1)); return 1; }
static int Iface0AnyNoop(lua_State* L) { return 0; }
static int Iface0AnyToString(lua_State* L) { lua_pushstring(L, "<iface0-stub>"); return 1; }

static bool g_iface0TraceReads = false;

static int Iface0LogIndex(lua_State* L)
{
    const char* raw = lua_tostring(L, 2);
    const std::string name = (raw != nullptr) ? raw : "?";
    lua_Debug ar;
    std::string caller = g_iface0Chunk.empty() ? std::string("?") : g_iface0Chunk;
    int line = 0;
    if (lua_getstack(L, 1, &ar) && lua_getinfo(L, "Sl", &ar))
    {

        const std::string src = Iface0Base(ar.source);
        if (!src.empty() && src != "(none)" && src != "?" && src != "[string") caller = src;
        line = ar.currentline;
    }
    Iface0Call& c = g_iface0Calls[name];
    c.count++;
    c.callers[caller]++;
    if (c.firstSite.empty())
    {
        char site[160];
        snprintf(site, sizeof site, "%s:%d", caller.c_str(), line);
        c.firstSite = site;
    }
    if (g_iface0TraceReads)
        Iface0Log("IFACE1 READ \"%s\" from %s", name.c_str(), caller.c_str());
    lua_pushvalue(L, lua_upvalueindex(1));
    return 1;
}

static bool g_ifConsoleScripts = false;

static const char* g_ifaceShellPlatform = "PS2";

static void Iface0SetConsoleScripts(bool on)
{
    g_ifConsoleScripts = on;
    g_ifaceShellPlatform = on ? "PS2" : "PC";
}

static bool Iface0LoadConsoleSource(const char* name)
{
    static const char* const kDirs[] = { "ux0:data/swbf2/BF2_ModTools/assets/Shell/scripts/",
                                         "ux0:data/swbf2/BF2_ModTools/data/Common/scripts/" };
    char path[512];
    for (size_t d = 0; d < sizeof(kDirs) / sizeof(kDirs[0]); ++d)
    {
        snprintf(path, sizeof path, "%s%s.lua", kDirs[d], name);
        FILE* f = fopen(path, "rb");
        if (f == nullptr) continue;
        std::string text;
        char buf[8192];
        size_t n = 0;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
        fclose(f);
        if (text.empty()) continue;
        g_iface0Loaded[name]++;
        const std::string chunk = std::string("=") + name;
        const std::string prev = g_iface0Chunk;
        g_iface0Chunk = name;
        int rc = luaL_loadbuffer(g_iface0L, text.c_str(), text.size(), chunk.c_str());
        if (rc == 0) rc = lua_pcall(g_iface0L, 0, 0, 0);
        if (rc != 0)
        {
            checkpointf("IFACE3 console script \"%s\" stopped: %s", path,
                        lua_isstring(g_iface0L, -1) ? lua_tostring(g_iface0L, -1) : "(no message)");
            lua_pop(g_iface0L, 1);
        }
        else checkpointf("IFACE3 console script: \"%s\" (%u byte(s) of source)", name, (unsigned)text.size());
        g_iface0Chunk = prev;
        if (rc == 0) return true;
        g_iface0Loaded.erase(name);
        return false;
    }
    return false;
}

static bool Iface0LoadScript(const char* name)
{
    if (g_iface0L == nullptr || name == nullptr || name[0] == 0) return false;
    std::map<std::string, int>::iterator seen = g_iface0Loaded.find(name);
    if (seen != g_iface0Loaded.end()) { return true; }
    if (g_ifConsoleScripts && Iface0LoadConsoleSource(name)) return true;

    const Script* sc = nullptr;
    if (g_iface0Lvl != nullptr) sc = g_iface0Lvl->GetScript(String(name));
    if (sc == nullptr && g_iface0Common != nullptr)
    {
        sc = g_iface0Common->GetScript(String(name));
        if (sc == nullptr)
        {
            std::string lower(name);
            for (size_t i = 0; i < lower.size(); ++i) lower[i] = (char)tolower((unsigned char)lower[i]);
            sc = g_iface0Common->GetScript(String(lower.c_str()));
        }
    }
    if (sc == nullptr) { checkpointf("IFACE1 script \"%s\" is not in shell.lvl or common.lvl", name); return false; }
    const uint8_t* data = nullptr; size_t size = 0;
    if (!sc->GetData(data, size) || data == nullptr || size == 0)
    { checkpointf("IFACE1 script \"%s\" has no data", name); return false; }
    g_iface0Loaded[name]++;
    const std::string chunk = std::string("=") + name;
    const std::string prev = g_iface0Chunk;
    g_iface0Chunk = name;
    int rc = luaL_loadbuffer(g_iface0L, (const char*)data, size, chunk.c_str());
    if (rc == 0) rc = lua_pcall(g_iface0L, 0, 0, 0);
    if (rc != 0)
    {
        checkpointf("IFACE1 load \"%s\" stopped: %s", name,
                    lua_isstring(g_iface0L, -1) ? lua_tostring(g_iface0L, -1) : "(no message)");
        lua_pop(g_iface0L, 1);
    }
    g_iface0Chunk = prev;
    return rc == 0;
}

static int Iface0DoFile(lua_State* L)
{
    const char* n = lua_tostring(L, 1);
    if (n != nullptr) Iface0LoadScript(n);
    return 0;
}

static int Iface0GetPlatform(lua_State* L) { lua_pushstring(L, g_ifaceShellPlatform); return 1; }
static int Iface0GetOnlineService(lua_State* L) { lua_pushstring(L, "None"); return 1; }
static int Iface0GetLanguage(lua_State* L) { lua_pushstring(L, "english"); lua_pushnumber(L, 0); return 2; }
static int Iface0IsPAL(lua_State* L) { lua_pushnumber(L, 0); return 1; }

static int Iface0Trace(lua_State* L)
{
    char out[768];
    int frames = 0;
    out[0] = 0;
    lua_Debug ar;
    for (int lvl = 1; lvl < 8 && lua_getstack(L, lvl, &ar); ++lvl)
    {
        ++frames;
        if (!lua_getinfo(L, "Sln", &ar)) continue;
        char part[160];
        snprintf(part, sizeof part, " <- %s:%d%s%s", ar.source ? ar.source : "?",
                 ar.currentline, ar.name ? " " : "", ar.name ? ar.name : "");
        if (strlen(out) + strlen(part) < sizeof out - 1) strcat(out, part);
    }
    const char* msg = lua_isstring(L, 1) ? lua_tostring(L, 1) : "(no message)";
    char full[1024];
    snprintf(full, sizeof full, "%s [%d frame(s)%s]", msg, frames, out);
    lua_pushstring(L, full);
    return 1;
}

static const char* Iface0TypeOf(const char* name)
{
    if (g_iface0L == nullptr) return "?";
    lua_getglobal(g_iface0L, name);
    const char* t = lua_typename(g_iface0L, lua_type(g_iface0L, -1));
    lua_pop(g_iface0L, 1);
    return t;
}

static std::string g_ifLastCalls;
static void Iface0CallHook(lua_State* L, lua_Debug* ar)
{
    if (ar == nullptr || ar->event != LUA_HOOKCALL) return;
    lua_Debug a;
    std::string f = "?";
    int def = -1;
    if (lua_getstack(L, 1, &a) && lua_getinfo(L, "Sn", &a))
    {
        if (a.name != nullptr) f = a.name;
        def = a.linedefined;
    }
    char part[160];
    snprintf(part, sizeof part, "%s:%d ", f.c_str(), def);
    g_ifLastCalls += part;
    if (g_ifLastCalls.size() > 500) g_ifLastCalls.erase(0, g_ifLastCalls.size() - 300);
}

static void Iface0ScreenMethod(const char* screen, const char* method, bool hasArg, double argValue)
{
    if (g_iface0L == nullptr) return;
    const std::string prev = g_iface0Chunk;
    g_iface0Chunk = screen;
    lua_getglobal(g_iface0L, screen);
    if (!lua_istable(g_iface0L, -1))
    {
        Iface0Log("IFACE1 %s:%s - no screen table \"%s\"", screen, method, screen);
        lua_pop(g_iface0L, 1); g_iface0Chunk = prev; return;
    }
    lua_pushcfunction(g_iface0L, Iface0Trace);
    const int errIdx = lua_gettop(g_iface0L);
    lua_pushstring(g_iface0L, method);
    lua_gettable(g_iface0L, -3);
    if (!lua_isfunction(g_iface0L, -1))
    {
        Iface0Log("IFACE1 %s:%s - not a function (%s)", screen, method, lua_typename(g_iface0L, lua_type(g_iface0L, -1)));
        lua_pop(g_iface0L, 3); g_iface0Chunk = prev; return;
    }
    lua_pushvalue(g_iface0L, -3);
    const int nargs = hasArg ? 2 : 1;
    if (hasArg) lua_pushnumber(g_iface0L, (lua_Number)argValue);
    const int rc = lua_pcall(g_iface0L, nargs, 0, errIdx);
    if (rc != 0)
    {
        Iface0Log("IFACE1 %s:%s error: %s", screen, method,
                  lua_isstring(g_iface0L, -1) ? lua_tostring(g_iface0L, -1) : "(no message)");
        Iface0Log("IFACE1 %s:%s last calls: ...%s", screen, method,
                  g_ifLastCalls.size() > 200 ? g_ifLastCalls.c_str() + (g_ifLastCalls.size() - 200) : g_ifLastCalls.c_str());
        lua_pop(g_iface0L, 1);
    }
    else
    {
        Iface0Log("IFACE1 %s:%s ok", screen, method);
    }
    lua_pop(g_iface0L, 2);
    g_iface0Chunk = prev;
}

static void Iface0Report(const char* phase)
{
    std::vector<std::pair<std::string, const Iface0Call*>> rows;
    int total = 0;
    for (std::map<std::string, Iface0Call>::const_iterator it = g_iface0Calls.begin(); it != g_iface0Calls.end(); ++it)
    { rows.push_back(std::make_pair(it->first, &it->second)); total += it->second.count; }
    std::stable_sort(rows.begin(), rows.end(),
                     [](const std::pair<std::string, const Iface0Call*>& a,
                        const std::pair<std::string, const Iface0Call*>& b) { return a.second->count > b.second->count; });
    Iface0Log("IFACE1 census %s: %u distinct unbound name(s), %d call(s), %u script(s) loaded",
              phase, (unsigned)rows.size(), total, (unsigned)g_iface0Loaded.size());
    for (size_t i = 0; i < rows.size(); ++i)
    {
        std::vector<std::pair<std::string, int>> who(rows[i].second->callers.begin(), rows[i].second->callers.end());
        std::stable_sort(who.begin(), who.end(),
                         [](const std::pair<std::string, int>& a, const std::pair<std::string, int>& b) { return a.second > b.second; });
        std::string list;
        for (size_t k = 0; k < who.size() && k < 4; ++k)
        {
            char part[96]; snprintf(part, sizeof part, "%s(%d)", who[k].first.c_str(), who[k].second);
            if (!list.empty()) list += " ";
            list += part;
        }
        if (who.size() > 4) { char more[32]; snprintf(more, sizeof more, " +%u", (unsigned)(who.size() - 4)); list += more; }
        Iface0Log("IFACE1 UNBOUND \"%s\" x%d first %s from %s", rows[i].first.c_str(), rows[i].second->count,
                  rows[i].second->firstSite.c_str(), list.c_str());
    }
}

static void IfNodeLine(const IfNode* n, int depth, int& budget)
{
    if (budget <= 0) return;
    --budget;
    std::string extra;
    char buf[320];
    if (n->kind == IFK_TEXT || n->kind == IFK_FLASHYTEXT)
    {
        snprintf(buf, sizeof buf, " key=\"%s\" text=\"%s\"%s font=%s(%d) box=%.0fx%.0f align=%s/%s scale=%.2fx%.2f",
                 n->textKey.c_str(), n->text.c_str(), n->textResolved ? "" : " UNRESOLVED",
                 n->font.c_str(), n->fontHeight, n->textw, n->texth,
                 n->halign.c_str(), n->valign.c_str(), n->scaleX, n->scaleY);
        extra = buf;
    }
    else if (n->kind == IFK_IMAGE || n->kind == IFK_MASKIMAGE)
    {
        snprintf(buf, sizeof buf, " rect=(%.1f,%.1f,%.1f,%.1f) uv=(%.3f,%.3f,%.3f,%.3f) tex=\"%s\"%s",
                 n->l, n->t, n->r, n->b, n->uvsL, n->uvsT, n->uvsR, n->uvsB, n->texture.c_str(),
                 n->maskTexture.empty() ? "" : (" mask=\"" + n->maskTexture + "\"").c_str());
        extra = buf;
    }
    else if (n->kind == IFK_BORDER)
    {
        snprintf(buf, sizeof buf, " rect=(%.1f,%.1f,%.1f,%.1f) border=%.1fx%.1f uvw=%.2fx%.2f tex=\"%s\"",
                 n->l, n->t, n->r, n->b, n->bw, n->bh, n->uvsW, n->uvsH, n->texture.c_str());
        extra = buf;
    }
    else if (n->kind == IFK_MODEL)
    {
        snprintf(buf, sizeof buf, " model=\"%s\" scale=%.2f depth=%.2f q=(%.2f,%.2f,%.2f,%.2f)",
                 n->model.c_str(), n->modelScale, n->modelDepth, n->qs, n->qx, n->qy, n->qz);
        extra = buf;
    }
    Iface0Log("IFACE1 OBJ %*s%-10s \"%s\" pos=(%.1f,%.1f,%.1f) srel=(%.3f,%.3f) safe=%d a=%u z=%u vis=%d en=%d rgb=(%u,%u,%u)%s",
              depth * 2, "", IfKindName(n->kind), n->name.c_str(), n->x, n->y, n->z, n->srelX, n->srelY,
              n->useSafeZone ? 1 : 0, (unsigned)n->alpha, (unsigned)n->zorder, n->visible ? 1 : 0,
              n->enabled ? 1 : 0, (unsigned)n->cr, (unsigned)n->cg, (unsigned)n->cb, extra.c_str());
    for (size_t i = 0; i < n->children.size(); ++i) IfNodeLine(n->children[i], depth + 1, budget);
}

static int IfCountNodes(const IfNode* n)
{
    int c = 1;
    for (size_t i = 0; i < n->children.size(); ++i) c += IfCountNodes(n->children[i]);
    return c;
}

static std::string g_iface0ScreenFilter = "ifs_start,ifs_main";

static void IfTreeReport(const char* phase)
{
    std::map<std::string, int> byKind;
    int total = 0;
    int textNodes = 0, textWithKey = 0, textResolved = 0;
    for (size_t i = 0; i < g_ifNodes.size(); ++i)
    {
        byKind[IfKindName(g_ifNodes[i]->kind)]++;
        total++;
        if (IfIsText(g_ifNodes[i]))
        {
            ++textNodes;
            if (!g_ifNodes[i]->textKey.empty()) ++textWithKey;
            if (g_ifNodes[i]->textResolved) ++textResolved;
        }
    }
    std::string kinds;
    for (std::map<std::string, int>::const_iterator it = byKind.begin(); it != byKind.end(); ++it)
    {
        char part[64]; snprintf(part, sizeof part, "%s=%d ", it->first.c_str(), it->second);
        kinds += part;
    }
    Iface0Log("IFACE1 tree %s: %u screen(s), %d element(s) {%s}", phase, (unsigned)g_ifScreens.size(), total, kinds.c_str());
    Iface0Log("IFACE1 text %s: %d text element(s), %d with a key, %d resolved from the shipped loc table",
              phase, textNodes, textWithKey, textResolved);
    for (size_t s = 0; s < g_ifScreens.size(); ++s)
    {
        const IfScreenState& scr = g_ifScreens[s];
        int n = 0;
        for (size_t g = 0; g < scr.groups.size(); ++g) n += IfCountNodes(scr.groups[g]);
        Iface0Log("IFACE1 screen \"%s\" viewport %d: %u top-level group(s), %d node(s), onScreen=%d",
                  scr.name.c_str(), scr.viewport, (unsigned)scr.groups.size(), n, scr.onScreen ? 1 : 0);
        const std::string filterList = "," + g_iface0ScreenFilter + ",";
        const bool wanted = g_iface0ScreenFilter.empty() || filterList.find("," + scr.name + ",") != std::string::npos;
        if (!scr.name.empty() && wanted)
        {
            int budget = 400;
            for (size_t g = 0; g < scr.groups.size(); ++g) IfNodeLine(scr.groups[g], 1, budget);
            if (budget <= 0) Iface0Log("IFACE1 screen \"%s\": tree print truncated at 400 lines", scr.name.c_str());
        }
    }
    Iface0Log("IFACE1 current screen: %s, stack %u, popup %d, errorbox %d, %u element name(s) in the search list",
              (g_ifCurScreen >= 0 && (size_t)g_ifCurScreen < g_ifScreens.size()) ? g_ifScreens[(size_t)g_ifCurScreen].name.c_str() : "(none)",
              (unsigned)g_ifScreenStack.size(), g_ifPopupOpen ? 1 : 0, g_ifErrorOpen ? 1 : 0, (unsigned)g_ifByName.size());
}

static void RunShellLuaProbe(bool bSkipEntryPoints = false)
{
    static bool s_done = false;
    if (s_done) return;
    s_done = true;
    Iface0Log("IFACE1 step: opening shell.lvl + common.lvl");
    const std::string path = std::string(GAME_DATA_ROOT) + "shell.lvl";
    const std::string commonPath = std::string(GAME_DATA_ROOT) + "common.lvl";
    try { g_iface0Lvl = Level::FromFile(String(path.c_str())); } catch (...) { g_iface0Lvl = nullptr; }
    try { g_iface0Common = Level::FromFile(String(commonPath.c_str())); } catch (...) { g_iface0Common = nullptr; }
    Iface0Log("IFACE1 step: levels opened (shell %s, common %s)",
              g_iface0Lvl ? "ok" : "FAILED", g_iface0Common ? "ok" : "FAILED");
    if (g_iface0Lvl == nullptr)
    {
        checkpointf("IFACE1 shell.lvl could not be opened (%s) - nothing measured", path.c_str());
        return;
    }
    g_iface0L = lua_open();
    if (g_iface0L == nullptr) { checkpoint("IFACE1 lua_open() failed"); return; }

    luaopen_base(g_iface0L);
    luaopen_table(g_iface0L);
    luaopen_string(g_iface0L);
    luaopen_math(g_iface0L);
    Iface0Log("IFACE1 step: lua state up (base/table/string/math open)");

    lua_newtable(g_iface0L);
    const int anyIdx = lua_gettop(g_iface0L);
    lua_newtable(g_iface0L);
    lua_pushstring(g_iface0L, "__index");
    lua_pushvalue(g_iface0L, anyIdx); lua_pushcclosure(g_iface0L, Iface0AnyIndex, 1); lua_settable(g_iface0L, -3);
    lua_pushstring(g_iface0L, "__newindex"); lua_pushcfunction(g_iface0L, Iface0AnyNoop); lua_settable(g_iface0L, -3);
    lua_pushstring(g_iface0L, "__tostring"); lua_pushcfunction(g_iface0L, Iface0AnyToString); lua_settable(g_iface0L, -3);
    for (const char* op : { "__call", "__add", "__sub", "__mul", "__div", "__mod", "__pow", "__unm",
                            "__concat", "__eq", "__lt", "__le" })
    {
        lua_pushstring(g_iface0L, op);
        lua_pushvalue(g_iface0L, anyIdx); lua_pushcclosure(g_iface0L, Iface0AnyOp, 1);
        lua_settable(g_iface0L, -3);
    }
    lua_setmetatable(g_iface0L, anyIdx);
    lua_pushvalue(g_iface0L, anyIdx);
    lua_setglobal(g_iface0L, "__iface0_stub");
    lua_settop(g_iface0L, 0);

    lua_pushvalue(g_iface0L, LUA_GLOBALSINDEX);
    lua_newtable(g_iface0L);
    lua_pushstring(g_iface0L, "__index");
    lua_getglobal(g_iface0L, "__iface0_stub"); lua_pushcclosure(g_iface0L, Iface0LogIndex, 1);
    lua_settable(g_iface0L, -3);
    lua_setmetatable(g_iface0L, -2);
    lua_settop(g_iface0L, 0);

    {
        struct { const char* name; bool value; } boot[] = {
            { "gMovieAttractMode", true },
            { "gDemoBuild", false }, { "gDemoHasMP", false }, { "gDemoHasSplitscreen", false },
            { "gDemoHost", false }, { "gXBox_DVDDemo", false }, { "gE3Demo", false },
            { "gNoControllerChanges", false }, { "gNoNewProfiles", false }, { "gFinalBuild", false },
        };
        for (size_t i = 0; i < sizeof(boot) / sizeof(boot[0]); ++i)
        {
            lua_pushstring(g_iface0L, boot[i].name);
            lua_pushboolean(g_iface0L, boot[i].value);
            lua_settable(g_iface0L, LUA_GLOBALSINDEX);
        }
        Iface0Log("IFACE1 step: shell boot globals set (T1d ShellLoop::Init: attract true, demo/final flags false)");
    }

    lua_register(g_iface0L, "ScriptCB_DoFile", Iface0DoFile);
    lua_register(g_iface0L, "ScriptCB_GetPlatform", Iface0GetPlatform);
    lua_register(g_iface0L, "ScriptCB_GetOnlineService", Iface0GetOnlineService);
    lua_register(g_iface0L, "ScriptCB_GetLanguage", Iface0GetLanguage);
    lua_register(g_iface0L, "ScriptCB_IsPAL", Iface0IsPAL);
    IfInstallCallbacks(g_iface0L);
    Iface0Log("IFACE1 step: %u engine callback(s) bound (IF object tree + the shell's own queries)",
              (unsigned)g_ifBindCount);

    for (const char* s : { "shell_interface", "ifs_start", "ifs_main" })
        Iface0LoadScript(s);
    Iface0Log("IFACE1 step: screens loaded (%u), %u screen object(s) created", (unsigned)g_iface0Loaded.size(),
              (unsigned)g_ifScreens.size());
    Iface0Report("after the load");
    IfTreeReport("after the load");
    {

        const char* names[] = { "gIFShellScreenTemplate_fnEnter", "gIFShellScreenTemplate_fnUpdate",
                                "gIFShellScreenTemplate_CommonUpdate", "AnimationMgr_AddAnimation",
                                "gHelptext_fnMoveIcon", "IFObj_fnSetVis", "IFText_fnSetString",
                                "gShellAnimTime", "gCurAnimationList", "gCurScreenStr",
                                "ifs_start", "ifs_main" };
        std::string types;
        for (const char* n : names) { types += n; types += "="; types += Iface0TypeOf(n); types += " "; }
        Iface0Log("IFACE1 shell library types: %s", types.c_str());
    }

    if (!bSkipEntryPoints)
    {
    lua_sethook(g_iface0L, Iface0CallHook, LUA_MASKCALL, 0);
    g_iface0TraceReads = true;
    Iface0Log("IFACE1 step: ifs_start:Enter/Update");
    Iface0ScreenMethod("ifs_start", "Enter", true, 1.0);
    Iface0ScreenMethod("ifs_start", "Update", true, 1.0 / 30.0);
    IfTreeReport("after ifs_start");
    Iface0Log("IFACE1 step: ifs_main:Enter/Update");
    Iface0ScreenMethod("ifs_main", "Enter", true, 1.0);
    Iface0ScreenMethod("ifs_main", "Update", true, 1.0 / 30.0);
    Iface0Report("after the entry points");
    IfTreeReport("after ifs_main");
    }
    else Iface0Log("IFACE1 step: entry points skipped - the IFACE3 driver runs them (real bindings)");

    if (!g_ifWantedLoc.empty())
    {
        std::vector<std::string> keys(g_ifWantedLoc.begin(), g_ifWantedLoc.end());
        LoadLocalizedStrings(keys);
        int resolved = 0, keyed = 0;
        for (size_t i = 0; i < g_ifNodes.size(); ++i)
        {
            IfNode* n = g_ifNodes[i];
            if (!IfIsText(n) || n->textKey.empty()) continue;
            ++keyed;
            std::map<std::string, std::string>::const_iterator it = g_loc.find(n->textKey);
            if (it != g_loc.end() && !it->second.empty())
            {
                n->text = it->second;
                n->textResolved = true;
                ++resolved;
            }
        }
        Iface0Log("IFACE1 text: %u key(s) requested from core.lvl, %d of %d keyed element(s) resolved",
                  (unsigned)keys.size(), resolved, keyed);
        IfTreeReport("after the loc pass");
    }

    Iface0Log("IFACE1 done: %u element(s), %u screen(s), %u script(s)", (unsigned)g_ifNodes.size(),
              (unsigned)g_ifScreens.size(), (unsigned)g_iface0Loaded.size());

    g_iface0Lvl = nullptr;
    g_iface0Common = nullptr;
}
