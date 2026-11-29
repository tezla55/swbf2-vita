
static bool g_ifUiOn = false;
static bool g_ifProfileOldDbg = false;
static bool g_ifProfileImeDbg = false;
static bool g_ifUiEntered = false;
static std::string g_ifUiScope;
static float g_ifUiTime = 0.0f;
static int g_ifUiFrames = 0;
static int g_ifUiShotIndex = 0;

struct IfUiCensus
{
    int frames = 0;
    int elements = 0;
    int drawn = 0;
    int texts = 0, images = 0, borders = 0, backgrounds = 0, modelsSkipped = 0, hidden = 0, noTexture = 0;
    int wrapNeeded = 0;
};
static IfUiCensus g_ifUiCensus;
static IfUiCensus g_ifUiScreenCensus;

enum IfUiEventKind { IFUI_EV_EXIT = 0, IFUI_EV_ENTER = 1 };
struct IfUiEvent { int kind; std::string screen; bool arg; };
static std::vector<IfUiEvent> g_ifUiEvents;

struct IfUiStep { float t; int press; std::string shot; std::string call; };
static std::vector<IfUiStep> g_ifUiScript;
static size_t g_ifUiScriptNext = 0;
enum { IFUI_P_UP = 1, IFUI_P_DOWN = 2, IFUI_P_ACCEPT = 4, IFUI_P_BACK = 8, IFUI_P_START = 16 };

static void IfUiLog(const char* fmt, ...);
static bool IfUiCallGlobal(const char* name);
static bool IfUiCallGlobalBool(const char* name, bool arg);
static void IfProfileBindings(lua_State* L);
static void IfProfileKeyboardForAccept(bool prompt);
static void IfProfileStateLine();
static void IfUiReport(const char* when);
static int IfUiGrabTextures(const IfScreenState* scr);
static std::string IfUiScopeField(const char* field);
static void IfUiDumpRows();
static void IfUiResolveLoc();
static void IfUiLogLuaExpr(const char* expr);

static bool IfUiCall(const std::string& screen, const char* method, bool hasArg, double arg)
{
    if (g_iface0L == nullptr || screen.empty()) return false;
    const std::string prev = g_iface0Chunk;
    g_iface0Chunk = screen;
    lua_getglobal(g_iface0L, screen.c_str());
    if (!lua_istable(g_iface0L, -1))
    {
        lua_pop(g_iface0L, 1);
        g_iface0Chunk = prev;
        IfUiLog("IFACE2 %s:%s - no screen table", screen.c_str(), method);
        return false;
    }
    lua_pushcfunction(g_iface0L, Iface0Trace);
    const int errIdx = lua_gettop(g_iface0L);
    lua_pushstring(g_iface0L, method);
    lua_gettable(g_iface0L, -3);
    if (!lua_isfunction(g_iface0L, -1))
    {
        lua_pop(g_iface0L, 3);
        g_iface0Chunk = prev;
        IfUiLog("IFACE2 %s:%s - not a function (%s)", screen.c_str(), method,
                lua_typename(g_iface0L, lua_type(g_iface0L, -1)));
        return false;
    }
    lua_pushvalue(g_iface0L, -3);
    const int nargs = hasArg ? 2 : 1;
    if (hasArg) lua_pushnumber(g_iface0L, (lua_Number)arg);
    const int rc = lua_pcall(g_iface0L, nargs, 0, errIdx);
    if (rc != 0)
    {
        IfUiLog("IFACE2 %s:%s error: %s", screen.c_str(), method,
                lua_isstring(g_iface0L, -1) ? lua_tostring(g_iface0L, -1) : "(no message)");
    }
    lua_pop(g_iface0L, 2);
    g_iface0Chunk = prev;
    return rc == 0;
}

static void IfUiSetScope(const std::string& name, bool onScreen)
{
    if (g_ifCurScreen >= 0 && (size_t)g_ifCurScreen < g_ifScreens.size())
    {
        IfScreenState& old = g_ifScreens[(size_t)g_ifCurScreen];
        old.onScreen = false;
        for (size_t i = 0; i < old.groups.size(); ++i) old.groups[i]->visible = false;
    }
    IfScreenState* scr = IfFindScreen(name);
    if (scr != nullptr)
    {
        g_ifCurScreen = (int)(scr - &g_ifScreens[0]);
        scr->onScreen = onScreen;
        for (size_t i = 0; i < scr->groups.size(); ++i) scr->groups[i]->visible = onScreen;
    }
    g_ifUiScope = name;
    g_ifUiScreenCensus = IfUiCensus();
}

static void IfUiExitScreen(bool arg)
{
    const std::string prev = g_ifUiScope;
    if (!prev.empty()) IfUiReport(prev.c_str());
    if (!prev.empty()) IfUiCall(prev, "Exit", true, arg ? 1.0 : 0.0);
    IfScreenState* scr = IfFindScreen(prev);
    if (scr != nullptr) scr->onScreen = false;
    g_ifUiEntered = false;
    IfUiLog("IFACE2 trace: EXIT  \"%s\" (arg %d)", prev.c_str(), arg ? 1 : 0);
    g_ifUiScope.clear();
}

static void IfUiResolveLoc()
{
    std::vector<std::string> keys;
    for (size_t i = 0; i < g_ifNodes.size(); ++i)
    {
        IfNode* n = g_ifNodes[i];
        if (!IfIsText(n) || n->textKey.empty() || n->textResolved) continue;
        keys.push_back(n->textKey);
    }
    if (keys.empty()) return;
    LoadLocalizedStrings(keys);
    int resolved = 0;
    for (size_t i = 0; i < g_ifNodes.size(); ++i)
    {
        IfNode* n = g_ifNodes[i];
        if (!IfIsText(n) || n->textKey.empty() || n->textResolved) continue;
        std::map<std::string, std::string>::const_iterator it = g_loc.find(n->textKey);
        if (it != g_loc.end() && !it->second.empty())
        {
            n->text = it->second;
            n->textResolved = true;
            ++resolved;
        }
    }
    IfUiLog("IFACE3 loc: %u key(s) requested, %d resolved", (unsigned)keys.size(), resolved);
}

static void IfUiEnterScreen(const std::string& name, bool arg)
{
    g_ifUiScope = name;
    const int grabbed = IfUiGrabTextures(IfFindScreen(name));
    if (grabbed != 0)
        IfUiLog("IFACE2 enter \"%s\": %d new texture(s) grabbed", name.c_str(), grabbed);
    IfUiCall(name, "Enter", true, arg ? 1.0 : 0.0);
    IfUiResolveLoc();
    IfUiSetScope(name, true);
    g_ifUiEntered = true;
    IfScreenState* scr = IfFindScreen(name);
    int n = 0;
    if (scr != nullptr)
        for (size_t g = 0; g < scr->groups.size(); ++g) n += IfCountNodes(scr->groups[g]);
    IfUiLog("IFACE2 trace: ENTER \"%s\" (arg %d) - %u top-level group(s), %d node(s), stack %u, CurButton \"%s\"",
            name.c_str(), arg ? 1 : 0, scr ? (unsigned)scr->groups.size() : 0u, n,
            (unsigned)g_ifScreenStack.size(), IfUiScopeField("CurButton").c_str());
    IfUiDumpRows();
}

static void IfUiQueueEvent(int kind, const std::string& name, bool arg)
{
    IfUiEvent e; e.kind = kind; e.screen = name; e.arg = arg;
    g_ifUiEvents.push_back(e);
}

static void IfUiProcessEvents()
{
    int guard = 0;
    while (!g_ifUiEvents.empty() && guard++ < 64)
    {
        std::vector<IfUiEvent> batch;
        batch.swap(g_ifUiEvents);
        for (size_t i = 0; i < batch.size(); ++i)
        {
            const IfUiEvent& e = batch[i];
            if (e.kind == IFUI_EV_EXIT) IfUiExitScreen(e.arg);
            else IfUiEnterScreen(e.screen, e.arg);
        }
    }
}

static std::string IfUiScopeField(const char* field)
{
    std::string out;
    if (g_iface0L == nullptr || g_ifUiScope.empty()) return out;
    lua_getglobal(g_iface0L, g_ifUiScope.c_str());
    if (!lua_istable(g_iface0L, -1)) { lua_pop(g_iface0L, 1); return out; }
    lua_pushstring(g_iface0L, field);
    lua_gettable(g_iface0L, -2);
    if (lua_isstring(g_iface0L, -1)) out = lua_tostring(g_iface0L, -1);
    lua_pop(g_iface0L, 2);
    return out;
}

static void IfUiPushField(lua_State* L, int idx, const char* name)
{
    lua_pushstring(L, name);
    lua_gettable(L, idx);
}

static std::string IfUiLocString(const std::string& key){
    std::map<std::string, std::string>::const_iterator it = g_loc.find(key);
    if (it != g_loc.end() && !it->second.empty()) return it->second;
    return std::string();
}

static void IfUiDumpRows()
{
    if (g_iface0L == nullptr || g_ifUiScope.empty()) return;
    const std::string cur = IfUiScopeField("CurButton");
    lua_getglobal(g_iface0L, g_ifUiScope.c_str());
    if (!lua_istable(g_iface0L, -1)) { lua_pop(g_iface0L, 1); return; }
    lua_pushstring(g_iface0L, "buttons");
    lua_gettable(g_iface0L, -2);
    if (!lua_istable(g_iface0L, -1)) { lua_pop(g_iface0L, 2); return; }
    const int tIdx = lua_gettop(g_iface0L);
    int rows = 0;
    lua_pushnil(g_iface0L);
    while (lua_next(g_iface0L, tIdx) != 0)
    {
        if (lua_istable(g_iface0L, -1))
        {
            const int bIdx = lua_gettop(g_iface0L);
            IfUiPushField(g_iface0L, bIdx, "tag");
            const bool hasTag = lua_isstring(g_iface0L, -1);
            const std::string tag = hasTag ? lua_tostring(g_iface0L, -1) : std::string();
            lua_pop(g_iface0L, 1);
            IfUiPushField(g_iface0L, bIdx, "label");
            const bool hasLabel = lua_istable(g_iface0L, -1);
            lua_pop(g_iface0L, 1);
            if (hasTag && hasLabel)
            {
                float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
                bool hidden = false, dimmed = false;
                IfUiPushField(g_iface0L, bIdx, "x");  x = (float)lua_tonumber(g_iface0L, -1); lua_pop(g_iface0L, 1);
                IfUiPushField(g_iface0L, bIdx, "y");  y = (float)lua_tonumber(g_iface0L, -1); lua_pop(g_iface0L, 1);
                IfUiPushField(g_iface0L, bIdx, "width");  w = (float)lua_tonumber(g_iface0L, -1); lua_pop(g_iface0L, 1);
                IfUiPushField(g_iface0L, bIdx, "height"); h = (float)lua_tonumber(g_iface0L, -1); lua_pop(g_iface0L, 1);
                IfUiPushField(g_iface0L, bIdx, "hidden");
                hidden = !lua_isnil(g_iface0L, -1) && lua_toboolean(g_iface0L, -1) != 0;
                lua_pop(g_iface0L, 1);
                IfUiPushField(g_iface0L, bIdx, "bDimmed");
                dimmed = !lua_isnil(g_iface0L, -1) && lua_toboolean(g_iface0L, -1) != 0;
                lua_pop(g_iface0L, 1);

                std::string str, font;
                IfUiPushField(g_iface0L, bIdx, "label");
                if (lua_istable(g_iface0L, -1))
                {
                    IfUiPushField(g_iface0L, lua_gettop(g_iface0L), "string");
                    if (lua_isstring(g_iface0L, -1)) str = lua_tostring(g_iface0L, -1);
                    lua_pop(g_iface0L, 1);
                    IfUiPushField(g_iface0L, lua_gettop(g_iface0L), "font");
                    if (lua_isstring(g_iface0L, -1)) font = lua_tostring(g_iface0L, -1);
                    lua_pop(g_iface0L, 1);
                }
                lua_pop(g_iface0L, 1);
                const std::string resolved = str.empty() ? std::string() : IfUiLocString(str);
                IfUiLog("IFACE2 row \"%s\": %s%s%s y=%.1f w=%.0f h=%.0f font=%s string=\"%s\"%s%s",
                        tag.c_str(), tag == cur ? "SELECTED" : "        ",
                        hidden ? " hidden" : "", dimmed ? " dimmed" : "",
                        y, w, h, font.c_str(), str.c_str(),
                        (resolved != str) ? " -> \"" : "", (resolved != str) ? (resolved + "\"").c_str() : "");
                ++rows;
            }
            else
            {
                std::string kdesc;
                lua_pushvalue(g_iface0L, -2);
                if (lua_isstring(g_iface0L, -1)) kdesc = lua_tostring(g_iface0L, -1);
                else kdesc = lua_typename(g_iface0L, lua_type(g_iface0L, -1));
                lua_pop(g_iface0L, 1);
                IfUiLog("IFACE2 row skipped key \"%s\" (tag %d, label %d)", kdesc.c_str(), (int)hasTag, (int)hasLabel);
            }
        }
        lua_pop(g_iface0L, 1);
    }
    lua_pop(g_iface0L, 2);
    if (rows != 0) IfUiLog("IFACE2 rows \"%s\": %d button row(s), selected \"%s\"", g_ifUiScope.c_str(), rows,
                           cur.c_str());
}

static void IfUiLogLuaExpr(const char* expr)
{
    if (g_iface0L == nullptr || expr == nullptr) return;
    const std::string code = std::string("return ") + expr;
    if (luaL_loadbuffer(g_iface0L, code.c_str(), code.size(), "=iface3probe") != 0)
    {
        IfUiLog("IFACE3 probe \"%s\": %s", expr,
                lua_isstring(g_iface0L, -1) ? lua_tostring(g_iface0L, -1) : "(no message)");
        lua_pop(g_iface0L, 1);
        return;
    }
    if (lua_pcall(g_iface0L, 0, LUA_MULTRET, 0) != 0)
    {
        IfUiLog("IFACE3 probe \"%s\" error: %s", expr,
                lua_isstring(g_iface0L, -1) ? lua_tostring(g_iface0L, -1) : "(no message)");
        lua_pop(g_iface0L, 1);
        return;
    }
    std::string out;
    const int n = lua_gettop(g_iface0L);
    for (int i = 1; i <= n; ++i)
    {
        if (i > 1) out += ", ";
        if (lua_isstring(g_iface0L, i)) out += lua_tostring(g_iface0L, i);
        else out += lua_typename(g_iface0L, lua_type(g_iface0L, i));
    }
    lua_pop(g_iface0L, n);
    IfUiLog("IFACE3 probe: %s = %s", expr, out.c_str());
}

static void IfUiPress(int press, bool fromPad = false)
{
    struct Row { int bit; const char* name; };
    static const Row kRows[] = {
        { IFUI_P_ACCEPT, "Accept" }, { IFUI_P_BACK, "Back" }, { IFUI_P_START, "Start" },
        { IFUI_P_UP, "GeneralUp" }, { IFUI_P_UP, "DPadUp" },
        { IFUI_P_DOWN, "GeneralDown" }, { IFUI_P_DOWN, "DPadDown" },
    };
    for (size_t i = 0; i < sizeof(kRows) / sizeof(kRows[0]); ++i)
    {
        if ((press & kRows[i].bit) == 0) continue;

        if ((press & IFUI_P_ACCEPT) != 0) IfProfileKeyboardForAccept(fromPad || g_ifProfileImeDbg);
        std::string method = "Input_";
        method += kRows[i].name;

        IfUiLog("IFACE2 input: %s on \"%s\" (CurButton \"%s\")", method.c_str(), g_ifUiScope.c_str(),
                IfUiScopeField("CurButton").c_str());
        IfUiCall(g_ifUiScope, method.c_str(), true, 0.0);
        IfUiProcessEvents();
    }
}

static const float IFUI_SPACE_W = 640.0f;
static const float IFUI_SPACE_H = 480.0f;

static void IfUiBlitUv(GLuint tex, float x, float y, float w, float h,
                       float u0, float v0, float u1, float v1,
                       float r, float g, float b, float a)
{
    if (tex == 0 || w <= 0.0f || h <= 0.0f) return;
    ApplyPass(PASS_UI);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex);
    glColor4f(r, g, b, a);
    glBegin(GL_TRIANGLES);
    glTexCoord2f(u0, v0); glVertex2f(x,     y);
    glTexCoord2f(u1, v0); glVertex2f(x + w, y);
    glTexCoord2f(u1, v1); glVertex2f(x + w, y + h);
    glTexCoord2f(u0, v0); glVertex2f(x,     y);
    glTexCoord2f(u1, v1); glVertex2f(x + w, y + h);
    glTexCoord2f(u0, v1); glVertex2f(x,     y + h);
    glEnd();
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glDisable(GL_TEXTURE_2D);
}

static float IfUiScaleX() { return (float)SCREEN_W / IFUI_SPACE_W; }
static float IfUiScaleY() { return (float)SCREEN_H / IFUI_SPACE_H; }

static float IfUiTextScale(int fontHeight)
{
    if (!g_uiFont.valid || g_uiFont.lineHeight <= 0 || fontHeight <= 0) return 0.0f;
    return (float)fontHeight / (float)g_uiFont.lineHeight;
}

static std::map<std::string, GLuint> g_ifUiTexCache;
static std::set<std::string> g_ifUiTextWarned;
static GLuint IfUiTexture(const std::string& n)
{
    if (n.empty()) return 0;
    std::map<std::string, GLuint>::iterator it = g_ifUiTexCache.find(n);
    if (it != g_ifUiTexCache.end()) return it->second;
    GLuint tex = LoadTGATexture((std::string("ux0:data/swbf2/BF2_ModTools/data/Common/interface/") + n + ".tga").c_str());
    if (tex == 0) tex = LvlTex(n.c_str());
    g_ifUiTexCache[n] = tex;
    return tex;
}

static void IfUiCollectTextures(const IfNode* n, std::set<std::string>& names)
{
    if (n == nullptr) return;
    if (!n->texture.empty()) names.insert(n->texture);
    if (!n->bgLeft.empty()) names.insert(n->bgLeft);
    if (!n->bgMid.empty()) names.insert(n->bgMid);
    if (!n->bgRight.empty()) names.insert(n->bgRight);
    if (!n->maskTexture.empty()) names.insert(n->maskTexture);
    for (size_t i = 0; i < n->children.size(); ++i) IfUiCollectTextures(n->children[i], names);
}

static int IfUiGrabTextures(const IfScreenState* scr)
{
    std::set<std::string> names;
    if (scr != nullptr)
        for (size_t i = 0; i < scr->groups.size(); ++i) IfUiCollectTextures(scr->groups[i], names);

    Level* shellLvl = nullptr;
    Level* commonLvl = nullptr;
    const std::string path = std::string(GAME_DATA_ROOT) + "shell.lvl";
    const std::string commonPath = std::string(GAME_DATA_ROOT) + "common.lvl";
    try { shellLvl = Level::FromFile(String(path.c_str())); } catch (...) { shellLvl = nullptr; }
    try { commonLvl = Level::FromFile(String(commonPath.c_str())); } catch (...) { commonLvl = nullptr; }
    int grabbed = 0;
    for (std::set<std::string>::const_iterator it = names.begin(); it != names.end(); ++it)
    {
        if (g_lvlTexPixels.count(*it) || g_lvlTex.count(*it)) continue;
        const size_t before = g_lvlTexPixels.size();
        if (shellLvl != nullptr) GrabLvlTexture(shellLvl, it->c_str());
        if (g_lvlTexPixels.size() == before && commonLvl != nullptr) GrabLvlTexture(commonLvl, it->c_str());
        if (g_lvlTexPixels.size() != before) ++grabbed;
    }
    UploadLvlTextures();
    return grabbed;
}

static void IfUiDrawText(const IfNode* n, float ox, float oy)
{

    std::string shown = n->text;
    if (shown.empty() && !n->textKey.empty())
    {
        for (std::map<std::string, std::string>::const_iterator it = g_loc.begin(); it != g_loc.end(); ++it)
        {
            if (it->first.size() != n->textKey.size()) continue;
            bool same = true;
            for (size_t i = 0; i < it->first.size() && same; ++i)
                same = tolower((unsigned char)it->first[i]) == tolower((unsigned char)n->textKey[i]);
            if (same && !it->second.empty()) { shown = it->second; break; }
        }
        if (g_ifUiTextWarned.insert(n->textKey).second)
            IfUiLog("IFACE2 text: key \"%s\" is not in the table in that case -> \"%s\"",
                    n->textKey.c_str(), shown.empty() ? "(unresolved)" : shown.c_str());
    }
    if (shown.empty()) return;
    const float sx = IfUiScaleX(), sy = IfUiScaleY();
    const float sc = IfUiTextScale(n->fontHeight > 0 ? n->fontHeight : 16);

    const float boxW = n->textw, boxH = n->texth;
    const float textW = RealTextWidth(g_uiFont, shown.c_str(), sc * sy) / sx;
    const float lineH = (float)n->fontHeight;
    float rx = 0.0f, ry = 0.0f;

    if (n->halign == "hright") rx = boxW - textW;
    else if (n->halign == "hcenter") rx = (boxW - textW) * 0.5f;
    if (n->valign == "bottom") ry = boxH - lineH;
    else if (n->valign == "vcenter") ry = (boxH - lineH) * 0.5f;
    else if (n->valign == "baseline") ry = -(float)g_uiFont.ascender / sy;

    if (textW > boxW + 0.5f && n->textBreak != 0) ++g_ifUiCensus.wrapNeeded;

    const float px = (ox + rx) * sx;
    const float py = (oy + ry) * sy;
    const float baseline = py + (float)g_uiFont.ascender * sc * sy;
    if (sc > 0.0f)
        DrawRealText(g_uiFont, shown.c_str(), px, baseline, sc * sy,
                     n->cr / 255.0f, n->cg / 255.0f, n->cb / 255.0f, n->alpha / 255.0f);
    ++g_ifUiCensus.texts;
    ++g_ifUiCensus.drawn;
    IfUiLog("IFACE2 draw text \"%s\" pos=(%.1f,%.1f) box=%.0fx%.0f align=%s/%s px=(%.1f,%.1f) scale=%.3f a=%u rgb=(%u,%u,%u)",
            shown.c_str(), ox, oy, boxW, boxH, n->halign.c_str(), n->valign.c_str(), px, baseline, sc * sy,
            (unsigned)n->alpha, (unsigned)n->cr, (unsigned)n->cg, (unsigned)n->cb);
}

static void IfUiDrawFlashyBg(const IfNode* n, float ox, float oy)
{
    if (n->bgLeft.empty() || !n->flashStarted) return;
    const float sx = IfUiScaleX(), sy = IfUiScaleY();
    const float sc = IfUiTextScale(n->fontHeight > 0 ? n->fontHeight : 16);
    const float textW = RealTextWidth(g_uiFont, n->text.empty() ? n->textKey.c_str() : n->text.c_str(), sc * sy) / sx;

    float left = 0.0f;
    if (n->halign == "hright") left = n->textw - textW;
    else if (n->halign == "hcenter") left = (n->textw - textW) * 0.5f;
    float top = 0.0f;
    if (n->valign == "bottom") top = n->texth - (float)n->fontHeight;
    else if (n->valign == "vcenter") top = (n->texth - (float)n->fontHeight) * 0.5f;
    const float right = left + textW, bottom = top + (float)n->fontHeight;

    const float ex = n->bgExpandX, ey = n->bgExpandY;
    const float fX = n->bgOffX + left - ex;
    const float fY = n->bgOffY + top - ey;
    const float fW = 2.0f * ex + (n->bgWidth > 0.0f ? n->bgWidth : (right - left)) + n->bgTail;
    const float fH = 2.0f * ey + (bottom - top);

    float r = n->tr / 255.0f, g = n->tg / 255.0f, b = n->tb / 255.0f;
    if (n->bgMid != "headerbuttonmid" && n->style != 2) { r = 0x96 / 255.0f; g = r; b = r; }
    const float a = n->alpha / 255.0f;

    const GLuint texL = IfUiTexture(n->bgLeft);
    const GLuint texM = IfUiTexture(n->bgMid);
    const GLuint texR = IfUiTexture(n->bgRight);
    if (texL == 0 && texM == 0 && texR == 0) { ++g_ifUiCensus.noTexture; return; }

    IfUiBlitUv(texL, (ox + fX) * sx, (oy + fY) * sy, fH * sx, fH * sy, 0, 0, 1, 1, r, g, b, a);
    IfUiBlitUv(texM, (ox + fX + fH) * sx, (oy + fY) * sy, (fW - fH) * sx, fH * sy, 0, 0, 1, 1, r, g, b, a);
    IfUiBlitUv(texR, (ox + fX + fW) * sx, (oy + fY) * sy, fH * sx, fH * sy, 0, 0, 1, 1, r, g, b, a);
    ++g_ifUiCensus.backgrounds;
}

static void IfUiDrawBorder(const IfNode* n, float ox, float oy)
{
    const float sx = IfUiScaleX(), sy = IfUiScaleY();
    const GLuint tex = IfUiTexture(n->texture);
    if (tex == 0) { ++g_ifUiCensus.noTexture; return; }
    const float xs[4] = { n->l, n->l + n->bw, n->r - n->bw, n->r };
    const float ys[4] = { n->t, n->t + n->bh, n->b - n->bh, n->b };
    const float us[4] = { n->uvsL, n->uvsL + n->uvsW, n->uvsR - n->uvsW, n->uvsR };
    const float vs[4] = { n->uvsT, n->uvsT + n->uvsH, n->uvsB - n->uvsH, n->uvsB };
    const float a = n->alpha / 255.0f;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
        {
            const float w = xs[c + 1] - xs[c], h = ys[r + 1] - ys[r];
            if (w <= 0.0f || h <= 0.0f) continue;
            IfUiBlitUv(tex, (ox + xs[c]) * sx, (oy + ys[r]) * sy, w * sx, h * sy,
                       us[c], vs[r], us[c + 1], vs[r + 1],
                       n->cr / 255.0f, n->cg / 255.0f, n->cb / 255.0f, a);
        }
    ++g_ifUiCensus.borders;
    ++g_ifUiCensus.drawn;
    IfUiLog("IFACE2 draw border \"%s\" rect=(%.0f,%.0f,%.0f,%.0f) border=%.0fx%.0f tex=\"%s\"",
            n->name.c_str(), n->l, n->t, n->r, n->b, n->bw, n->bh, n->texture.c_str());
}

static void IfUiDrawImage(const IfNode* n, float ox, float oy)
{
    const float sx = IfUiScaleX(), sy = IfUiScaleY();
    const GLuint tex = IfUiTexture(n->texture);
    if (tex == 0) { ++g_ifUiCensus.noTexture; IfUiLog("IFACE2 draw image \"%s\": no texture \"%s\"",
                                                     n->name.c_str(), n->texture.c_str()); return; }
    const float w = n->r - n->l, h = n->b - n->t;
    if (w <= 0.0f || h <= 0.0f) return;
    IfUiBlitUv(tex, (ox + n->l) * sx, (oy + n->t) * sy, w * sx, h * sy,
               n->uvsL, n->uvsT, n->uvsR, n->uvsB,
               n->cr / 255.0f, n->cg / 255.0f, n->cb / 255.0f, n->alpha / 255.0f);
    ++g_ifUiCensus.images;
    ++g_ifUiCensus.drawn;
    IfUiLog("IFACE2 draw image \"%s\" rect=(%.0f,%.0f,%.0f,%.0f) uv=(%.2f,%.2f,%.2f,%.2f) tex=\"%s\" a=%u",
            n->name.c_str(), n->l, n->t, n->r, n->b, n->uvsL, n->uvsT, n->uvsR, n->uvsB,
            n->texture.c_str(), (unsigned)n->alpha);
}

static bool IfUiNodeVisible(const IfNode* n)
{
    for (const IfNode* p = n; p != nullptr; p = p->parent)
        if (!p->visible || !p->enabled) return false;
    return true;
}

static void IfUiDrawNode(const IfNode* n, float ox, float oy, int depth)
{
    ++g_ifUiCensus.elements;
    if (!IfUiNodeVisible(n))
    {
        ++g_ifUiCensus.hidden;
        return;
    }
    const float x = ox + n->x, y = oy + n->y;
    switch (n->kind)
    {
    case IFK_TEXT:
        IfUiDrawText(n, x, y);
        break;
    case IFK_FLASHYTEXT:
        IfUiDrawFlashyBg(n, x, y);
        IfUiDrawText(n, x, y);
        break;
    case IFK_IMAGE:
    case IFK_MASKIMAGE:
        IfUiDrawImage(n, x, y);
        break;
    case IFK_BORDER:
        IfUiDrawBorder(n, x, y);
        break;
    case IFK_MODEL:
        ++g_ifUiCensus.modelsSkipped;
        break;
    case IFK_GROUP:
    case IFK_SCREENGROUP:
        break;
    }
    for (size_t i = 0; i < n->children.size(); ++i) IfUiDrawNode(n->children[i], x, y, depth + 1);
}

static void IfUiDraw()
{
    if (!g_ifUiEntered || g_ifUiScope.empty()) return;
    IfScreenState* scr = IfFindScreen(g_ifUiScope);
    if (scr == nullptr || !scr->onScreen) return;
    UiBeginOverlay();
    for (size_t g = 0; g < scr->groups.size(); ++g)
    {
        const IfNode* grp = scr->groups[g];

        IfUiDrawNode(grp, grp->srelX * IFUI_SPACE_W, grp->srelY * IFUI_SPACE_H, 0);
    }
    UiEndOverlay();
    ++g_ifUiCensus.frames;
    ++g_ifUiScreenCensus.frames;
    ++g_ifUiFrames;
}

static void IfUiShot(const char* name)
{
    char buf[96];
    snprintf(buf, sizeof buf, "iface_%s", name);
    g_shotRequest = buf;
}

static void IfUiRunScript()
{
    while (g_ifUiScriptNext < g_ifUiScript.size() && g_ifUiScript[g_ifUiScriptNext].t <= g_ifUiTime)
    {
        const IfUiStep& s = g_ifUiScript[g_ifUiScriptNext++];
        if (!s.call.empty())
        {
            IfUiLog("IFACE2 script: %s()", s.call.c_str());
            if (s.call == "select_ia")
            {

                int n = 0;
                for (; n < 8; ++n)
                {
                    if (IfUiScopeField("CurButton") == "ia") break;
                    IfUiPress(IFUI_P_DOWN);
                }
                IfUiLog("IFACE2 script: \"ia\" selected after %d d-pad press(es)", n);
            }
            else if (s.call == "dbg_list")
            {
                IfUiLogLuaExpr("table.getn(missionselect_listbox_contents), ifs_ms_MapList_layout.SelectedIdx, "
                               "table.getn(gPickedMapList), table.getn(sp_missionselect_listbox_contents)");
            }
            else if (s.call == "login_done")
            {

                IfUiLog("IFACE2 script: profile layer absent (IFACE3) - calling the shipped ifs_start_OnLoginDone");
                IfUiCallGlobal("ifs_start_OnLoginDone");
            }
            else if (s.call == "profile_state") IfProfileStateLine();
            else IfUiCall(g_ifUiScope, s.call.c_str(), false, 0.0);
            IfUiProcessEvents();
        }
        if (s.press != 0)
        {
            IfUiLog("IFACE2 script: press 0x%x at t=%.2f on \"%s\"", s.press, g_ifUiTime, g_ifUiScope.c_str());
            IfUiPress(s.press);
        }
        if (!s.shot.empty()) IfUiShot(s.shot.c_str());
    }
}

static void IfUiFrame(float dt, uint32_t buttons)
{
    if (!g_ifUiOn) return;
    g_ifUiTime += dt;
    IfUiProcessEvents();
    IfUiRunScript();

    static uint32_t s_prev = 0;
    const uint32_t pressed = buttons & ~s_prev;
    s_prev = buttons;
    const bool scriptDone = g_ifUiScriptNext >= g_ifUiScript.size();
    int press = 0;
    if (scriptDone)
    {
        if (pressed & SCE_CTRL_CROSS) press |= IFUI_P_ACCEPT;
        if (pressed & SCE_CTRL_CIRCLE) press |= IFUI_P_BACK;
        if (pressed & SCE_CTRL_START) press |= IFUI_P_START;
        if (pressed & SCE_CTRL_UP) press |= IFUI_P_UP;
        if (pressed & SCE_CTRL_DOWN) press |= IFUI_P_DOWN;
    }
    if (press != 0) IfUiPress(press, true);
    if (g_ifUiEntered && !g_ifUiScope.empty())
        IfUiCall(g_ifUiScope, "Update", true, (double)dt);
    IfUiProcessEvents();
    IfUiDraw();
    static bool s_reported = false;
    if (!s_reported && g_ifUiTime > 22.0f) { s_reported = true; IfUiReport("final"); }
}

static void IfUiBuildScript(bool profileWalk)
{
    g_ifUiScript.clear();
    struct { float t; int press; const char* shot; const char* call; } rows[] = {
        { 8.0f, 0, "start", nullptr },
        { 9.0f, IFUI_P_START, nullptr, nullptr },
        { 10.0f, 0, nullptr, "login_done" },
        { 12.0f, IFUI_P_DOWN, nullptr, nullptr },
        { 13.0f, IFUI_P_UP, nullptr, nullptr },
        { 14.0f, 0, "main", nullptr },
        { 15.0f, IFUI_P_ACCEPT, nullptr, nullptr },
        { 20.0f, 0, "singleplayer", nullptr },

        { 21.0f, 0, nullptr, "select_ia" },
        { 25.0f, IFUI_P_ACCEPT, nullptr, nullptr },
        { 30.0f, 0, "instant", nullptr },
        { 31.0f, 0, nullptr, "dbg_list" },
        { 32.0f, IFUI_P_DOWN, nullptr, nullptr },
        { 34.0f, 0, "instant2", nullptr },
    };

    struct { float t; int press; const char* shot; const char* call; } profileRows[] = {
        { 8.0f, 0, "start", nullptr },
        { 9.0f, IFUI_P_START, nullptr, nullptr },
        { 12.0f, 0, "login", nullptr },
        { 13.0f, IFUI_P_ACCEPT, nullptr, nullptr },
        { 16.0f, 0, "created", nullptr },
        { 18.0f, 0, nullptr, "profile_state" },
    };
    if (profileWalk)
    {
        for (size_t i = 0; i < sizeof(profileRows) / sizeof(profileRows[0]); ++i)
        {
            IfUiStep s; s.t = profileRows[i].t; s.press = profileRows[i].press;
            if (profileRows[i].shot != nullptr) s.shot = profileRows[i].shot;
            if (profileRows[i].call != nullptr) s.call = profileRows[i].call;
            g_ifUiScript.push_back(s);
        }
        return;
    }
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
    {
        IfUiStep s; s.t = rows[i].t; s.press = rows[i].press;
        if (rows[i].shot != nullptr) s.shot = rows[i].shot;
        if (rows[i].call != nullptr) s.call = rows[i].call;
        g_ifUiScript.push_back(s);
    }
}

static int IfUiLuaFalse(lua_State* L) { lua_pushboolean(L, false); return 1; }
static int IfUiLuaNoop(lua_State*) { return 0; }
static int IfUiLuaNumControllers(lua_State* L) { lua_pushnumber(L, 1); return 1; }
static int IfUiLuaNil(lua_State* L) { lua_pushnil(L); return 1; }

static const char* const kIfUiRulesNames[] = { "instantaction", "mp", "campaign", "metagame" };
static int IfUiLuaGetGameRules(lua_State* L)
{
    const int r = (g_shellGameRules >= 0 && g_shellGameRules < 4) ? g_shellGameRules : 0;
    lua_pushstring(L, kIfUiRulesNames[r]);
    return 1;
}
static int IfUiLuaSetGameRules(lua_State* L)
{
    if (lua_gettop(L) == 1 && lua_isstring(L, 1))
    {
        const std::string want = luaL_checklstring(L, 1, nullptr);
        for (int i = 0; i < 4; ++i)
            if (want == kIfUiRulesNames[i]) { g_shellGameRules = i; break; }
    }
    return 0;
}

static int IfUiLuaUnbound(lua_State* L)
{
    std::string name;
    lua_pushvalue(L, lua_upvalueindex(1));
    if (lua_isstring(L, -1)) name = lua_tostring(L, -1);
    lua_pop(L, 1);
    static std::map<std::string, int> s_seen;
    if (s_seen[name]++ == 0) IfUiLog("IFACE3 unbound engine name \"%s\": no-op stub (the card lists it)", name.c_str());
    return 0;
}

static int IfUiNullIndex(lua_State* L)
{
    const char* raw = lua_tostring(L, 2);
    if (raw != nullptr)
    {
        Iface0Call& c = g_iface0Calls[std::string(raw)];
        c.count++;
        c.callers[g_iface0Chunk]++;
        if (c.firstSite.empty())
        {
            char site[160];
            snprintf(site, sizeof site, "%s:0", g_iface0Chunk.empty() ? "?" : g_iface0Chunk.c_str());
            c.firstSite = site;
        }
        if (strncmp(raw, "ScriptCB_", 9) == 0)
        {
            lua_pushstring(L, raw);
            lua_pushcclosure(L, IfUiLuaUnbound, 1);
            return 1;
        }
    }
    lua_pushnil(L);
    return 1;
}

static int IfUiGlobalsStore(lua_State* L)
{
    lua_pushvalue(L, 2);
    lua_pushvalue(L, 3);
    lua_rawset(L, 1);
    return 0;
}

static void IfUiInstallRealGlobals()
{
    if (g_iface0L == nullptr) return;
    g_iface0TraceReads = false;
    lua_pushvalue(g_iface0L, LUA_GLOBALSINDEX);
    lua_newtable(g_iface0L);
    lua_pushstring(g_iface0L, "__index");
    lua_pushcfunction(g_iface0L, IfUiNullIndex);
    lua_settable(g_iface0L, -3);
    lua_pushstring(g_iface0L, "__newindex");
    lua_pushcfunction(g_iface0L, IfUiGlobalsStore);
    lua_settable(g_iface0L, -3);
    lua_setmetatable(g_iface0L, -2);
    lua_pop(g_iface0L, 1);
}

static bool IfUiCallGlobal(const char* name)
{
    if (g_iface0L == nullptr || name == nullptr) return false;
    lua_pushcfunction(g_iface0L, Iface0Trace);
    const int errIdx = lua_gettop(g_iface0L);
    lua_getglobal(g_iface0L, name);
    if (!lua_isfunction(g_iface0L, -1))
    {
        IfUiLog("IFACE2 global %s - not a function (%s)", name, lua_typename(g_iface0L, lua_type(g_iface0L, -1)));
        lua_pop(g_iface0L, 2);
        return false;
    }
    const int rc = lua_pcall(g_iface0L, 0, 0, errIdx);
    if (rc != 0)
    {
        IfUiLog("IFACE2 global %s error: %s", name,
                lua_isstring(g_iface0L, -1) ? lua_tostring(g_iface0L, -1) : "(no message)");
        lua_pop(g_iface0L, 2);
        return false;
    }
    lua_pop(g_iface0L, 1);
    return true;
}

static bool IfUiCallGlobalBool(const char* name, bool arg)
{
    if (g_iface0L == nullptr || name == nullptr) return false;
    lua_pushcfunction(g_iface0L, Iface0Trace);
    const int errIdx = lua_gettop(g_iface0L);
    lua_getglobal(g_iface0L, name);
    if (!lua_isfunction(g_iface0L, -1))
    {
        IfUiLog("PROFILE1 global %s - not a function (%s)", name, lua_typename(g_iface0L, lua_type(g_iface0L, -1)));
        lua_pop(g_iface0L, 2);
        return false;
    }
    lua_pushboolean(g_iface0L, arg);
    const int rc = lua_pcall(g_iface0L, 1, 0, errIdx);
    if (rc != 0)
    {
        IfUiLog("PROFILE1 global %s error: %s", name,
                lua_isstring(g_iface0L, -1) ? lua_tostring(g_iface0L, -1) : "(no message)");
        lua_pop(g_iface0L, 2);
        return false;
    }
    lua_pop(g_iface0L, 1);
    return true;
}

static int IfUiLuaNoError(lua_State* L)
{
    lua_pushnumber(L, 0);
    lua_pushstring(L, "");
    return 2;
}

static int IfUiLuaIsSplitscreen(lua_State* L) { lua_pushboolean(L, false); return 1; }

static int IfUiLuaGetDifficulty(lua_State* L)
{
    int d = AiDifficultyLevel();
    if (d < 1 || d > 3) d = 2;
    lua_pushnumber(L, (lua_Number)d);
    return 1;
}
static int IfUiLuaSetDifficulty(lua_State* L)
{
    const int n = lua_gettop(L);
    if ((n == 1 || n == 2) && lua_isnumber(L, 1))
    {
        int v = (int)lua_tonumber(L, 1);
        if (v < 1 || v > 3) v = 2;
        AiDifficultyLevel() = v;
    }
    return 0;
}

static int IfUiLuaMaxMissionQueue(lua_State* L) { lua_pushnumber(L, 256); return 1; }

static int IfUiLuaIdentityString(lua_State* L)
{
    if (lua_gettop(L) != 1 || !lua_isstring(L, 1)) return 0;
    lua_pushvalue(L, 1);
    return 1;
}

static int IfUiLuaSprintf(lua_State* L)
{
    const int n = lua_gettop(L);
    if (n < 1 || n > 7 || !lua_isstring(L, 1)) return 0;
    std::string fmt = IfUiLocString(lua_tostring(L, 1));
    if (fmt.empty()) fmt = lua_tostring(L, 1);
    std::string out;
    int arg = 2;
    for (size_t i = 0; i < fmt.size(); ++i)
    {
        if (fmt[i] == '%' && i + 1 < fmt.size() && arg <= n && lua_isstring(L, arg))
        {
            out += lua_tostring(L, arg);
            ++arg;
            ++i;
        }
        else out += fmt[i];
    }
    lua_pushlstring(L, out.c_str(), out.size());
    return 1;
}

static int IfUiLuaZero(lua_State* L) { lua_pushnumber(L, 0); return 1; }static int IfUiLuaPlayerOne(lua_State* L) { lua_pushstring(L, "Player 1"); return 1; }

static int IfUiLuaOne(lua_State* L) { lua_pushnumber(L, 1); return 1; }

static int IfUiLuaNetHeroDefaults(lua_State* L)
{
    const int unlock = g_campHeroRules.unlockRule;
    const int respawn = g_campHeroRules.respawnRule;
    const int respawnVal = g_campHeroRules.respawnVal;
    const int unlockVal = 1;
    const int player = 1;
    const int team = 1;
    const int iHeroUnlock = (unlock != 3) ? 5 : unlock;
    lua_newtable(L);
    lua_pushstring(L, "iHeroUnlock");     lua_pushnumber(L, iHeroUnlock);   lua_settable(L, -3);
    lua_pushstring(L, "iHeroUnlockVal");  lua_pushnumber(L, unlockVal);     lua_settable(L, -3);
    lua_pushstring(L, "iHeroPlayer");     lua_pushnumber(L, player < 4 ? 1 : (player < 7 ? 4 : 7)); lua_settable(L, -3);
    lua_pushstring(L, "iHeroRespawn");    lua_pushnumber(L, respawn);       lua_settable(L, -3);
    lua_pushstring(L, "iHeroRespawnVal"); lua_pushnumber(L, respawnVal);    lua_settable(L, -3);
    lua_pushstring(L, "iHeroTeam");       lua_pushnumber(L, team);          lua_settable(L, -3);
    return 1;
}

static int IfUiLuaNetGameDefaults(lua_State* L)
{
    struct Row { const char* k; int v; };
    static const Row kInts[] = {
        { "iNumPlayers", 64 }, { "iMaxPlayers", 64 }, { "iWarmUp", 45 }, { "iVote", 50 },
        { "iNumBots", 16 }, { "iMaxBots", 32 }, { "iTeamDmg", 100 }, { "iAutoAim", 0 },
        { "iStartCnt", 0 }, { "iDifficulty", 1 },
    };
    lua_newtable(L);
    for (size_t i = 0; i < sizeof(kInts) / sizeof(kInts[0]); ++i)
    {
        lua_pushstring(L, kInts[i].k); lua_pushnumber(L, kInts[i].v); lua_settable(L, -3);
    }
    lua_pushstring(L, "bShowNames");       lua_pushboolean(L, true);  lua_settable(L, -3);
    lua_pushstring(L, "bIsPrivate");       lua_pushboolean(L, false); lua_settable(L, -3);
    lua_pushstring(L, "bAutoAssignTeams"); lua_pushboolean(L, true);  lua_settable(L, -3);
    lua_pushstring(L, "bHeroesEnabled");   lua_pushboolean(L, g_campHeroRules.enabled); lua_settable(L, -3);
    return 1;
}

static void IfUiBindShellFlow()
{
    lua_register(g_iface0L, "ScriptCB_GetNetGameDefaults", IfUiLuaNetGameDefaults);
    lua_register(g_iface0L, "ScriptCB_GetNetHeroDefaults", IfUiLuaNetHeroDefaults);
    lua_register(g_iface0L, "ScriptCB_SetNetGameDefaults", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_SetNetHeroDefaults", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_GetNumCameras", IfUiLuaOne);
    lua_register(g_iface0L, "ScriptCB_SetNumCameras", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_IsCurProfileDirty", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_GetPrimaryController", IfUiLuaZero);
    lua_register(g_iface0L, "ScriptCB_GetProfileName", IfUiLuaPlayerOne);
    lua_register(g_iface0L, "ScriptCB_IsSplitscreen", IfUiLuaIsSplitscreen);
    lua_register(g_iface0L, "ScriptCB_GetDifficulty", IfUiLuaGetDifficulty);
    lua_register(g_iface0L, "ScriptCB_SetDifficulty", IfUiLuaSetDifficulty);
    lua_register(g_iface0L, "ScriptCB_GetMaxMissionQueue", IfUiLuaMaxMissionQueue);
    lua_register(g_iface0L, "ScriptCB_tounicode", IfUiLuaIdentityString);
    lua_register(g_iface0L, "ScriptCB_ununicode", IfUiLuaIdentityString);
    lua_register(g_iface0L, "ScriptCB_usprintf", IfUiLuaSprintf);
    lua_register(g_iface0L, "ScriptCB_IsPlayerLoggedIn", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_DoInitialMemcardCheck", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_GetNumControllers", IfUiLuaNumControllers);
    lua_register(g_iface0L, "ScriptCB_srand", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_SetAutoAcquireControllers", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_ReadAllControllers", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_SndPlaySound", IfUiLuaNoop);

    lua_register(g_iface0L, "ScriptCB_IsAutoNet", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_SkipToNTGUI", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_IsNetHWPresent", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_IsCmdlineJoinPending", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_GetInTrainingMission", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_IsCampaignStateSaved", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_IsMetagameStateSaved", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_OpenNetShell", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_SetInNetGame", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_UnbindController", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_SetIgnoreControllerRemoval", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_SetSplitscreen", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_CancelLogin", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_CloseNetShell", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_SetProfileAsDefault", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_SetGameRules", IfUiLuaSetGameRules);
    lua_register(g_iface0L, "ScriptCB_GetGameRules", IfUiLuaGetGameRules);
    lua_register(g_iface0L, "ScriptCB_GetLatestError", IfUiLuaNoError);
    lua_register(g_iface0L, "ScriptCB_UpdateScreen", IfUiLuaNoop);
    lua_register(g_iface0L, "ScriptCB_WasSplitscreen", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_IsSpecialJoinPending", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_IsBootInvitePending", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_IsLoggedIn", IfUiLuaFalse);
    lua_register(g_iface0L, "ScriptCB_GetWasHost", IfUiLuaFalse);
    IfProfileBindings(g_iface0L);
}

static void IfUiBoot(bool scripted, bool profileWalk, bool profileOld, bool imeWalk)
{
    if (g_ifUiOn) return;
    g_ifUiOn = true;
    g_ifProfileOldDbg = profileOld;
    g_ifProfileImeDbg = imeWalk;
    if (scripted) IfUiBuildScript(profileWalk); else g_ifUiScript.clear();
    IfUiBindShellFlow();
    IfUiInstallRealGlobals();

    for (const char* s : { "ifs_login", "ifs_movietrans", "ifs_saveop", "ifs_sp",
                           "ifs_instant_top", "ifs_missionselect", "ifs_instant_side",
                           "ifs_instant_options" })
        Iface0LoadScript(s);
    IfUiLog("IFACE2 boot: %u screen(s) after loading the path's scripts (%u script(s))",
            (unsigned)g_ifScreens.size(), (unsigned)g_iface0Loaded.size());

    if (!g_uiFont.valid) LoadRealFont("app0:ZeroesThree.ttf", 26, g_uiFont);
    IfUiLog("IFACE2 boot: font %s (lineHeight %d, ascender %d)", g_uiFont.valid ? "ok" : "MISSING",
            g_uiFont.lineHeight, g_uiFont.ascender);
    g_ifUiDispatch = true;

    g_iface0Loaded.erase("missionlist");
    Iface0LoadScript("missionlist");
    IfUiLogLuaExpr("table.getn(sp_missionselect_listbox_contents), tostring(gPCBetaBuild)");

    IfUiQueueEvent(IFUI_EV_ENTER, "ifs_start", true);
    IfUiProcessEvents();
}

static void IfUiReport(const char* when)
{
    IfUiLog("IFACE2 census %s: %d frame(s) drawn, %d element(s) walked, %d drawn (text %d, image %d, "
            "border %d, flashy background %d), %d hidden, %d no-texture, %d model skipped, %d wrap-needed",
            when, g_ifUiCensus.frames, g_ifUiCensus.elements, g_ifUiCensus.drawn, g_ifUiCensus.texts,
            g_ifUiCensus.images, g_ifUiCensus.borders, g_ifUiCensus.backgrounds, g_ifUiCensus.hidden,
            g_ifUiCensus.noTexture, g_ifUiCensus.modelsSkipped, g_ifUiCensus.wrapNeeded);
    g_ifUiScreenCensus = IfUiCensus();
}

static void IfUiLog(const char* fmt, ...)
{
    char line[512];
    va_list ap; va_start(ap, fmt); vsnprintf(line, sizeof line, fmt, ap); va_end(ap);
    checkpoint(line);
    fprintf(stderr, "%s\n", line);
    fflush(nullptr);
}

#include "iface_profile.h"
