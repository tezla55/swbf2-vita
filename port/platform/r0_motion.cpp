
#include <psp2/motion.h>
#include <string.h>
#include <stdio.h>

extern "C" void Stage4Log(const char* fmt, ...);

static int g_vitaAim = 0;
static int g_aimLog = 0;
static int g_gyroTest = 0;
static int g_gyroStarted = 0;
static int g_gyroStartRc = -999;

extern "C" void R0SetVitaAim(int v)
{
    g_vitaAim = v;
    Stage4Log("R0VITAIM token vitaaim=%d (token seen)", v);
}
extern "C" int R0VitaAimOn(void) { return g_vitaAim; }
extern "C" void R0SetAimLog(int v)
{
    g_aimLog = v;
    Stage4Log("R0VITAIM token aimlog=%d (token seen)", v);
}
extern "C" int R0AimLogOn(void) { return g_aimLog; }

static int g_assistTest = 0;
extern "C" void R0SetAssistTest(int v) { g_assistTest = v; }
extern "C" int R0AssistTest(void) { return g_assistTest; }
extern "C" void R0SetGyroTest(int v)
{
    g_gyroTest = v;
    Stage4Log("R0VITAIM token gyrotest=%d (token seen)", v);
}
extern "C" int R0GyroTestOn(void) { return g_gyroTest; }

#define R0_GYRO_FILE "ux0:data/swbf2/r0_gyro.txt"
enum { kGyroModeDef = 1, kGyroScaleDef = 5 };
static int g_gyroMode = kGyroModeDef, g_gyroScale = kGyroScaleDef, g_gyroLoaded = 0;
static int g_gyroZoomDiv = 0;
extern "C" void R0SetGyroZoomDiv(int v)
{
    g_gyroZoomDiv = v;
    Stage4Log("R0VITAIM token gyrozoomdiv=%d (token seen)", v);
}
extern "C" int R0GyroZoomDiv(void) { return g_gyroZoomDiv; }
static void R0GyroLoad(void)
{
    if (g_gyroLoaded) return;
    g_gyroLoaded = 1;
    FILE* f = fopen(R0_GYRO_FILE, "r");
    char k[32]; int v;
    if (f)
    {
        while (fscanf(f, "%31s %d", k, &v) == 2)
        {
            if (!strcmp(k, "gyromode") && v >= 0 && v <= 2) g_gyroMode = v;
            else if (!strcmp(k, "gyroscale") && v >= 1 && v <= 10) g_gyroScale = v;
        }
        fclose(f);
    }
    Stage4Log("R0GYROOPT %s: mode=%d scale=%d", f ? "loaded" : "defaults", g_gyroMode, g_gyroScale);
}
extern "C" int R0GyroMode(void) { R0GyroLoad(); return g_gyroMode; }
extern "C" int R0GyroScale(void) { R0GyroLoad(); return g_gyroScale; }
extern "C" void R0GyroSet(int mode, int scale)
{
    R0GyroLoad();
    if (mode < 0 || mode > 2) mode = kGyroModeDef;
    if (scale < 1 || scale > 10) scale = kGyroScaleDef;
    if (mode == g_gyroMode && scale == g_gyroScale) return;
    g_gyroMode = mode; g_gyroScale = scale;
    int ok = 0;
    if (FILE* f = fopen(R0_GYRO_FILE, "w"))
    {
        ok = fprintf(f, "gyromode %d\ngyroscale %d\n", mode, scale) > 0;
        if (fclose(f) != 0) ok = 0;
    }
    Stage4Log("R0GYROOPT set mode=%d scale=%d saved=%d", mode, scale, ok);
}
extern "C" void R0GyroReset(void) { R0GyroSet(kGyroModeDef, kGyroScaleDef); }

extern "C" int R0GyroSample(float* gx, float* gy, float* gz)
{
    if (g_gyroTest)
    {
        *gx = 30.0f * 0.017453292f;
        *gy = 60.0f * 0.017453292f;
        *gz = 0.0f;
        return 1;
    }
    if (!g_gyroStarted)
    {
        g_gyroStartRc = sceMotionStartSampling();
        g_gyroStarted = 1;
        Stage4Log("R0VITAIM gyro: sceMotionStartSampling -> 0x%08x", (unsigned)g_gyroStartRc);
    }
    if (g_gyroStartRc < 0) return 0;
    SceMotionSensorState st;
    memset(&st, 0, sizeof(st));
    if (sceMotionGetSensorState(&st, 1) < 0) return 0;
    *gx = st.gyro.x;
    *gy = st.gyro.y;
    *gz = st.gyro.z;
    return 1;
}
