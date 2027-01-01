#include <psp2/touch.h>
#include <psp2/kernel/processmgr.h>
#include <string.h>
#include <stdio.h>

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" unsigned R0FrameNo(void);

// Rear touch pad as 1, 2 or 4 extra buttons (raw pad inputs 10-13, bound in the controls menu like any other).
// zones 0 = off. tap 1 = the button goes down on the second of two quick taps, and stays down while the finger rests.
#define R0_REAR_FILE "ux0:data/swbf2/r0_rear.txt"
enum { kRearZonesDef = 0, kRearTapDef = 0, kDoubleTapUs = 350000 };
static int g_rearZones = kRearZonesDef, g_rearTap = kRearTapDef, g_rearLoaded = 0;
static int g_rearSampling = 0, g_rearMidX = 960, g_rearMidY = 498;
// The menu is waiting for a new button: one tap is enough, whatever the tap option says.
static int g_rearCapture = 0;

static int RearZonesOk(int v) { return v == 0 || v == 1 || v == 2 || v == 4; }

static void RearSampling(void)
{
    const int want = g_rearZones != 0;
    if (want == g_rearSampling) return;
    g_rearSampling = want;
    const int rc = sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, want ? SCE_TOUCH_SAMPLING_STATE_START : SCE_TOUCH_SAMPLING_STATE_STOP);
    if (want)
    {
        SceTouchPanelInfo pi;
        memset(&pi, 0, sizeof(pi));
        if (sceTouchGetPanelInfo(SCE_TOUCH_PORT_BACK, &pi) >= 0 && pi.maxAaX > pi.minAaX && pi.maxAaY > pi.minAaY)
        {
            g_rearMidX = (pi.minAaX + pi.maxAaX) / 2;
            g_rearMidY = (pi.minAaY + pi.maxAaY) / 2;
        }
    }
    Stage4Log("R0REAR sampling %s rc=0x%08x middle=%d,%d", want ? "on" : "off", (unsigned)rc, g_rearMidX, g_rearMidY);
}

static void RearLoad(void)
{
    if (g_rearLoaded) return;
    g_rearLoaded = 1;
    FILE* f = fopen(R0_REAR_FILE, "r");
    char k[32]; int v;
    if (f)
    {
        while (fscanf(f, "%31s %d", k, &v) == 2)
        {
            if (!strcmp(k, "rearzones") && RearZonesOk(v)) g_rearZones = v;
            else if (!strcmp(k, "reartap") && v >= 0 && v <= 1) g_rearTap = v;
        }
        fclose(f);
    }
    Stage4Log("R0REAR %s: zones=%d doubletap=%d", f ? "loaded" : "defaults", g_rearZones, g_rearTap);
    RearSampling();
}

extern "C" int R0RearZones(void) { RearLoad(); return g_rearZones; }
extern "C" int R0RearTap(void) { RearLoad(); return g_rearTap; }
extern "C" void R0RearCapture(int v) { g_rearCapture = v; }
extern "C" void R0RearSet(int zones, int tap)
{
    RearLoad();
    if (!RearZonesOk(zones)) zones = kRearZonesDef;
    if (tap < 0 || tap > 1) tap = kRearTapDef;
    if (zones == g_rearZones && tap == g_rearTap) return;
    g_rearZones = zones; g_rearTap = tap;
    int ok = 0;
    if (FILE* f = fopen(R0_REAR_FILE, "w"))
    {
        ok = fprintf(f, "rearzones %d\nreartap %d\n", zones, tap) > 0;
        if (fclose(f) != 0) ok = 0;
    }
    Stage4Log("R0REAR set zones=%d doubletap=%d saved=%d", zones, tap, ok);
    RearSampling();
}

// Bit n = zone n held. 1 zone: 0. 2 zones: left, right. 4 zones: top left, top right, bottom left, bottom right.
// Left and right are as seen from the front.
extern "C" unsigned R0RearButtons(void)
{
    static unsigned s_touch = 0, s_down = 0;
    static unsigned long long s_tap[4];
    RearLoad();
    if (!g_rearZones) { s_touch = s_down = 0; return 0; }

    SceTouchData t;
    memset(&t, 0, sizeof(t));
    unsigned touch = 0;
    int x = -1, y = -1;
    if (sceTouchPeek(SCE_TOUCH_PORT_BACK, &t, 1) >= 0)
    {
        for (unsigned i = 0; i < t.reportNum && i < SCE_TOUCH_MAX_REPORT; ++i)
        {
            const int right = t.report[i].x >= g_rearMidX, low = t.report[i].y >= g_rearMidY;
            const int zone = g_rearZones == 1 ? 0 : g_rearZones == 2 ? right : right + 2 * low;
            touch |= 1u << zone;
            x = t.report[i].x; y = t.report[i].y;
        }
    }

    const unsigned long long now = sceKernelGetProcessTimeWide();
    unsigned down = 0;
    for (int z = 0; z < 4; ++z)
    {
        const unsigned bit = 1u << z;
        if (!(touch & bit)) continue;
        if (!g_rearTap || g_rearCapture || (s_down & bit)) { down |= bit; continue; }
        if (s_touch & bit) continue;
        if (s_tap[z] && now - s_tap[z] <= kDoubleTapUs) { down |= bit; s_tap[z] = 0; }
        else s_tap[z] = now;
    }
    static unsigned s_logs = 0;
    if ((down & ~s_down) && s_logs < 200)
    {
        ++s_logs;
        Stage4Log("R0REAR press zones=%x of %d x=%d y=%d f=%u", down & ~s_down, g_rearZones, x, y, R0FrameNo());
    }
    s_touch = touch; s_down = down;
    return down;
}
