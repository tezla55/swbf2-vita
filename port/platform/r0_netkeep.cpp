
#include "Battlefront2/Source/NetGame.h"
#include <psp2/shellutil.h>
#include <psp2/rtc.h>
#include <psp2/kernel/processmgr.h>
extern "C" void Stage4Log(const char* fmt, ...);

static volatile int g_match = 0;
extern "C" void R0NetKeepState(int match) { g_match = match; }

extern "C" int R0NetKeepTick(void)
{
    static int s_init = 0, s_locked = 0;
    static SceUInt64 s_wall = 0, s_own = 0;
    SceRtcTick t; const SceUInt64 own = sceKernelGetProcessTimeWide();
    if (sceRtcGetCurrentTick(&t) >= 0)
    {
        const double wall = s_wall ? (double)(long long)(t.tick - s_wall) / 1e6 : 0.0, mine = s_own ? (double)(own - s_own) / 1e6 : 0.0;
        if (wall > 4.0) Stage4Log("R0NETKEEP no frame for %.1f s (own clock %.1f s) match=%d net=%d", wall, mine, g_match, (int)NetGame::IsEnabled());
        s_wall = t.tick; s_own = own;
    }
    const int want = g_match && NetGame::IsEnabled() ? 1 : 0;
    if (want != s_locked)
    {
        if (!s_init) { s_init = 1; Stage4Log("R0NETKEEP init rc=0x%08x", (unsigned)sceShellUtilInitEvents(0)); }
        const int rc = want ? sceShellUtilLock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN_2) : sceShellUtilUnlock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN_2);
        s_locked = want;
        Stage4Log("R0NETKEEP PS button %s rc=0x%08x", want ? "locked (network match)" : "unlocked", (unsigned)rc);
    }
    return want;
}

int g_r0LoadWait = 0;
void R0LoadWait() { if (g_r0LoadWait <= 0 || !NetGame::IsEnabled()) return; Stage4Log("R0LOADWAIT %d s", g_r0LoadWait); sceKernelDelayThread(g_r0LoadWait * 1000000u); }
