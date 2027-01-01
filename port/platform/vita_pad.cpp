
#include <windows.h>
#include <dinput.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/kernel/processmgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "RedEngineFL/input/pc/pcRedInputManager.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "Battlefront2/Source/FLInputManager.h"

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" unsigned R0FrameNo(void);

static int g_padOn = 0;
static int g_padScript = 0;
extern "C" int R0PadEnabled(void) { return g_padOn; }
static void ApplyAllLayouts();
static void ApplyGuiTable();
extern "C" void R0SetPad(int v) { g_padOn = v; if (v) { ApplyAllLayouts(); ApplyGuiTable(); } }
extern "C" void R0SetPadScript(int v) { g_padScript = v; Stage4Log("R0PAD script mode=%d (token seen)", v); }

extern "C" int g_r0ConUi;

static int g_shellPad = 0;

static int g_vitaCtl = 0;

static int g_conMenu = 0;
extern "C" int g_r0ConMenu;
static void* g_guiTable = 0;
static unsigned g_guiCount = 0;
extern "C" int R0ShellPadOn(void) { return g_shellPad; }
extern "C" int R0VitaCtlOn(void) { return g_vitaCtl || g_conMenu; }
extern "C" int R0ConMenuOn(void) { return g_conMenu; }
extern "C" int R0VitaAimOn(void);
extern "C" unsigned R0RearButtons(void);

static int g_ptrDtMs = 0;
extern "C" int R0PtrDtMs(void) { return g_ptrDtMs; }
extern "C" void R0SetPtrDtMs(int v) { g_ptrDtMs = v; Stage4Log("R0PAD ptrdt=%dms (token seen)", v); }
extern "C" void R0SetShellPad(int v)
{
    g_shellPad = v;
    Stage4Log("R0PAD shellpad=%d (token seen)", v);
    if (v) ApplyGuiTable();
}
extern "C" void R0SetVitaCtl(int v)
{
    g_vitaCtl = v;
    Stage4Log("R0PAD vitactl=%d (token seen)", v);
    if (v) { ApplyAllLayouts(); ApplyGuiTable(); }
}
extern "C" void R0SetConMenu(int v)
{
    g_conMenu = v;
    g_r0ConMenu = v;
    Stage4Log("R0PAD conmenu=%d (token seen)", v);
    if (v) ApplyGuiTable();
}

extern "C" void R0PadApplyGuiBindings(void* table, unsigned count)
{
    g_guiTable = table;
    g_guiCount = count;
    if (g_shellPad || g_conMenu) ApplyGuiTable();
}
struct R0UiBind { int a, b; };
static void ApplyGuiTable()
{
    if (!(g_shellPad || g_vitaCtl || g_conMenu) || !g_guiTable || g_guiCount < 76) return;
    R0UiBind* t = (R0UiBind*)g_guiTable;
    for (unsigned i = 0; i < g_guiCount; ++i) t[i].a = t[i].b = -1;

    t[0].a = 0;

    t[2].a = 4;
    t[3].a = 5;
    t[1].a = 1;
    t[4].a = 10;
    t[5].a = 11;
    t[6].a = 3;
    t[32].a = 6; t[34].a = 7; t[35].a = 8; t[33].a = 9;
    t[48].a = 17;
    t[51].a = 16;
    t[66].a = 0;
    t[74].a = 6; t[75].a = 7;
    Stage4Log("R0PAD %s: GUI table rebound (%u raw inputs, console focus mapping)",
              g_conMenu ? "conmenu" : (g_shellPad ? "shellpad" : "vitactl"), g_guiCount);
}

struct R0PadBind { int action; int raw0; int raw1; };

static const R0PadBind kVitaLayout[] = {
    { 0, 5, -1 },
    { 1, 2, -1 },
    { 2, 4, -1 },
    { 3, 0, -1 },
    { 4, 1, -1 },
    { 5, 6, -1 },
    { 8, 3, -1 },
    { 7, 34, -1 },
    { 9, 32, -1 },
    { 13, 33, -1 },
    { 15, 35, -1 },
    { 30, 48, -1 },
    { 31, 51, -1 },
    { 32, 54, -1 },
    { 33, 57, -1 },
};

static const R0PadBind kVitaCtlCommon[] = {
    { 0, 5, -1 },
    { 2, 4, -1 },
    { 3, 0, -1 },
    { 4, 1, -1 },
    { 8, 3, -1 },
    { 9, 32, -1 },
    { 13, 33, -1 },
    { 15, 35, -1 },
    { 28, 6, -1 },
    { 30, 48, -1 },
    { 31, 51, -1 },
    { 32, 54, -1 },
    { 33, 57, -1 },
};
static const R0PadBind kVitaCtlNormal[] = {
    { 1, 8, -1 },
    { 5, 9, -1 },
    { 7, 34, -1 },
    { 12, 2, -1 },
};
static const R0PadBind kVitaCtlJedi[] = {
    { 1, 2, -1 },
    { 7, 8, -1 },
    { 5, 9, -1 },
};

static void* g_bindTables[8];
static unsigned g_bindTableN = 0;
static void ApplyLayout(void* table, unsigned modes, unsigned actions, int only = -1);
extern "C" void R0PadApplyBindings(void* table, unsigned modes, unsigned actions)
{
    if (g_bindTableN < 8) g_bindTables[g_bindTableN++] = table;
    if (g_padOn) ApplyLayout(table, modes, actions);
}
static void ApplyAllLayouts()
{

    ApplyLayout(RawControllerInputs::sDefaultKeyboardBindings, 5, 43);
    for (unsigned i = 0; i < g_bindTableN; ++i) ApplyLayout(g_bindTables[i], 5, 43);
}

// Returns the modes that had no pad button at all, one bit each: they came from a PC profile.
// Usually all of them, or the rest when the player reset only one ("reset to default" does one mode).
extern "C" int R0PadMigrateBindings(void* table, unsigned modes, unsigned actions)
{
    if (!g_vitaCtl || !g_padOn) return 0;
    struct Key { unsigned short mKey[3]; };
    const Key* k = (const Key*)table;
    unsigned old = 0, none = 0;
    int pcModes = 0;
    for (unsigned m = 0; m < modes; ++m)
    {
        unsigned same = 0, pad = 0;
        const unsigned n = sizeof(kVitaLayout) / sizeof(kVitaLayout[0]);
        for (unsigned i = 0; i < n; ++i)
            if (k[m * actions + kVitaLayout[i].action].mKey[0] == (unsigned short)((kVitaLayout[i].raw0 + 1) << 8)) ++same;
        // Raw inputs 64-75 are the mouse: a profile copied from the PC has them, and they are not pad buttons.
        auto isPad = [](unsigned short key) { return key > 0xff && key < (unsigned short)((64 + 1) << 8); };
        for (unsigned a = 0; a < 30; ++a) if (isPad(k[m * actions + a].mKey[0]) || isPad(k[m * actions + a].mKey[1])) ++pad;
        if (same == n) ++old;
        if (!pad) { ++none; pcModes |= 1 << m; }
    }
    if (old || none == modes) ApplyLayout(table, modes, actions);
    else
    {
        for (unsigned m = 0; m < modes; ++m)
            if (pcModes & (1 << m)) ApplyLayout(table, modes, actions, (int)m);

        Key* w = (Key*)table;
        const unsigned short circle = (unsigned short)((1 + 1) << 8);
        for (unsigned m = 0; m < modes; m += 3)
        {
            Key& roll = w[m * actions + 29];
            if (w[m * actions + 4].mKey[0] == circle && roll.mKey[0] <= 0xff && roll.mKey[1] <= 0xff)
            { roll.mKey[0] = circle; roll.mKey[1] = 0; roll.mKey[2] = 0; Stage4Log("R0PROFBIND roll <- Circle in mode %u", m); }
        }

        {
            Key* f = &w[2 * actions];
            auto rk = [](int raw) { return (unsigned short)((raw + 1) << 8); };
            if (f[30].mKey[0] == rk(48) && f[31].mKey[0] == rk(51) && f[32].mKey[0] == rk(54) && f[33].mKey[0] == rk(57))
            {
                f[32].mKey[0] = rk(48); f[33].mKey[0] = rk(51); f[30].mKey[0] = rk(54); f[31].mKey[0] = rk(57);
                Stage4Log("R0PROFBIND flyer sticks swapped (mode 2)");
            }
        }
    }
    k = (const Key*)table;
    Stage4Log("R0PROFBIND old=%u none=%u %s | mode0 sec=%04x zoom=%04x lock=%04x map=%04x crouch=%04x roll=%04x", old, none,
              (old || none == modes) ? "-> Vita layout" : none ? "-> Vita layout in the modes without pad buttons" : "kept", k[1].mKey[0], k[5].mKey[0], k[12].mKey[0], k[28].mKey[0],
              k[4].mKey[0], k[29].mKey[0]);
    Stage4Log("R0PROFBIND mode2 strafe=%04x move=%04x turn=%04x pitch=%04x trick=%04x", k[2 * actions + 30].mKey[0],
              k[2 * actions + 31].mKey[0], k[2 * actions + 32].mKey[0], k[2 * actions + 33].mKey[0], k[2 * actions + 4].mKey[0]);
    return pcModes;
}
static void ApplyLayout(void* table, unsigned modes, unsigned actions, int only)
{
    struct Key { unsigned short mKey[3]; };
    Key* k = (Key*)table;
    for (unsigned m = 0; m < modes; ++m)
    {
        if (only >= 0 && (int)m != only) continue;

        for (unsigned a = 0; a < actions; ++a)
            for (int j = 0; j < 2; ++j)
                if (k[m * actions + a].mKey[j] > 0xff) { k[m * actions + a].mKey[j] = 0; }
        auto bind = [&](const R0PadBind& b)
        {
            Key& d = k[m * actions + b.action];
            d.mKey[0] = (unsigned short)((b.raw0 + 1) << 8);
            d.mKey[1] = b.raw1 >= 0 ? (unsigned short)((b.raw1 + 1) << 8) : 0;
            d.mKey[2] = 0;
        };
        if (!g_vitaCtl)
        {
            for (size_t i = 0; i < sizeof(kVitaLayout) / sizeof(kVitaLayout[0]); ++i) bind(kVitaLayout[i]);
            continue;
        }
        for (size_t i = 0; i < sizeof(kVitaCtlCommon) / sizeof(kVitaCtlCommon[0]); ++i) bind(kVitaCtlCommon[i]);
        const R0PadBind* aMode = (m == 3) ? kVitaCtlJedi : kVitaCtlNormal;
        const size_t nMode = (m == 3) ? sizeof(kVitaCtlJedi) / sizeof(kVitaCtlJedi[0])
                                      : sizeof(kVitaCtlNormal) / sizeof(kVitaCtlNormal[0]);
        for (size_t i = 0; i < nMode; ++i) bind(aMode[i]);

        if (m == 0 || m == 3) bind(R0PadBind{ 29, 1, -1 });

        if (m == 2)
        {
            bind(R0PadBind{ 32, 48, -1 });
            bind(R0PadBind{ 33, 51, -1 });
            bind(R0PadBind{ 30, 54, -1 });
            bind(R0PadBind{ 31, 57, -1 });
        }
    }
    Stage4Log("R0PAD bindings: Vita layout installed in %p (%u modes x %u actions)", table, modes, actions);
}

struct R0PadStep { unsigned f0, f1; unsigned buttons; unsigned char lx, ly, rx, ry; int tx, ty; };

static const unsigned kMaxPadSteps = 256;
static R0PadStep g_steps[kMaxPadSteps];
static unsigned g_stepN = 0;
static bool g_stepsLoaded = false;

static unsigned ButtonsFrom(const char* s)
{
    if (!strcmp(s, "-")) return 0;
    unsigned b = 0;
    char tmp[64];
    strncpy(tmp, s, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = 0;
    for (char* t = strtok(tmp, "+"); t; t = strtok(0, "+"))
    {
        if (!strcmp(t, "X")) b |= SCE_CTRL_CROSS;
        else if (!strcmp(t, "O")) b |= SCE_CTRL_CIRCLE;
        else if (!strcmp(t, "S")) b |= SCE_CTRL_SQUARE;
        else if (!strcmp(t, "T")) b |= SCE_CTRL_TRIANGLE;
        else if (!strcmp(t, "L")) b |= SCE_CTRL_LTRIGGER;
        else if (!strcmp(t, "R")) b |= SCE_CTRL_RTRIGGER;
        else if (!strcmp(t, "U")) b |= SCE_CTRL_UP;
        else if (!strcmp(t, "D")) b |= SCE_CTRL_DOWN;
        else if (!strcmp(t, "LF")) b |= SCE_CTRL_LEFT;
        else if (!strcmp(t, "RT")) b |= SCE_CTRL_RIGHT;
        else if (!strcmp(t, "ST")) b |= SCE_CTRL_START;
        else if (!strcmp(t, "SE")) b |= SCE_CTRL_SELECT;
    }
    return b;
}

static void LoadScript()
{
    g_stepsLoaded = true;
    FILE* f = fopen("ux0:data/swbf2/decomp_pad.txt", "r");
    if (!f) { Stage4Log("R0PAD script: no ux0:data/swbf2/decomp_pad.txt"); return; }
    char line[160];
    while (fgets(line, sizeof(line), f))
    {
        if (line[0] == '#' || line[0] == '\n') continue;
        unsigned f0, f1, lx, ly, rx, ry;
        int tx = -1, ty = -1;
        char bt[64];
        if (sscanf(line, "%u %u %63s %u %u %u %u %d %d", &f0, &f1, bt, &lx, &ly, &rx, &ry, &tx, &ty) >= 7)
        {
            R0PadStep s = { f0, f1, ButtonsFrom(bt), (unsigned char)lx, (unsigned char)ly,
                            (unsigned char)rx, (unsigned char)ry, tx, ty };
            if (g_stepN < kMaxPadSteps)
            {

                Stage4Log("R0PAD parsed[%u] f=%u..%u btn=%s(%08x) stick=%u,%u,%u,%u touch=%d,%d",
                          g_stepN, s.f0, s.f1, bt, s.buttons, s.lx, s.ly, s.rx, s.ry, s.tx, s.ty);
                g_steps[g_stepN++] = s;
            }
        }
    }
    fclose(f);
    Stage4Log("R0PAD script: %u steps", g_stepN);
}

static int g_touchAbsX = 0, g_touchAbsY = 0, g_touchAbsOn = 0;

static unsigned g_touchLastMs = 0; static int g_touchEver = 0;
extern "C" unsigned R0TouchAgeMs() { return g_touchEver ? (sceKernelGetProcessTimeLow() / 1000u - g_touchLastMs) : 0xFFFFFFFFu; }
extern "C" int R0TouchAbs(int* x, int* y)
{
    if (!g_touchAbsOn) return 0;
    *x = g_touchAbsX; *y = g_touchAbsY;
    return 1;
}

extern "C" void R0TouchLastPos(int* x, int* y) { *x = g_touchAbsX; *y = g_touchAbsY; }

static bool WirelessMuted(void);

static void ReadTouch(int* tx, int* ty)
{
    *tx = *ty = -1;
    if (g_padScript)
    {
        if (!g_stepsLoaded) LoadScript();
        const unsigned fr = R0FrameNo();
        for (unsigned i = 0; i < g_stepN; ++i)
            if (fr >= g_steps[i].f0 && fr < g_steps[i].f1 && g_steps[i].tx >= 0)
            { *tx = g_steps[i].tx; *ty = g_steps[i].ty; }
        return;
    }
    if (WirelessMuted()) return; // its touch pad comes as the screen, and connecting touches 0,0
    SceTouchData t;
    memset(&t, 0, sizeof(t));
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) >= 0 && t.reportNum > 0)
    { *tx = t.report[0].x; *ty = t.report[0].y; }
}

static unsigned g_padRawButtons = 0;
extern "C" unsigned R0PadRawButtons(void) { return g_padRawButtons; }

// A wireless controller (ds34vita, VitaControl) has L2, R2, L3 and R3. Only the Ext2 read reports them, and there
// L and R (the Vita's own too) are L1 and R1, while the trigger bits are L2 and R2.
// Bits: 1 L2, 2 R2, 4 L3, 8 R3 = raw pad inputs 14-17. Without a controller nothing changes.
static unsigned g_padExtra = 0;
static int g_wpadType = 0;
// The port info can go on saying "connected" after the controller is off (seen with ds34vita, also at start), so
// it only counts once a button that the Vita does not have was pressed.
static int g_wpadUsed = 0;

// Some controllers stop short of the edge on one side, and the game only turns at full speed at the very edge.
// Reach: percent of the stick travel that counts as all of it. Only while a controller is connected, and kept in
// a file of its own, so the Vita's sticks never take it.
#define R0_WPAD_FILE "ux0:data/swbf2/r0_wpad.txt"
enum { kReachDef = 85, kReachMin = 70, kReachMax = 100 };
static int g_padReach = kReachDef, g_padReachLoaded = 0;
extern "C" int R0WpadOn(void) { return g_wpadType && g_wpadUsed; }
// 0 no controller, 1 the Vita says one is connected but none of its own buttons was pressed yet, 2 in use
extern "C" int R0WpadState(void) { return !g_wpadType ? 0 : g_wpadUsed ? 2 : 1; }
// Battery as the controller plugin gives it (ds34vita: 0-5, 0xEE charging, 0xEF charged), and the last 0-5 seen.
static int g_wpadBatt = -1, g_wpadLastLevel = -1;
extern "C" int R0WpadBattery(void) { return R0WpadOn() ? g_wpadBatt : -1; }
extern "C" int R0WpadLastLevel(void) { return g_wpadLastLevel; }
// A controller that connects can send a burst of presses (1.3 s seen): none counts for 2 s.
enum { kMuteFrames = 60 };
static unsigned g_wpadMuteUntil = 0;
static void MuteWireless(const char* why)
{
    g_wpadMuteUntil = R0FrameNo() + kMuteFrames;
    Stage4Log("R0WPAD mute 2 s: %s f=%u", why, R0FrameNo());
}
extern "C" int R0WpadReach(void)
{
    if (!g_padReachLoaded)
    {
        g_padReachLoaded = 1;
        int v;
        if (FILE* f = fopen(R0_WPAD_FILE, "r"))
        {
            if (fscanf(f, "stickreach %d", &v) == 1 && v >= kReachMin && v <= kReachMax) g_padReach = v;
            fclose(f);
        }
        Stage4Log("R0WPAD reach loaded %d", g_padReach);
    }
    return g_padReach;
}
extern "C" void R0WpadSetReach(int v)
{
    if (v < kReachMin || v > kReachMax) v = kReachDef;
    if (v == R0WpadReach()) return;
    g_padReach = v;
    int ok = 0;
    if (FILE* f = fopen(R0_WPAD_FILE, "w"))
    {
        ok = fprintf(f, "stickreach %d\n", v) > 0;
        if (fclose(f) != 0) ok = 0;
    }
    Stage4Log("R0WPAD reach set %d saved=%d", v, ok);
}
static unsigned char StickReach(unsigned char v, int reach)
{
    const int w = 128 + ((int)v - 128) * 100 / reach;
    return (unsigned char)(w < 0 ? 0 : w > 255 ? 255 : w);
}

static void PollBattery(int port)
{
    SceUInt8 b = 0;
    const int rc = sceCtrlGetBatteryInfo(port, &b);
    const int batt = rc < 0 ? -1 : (int)b;
    if (batt == g_wpadBatt) return;
    Stage4Log("R0WPAD battery %d (port %d rc=%d) f=%u", batt, port, rc, R0FrameNo());
    // The port can say "connected" since the start with the controller off; ds34vita then clears the battery when
    // it really connects. From 1 it may just be running out.
    if (batt == 0 && g_wpadBatt > 1) MuteWireless("battery cleared");
    g_wpadBatt = batt;
    if (batt >= 0 && batt <= 5) g_wpadLastLevel = batt;
}

// Every frame, before the pad and the touch screen are read: the false presses start as soon as it connects.
static void PollWireless(void)
{
    static unsigned s_last = ~0u;
    const unsigned now = R0FrameNo();
    if (now == s_last) return;
    s_last = now;
    SceCtrlPortInfo pi;
    memset(&pi, 0, sizeof(pi));
    int port = 0;
    if (sceCtrlGetControllerPortInfo(&pi) >= 0)
        for (int i = 4; i > 0; --i) if (pi.port[i]) port = i;
    const int type = port ? pi.port[port] : 0;
    if (type != g_wpadType)
    {
        Stage4Log("R0WPAD controller %s type=%d ports=%d,%d,%d,%d,%d f=%u", type ? "connected" : "gone", type,
                  pi.port[0], pi.port[1], pi.port[2], pi.port[3], pi.port[4], now);
        if (!g_wpadType) MuteWireless("port");
        g_wpadType = type;
        if (!type) { g_wpadUsed = 0; g_wpadBatt = -1; }
    }
    if (type) PollBattery(port);
}

static bool WirelessMuted(void)
{
    PollWireless();
    return R0FrameNo() < g_wpadMuteUntil;
}

static void ReadWireless(SceCtrlData* d)
{
    g_padExtra = 0;
    const bool muted = WirelessMuted();
    if (!g_wpadType) return;
    if (muted)
    {
        d->buttons &= SCE_CTRL_INTERCEPTED;
        d->lx = d->ly = d->rx = d->ry = 128;
        return;
    }
    const int reach = g_wpadUsed ? R0WpadReach() : kReachMax;
    d->lx = StickReach(d->lx, reach); d->ly = StickReach(d->ly, reach);
    d->rx = StickReach(d->rx, reach); d->ry = StickReach(d->ry, reach);
    if (d->buttons & SCE_CTRL_INTERCEPTED) return;
    SceCtrlData e;
    memset(&e, 0, sizeof(e));
    if (sceCtrlPeekBufferPositiveExt2(0, &e, 1) < 0) return;
    d->buttons &= ~(SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER);
    if (e.buttons & SCE_CTRL_L1) d->buttons |= SCE_CTRL_LTRIGGER;
    if (e.buttons & SCE_CTRL_R1) d->buttons |= SCE_CTRL_RTRIGGER;
    g_padExtra = (e.buttons & SCE_CTRL_L2 ? 1u : 0) | (e.buttons & SCE_CTRL_R2 ? 2u : 0) |
                 (e.buttons & SCE_CTRL_L3 ? 4u : 0) | (e.buttons & SCE_CTRL_R3 ? 8u : 0);
    if (g_padExtra && !g_wpadUsed)
    {
        g_wpadUsed = 1;
        Stage4Log("R0WPAD in use: extra=%x f=%u", g_padExtra, R0FrameNo());
    }
}

static void ReadPad(SceCtrlData* d)
{
    memset(d, 0, sizeof(*d));
    d->lx = d->ly = d->rx = d->ry = 128;
    if (g_padScript)
    {
        if (!g_stepsLoaded) LoadScript();
        const unsigned fr = R0FrameNo();
        for (unsigned i = 0; i < g_stepN; ++i)
            if (fr >= g_steps[i].f0 && fr < g_steps[i].f1)
            {
                d->buttons |= g_steps[i].buttons;
                d->lx = g_steps[i].lx; d->ly = g_steps[i].ly; d->rx = g_steps[i].rx; d->ry = g_steps[i].ry;
            }
        g_padRawButtons = d->buttons;

        {
            static unsigned s_n = 0;
            if (d->buttons && s_n < 60)
            {
                ++s_n;
                Stage4Log("R0PADSEL frame=%u script=%d steps=%u btn=%08x", fr, g_padScript, (unsigned)g_stepN, d->buttons);
            }
            if ((fr % 120) == 0)
                Stage4Log("R0PADREAD frame=%u script=%d loaded=%d steps=%u", fr, g_padScript, (int)g_stepsLoaded, (unsigned)g_stepN);
        }
        return;
    }
    sceCtrlPeekBufferPositive(0, d, 1);
    ReadWireless(d);
    g_padRawButtons = d->buttons;
    {
        static unsigned s_n = 0;
        if (s_n < 8) { ++s_n; Stage4Log("R0PADREAD real pad frame=%u script=%d loaded=%d", R0FrameNo(), g_padScript, (int)g_stepsLoaded); }
    }
}

static int g_padOldLaw = 0;
extern "C" void R0SetPadOld(int v) { g_padOldLaw = v; }

static LONG Axis(unsigned char v, int look)
{
    float f = ((int)v - 128) / 127.0f;
    if (f > 1.0f) f = 1.0f;
    if (f < -1.0f) f = -1.0f;
    if (g_padOldLaw)
    {
        const float a = f < 0 ? -f : f;
        if (a <= 0.2f) return 0;
        const float s = (a - 0.2f) / 0.8f;
        return (LONG)((f < 0 ? -s : s) * 16384.0f);
    }
    if (look)
    {

        if (R0VitaAimOn())
        {
            const float span = (v >= 128) ? 127.0f : 128.0f;
            float w = ((int)v - 128) / span;
            if (w > 1.0f) w = 1.0f;
            if (w < -1.0f) w = -1.0f;
            return (LONG)(w * 16384.0f);
        }

        const float span = (v >= 128) ? 127.0f : 128.0f;
        float w = ((int)v - 128) / span;
        if (w > 1.0f) w = 1.0f;
        if (w < -1.0f) w = -1.0f;
        const float a = w < 0 ? -w : w;
        if (a <= 0.30f) return 0;
        const float s = (a - 0.30f) / 0.70f;
        if (s > 1.0f) return (LONG)((w < 0 ? -1.0f : 1.0f) * 16384.0f);
        return (LONG)((w < 0 ? -s : s) * 16384.0f);
    }

    f = ((int)v - 128) / 128.0f;
    if (f > 1.0f) f = 1.0f;
    if (f < -1.0f) f = -1.0f;
    const float a = f < 0 ? -f : f;
    if (a < 0.15f) return 0;
    const float s = (a - 0.15f) / 0.85f;
    return (LONG)((f < 0 ? -s : s) * 16384.0f);
}

static unsigned g_heroOfferFrame = 0;
extern "C" void R0HeroOfferOn(void) { g_heroOfferFrame = R0FrameNo() + 1; }
static int HeroPad(unsigned buttons)
{
    static bool s_armed = false, s_swallow = false;
    if (!g_vitaCtl) return 0;
    const bool offer = g_heroOfferFrame && R0FrameNo() + 1 - g_heroOfferFrame <= 3;
    const bool l = buttons & SCE_CTRL_LEFT, r = buttons & SCE_CTRL_RIGHT;
    if (offer) { s_swallow = true; if (!l && !r) s_armed = true; }
    else { s_armed = false; if (!l && !r) s_swallow = false; }
    int v = s_swallow ? 1 : 0;
    if (offer && s_armed && l != r) v |= l ? 2 : 4;
    return v;
}

class R0PadDevice : public FakeInputDevice
{
public:
    explicit R0PadDevice(int kind) : kind_(kind) {}

    STDMETHOD(Acquire)() { acquired_ = 1; return DI_OK; }
    STDMETHOD(Unacquire)() { acquired_ = 0; return DI_OK; }
    STDMETHOD(Poll)() { return acquired_ ? DI_OK : DIERR_NOTACQUIRED; }
    STDMETHOD(GetDeviceState)(DWORD cb, LPVOID p)
    {
        if (!p) return DI_OK;
        memset(p, 0, cb);
        SceCtrlData d;
        ReadPad(&d);
        if (kind_ == 0 && cb >= sizeof(DIJOYSTATE2))
        {
            DIJOYSTATE2* s = (DIJOYSTATE2*)p;
            s->lX = Axis(d.lx, 0);
            s->lY = Axis(d.ly, 0);
            s->lRx = Axis(d.rx, 1);
            s->lRy = Axis(d.ry, 1);
            static const unsigned kBtn[8] = { SCE_CTRL_CROSS, SCE_CTRL_CIRCLE, SCE_CTRL_SQUARE, SCE_CTRL_TRIANGLE,
                                              SCE_CTRL_LTRIGGER, SCE_CTRL_RTRIGGER, SCE_CTRL_SELECT, SCE_CTRL_START };
            for (int i = 0; i < 8; ++i) s->rgbButtons[i] = (d.buttons & kBtn[i]) ? 0x80 : 0;
            const bool swallow = HeroPad(d.buttons) & 1;
            const bool u = d.buttons & SCE_CTRL_UP, r = !swallow && (d.buttons & SCE_CTRL_RIGHT);
            const bool dn = d.buttons & SCE_CTRL_DOWN, l = !swallow && (d.buttons & SCE_CTRL_LEFT);
            DWORD pov = 0xFFFFFFFFu;
            if (u && r) pov = 4500; else if (r && dn) pov = 13500; else if (dn && l) pov = 22500;
            else if (l && u) pov = 31500; else if (u) pov = 0; else if (r) pov = 9000;
            else if (dn) pov = 18000; else if (l) pov = 27000;
            s->rgdwPOV[0] = pov;
            s->rgdwPOV[1] = s->rgdwPOV[2] = s->rgdwPOV[3] = 0xFFFFFFFFu;
            if (g_vitaCtl)
            {

                int tx, ty;
                ReadTouch(&tx, &ty);
                if (tx >= 0)
                {
                    if (tx < 960 && ty > 544) s->rgbButtons[8] = 0x80;
                    else if (tx >= 960 && ty > 544) s->rgbButtons[9] = 0x80;
                }
                const unsigned rear = g_padScript ? 0 : R0RearButtons();
                for (int i = 0; i < 4; ++i) if (rear & (1u << i)) s->rgbButtons[10 + i] = 0x80;
                for (int i = 0; i < 4; ++i) if (g_padExtra & (1u << i)) s->rgbButtons[14 + i] = 0x80;
                static int s_tl = 0, s_tr = 0;
                const int nl = s->rgbButtons[8] ? 1 : 0, nr = s->rgbButtons[9] ? 1 : 0;
                if (nl && !s_tl) Stage4Log("R0VITACL touch LEFT zone=secondaryfire x=%d y=%d f=%u", tx, ty, R0FrameNo());
                if (nr && !s_tr) Stage4Log("R0VITACL touch RIGHT zone=zoom x=%d y=%d f=%u", tx, ty, R0FrameNo());
                s_tl = nl; s_tr = nr;
            }
            static unsigned s_logs = 0;
            if (d.buttons && s_logs < 40)
            {
                ++s_logs;
                Stage4Log("R0PAD frame=%u buttons=%08x lx=%u ly=%u rx=%u ry=%u", R0FrameNo(), d.buttons, d.lx, d.ly,
                          d.rx, d.ry);
            }
            if ((d.rx != 128 || d.ry != 128) && (R0FrameNo() % 20) == 0)
                Stage4Log("R0PADAXIS frame=%u raw rx=%u ry=%u -> lRx=%ld lRy=%ld",
                          R0FrameNo(), d.rx, d.ry, (long)s->lRx, (long)s->lRy);
        }
        else if (kind_ == 1 && cb >= 256)
        {

            unsigned char* k = (unsigned char*)p;
            if (d.buttons & SCE_CTRL_START) k[DIK_ESCAPE] = 0x80;

            if (!g_conMenu && (d.buttons & SCE_CTRL_CROSS)) k[DIK_RETURN] = 0x80;

            const int hero = HeroPad(d.buttons);
            if (hero & 2) k[DIK_F1] = 0x80;
            if (hero & 4) k[DIK_F2] = 0x80;

            if (!g_vitaCtl && !g_conMenu)
            {
                if (d.buttons & SCE_CTRL_UP) k[DIK_UP] = 0x80;
                if (d.buttons & SCE_CTRL_DOWN) k[DIK_DOWN] = 0x80;
                if (d.buttons & SCE_CTRL_LEFT) k[DIK_LEFT] = 0x80;
                if (d.buttons & SCE_CTRL_RIGHT) k[DIK_RIGHT] = 0x80;
            }
        }
        else if (kind_ == 2 && cb >= sizeof(DIMOUSESTATE))
        {

            DIMOUSESTATE* m = (DIMOUSESTATE*)p;
            int tx, ty;
            ReadTouch(&tx, &ty);

            if (!g_shellPad && !g_r0ConUi && !g_vitaCtl)
            {
                if (d.buttons & SCE_CTRL_DOWN) m->lZ = 120;
                else if (d.buttons & SCE_CTRL_UP) m->lZ = -120;
            }

            const bool touching = tx >= 0;
            if (touching) { lastTx_ = tx; lastTy_ = ty; if (seq_ < 0) seq_ = 0; g_touchLastMs = sceKernelGetProcessTimeLow() / 1000u; g_touchEver = 1; }
            if (seq_ >= 0)
            {
                const int w = (int)RedInterfaceScreen::GetScreenWidth(), h = (int)RedInterfaceScreen::GetScreenHeight();
                const int px = lastTx_ * w / 1920, py = lastTy_ * h / 1088;
                m->lX = px - curX_;
                m->lY = py - curY_;
                curX_ = px;
                curY_ = py;
                g_touchAbsX = px; g_touchAbsY = py; g_touchAbsOn = 1;
                const bool down = seq_ >= 3 && (touching || seq_ < 5);
                if (down) m->rgbButtons[0] = 0x80;
                static unsigned s_tl = 0;
                if (s_tl < 60) { ++s_tl; Stage4Log("R0TOUCH frame=%u touch=%d,%d cursor=%d,%d seq=%d down=%d", R0FrameNo(), tx, ty, px, py, seq_, (int)down); }
                ++seq_;
                if (!touching && seq_ > 5) { seq_ = -1; g_touchAbsOn = 0; }
            }
        }
        return DI_OK;
    }
private:
    int kind_;
    int acquired_ = 0;
    int curX_ = 0, curY_ = 0, held_ = 0, seq_ = -1, lastTx_ = 0, lastTy_ = 0;
};

class R0PadDI : public FakeDirectInput
{
public:
    STDMETHOD(EnumDevices)(DWORD devType, LPDIENUMDEVICESCALLBACKA cb, LPVOID ref, DWORD)
    {
        if (devType == DI8DEVCLASS_GAMECTRL && cb)
        {
            DIDEVICEINSTANCEA di;
            memset(&di, 0, sizeof(di));
            di.dwSize = sizeof(di);
            di.guidInstance.Data1 = 0x56495441;
            strcpy(di.tszInstanceName, "PS Vita");
            strcpy(di.tszProductName, "PS Vita");
            cb(&di, ref);
        }
        return DI_OK;
    }
    STDMETHOD(CreateDevice)(REFGUID g, LPDIRECTINPUTDEVICE8A* out, LPUNKNOWN)
    {

        int kind = 2;
        if (g.Data1 == 0x56495441) kind = 0;
        else if (g.Data1 == 0x6F1D2B61) kind = 1;
        if (out) *out = new R0PadDevice(kind);
        Stage4Log("R0PAD CreateDevice %08x -> %s", (unsigned)g.Data1, kind == 0 ? "pad" : kind == 1 ? "keyboard" : "mouse");
        return DI_OK;
    }
};

extern "C" void* R0PadCreateDI(void)
{
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    Stage4Log("R0PAD DirectInput: Vita pad device (script=%d, binding tables=%u)", g_padScript, g_bindTableN);
    ApplyAllLayouts();
    return (IDirectInput8A*)new R0PadDI;
}
