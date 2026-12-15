#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

enum IfKind
{
    IFK_SCREENGROUP = 0,
    IFK_GROUP,
    IFK_TEXT,
    IFK_FLASHYTEXT,
    IFK_IMAGE,
    IFK_MASKIMAGE,
    IFK_BORDER,
    IFK_MODEL
};

static const char* IfKindName(IfKind k)
{
    switch (k)
    {
    case IFK_SCREENGROUP: return "screengroup";
    case IFK_GROUP: return "group";
    case IFK_TEXT: return "text";
    case IFK_FLASHYTEXT: return "flashytext";
    case IFK_IMAGE: return "image";
    case IFK_MASKIMAGE: return "maskimage";
    case IFK_BORDER: return "border";
    case IFK_MODEL: return "model";
    }
    return "?";
}

struct IfNode
{
    IfKind kind = IFK_GROUP;
    std::string name;
    IfNode* parent = nullptr;
    std::vector<IfNode*> children;
    int screen = -1;

    unsigned char zorder = 0;
    bool enabled = true;
    bool visible = true;
    unsigned char alpha = 255;
    unsigned char cr = 255, cg = 255, cb = 255;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float rotX = 0.0f, rotY = 0.0f, rotZ = 0.0f;

    float srelX = 0.0f, srelY = 0.0f;
    bool useSafeZone = true;

    std::string textKey;
    std::string text;
    bool textResolved = false;
    std::string font = "gamefont_small";
    int fontHeight = 0;
    std::string halign = "hcenter", valign = "top";
    float textw = 100.0f, texth = 30.0f;
    float scaleX = 1.0f, scaleY = 1.0f;
    float leading = 0.0f;
    int textBreak = 0;
    int style = 0;
    float flashDelay = 0.0f;
    bool bgFlipped = false, bgXFlipped = false, bgRightJustify = false;
    float bgWidth = 0.0f, bgTail = 0.0f;
    std::string bgLeft, bgMid, bgRight;
    float bgOffX = 0.0f, bgOffY = 0.0f, bgExpandX = 0.0f, bgExpandY = 0.0f;
    unsigned char tr = 255, tg = 255, tb = 255;
    bool flashStarted = false;

    float l = 0.0f, t = 0.0f, r = 100.0f, b = 100.0f;
    float bw = 0.0f, bh = 0.0f;
    float uvsL = 0.0f, uvsT = 0.0f, uvsR = 1.0f, uvsB = 1.0f, uvsW = 0.25f, uvsH = 0.25f;
    bool uvsDiag = false;
    std::string texture, maskTexture;

    std::string model;
    float modelScale = 0.5f, modelDepth = 2.6f;
    float qs = 1.0f, qx = 0.0f, qy = 0.0f, qz = 0.0f;

    bool hasHotspot = false;
    float hsL = 0.0f, hsT = 0.0f, hsR = -1.0f, hsB = -1.0f;
    int hotspotKind = 0;
};

struct IfScreenState
{
    std::string name;
    int viewport = -1;
    std::vector<IfNode*> groups;
    bool onScreen = false;
};

static std::vector<IfNode*> g_ifNodes;
static std::map<std::string, IfNode*> g_ifByName;
static std::vector<IfScreenState> g_ifScreens;
static int g_ifCurScreen = -1;
static IfNode* g_ifCurCreate = nullptr;
static IfNode* g_ifCurScreenGroup = nullptr;
static std::vector<std::string> g_ifScreenStack;
static bool g_ifPopupOpen = false;
static bool g_ifErrorOpen = false;
static int g_ifErrorLevel = 0;
static bool g_ifIgnoreInputs = false;
static std::set<std::string> g_ifWantedLoc;
static std::map<std::string, int> g_ifFontWarned;

static IfScreenState* IfFindScreen(const std::string& name)
{
    for (size_t i = 0; i < g_ifScreens.size(); ++i)
        if (g_ifScreens[i].name == name) return &g_ifScreens[i];
    return nullptr;
}

static IfNode* IfFindNode(const std::string& name)
{
    std::map<std::string, IfNode*>::iterator it = g_ifByName.find(name);
    return it == g_ifByName.end() ? nullptr : it->second;
}

static IfNode* IfNewNode(IfKind kind, const std::string& name)
{
    IfNode* n = new IfNode();
    n->kind = kind;
    n->name = name;
    n->screen = g_ifCurScreen;
    g_ifNodes.push_back(n);
    if (!name.empty()) g_ifByName[name] = n;
    return n;
}

static int IfFontHeight(const char* pcName)
{
    const std::string n = pcName ? pcName : "";
    if (n == "gamefont_large") return 22;
    if (n == "gamefont_medium") return 19;
    if (n == "gamefont_small") return 17;
    if (n == "gamefont_tiny") return 13;
    if (n == "gamefont_super_tiny") return 13;
    if (n == "starwars_small") return 12;
    if (g_ifFontWarned[n]++ == 0)
        checkpointf("IFACE1 font \"%s\" is not one of the six shipped .fff files - retail's own 16.0 fallback "
                    "(LuaCallbacks_IFace.cpp:1217)", n.c_str());
    return 16;
}

static IfNode* IfAddToHierarchy(IfNode* el, const char* pcName)
{
    g_ifCurCreate = el;
    g_ifCurScreenGroup = nullptr;
    const std::string name = pcName ? pcName : "";
    const size_t dot = name.find_last_of('.');
    if (dot == std::string::npos) return nullptr;
    const std::string parentName = name.substr(0, dot);
    IfScreenState* scr = IfFindScreen(parentName);
    if (scr != nullptr)
    {
        IfNode* group = IfNewNode(IFK_SCREENGROUP, name);
        group->useSafeZone = true;
        group->screen = (int)(scr - &g_ifScreens[0]);
        group->children.push_back(el);
        el->parent = group;
        el->screen = group->screen;
        if (scr->groups.size() < 256) scr->groups.push_back(group);
        g_ifCurScreenGroup = group;
        return group;
    }
    IfNode* parent = IfFindNode(parentName);
    if (parent == nullptr) return nullptr;
    if (parent->kind != IFK_GROUP && parent->kind != IFK_SCREENGROUP) return nullptr;
    parent->children.push_back(el);
    el->parent = parent;
    el->screen = parent->screen;
    return parent;
}

static IfNode* IfCreateGroupInHierarchy(const char* pcName)
{
    g_ifCurCreate = nullptr;
    g_ifCurScreenGroup = nullptr;
    const std::string name = pcName ? pcName : "";
    const size_t dot = name.find_last_of('.');
    if (dot == std::string::npos)
    {
        IfNode* group = IfNewNode(IFK_SCREENGROUP, name);
        group->useSafeZone = true;
        g_ifCurScreenGroup = group;
        g_ifCurCreate = group;
        return group;
    }
    const std::string parentName = name.substr(0, dot);
    IfScreenState* scr = IfFindScreen(parentName);
    if (scr != nullptr)
    {
        IfNode* group = IfNewNode(IFK_SCREENGROUP, name);
        group->useSafeZone = true;
        group->screen = (int)(scr - &g_ifScreens[0]);
        if (scr->groups.size() < 256) scr->groups.push_back(group);
        g_ifCurScreenGroup = group;
        g_ifCurCreate = group;
        return group;
    }
    IfNode* parent = IfFindNode(parentName);
    if (parent == nullptr) return nullptr;
    if (parent->kind != IFK_GROUP && parent->kind != IFK_SCREENGROUP) return nullptr;
    IfNode* group = IfNewNode(IFK_GROUP, name);
    group->screen = parent->screen;
    group->parent = parent;
    parent->children.push_back(group);
    g_ifCurCreate = group;
    return group;
}

static bool IfGetElement(lua_State* L, int nargs, IfNode*& el, int& argStart, bool exact)
{
    const int top = lua_gettop(L);
    if (top > nargs && lua_type(L, 1) == LUA_TLIGHTUSERDATA)
    {
        argStart = 2;
        if (exact && top > nargs + 1) return false;
        el = (IfNode*)lua_topointer(L, 1);
    }
    else
    {
        argStart = 1;
        if (top < nargs || (exact && top > nargs + 1)) return false;
        el = g_ifCurCreate;
    }
    return el != nullptr;
}

static bool IfGetScreenGroup(lua_State* L, int nargs, IfNode*& el, int& argStart, bool exact)
{
    const int top = lua_gettop(L);
    if (top > nargs && lua_type(L, 1) == LUA_TLIGHTUSERDATA)
    {
        argStart = 2;
        if (exact && top > nargs + 1) return false;
        el = (IfNode*)lua_topointer(L, 1);
        if (el == nullptr || el->kind != IFK_SCREENGROUP) return false;
    }
    else
    {
        argStart = 1;
        if (top < nargs || (exact && top > nargs + 1)) return false;
        el = g_ifCurScreenGroup;
    }
    return el != nullptr;
}

static bool IfIsText(const IfNode* n) { return n != nullptr && (n->kind == IFK_TEXT || n->kind == IFK_FLASHYTEXT); }
static bool IfIsGroup(const IfNode* n) { return n != nullptr && (n->kind == IFK_GROUP || n->kind == IFK_SCREENGROUP); }

static int IfLua_GetCPointer(lua_State* L)
{
    if (g_ifCurCreate == nullptr) return 0;
    lua_pushlightuserdata(L, g_ifCurCreate);
    return 1;
}

static int IfLua_AddText(lua_State* L)
{
    if (lua_gettop(L) == 1 && g_ifCurCreate == nullptr && lua_isstring(L, 1))
    {
        const char* n = luaL_checklstring(L, 1, nullptr);
        IfNode* el = IfNewNode(IFK_TEXT, n ? n : "");
        el->enabled = true;
        el->font = "gamefont_small";
        el->fontHeight = IfFontHeight(el->font.c_str());
        IfAddToHierarchy(el, n);
    }
    return 0;
}

static int IfLua_AddFlashyText(lua_State* L)
{
    if (lua_gettop(L) == 1 && g_ifCurCreate == nullptr && lua_isstring(L, 1))
    {
        const char* n = luaL_checklstring(L, 1, nullptr);
        IfNode* el = IfNewNode(IFK_FLASHYTEXT, n ? n : "");
        el->enabled = true;
        IfAddToHierarchy(el, n);
    }
    return 0;
}

static int IfLua_AddImage(lua_State* L, IfKind kind)
{
    if (lua_gettop(L) == 1 && g_ifCurCreate == nullptr && lua_isstring(L, 1))
    {
        const char* n = luaL_checklstring(L, 1, nullptr);
        IfNode* el = IfNewNode(kind, n ? n : "");
        el->enabled = true;
        el->l = 0.0f; el->t = 0.0f; el->r = 100.0f; el->b = 100.0f;
        IfAddToHierarchy(el, n);
    }
    return 0;
}

static int IfLua_AddImageCall(lua_State* L) { return IfLua_AddImage(L, IFK_IMAGE); }
static int IfLua_AddMaskImage(lua_State* L) { return IfLua_AddImage(L, IFK_MASKIMAGE); }

static int IfLua_AddBorder(lua_State* L)
{
    if (lua_gettop(L) == 1 && g_ifCurCreate == nullptr && lua_isstring(L, 1))
    {
        const char* n = luaL_checklstring(L, 1, nullptr);
        IfNode* el = IfNewNode(IFK_BORDER, n ? n : "");
        el->enabled = true;
        el->l = 0.0f; el->t = 0.0f; el->r = 100.0f; el->b = 100.0f; el->bw = 0.0f; el->bh = 0.0f;
        IfAddToHierarchy(el, n);
    }
    return 0;
}

static int IfLua_AddModel(lua_State* L)
{
    if (lua_gettop(L) == 1 && g_ifCurCreate == nullptr && lua_isstring(L, 1))
    {
        const char* n = luaL_checklstring(L, 1, nullptr);
        IfNode* el = IfNewNode(IFK_MODEL, n ? n : "");
        el->enabled = true;
        IfAddToHierarchy(el, n);
    }
    return 0;
}

static int IfLua_AddContainer(lua_State* L)
{
    if (lua_gettop(L) == 1 && g_ifCurCreate == nullptr && lua_isstring(L, 1))
    {
        const char* n = luaL_checklstring(L, 1, nullptr);
        IfCreateGroupInHierarchy(n);
    }
    return 0;
}

static int IfLua_EndObj(lua_State* L)
{
    if (lua_gettop(L) == 1 && g_ifCurCreate != nullptr)
    {
        if (lua_isstring(L, 1)) luaL_checklstring(L, 1, nullptr);
        g_ifCurCreate = nullptr;
        g_ifCurScreenGroup = nullptr;
    }
    return 0;
}

static int IfLua_AddScreen(lua_State* L)
{
    if (lua_gettop(L) == 1 && lua_isstring(L, 1))
    {
        const char* n = luaL_checklstring(L, 1, nullptr);
        IfScreenState scr;
        scr.name = n ? n : "";
        g_ifScreens.push_back(scr);
        g_ifCurScreen = (int)g_ifScreens.size() - 1;
        g_ifCurCreate = nullptr;
        g_ifCurScreenGroup = nullptr;
    }
    return 0;
}

static int IfLua_SetScreenViewport(lua_State* L)
{
    if (lua_gettop(L) == 2 && lua_isstring(L, 1) && lua_isnumber(L, 2))
    {
        const char* n = luaL_checklstring(L, 1, nullptr);
        IfScreenState* scr = IfFindScreen(n ? n : "");
        if (scr != nullptr) scr->viewport = (int)lua_tonumber(L, 2);
    }
    return 0;
}

static int IfLua_EndScreen(lua_State* L)
{
    if (lua_gettop(L) == 1 && lua_isstring(L, 1))
    {
        if (g_ifCurScreen >= 0 && (size_t)g_ifCurScreen < g_ifScreens.size())
        {
            IfScreenState& scr = g_ifScreens[(size_t)g_ifCurScreen];
            for (size_t i = 0; i < scr.groups.size(); ++i)
            {
                scr.groups[i]->visible = true;
                scr.groups[i]->visible = false;
            }
        }
        g_ifCurScreen = -1;
    }
    return 0;
}

static bool g_ifUiDispatch;
static void IfUiQueueEvent(int kind, const std::string& name, bool arg);

static int IfLua_SetIFScreen(lua_State* L)
{
    if (lua_gettop(L) == 1 && lua_isstring(L, 1))
    {
        const char* n = luaL_checklstring(L, 1, nullptr);
        g_ifPopupOpen = false;
        if (g_ifUiDispatch)
        {
            IfUiQueueEvent(0  , std::string(), false);
            IfUiQueueEvent(1  , n ? n : "", true);
            return 0;
        }
        IfScreenState* scr = IfFindScreen(n ? n : "");
        if (scr != nullptr)
        {
            if (g_ifCurScreen >= 0 && (size_t)g_ifCurScreen < g_ifScreens.size())
                g_ifScreens[(size_t)g_ifCurScreen].onScreen = false;
            g_ifCurScreen = (int)(scr - &g_ifScreens[0]);
            scr->onScreen = true;
            for (size_t i = 0; i < scr->groups.size(); ++i) scr->groups[i]->visible = true;
        }
        else
        {
            checkpointf("IFACE1 SetIFScreen(\"%s\"): no such screen (retail's GuiManager would push an "
                        "empty screen)", n ? n : "");
        }
    }
    return 0;
}

static void IfUiQueueEvent(int kind, const std::string& name, bool arg);

static int IfLua_PushScreen(lua_State* L)
{
    const char* n = nullptr;
    if (lua_gettop(L) >= 1 && lua_isstring(L, 1)) n = luaL_checklstring(L, 1, nullptr);
    if (!g_ifScreenStack.empty() && g_ifScreenStack.size() >= 32) return 0;
    g_ifPopupOpen = false;
    g_ifScreenStack.push_back(n ? n : "");
    IfScreenState* scr = IfFindScreen(n ? n : "");
    if (scr != nullptr)
    {
        g_ifCurScreen = (int)(scr - &g_ifScreens[0]);
        scr->onScreen = true;
    }
    checkpointf("IFACE1 PushScreen(\"%s\"): stack %u (the Enter/Exit Lua events are IFACE3's job)",
                n ? n : "", (unsigned)g_ifScreenStack.size());
    if (g_ifUiDispatch)
    {
        IfUiQueueEvent(0, std::string(), true);
        IfUiQueueEvent(1, n ? n : "", true);
    }
    return 0;
}

static int IfLua_PopScreen(lua_State* L)
{
    if (g_ifScreenStack.empty()) return 0;
    if (lua_gettop(L) == 0 || !lua_isstring(L, 1))
    {
        g_ifScreenStack.pop_back();
        const std::string top = g_ifScreenStack.empty() ? std::string() : g_ifScreenStack.back();
        IfScreenState* scr = IfFindScreen(top);
        g_ifCurScreen = scr ? (int)(scr - &g_ifScreens[0]) : -1;
        checkpointf("IFACE1 PopScreen(): stack %u, now \"%s\"", (unsigned)g_ifScreenStack.size(), top.c_str());
        if (g_ifUiDispatch)
        {
            IfUiQueueEvent(0, std::string(), false);
            IfUiQueueEvent(1, top, false);
        }
        return 0;
    }
    const char* n = luaL_checklstring(L, 1, nullptr);
    for (int i = (int)g_ifScreenStack.size() - 1; i >= 0; --i)
    {
        if (g_ifScreenStack[(size_t)i] == (n ? n : ""))
        {
            g_ifScreenStack.resize((size_t)i + 1);
            IfScreenState* scr = IfFindScreen(g_ifScreenStack[(size_t)i]);
            g_ifCurScreen = scr ? (int)(scr - &g_ifScreens[0]) : -1;
            checkpointf("IFACE1 PopScreen(\"%s\"): stack %u", n ? n : "", (unsigned)g_ifScreenStack.size());
            if (g_ifUiDispatch)
            {
                IfUiQueueEvent(0, std::string(), false);
                IfUiQueueEvent(1, g_ifScreenStack[(size_t)i], false);
            }
            return 0;
        }
    }
    return 0;
}

static int IfLua_IsScreenInStack(lua_State* L)
{
    bool found = false;
    if (lua_isstring(L, 1))
    {
        const char* n = luaL_checklstring(L, 1, nullptr);
        for (size_t i = 0; i < g_ifScreenStack.size(); ++i)
            if (g_ifScreenStack[i] == (n ? n : "")) found = true;
    }
    lua_pushboolean(L, found);
    return 1;
}

static int IfLua_SetPos(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 2, el, a, false)) return 0;
    const int n = lua_gettop(L) - a + 1;
    float fx = 0.0f, fy = 0.0f;
    if (lua_isnumber(L, a) && lua_isnumber(L, a + 1))
    {
        fx = (float)luaL_checknumber(L, a);
        fy = (float)luaL_checknumber(L, a + 1);
    }
    if (n != 2 && lua_isnumber(L, a + 2)) el->z = (float)luaL_checknumber(L, a + 2);
    el->x = fx; el->y = fy;
    return 0;
}

static int IfLua_GetPos(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr) return 0;
    lua_pushnumber(L, el->x);
    lua_pushnumber(L, el->y);
    return 2;
}

static int IfLua_SetBasicRotation(lua_State* L)
{
    IfNode* el; int a;
    if (IfGetElement(L, 1, el, a, true) && lua_isnumber(L, a)) el->rotZ = (float)luaL_checknumber(L, a);
    return 0;
}

static int IfLua_SetRelativeRotation(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 3, el, a, true)) return 0;
    if (!lua_isnumber(L, a) || !lua_isnumber(L, a + 1) || !lua_isnumber(L, a + 2)) return 0;
    el->rotX += (float)luaL_checknumber(L, a);
    el->rotY += (float)luaL_checknumber(L, a + 1);
    el->rotZ += (float)luaL_checknumber(L, a + 2);
    return 0;
}

static int IfLua_SetRotation(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 3, el, a, true)) return 0;
    el->rotX = lua_isnumber(L, a) ? (float)luaL_checknumber(L, a) : 0.0f;
    el->rotY = lua_isnumber(L, a + 1) ? (float)luaL_checknumber(L, a + 1) : 0.0f;
    el->rotZ = lua_isnumber(L, a + 2) ? (float)luaL_checknumber(L, a + 2) : 0.0f;
    return 0;
}

static int IfLua_SetAlpha(lua_State* L)
{
    IfNode* el; int a;
    if (IfGetElement(L, 1, el, a, true) && lua_isnumber(L, a))
    {
        const float f = (float)luaL_checknumber(L, a);
        el->alpha = (f > 0.99f) ? (unsigned char)0xff : (unsigned char)(int)(f * 255.0f);
    }
    return 0;
}

static int IfLua_GetAlpha(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr) return 0;
    lua_pushnumber(L, (lua_Number)el->alpha);
    return 1;
}

static int IfLua_SetColor(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 3, el, a, true)) return 0;
    if (lua_isnumber(L, a) && lua_isnumber(L, a + 1) && lua_isnumber(L, a + 2))
    {
        el->cr = (unsigned char)(float)luaL_checknumber(L, a);
        el->cg = (unsigned char)(float)luaL_checknumber(L, a + 1);
        el->cb = (unsigned char)(float)luaL_checknumber(L, a + 2);
    }
    return 0;
}

static int IfLua_GetColor(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr) return 0;
    lua_pushnumber(L, (lua_Number)el->cr);
    lua_pushnumber(L, (lua_Number)el->cg);
    lua_pushnumber(L, (lua_Number)el->cb);
    return 3;
}

static int IfLua_SetZOrder(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true) || !lua_isnumber(L, a)) return 0;
    el->zorder = (unsigned char)(int)(float)luaL_checknumber(L, a);
    if (el == g_ifCurCreate && g_ifCurScreenGroup != nullptr && g_ifCurScreenGroup != el)
        g_ifCurScreenGroup->zorder = el->zorder;
    return 0;
}

static int IfLua_GetZOrder(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr) return 0;
    lua_pushnumber(L, (lua_Number)(int)el->zorder);
    return 1;
}

static int IfLua_BringToFront(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr) return 0;
    IfNode* p = el->parent;
    if (p != nullptr)
    {
        std::vector<IfNode*>::iterator it = std::find(p->children.begin(), p->children.end(), el);
        if (it != p->children.end()) { p->children.erase(it); p->children.push_back(el); }
        if (el == g_ifCurCreate && g_ifCurScreenGroup != nullptr && g_ifCurScreenGroup != el)
            g_ifCurScreenGroup->zorder = 255;
    }
    return 0;
}

static int IfLua_SendToBack(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr) return 0;
    IfNode* p = el->parent;
    if (p != nullptr)
    {
        std::vector<IfNode*>::iterator it = std::find(p->children.begin(), p->children.end(), el);
        if (it != p->children.end()) { p->children.erase(it); p->children.insert(p->children.begin(), el); }
        if (el == g_ifCurCreate && g_ifCurScreenGroup != nullptr && g_ifCurScreenGroup != el)
            g_ifCurScreenGroup->zorder = 0;
    }
    return 0;
}

static int IfLua_Enable(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr || !lua_isnumber(L, a)) return 0;
    el->enabled = (int)(float)luaL_checknumber(L, a) != 0;
    return 0;
}

static int IfLua_IsEnabled(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr) return 0;
    lua_pushnumber(L, (lua_Number)(el->enabled ? 1 : 0));
    return 1;
}

static int IfLua_IsGroup(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr) return 0;
    lua_pushnumber(L, (lua_Number)(IfIsGroup(el) ? 1 : 0));
    return 1;
}

static int IfLua_SetVis(lua_State* L)
{
    IfNode* el; int a;
    if (IfGetElement(L, 1, el, a, true)) el->enabled = lua_toboolean(L, a) != 0;
    return 0;
}

static int IfLua_SetEnabled(lua_State* L)
{
    IfNode* el; int a;
    if (IfGetElement(L, 1, el, a, true)) el->visible = lua_toboolean(L, a) != 0;
    return 0;
}

static int IfLua_GetVis(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr) return 0;
    lua_pushboolean(L, el->enabled);
    return 1;
}

static int IfLua_SetWidthHeight(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 2, el, a, true) || !lua_isnumber(L, a) || !lua_isnumber(L, a + 1)) return 0;
    el->scaleX = (float)luaL_checknumber(L, a);
    el->scaleY = (float)luaL_checknumber(L, a + 1);
    return 0;
}

static int IfLua_GetWidthHeight(lua_State* L)
{
    IfNode* el; int a;
    IfGetElement(L, 0, el, a, true);
    return 0;
}

static int IfLua_SetPosition(lua_State* L)
{
    IfNode* el; int a;
    if (IfGetElement(L, 1, el, a, false)) {   }
    return 0;
}

static int IfLua_GetPosition(lua_State* L)
{
    IfNode* el; int a;
    IfGetElement(L, 0, el, a, true);
    return 0;
}

static int IfLua_MouseOver(lua_State* L)
{
    if (lua_gettop(L) != 3 || lua_type(L, 1) != LUA_TLIGHTUSERDATA || !lua_isnumber(L, 2) || !lua_isnumber(L, 3))
        return 0;
    IfNode* el = (IfNode*)lua_topointer(L, 1);
    const float fx = (float)luaL_checknumber(L, 2), fy = (float)luaL_checknumber(L, 3);
    bool over = false;
    if (el != nullptr && el->hasHotspot && el->hsR >= el->hsL && el->hsB >= el->hsT)
        over = fx >= el->hsL && fx <= el->hsR && fy >= el->hsT && fy <= el->hsB;
    lua_pushboolean(L, over);
    lua_pushnumber(L, (lua_Number)fx);
    lua_pushnumber(L, (lua_Number)fy);
    return 3;
}

static int IfLua_TestHotSpot(lua_State* L)
{
    if (lua_gettop(L) != 1) return 0;
    IfNode* el = (IfNode*)lua_topointer(L, 1);
    lua_pushboolean(L, el != nullptr && el->hasHotspot);
    return 1;
}

static int IfLua_CreateHotSpot(lua_State* L)
{
    const int top = lua_gettop(L);
    if (top < 1 || (top > 3 && top != 5) || lua_type(L, 1) != LUA_TLIGHTUSERDATA) return 0;
    for (int i = 2; i <= top; ++i)
        if (!lua_isnumber(L, i)) return 0;
    IfNode* el = (IfNode*)lua_topointer(L, 1);
    if (el == nullptr) return 0;
    el->hasHotspot = true;
    if (top == 1) { el->hotspotKind = 1; el->hsL = el->hsT = 0.0f; el->hsR = el->hsB = 0.0f; }
    else if (top == 2)
    {
        const float rad = (float)luaL_checknumber(L, 2);
        el->hotspotKind = 1; el->hsL = -rad; el->hsT = -rad; el->hsR = rad; el->hsB = rad;
    }
    else if (top == 3)
    {
        el->hotspotKind = 2;
        el->hsL = 0.0f; el->hsT = 0.0f;
        el->hsR = (float)luaL_checknumber(L, 2); el->hsB = (float)luaL_checknumber(L, 3);
    }
    else
    {
        el->hotspotKind = 3;
        el->hsL = (float)luaL_checknumber(L, 2); el->hsT = (float)luaL_checknumber(L, 3);
        el->hsR = (float)luaL_checknumber(L, 4); el->hsB = (float)luaL_checknumber(L, 5);
    }
    return 0;
}

static int IfLua_RemoveHotSpot(lua_State* L)
{
    IfNode* el; int a;
    if (IfGetElement(L, 0, el, a, true) && el != nullptr) { el->hasHotspot = false; el->hotspotKind = 0; }
    return 0;
}

static int IfLua_TextSetString(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, false)) return 0;
    if (!IfIsText(el)) return 0;
    if (!lua_isstring(L, a)) return 0;
    const char* key = luaL_checklstring(L, a, nullptr);
    if (key == nullptr) return 0;
    std::map<std::string, std::string>::const_iterator it = g_loc.find(key);
    std::string val;
    bool resolved = false;
    if (it != g_loc.end() && !it->second.empty()) { val = it->second; resolved = true; }
    else { val = key; g_ifWantedLoc.insert(key); }
    const int iCase = (int)(float)luaL_optnumber(L, a + 1, 0.0);
    if (iCase != 0)
    {
        for (size_t i = 0; i < val.size(); ++i)
            val[i] = (char)(iCase > 0 ? toupper((unsigned char)val[i]) : tolower((unsigned char)val[i]));
    }
    el->textKey = key;
    el->text = val;
    el->textResolved = resolved;
    return 0;
}

static int IfLua_TextSetUString(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true)) return 0;
    if (!IfIsText(el) || !lua_isstring(L, a)) return 0;
    const char* s = luaL_checklstring(L, a, nullptr);
    el->textKey.clear();
    el->text = s ? s : "";
    el->textResolved = true;
    return 0;
}

static int IfLua_TextSetTextPosition(lua_State* L)
{
    IfNode* el; int a;
    if (IfGetElement(L, 1, el, a, false)) {   }
    return 0;
}

static int IfLua_TextSetFont(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true)) return 0;
    if (!IfIsText(el) || !lua_isstring(L, a)) return 0;
    el->font = luaL_checklstring(L, a, nullptr);
    el->fontHeight = IfFontHeight(el->font.c_str());
    return 0;
}

static int IfLua_TextSetJustify(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, false)) return 0;
    if (!IfIsText(el)) return 0;
    const int top = lua_gettop(L);
    for (int i = a; i <= top; ++i)
    {
        if (!lua_isstring(L, i)) continue;
        const std::string w = luaL_checklstring(L, i, nullptr);
        if (w == "Left" || w == "left") el->halign = "Left";
        else if (w == "Right" || w == "right") el->halign = "Right";
        else if (w == "hcenter") el->halign = "hcenter";
        else if (w == "top") el->valign = "top";
        else if (w == "bottom") el->valign = "bottom";
        else if (w == "vcenter") el->valign = "vcenter";
        else if (w == "baseline") el->valign = "baseline";
    }
    return 0;
}

static int IfLua_TextSetTextBreak(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true)) return 0;
    if (!IfIsText(el) || !lua_isstring(L, a)) return 0;
    const std::string w = luaL_checklstring(L, a, nullptr);
    el->textBreak = (w == "word") ? 1 : (w == "none_reformat") ? 2 : (w == "word_reformat") ? 3 : 0;
    return 0;
}

static int IfLua_TextSetTextScale(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 2, el, a, true)) return 0;
    if (!IfIsText(el) || !lua_isnumber(L, a) || !lua_isnumber(L, a + 1)) return 0;
    el->scaleX = (float)luaL_checknumber(L, a);
    el->scaleY = (float)luaL_checknumber(L, a + 1);
    return 0;
}

static int IfLua_TextGetScaleX(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || !IfIsText(el)) return 0;
    lua_pushnumber(L, (lua_Number)el->scaleX);
    return 1;
}

static int IfLua_TextGetScaleY(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || !IfIsText(el)) return 0;
    lua_pushnumber(L, (lua_Number)el->scaleY);
    return 1;
}

static int IfLua_TextGetExtent(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || !IfIsText(el)) return 0;
    lua_pushnumber(L, 0.0f);
    return 1;
}

static int IfLua_TextGetDisplayRect(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || !IfIsText(el)) return 0;
    lua_pushnumber(L, (lua_Number)el->l);
    lua_pushnumber(L, (lua_Number)el->t);
    lua_pushnumber(L, (lua_Number)(el->l + el->textw));
    lua_pushnumber(L, (lua_Number)(el->t + el->texth));
    return 4;
}

static int IfLua_TextSetTextBox(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 2, el, a, true)) return 0;
    if (!IfIsText(el) || !lua_isnumber(L, a) || !lua_isnumber(L, a + 1)) return 0;
    el->textw = (float)(int)(float)luaL_checknumber(L, a);
    el->texth = (float)(int)(float)luaL_checknumber(L, a + 1);
    return 0;
}

static int IfLua_TextSetStyle(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true)) return 0;
    if (!IfIsText(el) || !lua_isstring(L, a)) return 0;
    const std::string w = luaL_checklstring(L, a, nullptr);
    el->style = (w == "shadow" || w == "glow" || w == "big_glow") ? 1 : (w == "selected") ? 2 : 0;
    return 0;
}

static int IfLua_TextSetLeading(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true)) return 0;
    if (!IfIsText(el) || !lua_isnumber(L, a)) return 0;
    el->leading = (float)luaL_checknumber(L, a);
    return 0;
}

static int IfLua_TextGetLeading(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || !IfIsText(el)) return 0;
    lua_pushnumber(L, (lua_Number)el->leading);
    return 1;
}

static int IfLua_FlashySetup(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 3, el, a, false)) return 0;
    if (el->kind != IFK_FLASHYTEXT) return 0;
    if (lua_isnumber(L, a)) el->flashDelay = (float)luaL_checknumber(L, a);
    if (lua_isnumber(L, a + 1)) el->bgFlipped = lua_toboolean(L, a + 1) != 0;
    if (lua_isnumber(L, a + 2)) el->bgWidth = (float)luaL_checknumber(L, a + 2);
    if (lua_isnumber(L, a + 3)) el->bgXFlipped = lua_toboolean(L, a + 3) != 0;
    if (lua_isnumber(L, a + 4)) el->bgTail = (float)luaL_checknumber(L, a + 4);
    return 0;
}

static int IfLua_FlashySetTextColor(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 3, el, a, false)) return 0;
    if (el->kind != IFK_FLASHYTEXT) return 0;
    if (lua_isnumber(L, a) && lua_isnumber(L, a + 1) && lua_isnumber(L, a + 2))
    {
        el->tr = (unsigned char)(float)luaL_checknumber(L, a);
        el->tg = (unsigned char)(float)luaL_checknumber(L, a + 1);
        el->tb = (unsigned char)(float)luaL_checknumber(L, a + 2);
    }
    return 0;
}

static int IfLua_FlashySetBackground(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 3, el, a, false)) return 0;
    if (el->kind != IFK_FLASHYTEXT) return 0;
    if (lua_isstring(L, a)) el->bgLeft = luaL_checklstring(L, a, nullptr);
    if (lua_isstring(L, a + 1)) el->bgMid = luaL_checklstring(L, a + 1, nullptr);
    if (lua_isstring(L, a + 2)) el->bgRight = luaL_checklstring(L, a + 2, nullptr);
    return 0;
}

static int IfLua_FlashySetBackgroundSize(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 4, el, a, false)) return 0;
    if (el->kind != IFK_FLASHYTEXT) return 0;
    if (lua_isnumber(L, a)) el->bgOffX = (float)luaL_checknumber(L, a);
    if (lua_isnumber(L, a + 1)) el->bgOffY = (float)luaL_checknumber(L, a + 1);
    if (lua_isnumber(L, a + 2)) el->bgExpandX = (float)luaL_checknumber(L, a + 2);
    if (lua_isnumber(L, a + 3)) el->bgExpandY = (float)luaL_checknumber(L, a + 3);
    return 0;
}

static int IfLua_FlashySetBackgroundRightJustify(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, false)) return 0;
    if (el->kind != IFK_FLASHYTEXT) return 0;
    el->bgRightJustify = lua_toboolean(L, a) != 0;
    return 0;
}

static int IfLua_FlashyStartFlashiness(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true)) return 0;
    if (el->kind != IFK_FLASHYTEXT) return 0;
    el->flashStarted = true;
    return 0;
}

static int IfLua_ImageSetTexture(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true)) return 0;
    if (!lua_isstring(L, a)) return 0;
    if (el->kind == IFK_IMAGE || el->kind == IFK_MASKIMAGE) el->texture = luaL_checklstring(L, a, nullptr);
    return 0;
}

static int IfLua_ImageSetRect(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 4, el, a, true)) return 0;
    if (el->kind != IFK_IMAGE && el->kind != IFK_MASKIMAGE) return 0;
    if (lua_isnumber(L, a)) el->l = (float)luaL_checknumber(L, a);
    if (lua_isnumber(L, a + 1)) el->t = (float)luaL_checknumber(L, a + 1);
    if (lua_isnumber(L, a + 2)) el->r = (float)luaL_checknumber(L, a + 2);
    if (lua_isnumber(L, a + 3)) el->b = (float)luaL_checknumber(L, a + 3);
    return 0;
}

static int IfLua_ImageSetTexCoords(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 4, el, a, false)) return 0;
    if (el->kind != IFK_IMAGE && el->kind != IFK_MASKIMAGE) return 0;
    if (lua_isnumber(L, a)) el->uvsL = (float)luaL_checknumber(L, a);
    if (lua_isnumber(L, a + 1)) el->uvsT = (float)luaL_checknumber(L, a + 1);
    if (lua_isnumber(L, a + 2)) el->uvsR = (float)luaL_checknumber(L, a + 2);
    if (lua_isnumber(L, a + 3)) el->uvsB = (float)luaL_checknumber(L, a + 3);
    el->uvsDiag = lua_gettop(L) >= a + 4 && lua_toboolean(L, a + 4) != 0;
    return 0;
}

static int IfLua_ImageGetRect(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true)) return 0;
    if (el->kind != IFK_IMAGE && el->kind != IFK_MASKIMAGE) return 0;
    lua_pushnumber(L, (lua_Number)el->l); lua_pushnumber(L, (lua_Number)el->t);
    lua_pushnumber(L, (lua_Number)el->r); lua_pushnumber(L, (lua_Number)el->b);
    return 4;
}

static int IfLua_ImageGetTexCoords(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true)) return 0;
    if (el->kind != IFK_IMAGE && el->kind != IFK_MASKIMAGE) return 0;
    lua_pushnumber(L, (lua_Number)el->uvsL); lua_pushnumber(L, (lua_Number)el->uvsT);
    lua_pushnumber(L, (lua_Number)el->uvsR); lua_pushnumber(L, (lua_Number)el->uvsB);
    return 4;
}

static int IfLua_MaskSetMaskTexture(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true)) return 0;
    if (el->kind != IFK_MASKIMAGE || !lua_isstring(L, a)) return 0;
    el->maskTexture = luaL_checklstring(L, a, nullptr);
    return 0;
}

static int IfLua_MaskSetMaskTexCoords(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 4, el, a, false)) return 0;
    if (el->kind != IFK_MASKIMAGE) return 0;
    return 0;
}

static int IfLua_MaskGetMaskTexCoords(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el == nullptr) return 0;
    if (el->kind != IFK_MASKIMAGE) return 0;
    lua_pushnumber(L, 0.0f); lua_pushnumber(L, 0.0f); lua_pushnumber(L, 1.0f); lua_pushnumber(L, 1.0f);
    return 4;
}

static int IfLua_BorderSetTexture(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true)) return 0;
    if (el->kind != IFK_BORDER || !lua_isstring(L, a)) return 0;
    el->texture = luaL_checklstring(L, a, nullptr);
    return 0;
}

static int IfLua_BorderSetRect(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 4, el, a, false)) return 0;
    if (el->kind != IFK_BORDER) return 0;
    if (lua_isnumber(L, a)) el->l = (float)luaL_checknumber(L, a);
    if (lua_isnumber(L, a + 1)) el->t = (float)luaL_checknumber(L, a + 1);
    if (lua_isnumber(L, a + 2)) el->r = (float)luaL_checknumber(L, a + 2);
    if (lua_isnumber(L, a + 3)) el->b = (float)luaL_checknumber(L, a + 3);
    if (lua_isnumber(L, a + 4)) el->bw = (float)luaL_checknumber(L, a + 4);
    if (lua_isnumber(L, a + 5)) el->bh = (float)luaL_checknumber(L, a + 5);
    return 0;
}

static int IfLua_BorderSetTexCoords(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 4, el, a, false)) return 0;
    if (el->kind != IFK_BORDER) return 0;
    if (lua_isnumber(L, a)) el->uvsL = (float)luaL_checknumber(L, a);
    if (lua_isnumber(L, a + 1)) el->uvsT = (float)luaL_checknumber(L, a + 1);
    if (lua_isnumber(L, a + 2)) el->uvsR = (float)luaL_checknumber(L, a + 2);
    if (lua_isnumber(L, a + 3)) el->uvsB = (float)luaL_checknumber(L, a + 3);
    if (lua_isnumber(L, a + 4)) el->uvsW = (float)luaL_checknumber(L, a + 4);
    if (lua_isnumber(L, a + 5)) el->uvsH = (float)luaL_checknumber(L, a + 5);
    el->uvsDiag = lua_gettop(L) >= a + 6 && lua_toboolean(L, a + 6) != 0;
    return 0;
}

static int IfLua_BorderGetRect(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true)) return 0;
    if (el->kind != IFK_BORDER) return 0;
    lua_pushnumber(L, (lua_Number)el->l); lua_pushnumber(L, (lua_Number)el->t);
    lua_pushnumber(L, (lua_Number)el->r); lua_pushnumber(L, (lua_Number)el->b);
    lua_pushnumber(L, (lua_Number)el->bw); lua_pushnumber(L, (lua_Number)el->bh);
    return 6;
}

static int IfLua_BorderGetTexCoords(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true)) return 0;
    if (el->kind != IFK_BORDER) return 0;
    lua_pushnumber(L, (lua_Number)el->uvsL); lua_pushnumber(L, (lua_Number)el->uvsT);
    lua_pushnumber(L, (lua_Number)el->uvsR); lua_pushnumber(L, (lua_Number)el->uvsB);
    lua_pushnumber(L, (lua_Number)el->uvsW); lua_pushnumber(L, (lua_Number)el->uvsH);
    return 6;
}

static int IfLua_ModelSetModel(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true)) return 0;
    if (el->kind != IFK_MODEL || !lua_isstring(L, a)) return 0;
    el->model = luaL_checklstring(L, a, nullptr);
    return 0;
}

static int IfLua_ModelSetScale(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true) || el->kind != IFK_MODEL || !lua_isnumber(L, a)) return 0;
    el->modelScale = (float)luaL_checknumber(L, a);
    return 0;
}

static int IfLua_ModelGetScale(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el->kind != IFK_MODEL) return 0;
    lua_pushnumber(L, (lua_Number)el->modelScale);
    return 1;
}

static int IfLua_ModelSetDepth(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 1, el, a, true) || el->kind != IFK_MODEL || !lua_isnumber(L, a)) return 0;
    el->modelDepth = (float)luaL_checknumber(L, a);
    return 0;
}

static int IfLua_ModelGetDepth(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el->kind != IFK_MODEL) return 0;
    lua_pushnumber(L, (lua_Number)el->modelDepth);
    return 1;
}

static int IfLua_ModelSetTranslation(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 3, el, a, false) || el->kind != IFK_MODEL) return 0;
    if (lua_isnumber(L, a)) el->x = (float)luaL_checknumber(L, a);
    if (lua_isnumber(L, a + 1)) el->y = (float)luaL_checknumber(L, a + 1);
    if (lua_isnumber(L, a + 2)) el->z = (float)luaL_checknumber(L, a + 2);
    return 0;
}

static int IfLua_ModelGetTranslation(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el->kind != IFK_MODEL) return 0;
    lua_pushnumber(L, (lua_Number)el->x); lua_pushnumber(L, (lua_Number)el->y); lua_pushnumber(L, (lua_Number)el->z);
    return 3;
}

static int IfLua_ModelSetRotation(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 4, el, a, false) || el->kind != IFK_MODEL) return 0;
    if (lua_isnumber(L, a)) el->qs = (float)luaL_checknumber(L, a);
    if (lua_isnumber(L, a + 1)) el->qx = (float)luaL_checknumber(L, a + 1);
    if (lua_isnumber(L, a + 2)) el->qy = (float)luaL_checknumber(L, a + 2);
    if (lua_isnumber(L, a + 3)) el->qz = (float)luaL_checknumber(L, a + 3);
    return 0;
}

static int IfLua_ModelGetRotation(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetElement(L, 0, el, a, true) || el->kind != IFK_MODEL) return 0;
    lua_pushnumber(L, (lua_Number)el->qs); lua_pushnumber(L, (lua_Number)el->qx);
    lua_pushnumber(L, (lua_Number)el->qy); lua_pushnumber(L, (lua_Number)el->qz);
    return 4;
}

static int IfLua_ModelStub(lua_State* L)
{
    if (lua_gettop(L) >= 2 && lua_isstring(L, 2))
        checkpointf("IFACE1 IFModel %s(\"%s\"): the model element's mesh/animation is IFACE2's draw",
                    "call", luaL_checklstring(L, 2, nullptr));
    return 0;
}

static int IfLua_SetScreenPosition(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetScreenGroup(L, 2, el, a, true)) return 0;
    if (!lua_isnumber(L, a) || !lua_isnumber(L, a + 1)) return 0;
    el->srelX = (float)luaL_checknumber(L, a);
    el->srelY = (float)luaL_checknumber(L, a + 1);
    return 0;
}

static int IfLua_SetUseSafezone(lua_State* L)
{
    IfNode* el; int a;
    if (!IfGetScreenGroup(L, 1, el, a, true)) return 0;
    if (!lua_isnumber(L, a)) return 0;
    el->useSafeZone = (float)luaL_checknumber(L, a) >= 0.1f;
    return 0;
}

static int IfLua_GetScreenInfo(lua_State* L)
{
    lua_pushnumber(L, (lua_Number)SCREEN_W);
    lua_pushnumber(L, (lua_Number)SCREEN_H);
    lua_pushnumber(L, 1.0);
    lua_pushnumber(L, 0.75 / ((double)SCREEN_W / (double)SCREEN_H));
    return 4;
}

static int IfLua_GetSafeScreenInfo(lua_State* L)
{
    const double safe = 1.0;
    lua_pushnumber(L, (lua_Number)(SCREEN_W * safe));
    lua_pushnumber(L, (lua_Number)(SCREEN_H * safe));
    lua_pushnumber(L, 1.0);
    return 3;
}

static int IfLua_GetFontHeight(lua_State* L)
{
    const char* n = luaL_checklstring(L, 1, nullptr);
    lua_pushnumber(L, (lua_Number)IfFontHeight(n));
    return 1;
}

static int IfLua_GetShellActive(lua_State* L) { lua_pushboolean(L, true); return 1; }

static int IfLua_GetLocalizeStr(lua_State* L)
{
    const int top = lua_gettop(L);
    if (top != 1 && top != 2) return 0;
    if (!lua_isstring(L, 1)) return 0;
    const char* key = luaL_checklstring(L, 1, nullptr);
    std::map<std::string, std::string>::const_iterator it = key ? g_loc.find(key) : g_loc.end();
    if (it != g_loc.end() && !it->second.empty()) { lua_pushstring(L, it->second.c_str()); return 1; }
    if (key != nullptr) g_ifWantedLoc.insert(key);
    if (top == 2 && lua_toboolean(L, 2) != 0) return 0;
    lua_pushstring(L, key ? key : "");
    return 1;
}

static int IfLua_IsErrorBoxOpen(lua_State* L) { lua_pushboolean(L, g_ifErrorOpen); return 1; }
static int IfLua_IsPopupOpen(lua_State* L) { lua_pushboolean(L, g_ifPopupOpen); return 1; }
static int IfLua_OpenPopup(lua_State* L)
{
    if (lua_isstring(L, 1)) g_ifPopupOpen = true;
    return 0;
}
static int IfLua_ClosePopup(lua_State* L) { g_ifPopupOpen = false; return 0; }
static int IfLua_OpenErrorBox(lua_State* L)
{
    g_ifErrorOpen = true;
    if (lua_isnumber(L, 1)) g_ifErrorLevel = (int)(float)lua_tonumber(L, 1);
    return 0;
}
static int IfLua_CloseErrorBox(lua_State* L) { g_ifErrorOpen = false; return 0; }
static int IfLua_GetErrorLevel(lua_State* L) { lua_pushnumber(L, (lua_Number)g_ifErrorLevel); return 1; }
static int IfLua_SetIgnoreInputs(lua_State* L) { g_ifIgnoreInputs = lua_toboolean(L, 1) != 0; return 0; }

static int IfLua_MovieCall(lua_State* L)
{
    if (lua_gettop(L) >= 1 && lua_isstring(L, 1))
        checkpointf("IFACE1 shell flow: \"%s\" requested (IFACE5 plays it)", luaL_checklstring(L, 1, nullptr));
    return 0;
}
static int IfLua_False(lua_State* L) { lua_pushboolean(L, false); return 1; }

static int IfLua_ShellDataFile(lua_State* L)
{
    if (lua_isstring(L, 1))
        checkpointf("IFACE1 shell flow: ReadDataFile(\"%s\") - the native shell already loads its data (M480)",
                    luaL_checklstring(L, 1, nullptr));
    return 0;
}

static int IfLua_SetPS2ModelMemory(lua_State* L) { return 0; }

struct IfBind { const char* name; lua_CFunction fn; };
static int g_ifBindCount = 0;
static void GcInstallStubs(lua_State* L);
static void IfInstallCallbacks(lua_State* L)
{
    const IfBind binds[] = {
        { "ScriptCB_AddIFScreen", IfLua_AddScreen },
        { "ScriptCB_SetIFScreenViewport", IfLua_SetScreenViewport },
        { "ScriptCB_EndIFScreen", IfLua_EndScreen },
        { "ScriptCB_AddIFText", IfLua_AddText },
        { "ScriptCB_AddIFFlashyText", IfLua_AddFlashyText },
        { "ScriptCB_AddIFImage", IfLua_AddImageCall },
        { "ScriptCB_AddIFMaskImage", IfLua_AddMaskImage },
        { "ScriptCB_AddIFBorder", IfLua_AddBorder },
        { "ScriptCB_AddIFModel", IfLua_AddModel },
        { "ScriptCB_AddIFContainer", IfLua_AddContainer },
        { "ScriptCB_EndIFObj", IfLua_EndObj },
        { "ScriptCB_IFObj_GetCPointer", IfLua_GetCPointer },
        { "ScriptCB_IFObj_SetPos", IfLua_SetPos },
        { "ScriptCB_IFObj_GetPos", IfLua_GetPos },
        { "ScriptCB_IFObj_SetBasicRotation", IfLua_SetBasicRotation },
        { "ScriptCB_IFObj_SetRelativeRotation", IfLua_SetRelativeRotation },
        { "ScriptCB_IFObj_SetRotation", IfLua_SetRotation },
        { "ScriptCB_IFObj_SetAlpha", IfLua_SetAlpha },
        { "ScriptCB_IFObj_GetAlpha", IfLua_GetAlpha },
        { "ScriptCB_IFObj_SetColor", IfLua_SetColor },
        { "ScriptCB_IFObj_GetColor", IfLua_GetColor },
        { "ScriptCB_IFObj_SetZOrder", IfLua_SetZOrder },
        { "ScriptCB_IFObj_GetZOrder", IfLua_GetZOrder },
        { "ScriptCB_IFObj_BringToFront", IfLua_BringToFront },
        { "ScriptCB_IFObj_SendToBack", IfLua_SendToBack },
        { "ScriptCB_IFObj_Enable", IfLua_Enable },
        { "ScriptCB_IFObj_IsEnabled", IfLua_IsEnabled },
        { "ScriptCB_IFObj_IsGroup", IfLua_IsGroup },
        { "ScriptCB_IFObj_SetVis", IfLua_SetVis },
        { "ScriptCB_IFObj_SetEnabled", IfLua_SetEnabled },
        { "ScriptCB_IFObj_GetVis", IfLua_GetVis },
        { "ScriptCB_IFObj_SetWidthHeight", IfLua_SetWidthHeight },
        { "ScriptCB_IFObj_GetWidthHeight", IfLua_GetWidthHeight },
        { "ScriptCB_IFObj_SetPosition", IfLua_SetPosition },
        { "ScriptCB_IFObj_GetPosition", IfLua_GetPosition },
        { "ScriptCB_IFObj_MouseOver", IfLua_MouseOver },
        { "ScriptCB_IFObj_TestHotSpot", IfLua_TestHotSpot },
        { "ScriptCB_IFObj_CreateHotSpot", IfLua_CreateHotSpot },
        { "ScriptCB_IFObj_RemoveHotSpot", IfLua_RemoveHotSpot },
        { "ScriptCB_IFObj_SetScreenPosition", IfLua_SetScreenPosition },
        { "ScriptCB_IFObj_SetUseSafezone", IfLua_SetUseSafezone },
        { "ScriptCB_IFText_SetString", IfLua_TextSetString },
        { "ScriptCB_IFText_SetUString", IfLua_TextSetUString },
        { "ScriptCB_IFText_SetTextPosition", IfLua_TextSetTextPosition },
        { "ScriptCB_IFText_SetFont", IfLua_TextSetFont },
        { "ScriptCB_IFText_SetJustify", IfLua_TextSetJustify },
        { "ScriptCB_IFText_SetTextBreak", IfLua_TextSetTextBreak },
        { "ScriptCB_IFText_SetTextScale", IfLua_TextSetTextScale },
        { "ScriptCB_IFText_GetTextScaleX", IfLua_TextGetScaleX },
        { "ScriptCB_IFText_GetTextScaleY", IfLua_TextGetScaleY },
        { "ScriptCB_IFText_GetTextExtent", IfLua_TextGetExtent },
        { "ScriptCB_IFText_GetDisplayRect", IfLua_TextGetDisplayRect },
        { "ScriptCB_IFText_SetTextBox", IfLua_TextSetTextBox },
        { "ScriptCB_IFText_SetTextStyle", IfLua_TextSetStyle },
        { "ScriptCB_IFText_SetLeading", IfLua_TextSetLeading },
        { "ScriptCB_IFText_GetLeading", IfLua_TextGetLeading },
        { "ScriptCB_IFFlashyText_Setup", IfLua_FlashySetup },
        { "ScriptCB_IFFlashyText_SetTextColor", IfLua_FlashySetTextColor },
        { "ScriptCB_IFFlashyText_SetBackground", IfLua_FlashySetBackground },
        { "ScriptCB_IFFlashyText_SetBackgroundSize", IfLua_FlashySetBackgroundSize },
        { "ScriptCB_IFFlashyText_SetBackgroundRightJustify", IfLua_FlashySetBackgroundRightJustify },
        { "ScriptCB_IFFlashyText_StartFlashiness", IfLua_FlashyStartFlashiness },
        { "ScriptCB_IFImage_SetTexture", IfLua_ImageSetTexture },
        { "ScriptCB_IFImage_SetRect", IfLua_ImageSetRect },
        { "ScriptCB_IFImage_SetTexCoords", IfLua_ImageSetTexCoords },
        { "ScriptCB_IFImage_GetRect", IfLua_ImageGetRect },
        { "ScriptCB_IFImage_GetTexCoords", IfLua_ImageGetTexCoords },
        { "ScriptCB_IFMaskImage_SetMaskTexture", IfLua_MaskSetMaskTexture },
        { "ScriptCB_IFMaskImage_SetMaskTexCoords", IfLua_MaskSetMaskTexCoords },
        { "ScriptCB_IFMaskImage_GetMaskTexCoords", IfLua_MaskGetMaskTexCoords },
        { "ScriptCB_IFBorder_SetTexture", IfLua_BorderSetTexture },
        { "ScriptCB_IFBorder_SetRect", IfLua_BorderSetRect },
        { "ScriptCB_IFBorder_SetTexCoords", IfLua_BorderSetTexCoords },
        { "ScriptCB_IFBorder_GetRect", IfLua_BorderGetRect },
        { "ScriptCB_IFBorder_GetTexCoords", IfLua_BorderGetTexCoords },
        { "ScriptCB_IFModel_SetModel", IfLua_ModelSetModel },
        { "ScriptCB_IFModel_SetScale", IfLua_ModelSetScale },
        { "ScriptCB_IFModel_GetScale", IfLua_ModelGetScale },
        { "ScriptCB_IFModel_SetDepth", IfLua_ModelSetDepth },
        { "ScriptCB_IFModel_GetDepth", IfLua_ModelGetDepth },
        { "ScriptCB_IFModel_SetTranslation", IfLua_ModelSetTranslation },
        { "ScriptCB_IFModel_GetTranslation", IfLua_ModelGetTranslation },
        { "ScriptCB_IFModel_SetRotation", IfLua_ModelSetRotation },
        { "ScriptCB_IFModel_GetRotation", IfLua_ModelGetRotation },
        { "ScriptCB_IFModel_SetAnimation", IfLua_ModelStub },
        { "ScriptCB_IFModel_QueueAnimation", IfLua_ModelStub },
        { "ScriptCB_IFModel_SetAnimationBanks", IfLua_ModelStub },
        { "ScriptCB_IFModel_SetAnimationTime", IfLua_ModelStub },
        { "ScriptCB_IFModel_AttachModel", IfLua_ModelStub },
        { "ScriptCB_IFModel_SetOmegaY", IfLua_ModelStub },
        { "ScriptCB_IFModel_UpdateAnimation", IfLua_ModelStub },
        { "ScriptCB_IFModel_SetAnimationLooping", IfLua_ModelStub },
        { "ScriptCB_IFModel_SetLighting", IfLua_ModelStub },
        { "ScriptCB_SetIFScreen", IfLua_SetIFScreen },
        { "ScriptCB_PushScreen", IfLua_PushScreen },
        { "ScriptCB_PopScreen", IfLua_PopScreen },
        { "ScriptCB_IsScreenInStack", IfLua_IsScreenInStack },
        { "ScriptCB_OpenPopup", IfLua_OpenPopup },
        { "ScriptCB_ClosePopup", IfLua_ClosePopup },
        { "ScriptCB_IsPopupOpen", IfLua_IsPopupOpen },
        { "ScriptCB_IsErrorBoxOpen", IfLua_IsErrorBoxOpen },
        { "ScriptCB_OpenErrorBox", IfLua_OpenErrorBox },
        { "ScriptCB_CloseErrorBox", IfLua_CloseErrorBox },
        { "ScriptCB_GetErrorLevel", IfLua_GetErrorLevel },
        { "ScriptCB_SetIgnoreInputs", IfLua_SetIgnoreInputs },
        { "ScriptCB_GetScreenInfo", IfLua_GetScreenInfo },
        { "ScriptCB_GetSafeScreenInfo", IfLua_GetSafeScreenInfo },
        { "ScriptCB_GetFontHeight", IfLua_GetFontHeight },
        { "ScriptCB_GetShellActive", IfLua_GetShellActive },
        { "ScriptCB_getlocalizestr", IfLua_GetLocalizeStr },
        { "ScriptCB_OpenMovie", IfLua_MovieCall },
        { "ScriptCB_CloseMovie", IfLua_MovieCall },
        { "ScriptCB_PlayMovie", IfLua_MovieCall },
        { "ScriptCB_StopMovie", IfLua_MovieCall },
        { "ScriptCB_SetMovieAudioBus", IfLua_MovieCall },
        { "ScriptCB_SetShellMusic", IfLua_MovieCall },
        { "ScriptCB_SndBusFade", IfLua_MovieCall },
        { "ScriptCB_OpenAudioStream", IfLua_MovieCall },
        { "ScriptCB_IsMoviePlaying", IfLua_False },
        { "ScriptCB_AreMoviePropertiesPlaying", IfLua_False },
        { "ScriptCB_IsPropertyPlayingNow", IfLua_False },
        { "ScriptCB_InMultiplayer", IfLua_False },
        { "ScriptCB_IsInShell", IfLua_False },
        { "ScriptCB_ReadDataFile", IfLua_ShellDataFile },
        { "ReadDataFile", IfLua_ShellDataFile },
        { "OpenAudioStream", IfLua_MovieCall },
        { "ScriptCB_OpenAudioStream", IfLua_MovieCall },
        { "ScriptCB_SetPS2ModelMemory", IfLua_SetPS2ModelMemory },
        { "SetPS2ModelMemory", IfLua_SetPS2ModelMemory },
    };
    for (size_t i = 0; i < sizeof(binds) / sizeof(binds[0]); ++i) lua_register(L, binds[i].name, binds[i].fn);
    GcInstallStubs(L);
    g_ifBindCount = (int)(sizeof(binds) / sizeof(binds[0]));
}
