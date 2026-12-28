
#include <vitaGL.h>
#include <psp2/display.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" { extern int g_r0World; }
extern "C" int R0SkyR(void);
extern "C" int R0SkyG(void);
extern "C" int R0SkyB(void);

#define R0_W 960
#define R0_H 544
#define R0_TGA "ux0:data/swbf2/decomp_render.tga"

static int s_on = 0;
static int s_inited = 0;
static int s_frames = 0;
static int s_shark = -2;
static int s_skySet = -1;
static int s_shots = 0;

static const unsigned char kFallback[3] = { 84, 112, 156 };

static void CaptureTga(void)
{
    static unsigned char* buf = 0;
    unsigned char hdr[18];
    FILE* f;
    if (!buf)
    {
        buf = (unsigned char*)malloc(R0_W * R0_H * 4);
        if (!buf)
        {
            Stage4Log("R0RENDER capture: no buffer");
            return;
        }
    }
    glReadPixels(0, 0, R0_W, R0_H, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    memset(hdr, 0, sizeof(hdr));
    hdr[2] = 2;
    hdr[12] = (unsigned char)(R0_W & 0xFF);
    hdr[13] = (unsigned char)(R0_W >> 8);
    hdr[14] = (unsigned char)(R0_H & 0xFF);
    hdr[15] = (unsigned char)(R0_H >> 8);
    hdr[16] = 32;
    hdr[17] = 0x28;
    f = fopen(R0_TGA, "wb");
    if (!f)
    {
        Stage4Log("R0RENDER capture: open %s failed", R0_TGA);
        return;
    }
    fwrite(hdr, 1, sizeof(hdr), f);

    for (int y = R0_H - 1; y >= 0; --y)
    {
        const unsigned char* row = buf + (size_t)y * R0_W * 4;
        for (int x = 0; x < R0_W; ++x)
        {
            unsigned char bgra[4];
            bgra[0] = row[x * 4 + 2];
            bgra[1] = row[x * 4 + 1];
            bgra[2] = row[x * 4 + 0];
            bgra[3] = row[x * 4 + 3];
            fwrite(bgra, 1, 4, f);
        }
    }
    fclose(f);
    ++s_shots;
    Stage4Log("R0RENDER capture %s frame=%d", R0_TGA, s_frames);
}

static void Init(void)
{
    if (s_inited)
    {
        return;
    }
    s_shark = shark_init("app0:/sce_module/libshacccg.suprx");
    const GLboolean clamped = vglInitExtended(0x800000, R0_W, R0_H, 0x1000000,
                                              SCE_GXM_MULTISAMPLE_NONE);
    s_inited = 1;
    Stage4Log("R0RENDER vglInitExtended rc=%d clamped=%d shark=%d viewport=%dx%d",
              (int)clamped, (int)clamped, s_shark, R0_W, R0_H);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
}

extern "C" {

void R0RenderEnable(int on)
{
    s_on = on ? 1 : 0;
    Stage4Log("R0RENDER requested=%d", s_on);
}

extern "C" void R0MtDrainC(void);
void R0RenderFrame(void)
{
    if (!s_on)
    {
        return;
    }

    if (g_r0World)
    {
        return;
    }
    R0MtDrainC();
    if (!s_inited)
    {
        Init();
    }
    int r = R0SkyR();
    int g = R0SkyG();
    int b = R0SkyB();
    if (r > 0 || g > 0 || b > 0)
    {
        s_skySet = 1;
    }
    else
    {
        r = kFallback[0];
        g = kFallback[1];
        b = kFallback[2];
        s_skySet = 0;
    }
    glViewport(0, 0, R0_W, R0_H);
    glClearColor(r / 255.0f, g / 255.0f, b / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    ++s_frames;
    if (s_frames == 30 || s_frames == 300)
    {
        CaptureTga();
    }
    if (s_frames == 1 || s_frames == 30 || s_frames == 300 || (s_frames % 600) == 0)
    {
        Stage4Log("R0RENDER frame=%d clear=%d,%d,%d source=%s shots=%d",
                  s_frames, r, g, b, s_skySet ? "level-fog" : "fallback", s_shots);
    }
    vglSwapBuffers(GL_FALSE);
}

}
