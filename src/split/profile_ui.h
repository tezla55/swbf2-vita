
static const char kVKeyboardKeys[104] = {
    'A','B','C','D','E','F','G','H','I','J','K','L','M',
    'N','O','P','Q','R','S','T','U','V','W','X','Y','Z',
    'a','b','c','d','e','f','g','h','i','j','k','l','m',
    'n','o','p','q','r','s','t','u','v','w','x','y','z',
    '0','1','2','3','4','5','6','7','8','9','@','.','-',
    ' ','#','$','%','&','(',')','[',']','*','+','\'','"',
    '!','=','^','{','}','_','<','>',':',';','?','`','|',
    '/',',','~',' ',' ',' ',' ',' ',' ',' ',' ',' ',' ',
};
static const int VK_COLS = 13, VK_ROWS = 4;
static const size_t VK_MAXLEN = 10;

struct ProfileUiState
{
    int listCur = 0;
    std::string text;
    int cx = 0, cy = VK_ROWS;
    int btn = 2;
    bool symbols = false;
};
static ProfileUiState g_profUi;

static bool ProfileUiTop(const char* tag)
{
    const UiScreenState* t = UiTop();
    return t != nullptr && t->id == UI_SCREEN_GC && t->tag == tag;
}
static bool ProfileUiShown() { return ProfileUiTop("profiles") || ProfileUiTop("vkey"); }

static void ProfileUiOpenKeyboard()
{
    g_profUi.text = ProfileUniqueDefaultName();
    g_profUi.cx = 0; g_profUi.cy = VK_ROWS; g_profUi.btn = 2; g_profUi.symbols = false;
    UiScreenState s; s.id = UI_SCREEN_GC; s.tag = "vkey"; s.title = LocString("ifs.vkeyboard.title_login", "Enter profile name:");
    UiPush(s);
    checkpointf("PROFILEUI keyboard: open, default \"%s\"", g_profUi.text.c_str());
}

static int ProfileUiRowKeys(int row) { return (g_profUi.symbols && row == 3) ? 3 : VK_COLS; }
static char ProfileUiKey(int row, int col) { return kVKeyboardKeys[(g_profUi.symbols ? VK_COLS * VK_ROWS : 0) + row * VK_COLS + col]; }

static void ProfileUiAccept()
{
    std::string n = g_profUi.text;
    while (!n.empty() && n.back() == ' ') n.pop_back();
    while (!n.empty() && n.front() == ' ') n.erase(n.begin());
    if (n.size() <= 2)
    {
        checkpointf("PROFILEUI keyboard: \"%s\" too short", n.c_str());
        UiPush(GcBuildYesNo("profdup", LocString("ifs.vkeyboard.tooshort", "The name entered is too short."), "prof:dupok", "prof:dupok"));
        return;
    }
    if (ProfileNameTaken(n))
    {
        checkpointf("PROFILEUI keyboard: \"%s\" is taken", n.c_str());
        UiPush(GcBuildYesNo("profdup", LocString("ifs.Profile.dupname", "Entered name is already in use"), "prof:dupok", "prof:dupok"));
        return;
    }
    g_profilePendingName = n;
    UiPop();
    UiPush(GcBuildDifficulty());
    checkpointf("PROFILEUI keyboard: accepted \"%s\" -> Select Difficulty", n.c_str());
}

static bool ProfileUiInput(uint32_t pressed)
{
    if (ProfileUiTop("profiles"))
    {
        ProfilesLoad();
        const int n = (int)g_prof.list.size();
        const bool canCreate = g_prof.list.size() < PROFILE_MAX;
        const int last = canCreate ? n : n - 1;
        if (g_profUi.listCur > last) g_profUi.listCur = std::max(0, last);
        if (pressed & SCE_CTRL_UP)   { if (g_profUi.listCur > 0) { --g_profUi.listCur; PlayUiSoundEffect(UI_SFX_NAVIGATE); } }
        if (pressed & SCE_CTRL_DOWN) { if (g_profUi.listCur < last) { ++g_profUi.listCur; PlayUiSoundEffect(UI_SFX_NAVIGATE); } }
        if (pressed & SCE_CTRL_CROSS)
        {
            PlayUiSoundEffect(UI_SFX_CONFIRM);
            if (g_profUi.listCur < n)
            {
                UiScreenState* t = UiTop();
                for (size_t r = 0; r < t->rows.size(); ++r)
                    if (t->rows[r].key == "prof:pick:" + std::to_string(g_profUi.listCur)) { g_uiPendingAction = UI_ACT_GC; g_uiPendingRow = (int)r; break; }
            }
            else if (canCreate) ProfileUiOpenKeyboard();
        }
        if ((pressed & SCE_CTRL_SQUARE) && g_profUi.listCur < n)
        {
            PlayUiSoundEffect(UI_SFX_CONFIRM);
            UiPush(GcBuildYesNo("profdelask", LocString("ifs.Profile.confirm_delete", "Are you sure you want to delete this profile?"),
                                "prof:delyes:" + std::to_string(g_profUi.listCur), "prof:delno"));
        }
        if (pressed & SCE_CTRL_CIRCLE) { PlayUiSoundEffect(UI_SFX_CANCEL); UiPop(); }
        return true;
    }
    if (ProfileUiTop("vkey"))
    {
        ProfileUiState& k = g_profUi;
        auto addChar = [&](char c) { if (k.text.size() < VK_MAXLEN) { k.text += c; PlayUiSoundEffect(UI_SFX_NAVIGATE); } };
        auto backspace = [&]() { if (!k.text.empty()) { k.text.pop_back(); PlayUiSoundEffect(UI_SFX_CANCEL); } };
        if (pressed & SCE_CTRL_UP)
        {
            if (k.cy == VK_ROWS) { k.cy = VK_ROWS - 1; k.cx = k.btn == 0 ? (int)(VK_COLS * 0.15f) : k.btn == 1 ? VK_COLS / 2 : (int)(VK_COLS * 0.85f); }
            else k.cy = (k.cy + VK_ROWS) % (VK_ROWS + 1);
            if (k.cy < VK_ROWS && k.cx >= ProfileUiRowKeys(k.cy)) k.cx = ProfileUiRowKeys(k.cy) - 1;
        }
        if (pressed & SCE_CTRL_DOWN)
        {
            k.cy = (k.cy + 1) % (VK_ROWS + 1);
            if (k.cy == VK_ROWS) k.btn = k.cx < VK_COLS * 0.30f ? 0 : k.cx < VK_COLS * 0.67f ? 1 : 2;
            else if (k.cx >= ProfileUiRowKeys(k.cy)) k.cx = ProfileUiRowKeys(k.cy) - 1;
        }
        if (pressed & SCE_CTRL_LEFT)  { if (k.cy == VK_ROWS) k.btn = (k.btn + 2) % 3; else k.cx = (k.cx + ProfileUiRowKeys(k.cy) - 1) % ProfileUiRowKeys(k.cy); }
        if (pressed & SCE_CTRL_RIGHT) { if (k.cy == VK_ROWS) k.btn = (k.btn + 1) % 3; else k.cx = (k.cx + 1) % ProfileUiRowKeys(k.cy); }
        if (pressed & SCE_CTRL_SQUARE) backspace();
        if (pressed & SCE_CTRL_TRIANGLE)
        {
            k.symbols = !k.symbols; PlayUiSoundEffect(UI_SFX_NAVIGATE);
            if (k.cy < VK_ROWS && k.cx >= ProfileUiRowKeys(k.cy)) k.cx = ProfileUiRowKeys(k.cy) - 1;
        }
        if (pressed & SCE_CTRL_CIRCLE) { PlayUiSoundEffect(UI_SFX_CANCEL); UiPop(); checkpoint("PROFILEUI keyboard: cancelled"); return true; }
        if (pressed & SCE_CTRL_CROSS)
        {
            if (k.cy < VK_ROWS) addChar(ProfileUiKey(k.cy, k.cx));
            else if (k.btn == 0) { PlayUiSoundEffect(UI_SFX_CANCEL); UiPop(); checkpoint("PROFILEUI keyboard: cancelled"); }
            else if (k.btn == 1) backspace();
            else { PlayUiSoundEffect(UI_SFX_CONFIRM); ProfileUiAccept(); }
        }
        return true;
    }
    return false;
}

static void ProfileUiOutline(float x, float y, float w, float h, float t, float r, float g, float b, float a)
{
    UiDrawQuad(x, y, w, t, r, g, b, a); UiDrawQuad(x, y + h - t, w, t, r, g, b, a);
    UiDrawQuad(x, y, t, h, r, g, b, a); UiDrawQuad(x + w - t, y, t, h, r, g, b, a);
}

static void ProfileUiHint(const char* token, const std::string& label, bool right, float y448, float anim)
{
    const float sx = (float)SCREEN_W / 640.0f, sy = (float)SCREEN_H / 448.0f, sc = 0.62f;
    const std::string s = right ? (label + " " + token) : (std::string(token) + " " + label);
    const float w = RealTextWidth(g_uiFont, s.c_str(), sc);
    const float x = right ? 602.0f * sx - w : 44.0f * sx;
    DrawRealText(g_uiFont, s.c_str(), x, y448 * sy, sc, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f * anim);
}

static void ProfileUiDraw()
{
    const float W = (float)SCREEN_W, H = (float)SCREEN_H, sx = W / 640.0f, sy = H / 448.0f;
    const float anim = fminf(1.0f, g_uiOpenAnimSec / 0.4f);
    UiBeginOverlay();
    if (ProfileUiTop("profiles"))
    {
        ProfilesLoad();
        const int n = (int)g_prof.list.size();
        const bool canCreate = g_prof.list.size() < PROFILE_MAX;

        const float bx = 133.0f * sx, bw = 376.0f * sx;
        UiDrawRowStrip(g_uiChrome.topL, g_uiChrome.titleC, g_uiChrome.topR, bx, 69.0f * sy, bw, 27.0f * sy, 0.9f * anim);
        const std::string title = LocString("ifs.Profile.title", "Pick a Profile");
        DrawRealText(g_uiFont, title.c_str(), (W - RealTextWidth(g_uiFont, title.c_str(), 0.85f)) * 0.5f, 69.0f * sy + 27.0f * sy * 0.74f, 0.85f,
                     UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, 0.9f * anim);
        UiDrawQuad(bx, 100.0f * sy, bw, 170.0f * sy, 0.0f, 0.0f, 0.0f, 0.72f * anim);
        UiBorder9(g_uiChrome.border3, bx, 100.0f * sy, bw, 170.0f * sy, 14.0f, 0.9f * anim);
        for (int i = 0; i < n && i < 6; ++i)
        {
            const float ry = (118.0f + 25.0f * (float)i) * sy, rh = 24.0f * sy;
            const bool sel = (g_profUi.listCur == i);
            if (sel) ProfileUiOutline(bx + 7.0f * sx, ry, bw - 14.0f * sx, rh, 2.0f, UI_SEL_R, UI_SEL_G, UI_SEL_B, 0.95f * anim);
            if (i == g_prof.current) UiDrawQuad(bx + 9.0f * sx, ry + 2.0f, bw - 18.0f * sx, rh - 4.0f, 1.0f, 1.0f, 1.0f, 0.06f * anim);
            const float r = sel ? UI_SEL_R : UI_UNSEL_R, g = sel ? UI_SEL_G : UI_UNSEL_G, b = sel ? UI_SEL_B : UI_UNSEL_B;
            DrawRealText(g_uiFont, g_prof.list[(size_t)i].name.c_str(), bx + 14.0f * sx, ry + rh * 0.78f, 0.85f, r, g, b, 0.95f * anim);
        }
        if (canCreate)
        {
            const bool sel = (g_profUi.listCur == n);
            UiDrawRowStrip(g_uiChrome.botL, g_uiChrome.itemsC, g_uiChrome.botR, 139.0f * sx, 277.0f * sy, 368.0f * sx, 28.0f * sy, (sel ? 1.0f : 0.75f) * anim);
            const std::string c = LocString("ifs.Profile.create", "Create");
            const float r = sel ? UI_SEL_R : UI_UNSEL_R, g = sel ? UI_SEL_G : UI_UNSEL_G, b = sel ? UI_SEL_B : UI_UNSEL_B;
            DrawRealText(g_uiFont, c.c_str(), (W - RealTextWidth(g_uiFont, c.c_str(), 0.85f)) * 0.5f, 277.0f * sy + 28.0f * sy * 0.76f, 0.85f, r, g, b, 0.95f * anim);
        }
        ProfileUiHint("{btnb}", LocString("common.back", "Back"), false, 414.0f, anim);
        if (n > 0) ProfileUiHint("{btnmisc}", LocString("ifs.Profile.delete", "Delete"), true, 389.0f, anim);
        ProfileUiHint("{btna}", LocString("common.select", "Select"), true, 414.0f, anim);
    }
    else if (ProfileUiTop("vkey"))
    {
        const ProfileUiState& k = g_profUi;

        const std::string title = UiTop()->title;
        DrawRealText(g_uiFont, title.c_str(), (W - RealTextWidth(g_uiFont, title.c_str(), 0.95f)) * 0.5f, 40.0f * sy, 0.95f,
                     UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.95f * anim);
        UiDrawQuad(27.0f * sx, 76.0f * sy, 584.0f * sx, 241.0f * sy, 0.0f, 0.0f, 0.0f, 0.62f * anim);
        UiBorder9(g_uiChrome.border3, 27.0f * sx, 76.0f * sy, 584.0f * sx, 241.0f * sy, 16.0f, 0.95f * anim);

        UiDrawQuad(41.0f * sx, 89.0f * sy, 557.0f * sx, 41.0f * sy, 0.0f, 0.0f, 0.0f, 0.80f * anim);
        ProfileUiOutline(41.0f * sx, 89.0f * sy, 557.0f * sx, 41.0f * sy, 1.5f, 0.32f, 0.32f, 0.36f, 0.9f * anim);
        {
            const float tw = RealTextWidth(g_uiFont, k.text.c_str(), 0.9f);
            const float tx = (W - tw) * 0.5f, ty = 106.0f * sy + 9.0f * sy;
            DrawRealText(g_uiFont, k.text.c_str(), tx, ty, 0.9f, UI_SEL_R, UI_SEL_G, UI_SEL_B, 0.98f * anim);
            if (fmodf(g_uiOpenAnimSec, 1.0f) < 0.6f && k.text.size() < VK_MAXLEN)
                UiDrawQuad(tx + tw + 2.0f, 96.0f * sy, 2.0f, 26.0f * sy, UI_SEL_R, UI_SEL_G, UI_SEL_B, 0.9f * anim);
        }
        for (int r = 0; r < VK_ROWS; ++r)
            for (int c = 0; c < ProfileUiRowKeys(r); ++c)
            {
                const char ch = ProfileUiKey(r, c);
                const char s[2] = { ch == ' ' ? '_' : ch, 0 };
                const float kx = (68.0f + 42.25f * (float)c) * sx, ky = (153.0f + 35.4f * (float)r) * sy;
                const bool sel = (k.cy == r && k.cx == c);
                if (sel) ProfileUiOutline(kx - 15.0f * sx, ky - 14.0f * sy, 30.0f * sx, 28.0f * sy, 2.0f, UI_SEL_R, UI_SEL_G, UI_SEL_B, 0.95f * anim);
                const float w = RealTextWidth(g_uiFont, s, 0.85f);
                const float rr = sel ? UI_SEL_R : UI_UNSEL_R, gg = sel ? UI_SEL_G : UI_UNSEL_G, bb = sel ? UI_SEL_B : UI_UNSEL_B;
                DrawRealText(g_uiFont, s, kx - w * 0.5f, ky + 8.0f * sy, 0.85f, rr, gg, bb, 0.95f * anim);
            }
        const char* bk[3] = { "ifs.vkeyboard.cancel", "ifs.vkeyboard.backspace", "ifs.vkeyboard.accept" };
        const char* bd[3] = { "Cancel", "Backspace", "Accept" };
        const float bxs[3] = { 131.0f, 318.0f, 507.0f };
        for (int i = 0; i < 3; ++i)
        {
            const std::string s = LocString(bk[i], bd[i]);
            const bool sel = (k.cy == VK_ROWS && k.btn == i);
            const float w = RealTextWidth(g_uiFont, s.c_str(), 0.85f);
            const float rr = sel ? UI_SEL_R : UI_UNSEL_R, gg = sel ? UI_SEL_G : UI_UNSEL_G, bb = sel ? UI_SEL_B : UI_UNSEL_B;
            DrawRealText(g_uiFont, s.c_str(), bxs[i] * sx - w * 0.5f, 294.0f * sy + 9.0f * sy, 0.85f, rr, gg, bb, 0.95f * anim);
        }
        ProfileUiHint("{btnmisc}", LocString("ifs.vkeyboard.backspace", "Backspace"), false, 389.0f, anim);
        ProfileUiHint("{btnb}", LocString("common.back", "Back"), false, 414.0f, anim);
        ProfileUiHint("{btnmisc2}", LocString(k.symbols ? "ifs.vkeyboard.mode_letters" : "ifs.vkeyboard.mode_symbols", k.symbols ? "Letters" : "Symbols"), true, 389.0f, anim);
        ProfileUiHint("{btna}", LocString("common.select", "Select"), true, 414.0f, anim);
    }
    UiEndOverlay();
}

static uint32_t ProfileUiAutotest(float clock, std::string& shot)
{
    static float next = 2.0f; static int ph = 0; static std::string queue; static size_t qi = 0; static int clears = 0;
    if (clock < next || ph >= 99) return 0;
    next = clock + 0.3f;
    const UiScreenState* t = UiTop();
    const std::string tag = (t && t->id == UI_SCREEN_GC) ? t->tag : std::string();

    static std::string s_lastTag; static float s_enter = 0.0f; static bool s_shotTaken = false;
    if (tag != s_lastTag) { s_lastTag = tag; s_enter = clock; s_shotTaken = false; }
    if (clock - s_enter < 0.6f) return 0;
    if (!s_shotTaken && !tag.empty())
    {
        s_shotTaken = true;
        static int s_n = 0;
        shot = "prof_" + std::to_string(s_n++) + "_" + tag;
        return 0;
    }
    ProfilesLoad();
    const int n = (int)g_prof.list.size();
    ProfileUiState& k = g_profUi;
    auto moveTo = [&](char want) -> uint32_t {
        for (int r = 0; r < VK_ROWS; ++r) for (int c = 0; c < VK_COLS; ++c)
            if (kVKeyboardKeys[r * VK_COLS + c] == want)
            {
                if (k.symbols) return SCE_CTRL_TRIANGLE;
                if (k.cy != r) return (k.cy == VK_ROWS || k.cy < r) ? SCE_CTRL_DOWN : SCE_CTRL_UP;
                if (k.cx != c) return k.cx < c ? SCE_CTRL_RIGHT : SCE_CTRL_LEFT;
                ++qi; return SCE_CTRL_CROSS;
            }
        ++qi; return 0;
    };
    auto toAccept = [&]() -> uint32_t { if (k.cy != VK_ROWS) return SCE_CTRL_DOWN; if (k.btn != 2) return SCE_CTRL_RIGHT; return SCE_CTRL_CROSS; };
    if (tag == "profiles")
    {
        if (ph == 0 && n > 0) { if (k.listCur != 0) return SCE_CTRL_UP; checkpointf("PROFILEUI test: delete \"%s\"", g_prof.list[0].name.c_str()); ph = 1; return SCE_CTRL_SQUARE; }
        if (ph <= 2) { if (k.listCur < n) return SCE_CTRL_DOWN; checkpoint("PROFILEUI test: Create"); ph = 3; queue = "Ab"; qi = 0; clears = 0; return SCE_CTRL_CROSS; }
        return 0;
    }
    if (tag == "profdelask") { if (t->cursor != 1) return SCE_CTRL_DOWN; ph = 2; return SCE_CTRL_CROSS; }
    if (tag == "profdup") { checkpointf("PROFILEUI test: popup \"%s\" - OK", t->prompt.c_str()); ph = 5; queue = "c"; qi = 0; return SCE_CTRL_CROSS; }
    if (tag == "vkey")
    {
        if (clears < 12) { ++clears; return SCE_CTRL_SQUARE; }
        if (qi < queue.size()) return moveTo(queue[qi]);
        if (ph == 3 || ph == 5) { const uint32_t b = toAccept(); if (b == SCE_CTRL_CROSS) { checkpointf("PROFILEUI test: Accept \"%s\"", k.text.c_str()); ph = (ph == 3) ? 4 : 6; } return b; }
        return 0;
    }
    if (tag == "difficulty")
    {
        if (t->cursor != 1) return SCE_CTRL_DOWN;
        checkpoint("PROFILEUI test: Elite"); ph = 99; return SCE_CTRL_CROSS;
    }
    return 0;
}
