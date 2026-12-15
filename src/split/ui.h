
enum UiScreenId
{
    UI_SCREEN_NONE = 0,
    UI_SCREEN_SANITY,
    UI_SCREEN_PAUSE,
    UI_SCREEN_UNIT,
    UI_SCREEN_POST,
    UI_SCREEN_FACTION,
    UI_SCREEN_MISSIONEND,
    UI_SCREEN_DEBUG,
    UI_SCREEN_OPTIONS,
    UI_SCREEN_OBJECTIVE,
    UI_SCREEN_GC,
};

struct UiRow
{
    std::string label;
    std::string detail;
    bool selectable = true;
    bool enemy = false;
    int action = 0;
    bool adjust = false;
    std::string key;
};

struct UiScreenState
{
    UiScreenId id = UI_SCREEN_NONE;
    std::string title;
    std::string prompt;
    std::vector<UiRow> rows;
    int cursor = 0;
    bool pausesGame = false;
    std::vector<float> mapX, mapZ;
    std::string tag;
    bool noBack = false;
};

static std::vector<UiScreenState> g_uiStack;
static std::string g_shotRequest;
static bool ProofShotsOn()
{
    static int s = -1;
    if (s < 0) { s = 0; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { char b[8] = {}; s = fread(b, 1, sizeof(b), f) > 0 ? 1 : 0; fclose(f); } }
    return s == 1;
}
static bool g_camInsideBody = false;
static bool g_gpuabOn = false;
static uint32_t g_gpuGroupN[4] = { 0, 0, 0, 0 };
int g_dbgSkip = 0;
static bool g_showFps = false;
static bool g_optRetailMenus = false;
static int g_resabShift = 0;
static float g_lodScale = 1.0f;
static bool g_farVisOldDbg = false;
static bool g_farVisCensus = false;
static bool g_farUnitsDbg = false;
static bool g_farUnitsOld = false;
static size_t g_farAtPlaced = SIZE_MAX;
static uint32_t g_farUnitsLowdVerts = 0;
bool g_poseDump = false;
bool g_vehPoseOldDbg = false;
bool g_animLodOldDbg = false;
int g_waterDbg = 0;
static bool g_waterDrawOn = true;

static const float kDynResSteps[] = { 1.00f, 0.95f, 0.90f, 0.85f, 0.80f };
static const int kDynResN = (int)(sizeof(kDynResSteps) / sizeof(kDynResSteps[0]));
static int g_dynResStep = 0;
static int g_dynResApplied = -1;
static float g_dynResEwmaMs = 33.3f;
static float g_dynResBadT = 0.0f, g_dynResGoodT = 0.0f;
static float g_dynResWarmup = 4.0f;
static float g_dynResSettle = 0.0f;
static float g_dynResUpHold = 0.0f;
static float g_dynResProbeT = -1.0f;
static int g_dynResBackoff = 0;
static bool g_dynResOn = true;
static float g_dynResPinned = -1.0f;
static std::string g_shotRequestPreHud;
static bool  g_autoWalk = false;
static float g_autoWalkX = 0.0f, g_autoWalkZ = 0.0f;
static float g_autoWalkFrom = 0.0f;
static void SaveScreenshotTGA(const std::string& name)
{
    GLint boundFbo = -1;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &boundFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    std::vector<uint8_t> px((size_t)SCREEN_W * SCREEN_H * 4);
    glReadPixels(0, 0, SCREEN_W, SCREEN_H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    uint64_t firstSum = 0; unsigned firstN = 0;
    for (int y = 0; y < SCREEN_H; y += 16)
        for (int x = 0; x < SCREEN_W; x += 16)
        { const uint8_t* s = &px[((size_t)y * SCREEN_W + x) * 4]; firstSum += (unsigned)(s[0] + s[1] + s[2]) / 3u; ++firstN; }
    glReadPixels(0, 0, SCREEN_W, SCREEN_H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)(boundFbo > 0 ? boundFbo : 0));
    const std::string path = "ux0:data/swbf2/shot_" + name + ".tga";
    FILE* f = fopen(path.c_str(), "wb");
    if (f == nullptr) { checkpointf("M452 screenshot: could not open %s", path.c_str()); return; }
    uint8_t hdr[18] = {0};
    hdr[2] = 2; hdr[12] = SCREEN_W & 0xff; hdr[13] = SCREEN_W >> 8; hdr[14] = SCREEN_H & 0xff; hdr[15] = SCREEN_H >> 8; hdr[16] = 24;
    fwrite(hdr, 1, 18, f);
    std::vector<uint8_t> row((size_t)SCREEN_W * 3);
    uint64_t lumaSum = 0; unsigned lumaN = 0, lit = 0;
    for (int y = 0; y < SCREEN_H; ++y)
    {
        const uint8_t* src = &px[(size_t)y * SCREEN_W * 4];
        for (int x = 0; x < SCREEN_W; ++x)
        {
            row[x * 3] = src[x * 4 + 2]; row[x * 3 + 1] = src[x * 4 + 1]; row[x * 3 + 2] = src[x * 4];
            if (((x | y) & 15) == 0) { const unsigned l = (unsigned)(src[x * 4] + src[x * 4 + 1] + src[x * 4 + 2]) / 3u; lumaSum += l; ++lumaN; if (l > 8u) ++lit; }
        }
        fwrite(row.data(), 1, row.size(), f);
    }
    fclose(f);
    checkpointf("M452 screenshot saved: %s (mean luma %.1f [first read %.1f], lit %u.%u%% of %u samples, fbo %d -> 0)",
                path.c_str(), lumaN ? (double)lumaSum / (double)lumaN : 0.0, firstN ? (double)firstSum / (double)firstN : 0.0,
                lumaN ? (lit * 100u) / lumaN : 0u, lumaN ? ((lit * 1000u) / lumaN) % 10u : 0u, lumaN, (int)boundFbo);
}
enum UiAction
{
    UI_ACT_NONE = 0,
    UI_ACT_RESUME,
    UI_ACT_TOGGLE_COLLISION,
    UI_ACT_TOGGLE_FREECAM,
    UI_ACT_RESPAWN,
    UI_ACT_PICK_UNIT,
    UI_ACT_PICK_POST,
    UI_ACT_RESTART_MATCH,
    UI_ACT_PICK_FACTION,
    UI_ACT_BACK_TO_POST,
    UI_ACT_OPEN_DEBUG,
    UI_ACT_TOGGLE_AUTOPRESS,
    UI_ACT_TOGGLE_AIRULES,
    UI_ACT_TOGGLE_MIST,
    UI_ACT_TOGGLE_ROTE,
    UI_ACT_TOGGLE_HEROES,
    UI_ACT_TOGGLE_FXAA,
    UI_ACT_CYCLE_MSAA,
    UI_ACT_CYCLE_DIFFICULTY,
    UI_ACT_TOGGLE_GROUNDLIGHT,
    UI_ACT_CYCLE_SOLDIERLOD,
    UI_ACT_TOGGLE_FARSCENE,
    UI_ACT_TOGGLE_UNITSHADOW,
    UI_ACT_CYCLE_AA,
    UI_ACT_CYCLE_LIGHTSHADOW,
    UI_ACT_TOGGLE_FPSCAP,
    UI_ACT_TOGGLE_SHOWFPS,
    UI_ACT_TOGGLE_RETAILMENUS,
    UI_ACT_BACK,
    UI_ACT_OPEN_OPTIONS,
    UI_ACT_OPEN_OPT_CTRLMODES,
    UI_ACT_OPEN_OPT_CTRL,
    UI_ACT_OPEN_OPT_GAME,
    UI_ACT_OPT_LOOKX,
    UI_ACT_OPT_LOOKY,
    UI_ACT_OPT_FLIPY,
    UI_ACT_OPT_CTRL_RESET,
    UI_ACT_OPT_GYROMODE,
    UI_ACT_OPT_GYROSCALE,
    UI_ACT_OPT_AIMASSIST,
    UI_ACT_OPT_AUTOAIM,
    UI_ACT_OPT_STICKY,
    UI_ACT_QUIT_ASK,
    UI_ACT_QUIT_YES,
    UI_ACT_GC,
};

enum UiSoundEvent
{
    UI_SFX_NAVIGATE,
    UI_SFX_CONFIRM,
    UI_SFX_CANCEL,
    UI_SFX_ERROR,
};
static void PlayUiSoundEffect(UiSoundEvent event);
static bool g_uiSndDbg = false;
static bool g_menuSndOld = false;
static int g_uiPendingRow = -1;
static int g_uiPendingDir = 1;
static int g_uiOptMode = 0;
static bool g_autoTouchOffhand = false;
static bool g_autoHoldOffhand = false;
static bool g_autoJumpHold = false;
static bool g_autoBlock = false;
static bool g_animTraceOn = false;
static bool g_dekaTraceOn = false;
static bool g_heroAnimTraceOn = false;
static float g_heroTorsoTwistDeg = 0.0f;
static CRCChecksum g_comboClipCrc = 0;
static bool ComboAnimClockOldToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "animclockold")) s_read = 1; }
    }
    return s_read == 1;
}
static bool ComboRawSampleOldToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "rawsampleold")) s_read = 1; }
    }
    return s_read == 1;
}
static bool g_dekaRollOldDbg = false;
static bool g_jetTraceOn = false;
static bool g_jetClipDbg = false;
static bool g_jetHoverOldDbg = false;
static bool g_jetHoverOabDbg = false;
static bool g_jetHoverOldArm = false;
static bool JetHoverOldRule() { return g_jetHoverOldDbg || (g_jetHoverOabDbg && g_jetHoverOldArm); }
static bool g_jetHoverRan = false;
static bool g_jetFuelOldDbg = false;
static constexpr float kDekaTableClipRate = 2.0f;
static float DekaTableClipRate(CRCChecksum a);
static bool DekaTraceOnce(uint64_t key)
{
    static std::set<uint64_t> seen;
    if (seen.size() >= 48) return false;
    return seen.insert(key).second;
}
static int g_uiChosenUnitClass = -1;
static bool g_spawnSelOldDbg = false;

static std::vector<std::string> g_uiUnitRoster;
static std::vector<int> g_uiPostRows;

static void UiOpenUnitSelect(int playerTeam);
static void UiOpenFactionSelect();
static void UiOpenPauseMenu();
struct UiScreenState; static void UiRefreshPostScreen(UiScreenState& scr);
static void UiOpenPostSelect(int playerTeam);
static int UiUnlockCostOf(const std::string& cls);
static bool UiUnitClassLocked(const std::string& cls);
static int UiUnitClassLockedPointsLeft(const std::string& cls);
static int UiPlayerPoints();
static int g_unlockRefusals = 0;
static bool g_unlockOffDbg = getenv("SWBF2_NOLOCK") != nullptr;
static bool g_selPauseOldDbg = false;
static bool g_pauseBlankOldDbg = false;
static bool g_rdMenuDbg = false;
static bool g_menuTextDbg = false;
static bool g_menuTextOldDbg = false;
static bool g_shellNoMovieDbg = false;
static bool g_playerGunDbg = false;
static bool g_noPlayerWeaponDbg = false;
static int g_uiPendingAction = UI_ACT_NONE;
static uint32_t g_uiSwallowButtons = 0;
static float g_uiOpenAnimSec = 0.0f;
static bool g_uiConsumedInputThisFrame = false;

static bool UiIsActive() { return !g_uiStack.empty(); }
static bool g_autoPressEnabled = true;
static uint64_t g_spkAIUnitsUs = 0, g_spkOrdUs = 0, g_spkVehUs = 0;
static uint64_t g_aiDrvStageUs[6] = {};
static bool g_aiVehicleLod = true;
static uint64_t g_aiDrvUs[3] = { 0, 0, 0 }; static uint32_t g_aiDrvN = 0;
static uint64_t g_aiuVehUsWindow = 0;
static uint64_t g_aiuWorstUs = 0, g_aiuNavUs = 0, g_aiuVehUs = 0; static size_t g_aiuWorstUnit = 0; static uint32_t g_aiuNavCalls = 0;
static int g_uiChosenPost = -1;
static bool UiSpawnFlowActive()
{
    if (g_uiStack.empty()) return false;
    for (size_t i = g_uiStack.size(); i-- > 0; )
    {
        const UiScreenId id = g_uiStack[i].id;
        if (id == UI_SCREEN_FACTION || id == UI_SCREEN_POST || id == UI_SCREEN_UNIT) return true;
        if (id == UI_SCREEN_PAUSE || id == UI_SCREEN_DEBUG || id == UI_SCREEN_OPTIONS) continue;
        break;
    }
    return false;
}
static bool UiMapProject(float wx, float wz, float cx, float cy, float radius, float& sx, float& sy);
bool UiPausesGame()
{
    return !g_uiStack.empty() && g_uiStack.back().pausesGame;
}
static UiScreenState* UiTop() { return g_uiStack.empty() ? nullptr : &g_uiStack.back(); }
static bool  g_pauseAllOldDbg = false;
static bool  g_pauseAllHoldPress = false;
static float g_pauseAllGyroDbg = 0.0f;
static bool PauseAllFrozen() { return !g_pauseAllOldDbg && UiPausesGame(); }

static void UiMoveCursor(UiScreenState& scr, int delta)
{
    if (scr.rows.empty()) return;
    const int n = (int)scr.rows.size();
    int i = scr.cursor;
    for (int step = 0; step < n; ++step)
    {
        i = (i + delta + n) % n;
        if (scr.rows[(size_t)i].selectable) { scr.cursor = i; return; }
    }
}

static void UiPush(const UiScreenState& scr)
{
    g_uiStack.push_back(scr);
    g_uiOpenAnimSec = 0.0f;
    UiScreenState& top = g_uiStack.back();
    if (!top.rows.empty() && !top.rows[(size_t)top.cursor].selectable)
        UiMoveCursor(top, +1);
    checkpointf("MILESTONE 122 - UI screen pushed (\"%s\"), depth %u",
        top.title.c_str(), (unsigned)g_uiStack.size());
}

static void UiPop()
{
    if (g_uiStack.empty()) return;
    checkpointf("MILESTONE 122 - UI screen popped (\"%s\"), depth %u",
        g_uiStack.back().title.c_str(), (unsigned)g_uiStack.size() - 1);
    g_uiStack.pop_back();
}

static void UiHandleInput(uint32_t buttons, uint32_t prevButtons)
{
    g_uiConsumedInputThisFrame = false;
    UiScreenState* scr = UiTop();
    if (scr == nullptr) return;
    g_uiConsumedInputThisFrame = true;

    const uint32_t pressed = buttons & ~prevButtons;
    if (scr->id == UI_SCREEN_MISSIONEND) return;
    if (!g_selPauseOldDbg && (pressed & SCE_CTRL_START)
        && (scr->id == UI_SCREEN_FACTION || scr->id == UI_SCREEN_POST || scr->id == UI_SCREEN_UNIT))
    {
        const int sid = (int)scr->id;
        const std::string stitle = scr->title;
        g_uiSwallowButtons |= SCE_CTRL_START;
        UiOpenPauseMenu();
        checkpointf("SELPAUSE [N3]: START on screen %d \"%s\" -> pause menu pushed (depth %u)",
                    sid, stitle.c_str(), (unsigned)g_uiStack.size());
        return;
    }

    if (scr->id == UI_SCREEN_POST)
    {
        UiRefreshPostScreen(*scr);
        int dx = 0, dy = 0;
        if (pressed & SCE_CTRL_LEFT) dx = -1; else if (pressed & SCE_CTRL_RIGHT) dx = 1;
        else if (pressed & SCE_CTRL_UP) dy = -1; else if (pressed & SCE_CTRL_DOWN) dy = 1;
        if (dx != 0 || dy != 0)
        {
            float cx0 = 0.0f, cy0 = 0.0f, best = 1e9f; int bestRow = -1;
            const bool haveCur = UiMapProject(scr->rows.empty() ? 0.0f : scr->mapX[(size_t)scr->cursor],
                                              scr->rows.empty() ? 0.0f : scr->mapZ[(size_t)scr->cursor], 0.0f, 0.0f, 1.0f, cx0, cy0);
            for (size_t i = 0; haveCur && i < scr->rows.size(); ++i)
            {
                if ((int)i == scr->cursor || !scr->rows[i].selectable) continue;
                float sx = 0.0f, sy = 0.0f;
                UiMapProject(scr->mapX[i], scr->mapZ[i], 0.0f, 0.0f, 1.0f, sx, sy);
                const float ex = sx - cx0, ey = sy - cy0;
                const float along = ex * dx + ey * dy;
                if (along <= 0.0f) continue;
                const float across = fabsf(ex * dy) + fabsf(ey * dx);
                const float score = along + 2.0f * across;
                if (score < best) { best = score; bestRow = (int)i; }
            }
            if (bestRow >= 0) { scr->cursor = bestRow; PlayUiSoundEffect(UI_SFX_NAVIGATE); }
        }
        if (pressed & SCE_CTRL_CROSS)
        {
            if (!scr->rows.empty() && scr->rows[(size_t)scr->cursor].selectable)
            {
                g_uiSwallowButtons |= SCE_CTRL_CROSS;
                PlayUiSoundEffect(UI_SFX_CONFIRM);
                g_uiPendingAction = scr->rows[(size_t)scr->cursor].action;
                g_uiPendingRow = scr->cursor;
                checkpointf("MILESTONE 123 - UI accept: row %d (\"%s\") action %d", scr->cursor,
                            scr->rows[(size_t)scr->cursor].label.c_str(), g_uiPendingAction);
            }
        }
        return;
    }
    if (scr->id == UI_SCREEN_UNIT && !scr->rows.empty())
    {
        if (pressed & SCE_CTRL_LEFT)  { UiMoveCursor(*scr, -1); PlayUiSoundEffect(UI_SFX_NAVIGATE); }
        if (pressed & SCE_CTRL_RIGHT) { UiMoveCursor(*scr, +1); PlayUiSoundEffect(UI_SFX_NAVIGATE); }
        if (pressed & SCE_CTRL_CIRCLE)
        {
            g_uiSwallowButtons |= SCE_CTRL_CIRCLE;
            PlayUiSoundEffect(UI_SFX_CANCEL);
            g_uiPendingAction = UI_ACT_BACK_TO_POST;
            return;
        }
    }
    if (scr->id == UI_SCREEN_FACTION && (pressed & SCE_CTRL_CIRCLE)) return;
    if (scr->id == UI_SCREEN_OPTIONS && !scr->rows.empty() && (pressed & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))
        && scr->rows[(size_t)scr->cursor].adjust)
    {
        PlayUiSoundEffect(UI_SFX_NAVIGATE);
        g_uiPendingAction = scr->rows[(size_t)scr->cursor].action;
        g_uiPendingRow = scr->cursor;
        g_uiPendingDir = (pressed & SCE_CTRL_LEFT) ? -1 : 1;
        return;
    }
    if ((pressed & SCE_CTRL_UP) && !scr->rows.empty())
    {
        UiMoveCursor(*scr, -1);
        PlayUiSoundEffect(UI_SFX_NAVIGATE);
    }
    if ((pressed & SCE_CTRL_DOWN) && !scr->rows.empty())
    {
        UiMoveCursor(*scr, +1);
        PlayUiSoundEffect(UI_SFX_NAVIGATE);
    }
    if ((pressed & SCE_CTRL_CIRCLE) && !scr->noBack)
    {
        g_uiSwallowButtons |= SCE_CTRL_CIRCLE;
        PlayUiSoundEffect(UI_SFX_CANCEL);
        UiPop();
        return;
    }
    if (pressed & SCE_CTRL_CROSS)
    {
        if (!scr->rows.empty() && scr->rows[(size_t)scr->cursor].selectable)
        {
            if (scr->id == UI_SCREEN_UNIT && (size_t)scr->cursor < g_uiUnitRoster.size()
                && UiUnitClassLocked(g_uiUnitRoster[(size_t)scr->cursor]))
            {
                g_uiSwallowButtons |= SCE_CTRL_CROSS;
                PlayUiSoundEffect(UI_SFX_CANCEL);
                ++g_unlockRefusals;
                checkpointf("UNLOCK: \"%s\" refused - %d points, needs %d (Get %d more)",
                    g_uiUnitRoster[(size_t)scr->cursor].c_str(), UiPlayerPoints(),
                    UiUnlockCostOf(g_uiUnitRoster[(size_t)scr->cursor]),
                    UiUnitClassLockedPointsLeft(g_uiUnitRoster[(size_t)scr->cursor]));
                return;
            }
            g_uiSwallowButtons |= SCE_CTRL_CROSS;
            PlayUiSoundEffect(UI_SFX_CONFIRM);
            g_uiPendingAction = scr->rows[(size_t)scr->cursor].action;
            g_uiPendingRow = scr->cursor;
            g_uiPendingDir = 1;
            checkpointf("MILESTONE 123 - UI accept: row %d (\"%s\") action %d",
                scr->cursor, scr->rows[(size_t)scr->cursor].label.c_str(),
                g_uiPendingAction);
        }
    }
}

