
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <psp2/kernel/threadmgr.h>

extern "C" void Stage4Log(const char* fmt, ...);

extern "C" { int g_r0ConUi = 1; }

extern "C" { int g_r0TextMin = 11; }

extern "C" { int g_r0FontCaps = 0; }

extern "C" { int g_r0ConMenu = 0; }

static unsigned char* ReadAll(const char* path, long* pn)
{
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char* d = (unsigned char*)malloc(n > 0 ? n : 1);
    if (d && fread(d, 1, n, f) != (size_t)n) { free(d); d = 0; }
    fclose(f);
    *pn = n;
    return d;
}

static unsigned char* DecodeTga(const unsigned char* d, long n, int* pw, int* ph)
{
    if (n < 18) return 0;
    const int idLen = d[0], cmap = d[1], type = d[2];
    const int w = d[12] | d[13] << 8, h = d[14] | d[15] << 8, bpp = d[16], desc = d[17];
    if (cmap || (type != 2 && type != 10) || (bpp != 24 && bpp != 32) || w <= 0 || h <= 0) return 0;
    const int bp = bpp / 8;
    unsigned char* out = (unsigned char*)malloc((size_t)w * h * 4);
    if (!out) return 0;
    const unsigned char* s = d + 18 + idLen;
    const unsigned char* end = d + n;
    const bool topFirst = (desc & 0x20) != 0;
    long px = 0, total = (long)w * h;
    while (px < total)
    {
        int run = 1, raw = 1;
        if (type == 10)
        {
            if (s >= end) break;
            const int c = *s++;
            run = (c & 0x7f) + 1;
            raw = !(c & 0x80);
        }
        for (int i = 0; i < run && px < total; ++i, ++px)
        {
            if (s + bp > end) { px = total; break; }
            const long y = px / w, x = px % w;
            const long row = topFirst ? y : (h - 1 - y);
            unsigned char* o = out + (row * w + x) * 4;
            o[0] = s[0]; o[1] = s[1]; o[2] = s[2]; o[3] = bp == 4 ? s[3] : 255;
            if (raw || i == run - 1) s += bp;
        }
    }
    *pw = w;
    *ph = h;
    return out;
}

struct R0ByteFile
{
    FILE* f; int n, at; unsigned char b[16384];
    int Get() { if (at >= n) { n = (int)fread(b, 1, sizeof b, f); at = 0; if (n <= 0) { n = 0; return -1; } } return b[at++]; }
    bool Get(unsigned char* o, int k) { while (k-- > 0) { const int c = Get(); if (c < 0) return false; *o++ = (unsigned char)c; } return true; }
};

extern "C" unsigned char* R0TgaLoadSmall(const char* path, int maxW, int maxH, int* pw, int* ph)
{
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    unsigned char d[18];
    if (fread(d, 1, 18, f) != 18) { fclose(f); return 0; }
    const int type = d[2], w = d[12] | d[13] << 8, h = d[14] | d[15] << 8, bp = d[16] / 8;
    const bool ok = !d[1] && (type == 2 || type == 10) && (d[16] == 24 || d[16] == 32) && w > 0 && h > 0 && w <= 4096 && h <= 4096;
    const int fx = ok ? (w + maxW - 1) / maxW : 1, fy = ok ? (h + maxH - 1) / maxH : 1, ow = ok ? w / fx : 0, oh = ok ? h / fy : 0;
    unsigned char* row = ok ? (unsigned char*)malloc((size_t)w * bp) : 0;
    unsigned* sum = ok ? (unsigned*)calloc((size_t)ow * 3 + 1, sizeof(unsigned)) : 0;
    unsigned char* out = ok && ow > 0 && oh > 0 ? (unsigned char*)malloc((size_t)ow * oh * 4) : 0;
    bool good = row && sum && out && fseek(f, 18 + d[0], SEEK_SET) == 0;
    static R0ByteFile s_in;
    s_in.f = f; s_in.n = s_in.at = 0;
    int run = 0, raw = 0;
    unsigned char px[4] = { 0, 0, 0, 0 };
    for (int y = 0; good && y < oh * fy; ++y)
    {
        if (type == 2) good = fread(row, bp, w, f) == (size_t)w;
        else
            for (int x = 0; good && x < w; ++x)
            {
                if (!run)
                {
                    const int c = s_in.Get();
                    if (c < 0) { good = false; break; }
                    run = (c & 0x7f) + 1; raw = !(c & 0x80);
                    if (!raw) good = s_in.Get(px, bp);
                }
                if (raw) good = good && s_in.Get(px, bp);
                memcpy(row + x * bp, px, bp);
                --run;
            }
        if (!good) break;
        for (int x = 0; x < ow * fx; ++x)
            for (int c = 0; c < 3; ++c) sum[x / fx * 3 + c] += row[x * bp + c];
        if (y % fy != fy - 1) continue;
        const int oy = (d[17] & 0x20) ? y / fy : oh - 1 - y / fy;
        for (int x = 0; x < ow; ++x)
        {
            unsigned char* o = out + ((size_t)oy * ow + x) * 4;
            for (int c = 0; c < 3; ++c) o[c] = (unsigned char)((sum[x * 3 + c] + fx * fy / 2) / (fx * fy));
            o[3] = 255;
        }
        memset(sum, 0, (size_t)ow * 3 * sizeof(unsigned));
    }
    fclose(f);
    free(row); free(sum);
    Stage4Log("R0CONUI %s: %s %dx%d -> %dx%d", path, good ? "ok" : "BAD TGA", w, h, ow, oh);
    if (!good) { free(out); return 0; }
    *pw = ow; *ph = oh;
    return out;
}

static int s_bgThread = -1;
static void (*s_bgJob)(void);
static int BgJobThread(SceSize, void*) { s_bgJob(); return 0; }
extern "C" void R0BgJobWait(void)
{
    if (s_bgThread < 0) return;
    sceKernelWaitThreadEnd(s_bgThread, 0, 0);
    sceKernelDeleteThread(s_bgThread);
    s_bgThread = -1;
}
extern "C" int R0BgJobStart(void (*job)(void))
{
    R0BgJobWait();
    s_bgJob = job;
    s_bgThread = sceKernelCreateThread("r0_bgjob", BgJobThread, 0x10000100 + 20, 0x10000, 0,
                                       SCE_KERNEL_CPU_MASK_USER_0 | SCE_KERNEL_CPU_MASK_USER_2, 0);
    if (s_bgThread >= 0 && sceKernelStartThread(s_bgThread, 0, 0) >= 0) return 1;
    Stage4Log("R0BGJOB thread failed 0x%08x", (unsigned)s_bgThread);
    if (s_bgThread >= 0) sceKernelDeleteThread(s_bgThread);
    s_bgThread = -1;
    return 0;
}

extern "C" unsigned char* R0ConUiLoad(const char* name, int* pw, int* ph)
{
    static const char* const dirs[] = {
        "app0:console_ui/",
        "ux0:data/swbf2/BF2_ModTools/data/Common/interface/",
    };
    for (unsigned i = 0; i < sizeof(dirs) / sizeof(dirs[0]); ++i)
    {
        char path[256];
        snprintf(path, sizeof(path), "%s%s.tga", dirs[i], name);
        long n = 0;
        unsigned char* d = ReadAll(path, &n);
        if (!d) continue;
        unsigned char* px = DecodeTga(d, n, pw, ph);
        free(d);
        Stage4Log("R0CONUI %s from %s: %s %dx%d", name, dirs[i], px ? "ok" : "BAD TGA", px ? *pw : 0, px ? *ph : 0);
        if (px) return px;
    }
    Stage4Log("R0CONUI %s: not found (PC art stays)", name);
    return 0;
}

#include <ft2build.h>
#include FT_FREETYPE_H

struct R0CGlyph
{
    int w, h, bearX, bearY, adv;
    const unsigned char* px;
};

static FT_Library s_ftLib = 0;
static FT_Face s_ftFace = 0;
static unsigned char* s_ftData = 0;
static int s_ftTried = 0, s_ftSize = 0;
static unsigned char* s_ftBuf = 0;
static size_t s_ftBufCap = 0;

extern "C" int R0ConUiGlyph(unsigned short code, int pxSize, R0CGlyph* g)
{
    if (!s_ftTried)
    {
        s_ftTried = 1;
        static const char* const paths[] = { "app0:console_ui/ZeroesThree.ttf", "ux0:data/swbf2/fonts/ZeroesThree.ttf" };
        for (unsigned i = 0; i < 2 && !s_ftFace; ++i)
        {
            long n = 0;
            unsigned char* d = ReadAll(paths[i], &n);
            if (!d) continue;
            if (!s_ftLib && FT_Init_FreeType(&s_ftLib)) { free(d); break; }
            if (FT_New_Memory_Face(s_ftLib, d, n, 0, &s_ftFace)) { free(d); s_ftFace = 0; continue; }
            s_ftData = d;
            Stage4Log("R0CONUIFONT face %s (%ld bytes, %ld glyphs)", paths[i], n, (long)s_ftFace->num_glyphs);
        }
        if (!s_ftFace) Stage4Log("R0CONUIFONT ZeroesThree.ttf not found: PC fonts stay");
    }
    if (!s_ftFace || pxSize <= 0) return 0;
    const FT_UInt gi = FT_Get_Char_Index(s_ftFace, code);
    if (!gi) return 0;
    if (pxSize != s_ftSize) { FT_Set_Pixel_Sizes(s_ftFace, 0, pxSize); s_ftSize = pxSize; }
    if (FT_Load_Glyph(s_ftFace, gi, FT_LOAD_RENDER)) return 0;
    const FT_GlyphSlot s = s_ftFace->glyph;
    const int w = (int)s->bitmap.width, h = (int)s->bitmap.rows;
    const size_t need = (size_t)(w > 0 ? w : 1) * (h > 0 ? h : 1);
    if (need > s_ftBufCap) { free(s_ftBuf); s_ftBuf = (unsigned char*)malloc(need); s_ftBufCap = s_ftBuf ? need : 0; }
    if (!s_ftBuf) return 0;
    for (int y = 0; y < h; ++y)
        memcpy(s_ftBuf + y * w, s->bitmap.buffer + y * s->bitmap.pitch, w);
    g->w = w;
    g->h = h;
    g->bearX = s->bitmap_left;
    g->bearY = s->bitmap_top;
    g->adv = (int)((s->advance.x + 32) >> 6);
    g->px = s_ftBuf;
    return 1;
}

extern "C" unsigned char* R0ConUiLoad(const char* name, int* pw, int* ph);
extern "C" int R0ConUiPadGlyph(int i, int capPx, R0CGlyph* g)
{
    static unsigned char* s_out = 0;
    char name[16];
    const bool small = i == 17;
    snprintf(name, sizeof(name), "pad%02d", small ? 0 : i);
    int w = 0, h = 0;
    unsigned char* src = R0ConUiLoad(name, &w, &h);
    if (!src) return 0;
    const bool dpad = i >= 8 && i <= 12;
    const int dh = (int)(capPx * (small ? 1.1f : dpad ? 1.7f : h > 45 ? 1.45f : 1.15f) + 0.5f), dw = (w * dh + h / 2) / h;
    free(s_out);
    s_out = (unsigned char*)calloc(dw * dh, 4);
    if (!s_out || dh <= 0) { free(src); return 0; }
    for (int y = 0; y < dh; ++y)
        for (int x = 0; x < dw; ++x)
        {

            const float x0 = (float)x * w / dw, x1 = (float)(x + 1) * w / dw, y0 = (float)y * h / dh, y1 = (float)(y + 1) * h / dh;
            float c[3] = { 0, 0, 0 }, a = 0, n = 0;
            for (int sy = (int)y0; sy < h && sy < y1; ++sy)
                for (int sx = (int)x0; sx < w && sx < x1; ++sx)
                {
                    const float k = ((x1 < sx + 1 ? x1 : sx + 1) - (x0 > sx ? x0 : sx)) * ((y1 < sy + 1 ? y1 : sy + 1) - (y0 > sy ? y0 : sy));
                    const unsigned char* p = src + (sy * w + sx) * 4;
                    for (int j = 0; j < 3; ++j) c[j] += k * p[3] * p[j];
                    a += k * p[3];
                    n += k;
                }
            unsigned char* o = s_out + (y * dw + x) * 4;
            if (a > 0) for (int j = 0; j < 3; ++j) o[j] = (unsigned char)(sqrtf(c[j] / a / 255.0f) * 255.0f + 0.5f);
            o[3] = n > 0 ? (unsigned char)(a / n + 0.5f) : 0;
        }
    free(src);
    g->w = dw;
    g->h = dh;
    g->bearX = 2;
    g->bearY = (capPx + dh) / 2;
    g->adv = dw + 4;
    g->px = s_out;
    return 1;
}

#include "lua.h"
#include "lauxlib.h"

static const char kPauseNoExit[] =
    "if ifs_pausemenu_fnEnter and not r0conui_pause_enter then\n"
    "  r0conui_pause_enter = ifs_pausemenu_fnEnter\n"
    "  ifs_pausemenu_fnEnter = function(this, bFwd, iInstance)\n"
    "    r0conui_pause_enter(this, bFwd, iInstance)\n"
    "    if this.buttons and this.buttons.exit and not this.buttons.exit.hidden then\n"
    "      this.buttons.exit.hidden = 1\n"
    "      this.CurButton = ShowHideVerticalButtons(this.buttons, ifspausemenu_vbutton_layout)\n"
    "      SetCurButton(this.CurButton, this)\n"
    "    end\n"
    "  end\n"
    "end\n";

static const char kShellMenuNoExit[] =
    "local function r0noexit(fname, layoutname)\n"
    "  local old = _G[fname]\n"
    "  if not old or _G['r0noexit_' .. fname] then return end\n"
    "  _G['r0noexit_' .. fname] = old\n"
    "  _G[fname] = function(this, bFwd)\n"
    "    old(this, bFwd)\n"
    "    if this.buttons and this.buttons.exit and not this.buttons.exit.hidden then\n"
    "      this.buttons.exit.hidden = 1\n"
    "      this.CurButton = ShowHideVerticalButtons(this.buttons, _G[layoutname])\n"
    "      SetCurButton(this.CurButton)\n"
    "    end\n"
    "  end\n"
    "end\n"
    "r0noexit('ifs_freeform_menu_fnEnter', 'ifsfreeformmenu_vbutton_layout')\n"
    "r0noexit('ifs_campaign_menu_fnEnter', 'ifscampaignmenu_vbutton_layout')\n";

static const char kSideSelectCursor[] =
    "if ifs_sideselect_fnEnter and not r0side_enter then\n"
    "  r0side_enter = ifs_sideselect_fnEnter\n"
    "  ifs_sideselect_fnEnter = function(this, bFwd)\n"
    "    r0side_enter(this, bFwd)\n"
    "    local b = this.buttons\n"
    "    local l = ifs_sideselect_vbutton_layout\n"
    "    if R0_Log and b then R0_Log('side enter cur=' .. tostring(this.CurButton) .. ' t1dim=' .. tostring(b.team1 and b.team1.bDimmed) .. ' g=' .. tostring(gCurScreenTable == this)) end\n"
    "    if b and l and l.buttonlist and this.CurButton and b[this.CurButton] and b[this.CurButton].bDimmed then\n"
    "      for i = 1, table.getn(l.buttonlist) do\n"
    "        local t = l.buttonlist[i].tag\n"
    "        if b[t] and not b[t].hidden and not b[t].bDimmed then\n"
    "          this.CurButton = t\n"
    "          if this.Viewport then SetCurButton(t, this) else SetCurButton(t) end\n"
    "          break\n"
    "        end\n"
    "      end\n"
    "    end\n"
    "  end\n"
    "end\n";

static const char kWideFlatPre[] =
    "if not r0ws_gsi then\n"
    "  r0ws_gsi = ScriptCB_GetScreenInfo\n"
    "  r0ws_flat = 0\n"
    "  ScriptCB_GetScreenInfo = function()\n"
    "    local a, b, c, d = r0ws_gsi()\n"
    "    if r0ws_flat > 0 then d = 1 end\n"
    "    return a, b, c, d\n"
    "  end\n"
    "end\n"
    "r0ws_flat = 1\n";
static const char kWideFlatPost[] =
    "r0ws_flat = 0\n"
    "if ifs_freeform_AddCommonElements and not r0ws_ace then\n"
    "  r0ws_ace = ifs_freeform_AddCommonElements\n"
    "  ifs_freeform_AddCommonElements = function(this)\n"
    "    r0ws_flat = r0ws_flat + 1\n"
    "    r0ws_ace(this)\n"
    "    r0ws_flat = r0ws_flat - 1\n"
    "  end\n"
    "end\n";

static const char kConUiBoot[] =
    "if not r0conui_foot then\n"
    "  r0conui_foot = function(this, acceptKey)\n"
    "    if not this or this.R0ConUiFoot then return end\n"
    "    this.R0ConUiFoot = 1\n"
    "    this.R0ConUiFootBack = NewIFContainer { ScreenRelativeX = 0.0, ScreenRelativeY = 1.0, y = -15, x = 0,\n"
    "      helpstr = NewIFText { string = \"common.back\", font = \"gamefont_large\", textw = 460, x = 12, y = -8,\n"
    "        halign = \"left\", nocreatebackground = 1, flashy = 0, ColorR = 240, ColorG = 240, ColorB = 240, alpha = 0.85 } }\n"
    "    this.R0ConUiFootAccept = NewIFContainer { ScreenRelativeX = 1.0, ScreenRelativeY = 1.0, y = -15, x = 0,\n"
    "      helpstr = NewIFText { string = acceptKey or \"common.select\", font = \"gamefont_large\", textw = 460, x = -480, y = -8,\n"
    "        halign = \"right\", nocreatebackground = 1, flashy = 0, ColorR = 240, ColorG = 240, ColorB = 240, alpha = 0.85 } }\n"
    "    local sn = this.ScreenName\n"
    "    if sn and AddIFObjContainer then\n"
    "      AddIFObjContainer(this.R0ConUiFootBack, sn .. \".R0ConUiFootBack\")\n"
    "      AddIFObjContainer(this.R0ConUiFootAccept, sn .. \".R0ConUiFootAccept\")\n"
    "    end\n"
    "  end\n"
    "  r0conui_first_visible = function(cont, layout)\n"
    "    if cont and layout and layout.buttonlist then\n"
    "      local n = table.getn(layout.buttonlist)\n"
    "      for i = 1, n do\n"
    "        local tag = layout.buttonlist[i].tag\n"
    "        local b = cont[tag]\n"
    "        if b and not b.hidden and not b.bDimmed then return tag end\n"
    "      end\n"
    "    end\n"
    "    if cont then return cont.TagOfFirst end\n"
    "    return nil\n"
    "  end\n"
    "  r0conui_seed_links = function(self)\n"
    "    if self and self.buttons and (not self.CurButton or self.CurButton == \"\") then\n"
    "      local tag = self.buttons.TagOfFirst\n"
    "      if tag then\n"
    "        self.CurButton = tag\n"
    "        SetCurButton(tag, self)\n"
    "      end\n"
    "    end\n"
    "  end\n"
    "  r0conui_wrap_links = function(this)\n"
    "    if not this or this.R0ConUiNav then return end\n"
    "    this.R0ConUiNav = 1\n"
    "    local names = { \"Input_GeneralUp\", \"Input_GeneralDown\", \"Input_GeneralLeft\", \"Input_GeneralRight\", \"Input_Accept\" }\n"
    "    for i = 1, 5 do\n"
    "      local nm = names[i]\n"
    "      local fn = this[nm]\n"
    "      if fn then\n"
    "        this[nm] = function(self)\n"
    "          r0conui_seed_links(self)\n"
    "          local r = fn(self)\n"
    "          -- not while a popup is open: SetCurButton writes gCurPopup.CurButton (training Play/Skip, 2026-12-19)\n"
    "          if self.CurButton and self.buttons and not gCurPopup then SetCurButton(self.CurButton, self) end\n"
    "          return r\n"
    "        end\n"
    "      end\n"
    "    end\n"
    "  end\n"
    "  r0conui_form_cur = function(self)\n"
    "    local cur = self.CurButton or \"\"\n"
    "    if string.sub(cur, 1, 7) == \"button_\" then cur = string.sub(cur, 8) end\n"
    "    return cur\n"
    "  end\n"
    "  r0conui_form_highlight = function(self, form)\n"
    "    if not form or not form.text then return end\n"
    "    local cur = r0conui_form_cur(self)\n"
    "    local k, t\n"
    "    for k, t in pairs(form.text) do\n"
    "      if type(t) == \"table\" and t.cp then\n"
    "        if k == cur then IFObj_fnSetColor(t, 255, 230, 90)\n"
    "        else IFObj_fnSetColor(t, 232, 232, 232) end\n"
    "      end\n"
    "    end\n"
    "  end\n"
    "  r0conui_form_seed = function(self, form)\n"
    "    if self and self.buttons and (not self.CurButton or self.CurButton == \"\") then\n"
    "      local tag = r0conui_first_visible(self.buttons, form.layout)\n"
    "      if tag then\n"
    "        self.CurButton = tag\n"
    "        SetCurButton(tag, self)\n"
    "      end\n"
    "    end\n"
    "  end\n"
    "  r0conui_form_adjust_slider = function(self, form, dir)\n"
    "    if not form or not form.elements then return nil end\n"
    "    local cur = r0conui_form_cur(self)\n"
    "    local el = form.elements[cur]\n"
    "    if not el or el.control ~= \"slider\" then return nil end\n"
    "    local v = el.selValue or 0\n"
    "    local step = 0.05 * dir\n"
    "    local minv = el.minValue or 0\n"
    "    local maxv = el.maxValue or 1\n"
    "    v = v + step\n"
    "    if v < minv then v = minv end\n"
    "    if v > maxv then v = maxv end\n"
    "    el.selValue = v\n"
    "    if el.fnChanged then el.fnChanged(form, el) end\n"
    "    Form_SetValues(form)\n"
    "    return 1\n"
    "  end\n"
    "  r0conui_wire_form = function(this)\n"
    "    if not this or this.R0ConUiWired then return end\n"
    "    this.R0ConUiWired = 1\n"
    "    local form = nil\n"
    "    if this.formcontainergeneral and this.formcontainergeneral.form then\n"
    "      form = this.formcontainergeneral.form\n"
    "    elseif this.formcontainer and this.formcontainer.form then\n"
    "      form = this.formcontainer.form\n"
    "    end\n"
    "    if form and form.buttons then\n"
    "      if not this.buttons or not this.buttons.TagOfFirst then this.buttons = form.buttons end\n"
    "      local oldEnter = this.Enter\n"
    "      if oldEnter then\n"
    "        this.Enter = function(self, bFwd)\n"
    "          oldEnter(self, bFwd)\n"
    "          r0conui_form_seed(self, form)\n"
    "          r0conui_form_highlight(self, form)\n"
    "        end\n"
    "      end\n"
    "      local oldUpdate = this.Update\n"
    "      if oldUpdate then\n"
    "        this.Update = function(self, fDt)\n"
    "          r0conui_form_seed(self, form)\n"
    "          oldUpdate(self, fDt)\n"
    "          r0conui_form_highlight(self, form)\n"
    "        end\n"
    "      end\n"
    "      local oldUp = this.Input_GeneralUp\n"
    "      local oldDown = this.Input_GeneralDown\n"
    "      local oldLeft = this.Input_GeneralLeft\n"
    "      local oldRight = this.Input_GeneralRight\n"
    "      local oldAccept = this.Input_Accept\n"
    "      if oldUp then\n"
    "        this.Input_GeneralUp = function(self)\n"
    "          r0conui_form_seed(self, form)\n"
    "          local r = oldUp(self)\n"
    "          r0conui_form_highlight(self, form)\n"
    "          return r\n"
    "        end\n"
    "      end\n"
    "      if oldDown then\n"
    "        this.Input_GeneralDown = function(self)\n"
    "          r0conui_form_seed(self, form)\n"
    "          local r = oldDown(self)\n"
    "          r0conui_form_highlight(self, form)\n"
    "          return r\n"
    "        end\n"
    "      end\n"
    "      if oldLeft then\n"
    "        this.Input_GeneralLeft = function(self)\n"
    "          r0conui_form_seed(self, form)\n"
    "          if self.ScreenName == \"ifs_opt_general\" and r0conui_form_adjust_slider(self, form, -1) then\n"
    "            r0conui_form_highlight(self, form)\n"
    "            return\n"
    "          end\n"
    "          local r = oldLeft(self)\n"
    "          r0conui_form_highlight(self, form)\n"
    "          return r\n"
    "        end\n"
    "      end\n"
    "      if oldRight then\n"
    "        this.Input_GeneralRight = function(self)\n"
    "          r0conui_form_seed(self, form)\n"
    "          if self.ScreenName == \"ifs_opt_general\" and r0conui_form_adjust_slider(self, form, 1) then\n"
    "            r0conui_form_highlight(self, form)\n"
    "            return\n"
    "          end\n"
    "          local r = oldRight(self)\n"
    "          r0conui_form_highlight(self, form)\n"
    "          return r\n"
    "        end\n"
    "      end\n"
    "      if oldAccept then\n"
    "        this.Input_Accept = function(self)\n"
    "          r0conui_form_seed(self, form)\n"
    "          local cur = r0conui_form_cur(self)\n"
    "          local el = form.elements and form.elements[cur]\n"
    "          local r = oldAccept(self)\n"
    "          if el and el.control == \"radio\" then\n"
    "            local right = self.Input_GeneralRight\n"
    "            if right then right(self) end\n"
    "          elseif el and el.control == \"slider\" then\n"
    "            r0conui_form_adjust_slider(self, form, 1)\n"
    "          end\n"
    "          r0conui_form_highlight(self, form)\n"
    "          return r\n"
    "        end\n"
    "      end\n"
    "    end\n"
    "    r0conui_wrap_links(this)\n"
    "  end\n"
    "end\n";

static const char kSpNav[] =
    "if ifs_sp_campaign then r0conui_wrap_links(ifs_sp_campaign) end\n"
    "if ifs_sp_gc_main then r0conui_wrap_links(ifs_sp_gc_main) end\n";

static const char kSpFoot[] =
    "if ifs_sp_campaign then r0conui_foot(ifs_sp_campaign, \"common.accept\") end\n"
    "if ifs_sp_gc_main then r0conui_foot(ifs_sp_gc_main, \"common.accept\") end\n";

static const char kSpScreenNav[] =
    "if ifs_sp then r0conui_wrap_links(ifs_sp) end\n";

static const char kMainNav[] =
    "if ifs_main then r0conui_wrap_links(ifs_main) end\n";

static const char kOptWire[] =
    "if ifs_opt_general then r0conui_wire_form(ifs_opt_general) end\n"
    "if ifs_opt_sound then r0conui_wire_form(ifs_opt_sound) end\n"
    "if ifs_opt_pcvideo then r0conui_wire_form(ifs_opt_pcvideo) end\n"
    "if ifs_opt_pccontrols then r0conui_wire_form(ifs_opt_pccontrols) end\n"
    "if ifs_opt_mp then r0conui_wire_form(ifs_opt_mp) end\n";

static const char kPauseNav[] =
    "if ifs_pausemenu and not ifs_pausemenu.R0ConUiPad then\n"
    "  ifs_pausemenu.R0ConUiPad = 1\n"
    "  local function seed(self)\n"
    "    if gMouseListBox then gMouseListBox = nil end\n"
    "    if not self.CurButton or self.CurButton == \"\" then\n"
    "      local tag = self.buttons and self.buttons.TagOfFirst\n"
    "      if (not tag or not self.buttons[tag] or self.buttons[tag].hidden) and ifspausemenu_vbutton_layout then\n"
    "        local bl = ifspausemenu_vbutton_layout.buttonlist\n"
    "        for i = 1, table.getn(bl) do\n"
    "          local t = bl[i].tag\n"
    "          local b = self.buttons[t]\n"
    "          if b and not b.hidden and not b.bDimmed then tag = t; break end\n"
    "        end\n"
    "      end\n"
    "      if tag then self.CurButton = tag; SetCurButton(tag, self) end\n"
    "    end\n"
    "  end\n"
    "  local oldUp = ifs_pausemenu.Input_GeneralUp\n"
    "  local oldDown = ifs_pausemenu.Input_GeneralDown\n"
    "  local oldAcc = ifs_pausemenu.Input_Accept\n"
    "  if oldUp then\n"
    "    ifs_pausemenu.Input_GeneralUp = function(self)\n"
    "      seed(self)\n"
    "      local r = oldUp(self)\n"
    "      if self.CurButton then SetCurButton(self.CurButton, self) end\n"
    "      return r\n"
    "    end\n"
    "  end\n"
    "  if oldDown then\n"
    "    ifs_pausemenu.Input_GeneralDown = function(self)\n"
    "      seed(self)\n"
    "      local r = oldDown(self)\n"
    "      if self.CurButton then SetCurButton(self.CurButton, self) end\n"
    "      return r\n"
    "    end\n"
    "  end\n"
    "  if oldAcc then\n"
    "    ifs_pausemenu.Input_Accept = function(self)\n"
    "      seed(self)\n"
    "      return oldAcc(self)\n"
    "    end\n"
    "  end\n"
    "end\n";

static const char kConStart[] =
    "if ifs_start_OnLoginDone and not r0con_oldLoginDone then\n"
    "  r0con_oldLoginDone = ifs_start_OnLoginDone\n"
    "  ifs_start_OnLoginDone = function()\n"
    "    if ScriptCB_IsCmdlineJoinPending() or ScriptCB_IsSpecialJoinPending()\n"
    "       or ScriptCB_IsMetagameStateSaved() or ScriptCB_IsCampaignStateSaved() or not ifs_main then\n"
    "      return r0con_oldLoginDone()\n"
    "    end\n"
    "    ifs_login.bGoToSP = nil\n"

    "    if ScriptCB_InMultiplayer() and ifs_r0mp then\n"
    "      ifs_main.option_mp = 1\n"
    "      ScriptCB_SetGameRules(\"mp\")\n"
    "      ifs_movietrans_PushScreen(ifs_main)\n"
    "      ifs_movietrans_PushScreen(ifs_r0mp)\n"
    "      return\n"
    "    end\n"
    "    ifs_movietrans_PushScreen(ifs_main)\n"
    "  end\n"
    "end\n";

static const char kConMain[] =
    "r0con_titlecase = function(cont, layout)\n"
    "  if not cont or not layout or not ScriptCB_ununicode then return end\n"
    "  local function tc(el, key)\n"
    "    if not el or not key then return end\n"
    "    local s = ScriptCB_ununicode(ScriptCB_getlocalizestr(key))\n"
    "    if s and r0cs and r0cs.lang and r0cs.lang() ~= 0 then\n"
    "      s = string.len(s) > 2 and r0cs.titlecase(s)\n"
    "      if s then IFText_fnSetUString(el, ScriptCB_tounicode(s)) end\n"
    "      return\n"
    "    end\n"
    "    if not s or string.len(s) < 3 or string.find(s, \"[%l\\128-\\255]\") then return end\n"
    "    s = string.gsub(string.lower(s), \"(%a)([%w']*)\", function(a, b) return string.upper(a) .. b end)\n"
    "    IFText_fnSetUString(el, ScriptCB_tounicode(s))\n"
    "  end\n"
    "  local i\n"
    "  for i = 1, table.getn(layout.buttonlist) do\n"
    "    local b = cont[layout.buttonlist[i].tag]\n"
    "    if b then tc(b.label, layout.buttonlist[i].string) end\n"
    "  end\n"
    "  if layout.title then tc(cont._titlebar_, layout.title) end\n"
    "end\n"
    "if ifs_main and not ifs_main.R0ConMain then\n"
    "  ifs_main.R0ConMain = 1\n"
    "  local oldEnter = ifs_main.Enter\n"
    "  ifs_main.Enter = function(this, bFwd)\n"
    "    oldEnter(this, bFwd)\n"
    "    if this.buttons.quit then this.buttons.quit.hidden = 1 end\n"
    "    if this.buttons.back2 then this.buttons.back2.hidden = nil end\n"
    "    if this.CurButton == \"quit\" or not this.CurButton then this.CurButton = \"sp\" end\n"
    "    ShowHideVerticalButtons(this.buttons, ifsmain_vbutton_layout)\n"
    "    if not this.R0Tc then this.R0Tc = 1; r0con_titlecase(this.buttons, ifsmain_vbutton_layout) end\n"
    "    SetCurButton(this.CurButton, this)\n"
    "  end\n"
    "  local oldUpdate = ifs_main.Update\n"
    "  ifs_main.Update = function(this, fDt)\n"
    "    oldUpdate(this, fDt)\n"
    "    if not this.CurButton and not ScriptCB_IsPopupOpen() then\n"
    "      local last = this.R0Last\n"
    "      if last and this.buttons[last] and not this.buttons[last].hidden then this.CurButton = last\n"
    "      else this.CurButton = r0conui_first_visible(this.buttons, ifsmain_vbutton_layout) end\n"
    "      if this.CurButton then SetCurButton(this.CurButton, this) end\n"
    "    end\n"
    "  end\n"
    "  local oldAccept = ifs_main.Input_Accept\n"
    "  ifs_main.Input_Accept = function(this)\n"
    "    this.R0Last = this.CurButton\n"
    "    if this.CurButton == \"sp\" and ifs_sp then\n"
    "      if gShellScreen_fnDefaultInputAccept(this) then return end\n"
    "      ifelm_shellscreen_fnPlaySound(this.acceptSound)\n"
    "      ifs_sp.bForSplitScreen = nil\n"
    "      ScriptCB_SetSplitscreen(nil)\n"
    "      ScriptCB_CancelLogin()\n"
    "      ScriptCB_CloseNetShell(1)\n"
    "      ScriptCB_SetInNetGame(nil)\n"
    "      ifs_movietrans_PushScreen(ifs_sp)\n"
    "      return\n"
    "    end\n"
    "    if this.CurButton == \"opts\" and ifs_opt_top then\n"
    "      if gShellScreen_fnDefaultInputAccept(this) then return end\n"
    "      ifelm_shellscreen_fnPlaySound(this.acceptSound)\n"
    "      ifs_movietrans_PushScreen(ifs_opt_top)\n"
    "      return\n"
    "    end\n"
    "    if this.CurButton == \"quit\" then return end\n"
    "    return oldAccept(this)\n"
    "  end\n"
    "end\n";

static const char kOptBack[] =
    "local r0n\n"
    "for _, r0n in ipairs({ \"ifs_opt_general\", \"ifs_opt_sound\", \"ifs_opt_pcvideo\", \"ifs_opt_pccontrols\", \"ifs_opt_mp\" }) do\n"
    "  local scr = _G[r0n]\n"
    "  if scr and scr.Input_Back and not scr.R0ConBack then\n"
    "    scr.R0ConBack = 1\n"
    "    local oldBack = scr.Input_Back\n"
    "    scr.Input_Back = function(this, a)\n"
    "      local r = oldBack(this, a)\n"
    "      if this.bShellMode and ScriptCB_GetShellActive() and ifs_main and ifs_main.R0ConMain then ScriptCB_PopScreen() end\n"
    "      return r\n"
    "    end\n"
    "  end\n"
    "end\n";

extern "C" unsigned R0LanAddr(void);
static int R0LuaLog(lua_State* L)
{
    const char* m = lua_tostring(L, 1);
    Stage4Log("R0LUA %s", m ? m : "(nil)");
    return 0;
}
extern "C" unsigned R0TouchAgeMs();
extern "C" void R0TouchLastPos(int* x, int* y);
static int R0LuaTouchPos(lua_State* L)
{
    int x = 0, y = 0;
    R0TouchLastPos(&x, &y);
    lua_pushnumber(L, x); lua_pushnumber(L, y);
    return 2;
}
static int R0LuaTouchAge(lua_State* L)
{
    const unsigned a = R0TouchAgeMs();
    lua_pushnumber(L, a > 1000000u ? 1000000.0 : (double)a);
    return 1;
}
static int R0LuaHasNetwork(lua_State* L)
{
    lua_pushboolean(L, R0LanAddr() != 0);
    return 1;
}

static char g_launch[64] = "";
extern "C" void R0SetLaunch(const char* s) { snprintf(g_launch, sizeof g_launch, "%s", s); }
static int R0LuaTestLaunch(lua_State* L)
{
    if (!g_launch[0]) return 0;
    char* c = strchr(g_launch, ',');
    if (c) { *c = 0; lua_pushstring(L, g_launch); memmove(g_launch, c + 1, strlen(c + 1) + 1); return 1; }
    lua_pushstring(L, g_launch);
    g_launch[0] = 0;
    return 1;
}

extern "C" int R0SetJoinIPStr(const char* s);
#define R0_JOINIP_FILE "ux0:data/swbf2/r0_joinip.txt"
static int R0LuaGetJoinIP(lua_State* L)
{
    char s[32] = "";
    FILE* f = fopen(R0_JOINIP_FILE, "r");
    if (f) { if (!fgets(s, sizeof s, f)) s[0] = 0; fclose(f); }
    for (char* c = s; *c; ++c) if (*c == '\r' || *c == '\n') { *c = 0; break; }
    lua_pushstring(L, s);
    return 1;
}
static int R0LuaSetJoinIP(lua_State* L)
{
    const char* s = lua_isstring(L, 1) ? lua_tostring(L, 1) : "";
    if (!R0SetJoinIPStr(s)) { lua_pushboolean(L, 0); return 1; }
    FILE* f = fopen(R0_JOINIP_FILE, "w");
    if (f) { fputs(s, f); fclose(f); }
    lua_pushboolean(L, 1);
    return 1;
}

extern "C" int R0GyroMode(void);
extern "C" int R0GyroScale(void);
extern "C" void R0GyroSet(int mode, int scale);
extern "C" void R0GyroReset(void);
static int R0LuaGetGyro(lua_State* L)
{
    lua_pushnumber(L, (float)R0GyroMode());
    lua_pushnumber(L, (float)R0GyroScale());
    return 2;
}
static int R0LuaSetGyro(lua_State* L)
{
    if (lua_isnumber(L, 1) && lua_isnumber(L, 2)) R0GyroSet((int)lua_tonumber(L, 1), (int)lua_tonumber(L, 2));
    else R0GyroReset();
    return 0;
}
extern "C" int R0RearZones(void);
extern "C" int R0RearTap(void);
extern "C" void R0RearSet(int zones, int tap);
extern "C" void R0RearCapture(int v);
static int R0LuaGetRear(lua_State* L)
{
    lua_pushnumber(L, (float)R0RearZones());
    lua_pushnumber(L, (float)R0RearTap());
    return 2;
}
static int R0LuaSetRear(lua_State* L)
{
    if (lua_isnumber(L, 1) && lua_isnumber(L, 2)) R0RearSet((int)lua_tonumber(L, 1), (int)lua_tonumber(L, 2));
    return 0;
}
static int R0LuaRearCapture(lua_State* L)
{
    R0RearCapture(lua_isnumber(L, 1) && lua_tonumber(L, 1) != 0);
    return 0;
}
extern "C" int R0WpadOn(void);
extern "C" int R0WpadReach(void);
extern "C" void R0WpadSetReach(int v);
static int R0LuaGetWpad(lua_State* L)
{
    if (!R0WpadOn()) return 0;
    lua_pushnumber(L, (float)R0WpadReach());
    return 1;
}
extern "C" int R0WpadState(void);
extern "C" void R0PadBatteryShow(void);
static int R0LuaPadBattery(lua_State*)
{
    R0PadBatteryShow();
    return 0;
}
static int R0LuaWpadState(lua_State* L)
{
    lua_pushnumber(L, (float)R0WpadState());
    return 1;
}
static int R0LuaSetWpad(lua_State* L)
{
    if (R0WpadOn()) R0WpadSetReach(lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : 0);
    return 0;
}
extern "C" int R0MenuBgGet(void);
extern "C" void R0MenuBgSet(int mode);
extern "C" int R0MenuBgConsole(void);
static int R0LuaGetMenuBg(lua_State* L)
{
    lua_pushnumber(L, (float)R0MenuBgGet());
    lua_pushboolean(L, R0MenuBgConsole());
    return 2;
}
static int R0LuaSetMenuBg(lua_State* L)
{
    if (lua_isnumber(L, 1)) R0MenuBgSet((int)lua_tonumber(L, 1));
    return 0;
}
static int R0ConUiRunFile(lua_State* L, const char* file);

static int g_testAskTrain = 0;
extern "C" void R0SetTestAskTrain(int on) { g_testAskTrain = on; }
static int R0LuaTestAskTrain(lua_State* L) { lua_pushboolean(L, g_testAskTrain); return 1; }

extern "C" int R0LangOff(void);
extern "C" unsigned R0LangAvail(void);
extern "C" unsigned R0LangVoices(void);
extern "C" int R0LangStored(void);
extern "C" int R0LangSystem(void);
extern "C" int R0LangGetActive(void);
extern "C" int R0LangStore(int id);
namespace GameState { void SetState(unsigned int uiState); }
static int R0LuaLangInfo(lua_State* L)
{
    lua_pushnumber(L, (float)R0LangAvail());
    lua_pushnumber(L, (float)R0LangGetActive());
    lua_pushnumber(L, (float)R0LangStored());
    lua_pushnumber(L, (float)R0LangSystem());
    lua_pushnumber(L, (float)R0LangVoices());
    return 5;
}
static int R0LuaLangSet(lua_State* L)
{
    if (!lua_isnumber(L, 1)) return 0;
    const int id = (int)lua_tonumber(L, 1);
    if (!R0LangStore(id) || id == R0LangGetActive()) return 0;
    GameState::SetState(0x11E1FC01);
    return 0;
}
static int R0CsBoot(lua_State* L)
{
    if (!R0LangOff())
    {
        lua_register(L, "R0_LangInfo", R0LuaLangInfo);
        lua_register(L, "R0_LangSet", R0LuaLangSet);
    }
    lua_register(L, "R0_TestLaunch", R0LuaTestLaunch);
    lua_register(L, "R0_TestAskTrain", R0LuaTestAskTrain);
    lua_register(L, "R0_Log", R0LuaLog);
    lua_register(L, "R0_GetJoinIP", R0LuaGetJoinIP);
    lua_register(L, "R0_SetJoinIP", R0LuaSetJoinIP);
    lua_register(L, "R0_HasNetwork", R0LuaHasNetwork);
    lua_register(L, "R0_GetGyro", R0LuaGetGyro);
    lua_register(L, "R0_SetGyro", R0LuaSetGyro);
    lua_register(L, "R0_GetRear", R0LuaGetRear);
    lua_register(L, "R0_SetRear", R0LuaSetRear);
    lua_register(L, "R0_RearCapture", R0LuaRearCapture);
    lua_register(L, "R0_GetWpad", R0LuaGetWpad);
    lua_register(L, "R0_SetWpad", R0LuaSetWpad);
    lua_register(L, "R0_WpadState", R0LuaWpadState);
    lua_register(L, "R0_PadBattery", R0LuaPadBattery);
    lua_register(L, "R0_GetMenuBg", R0LuaGetMenuBg);
    lua_register(L, "R0_SetMenuBg", R0LuaSetMenuBg);
    lua_register(L, "R0_TouchAge", R0LuaTouchAge);
    lua_register(L, "R0_TouchPos", R0LuaTouchPos);
    const int top = lua_gettop(L);
    long bn = 0;
    unsigned char* b = ReadAll("app0:console_ui/scripts/r0_boot.lua", &bn);
    if (!b) return 0;
    const int rc = lua_dobuffer(L, (const char*)b, bn, "@r0_boot.lua");
    free(b);
    Stage4Log("R0CS boot rc=%d", rc);
    lua_settop(L, top);
    R0ConUiRunFile(L, "r0_lang");
    return rc == 0;
}

static int R0ConUiRunFile(lua_State* L, const char* file)
{
    char path[160];
    snprintf(path, sizeof(path), "app0:console_ui/scripts/%s.lua", file);
    long n = 0;
    unsigned char* b = ReadAll(path, &n);
    if (!b) { Stage4Log("R0CS %s: no file", file); return 0; }
    const int top = lua_gettop(L);
    char chunk[96]; snprintf(chunk, sizeof(chunk), "@%s.lua", file);
    const int rc = lua_dobuffer(L, (const char*)b, n, chunk);
    free(b);
    lua_settop(L, top);
    return rc == 0;
}

static int R0CsRun(lua_State* L, const char* name, int kind)
{
    char path[160];
    snprintf(path, sizeof(path), "app0:console_ui/scripts/%s.lua", name);
    long n = 0;
    unsigned char* d = ReadAll(path, &n);
    if (!d) { Stage4Log("R0CS %s: no file", name); return 0; }
    const int top = lua_gettop(L);
    lua_pushstring(L, "r0cs");
    lua_gettable(L, LUA_GLOBALSINDEX);
    if (!lua_istable(L, -1))
    {
        lua_settop(L, top);
        if (!R0CsBoot(L)) { free(d); return 0; }
        lua_pushstring(L, "r0cs");
        lua_gettable(L, LUA_GLOBALSINDEX);
        if (!lua_istable(L, -1)) { lua_settop(L, top); free(d); return 0; }
    }
    const int tab = lua_gettop(L);
    lua_pushstring(L, "private");
    lua_pushboolean(L, kind == 2);
    lua_rawset(L, tab);
    char chunk[96];
    snprintf(chunk, sizeof(chunk), "@con/%s.lua", name);
    int rc = luaL_loadbuffer(L, (const char*)d, n, chunk);
    free(d);
    if (rc == 0)
    {
        lua_pushstring(L, kind == 1 ? "pc" : "ps2");
        lua_rawget(L, tab);
        lua_setfenv(L, -2);
        rc = lua_pcall(L, 0, 0, 0);
    }
    if (rc != 0) Stage4Log("R0CS %s ERROR %s", name, lua_tostring(L, -1) ? lua_tostring(L, -1) : "?");
    lua_settop(L, tab);
    lua_pushstring(L, "private");
    lua_pushboolean(L, 0);
    lua_rawset(L, tab);
    if (rc == 0)
    {
        lua_pushstring(L, "after");
        lua_rawget(L, tab);
        lua_pushstring(L, name);
        const int rc2 = lua_pcall(L, 1, 0, 0);
        if (rc2) Stage4Log("R0CS after(%s) ERROR %s", name, lua_tostring(L, -1) ? lua_tostring(L, -1) : "?");
    }
    lua_settop(L, top);
    Stage4Log("R0CS %s kind=%d rc=%d", name, kind, rc);
    return rc == 0;
}

namespace LuaHelper { void R0LuaError(const char* m) { Stage4Log("R0LUAERR %s", m ? m : "?"); } }
void R0LuaError(const char* m) { LuaHelper::R0LuaError(m); }
int R0ConScreen(lua_State* L, const char* name)
{
    if (!g_r0ConUi || !g_r0ConMenu || !L || !name || !name[0]) return 0;
    const int top = lua_gettop(L);
    int r = 0;
    lua_pushstring(L, name);
    lua_gettable(L, LUA_GLOBALSINDEX);
    if (lua_istable(L, -1))
    {
        lua_pushstring(L, "R0Console");
        lua_rawget(L, -2);
        r = lua_toboolean(L, -1);
    }
    lua_settop(L, top);
    return r;
}

static const struct { const char* name; int kind; } kCs[] = {
    { "ifs_login", 0 }, { "ifs_main", 1 }, { "ifs_sp", 0 }, { "ifs_sp_campaign", 2 },
    { "ifs_missionselect", 0 }, { "ifs_instant_options_tags", 2 }, { "ifs_instant_options", 2 },
    { "ifs_instant_options_overview", 2 }, { "ifs_opt_top", 1 },     { "ifs_opt_mp", 0 },
    { "ifs_pc_SpawnSelect", 0 },
    { "ifs_vkeyboard", 1 }, { "ifs_difficulty", 1 },
    { "ifs_mp_sessionlist", 4 },
    { "ifs_opt_pccontrols", 3 },
};

static const char* const kCsGc[] = {
    "ifs_freeform_main", "ifs_freeform_fleet", "ifs_freeform_battle", "ifs_freeform_battle_card",
    "ifs_freeform_battle_mode", "ifs_freeform_menu", "ifs_freeform_pickscenario", "ifs_freeform_purchase_fleet",
    "ifs_freeform_purchase_tech", "ifs_freeform_purchase_unit", "ifs_freeform_result", "ifs_freeform_sides",
    "ifs_freeform_summary",

    "ifs_campaign_battle", "ifs_campaign_battle_card", "ifs_campaign_menu", "ifs_campaign_overview",
    "ifs_campaign_result", "ifs_campaign_summary",
};
static int g_r0ConGc = 1;
static int ScriptCB_ShellActiveR0Impl(lua_State* L)
{
    const int top = lua_gettop(L);
    lua_pushstring(L, "ScriptCB_GetShellActive");
    lua_gettable(L, LUA_GLOBALSINDEX);
    int on = 0;
    if (lua_isfunction(L, -1) && lua_pcall(L, 0, 1, 0) == 0) on = lua_toboolean(L, -1);
    lua_settop(L, top);
    return on;
}
#define ScriptCB_ShellActiveR0() ScriptCB_ShellActiveR0Impl(L)
extern "C" void R0SetConGc(int v) { g_r0ConGc = v; }

static int R0ConUiDo(lua_State* L, const char* code, size_t n, const char* chunk);
int R0ConUiReplace(lua_State* L, const char* name)
{
    if (L && name && !strcmp(name, "ifs_freeform_main"))
        Stage4Log("R0WIDE flat layout pre rc=%d", R0ConUiDo(L, kWideFlatPre, sizeof(kWideFlatPre) - 1, "r0wide_pre"));
    if (!g_r0ConUi || !g_r0ConMenu || !L || !name) return 0;
    for (unsigned i = 0; i < sizeof(kCs) / sizeof(kCs[0]); ++i)
        if (kCs[i].kind < 2 && !strcmp(name, kCs[i].name)) return R0CsRun(L, name, kCs[i].kind);
    if (g_r0ConGc && ScriptCB_ShellActiveR0())
        for (unsigned i = 0; i < sizeof(kCsGc) / sizeof(kCsGc[0]); ++i)
            if (!strcmp(name, kCsGc[i]))
            {
                static const char kOn[] = "if r0cs then r0cs.nobg = 1 end", kOff[] = "if r0cs then r0cs.nobg = nil end";
                R0ConUiDo(L, kOn, sizeof(kOn) - 1, "r0congc_on");
                const int rc = R0CsRun(L, name, 0);
                R0ConUiDo(L, kOff, sizeof(kOff) - 1, "r0congc_off");
                Stage4Log("R0CONGC %s console layout rc=%d", name, rc);
                return rc;
            }
    return 0;
}

static int R0ConUiDo(lua_State* L, const char* code, size_t n, const char* chunk)
{
    return lua_dobuffer(L, code, n, chunk);
}

void R0ConUiAfterScript(lua_State* L, const char* name)
{
    if (!g_r0ConUi || !L || !name) return;
    if (g_r0ConMenu && !strcmp(name, "ifelem_shellscreen")) R0CsBoot(L);
    if (g_r0ConMenu)
        for (unsigned i = 0; i < sizeof(kCs) / sizeof(kCs[0]); ++i)
            if (kCs[i].kind >= 2 && !strcmp(name, kCs[i].name)) R0CsRun(L, kCs[i].kind == 3 ? "r0_rows" : kCs[i].kind == 4 ? "r0_mp" : name, kCs[i].kind);
    if (!strcmp(name, "ifs_pausemenu"))
    {
        const int rc = R0ConUiDo(L, kPauseNoExit, sizeof(kPauseNoExit) - 1, "r0conui_pause");
        Stage4Log("R0CONUI pause menu: Exit to Windows hidden (rc=%d)", rc);
        if (g_r0ConMenu)
        {
            const int rc2 = R0ConUiDo(L, kPauseNav, sizeof(kPauseNav) - 1, "r0conui_pausenav");
            Stage4Log("R0CONUI pause menu nav hook (rc=%d)", rc2);
        }
    }
    if (!strcmp(name, "ifs_freeform_main"))
        Stage4Log("R0WIDE flat layout post rc=%d", R0ConUiDo(L, kWideFlatPost, sizeof(kWideFlatPost) - 1, "r0wide_post"));
    if (!strcmp(name, "ifs_campaign_battle"))
        Stage4Log("R0CAMP pad attack hook ok=%d", R0ConUiRunFile(L, "r0_campaign"));
    if (!strcmp(name, "ifs_credits"))
        Stage4Log("R0CREDITS hook ok=%d", R0ConUiRunFile(L, "r0_credits"));
    if (!strcmp(name, "ifs_sideselect"))
        Stage4Log("R0CONUI sideselect cursor hook rc=%d", R0ConUiDo(L, kSideSelectCursor, sizeof(kSideSelectCursor) - 1, "r0conui_side"));
    if (!strcmp(name, "ifs_freeform_load") || !strcmp(name, "ifs_campaign_load") || !strcmp(name, "popup_loadsave2"))
        Stage4Log("R0SAVE pad save after %s ok=%d", name, R0ConUiRunFile(L, "r0_save"));
    if (!strcmp(name, "ifs_freeform_menu") || !strcmp(name, "ifs_campaign_menu"))
        Stage4Log("R0CONUI %s: Exit to Windows hidden (rc=%d)", name,
                  R0ConUiDo(L, kShellMenuNoExit, sizeof(kShellMenuNoExit) - 1, "r0conui_noexit"));
    if (g_r0ConMenu && !strcmp(name, "ifs_start"))
        Stage4Log("R0CONMAIN ifs_start login->ifs_main hook rc=%d", R0ConUiDo(L, kConStart, sizeof(kConStart) - 1, "r0con_start"));
    if (!strcmp(name, "ifs_sp_campaign") || !strcmp(name, "ifs_sp") || !strcmp(name, "ifs_main") ||
        !strcmp(name, "ifs_missionselect") || !strcmp(name, "ifs_login") ||
        !strcmp(name, "ifs_opt_general") || !strcmp(name, "ifs_opt_sound") ||
        !strcmp(name, "ifs_opt_pcvideo") || !strcmp(name, "ifs_opt_pccontrols") ||
        !strcmp(name, "ifs_opt_mp"))
    {
        const int rc = R0ConUiDo(L, kConUiBoot, sizeof(kConUiBoot) - 1, "r0conui_boot");
        if (rc != 0) Stage4Log("R0CONUI boot hook failed name=%s rc=%d", name, rc);
        if (!strcmp(name, "ifs_sp_campaign"))
        {
            R0ConUiDo(L, kSpFoot, sizeof(kSpFoot) - 1, "r0conui_spfoot");
            if (g_r0ConMenu) R0ConUiDo(L, kSpNav, sizeof(kSpNav) - 1, "r0conui_spnav");

            Stage4Log("R0CONUI shell hook ifs_sp_campaign (conui=%d conmenu=%d)", g_r0ConUi, g_r0ConMenu);
        }
        else if (!strcmp(name, "ifs_sp"))
        {
            if (g_r0ConMenu) R0ConUiDo(L, kSpScreenNav, sizeof(kSpScreenNav) - 1, "r0conui_spnav");
        }
        else if (!strcmp(name, "ifs_main"))
        {
            if (g_r0ConMenu) R0ConUiDo(L, kMainNav, sizeof(kMainNav) - 1, "r0conui_mainnav");
            if (g_r0ConMenu) Stage4Log("R0CONMAIN ifs_main console hook rc=%d", R0ConUiDo(L, kConMain, sizeof(kConMain) - 1, "r0con_main"));
        }
        else if (!strcmp(name, "ifs_missionselect"))
        {
            R0ConUiDo(L, kOptWire, sizeof(kOptWire) - 1, "r0conui_optwire");
            Stage4Log("R0CONUI shell hook ifs_missionselect (conui=%d conmenu=%d)", g_r0ConUi, g_r0ConMenu);
        }
        else if (!strcmp(name, "ifs_login"))
        {

            Stage4Log("R0CONUI shell hook ifs_login (conui=%d conmenu=%d)", g_r0ConUi, g_r0ConMenu);
        }
        else
        {
            if (g_r0ConMenu) R0ConUiDo(L, kOptWire, sizeof(kOptWire) - 1, "r0conui_optwire");
            if (g_r0ConMenu) R0ConUiDo(L, kOptBack, sizeof(kOptBack) - 1, "r0con_optback");
            Stage4Log("R0CONUI shell hook %s (conui=%d conmenu=%d)", name, g_r0ConUi, g_r0ConMenu);
        }
    }
}

#define R0_LOADTIME_FILE "ux0:data/swbf2/r0_loadtimes.txt"
#define R0_LOADTIME_MAX 128
static unsigned g_ltHash[R0_LOADTIME_MAX];
static float g_ltSec[R0_LOADTIME_MAX];
static int g_ltN = -1;
static void R0LoadTimeRead()
{
    if (g_ltN >= 0) return;
    g_ltN = 0;
    FILE* f = fopen(R0_LOADTIME_FILE, "r");
    if (!f) return;
    unsigned h; float s;
    while (g_ltN < R0_LOADTIME_MAX && fscanf(f, "%x %f", &h, &s) == 2)
        if (s > 0.5f && s < 600.0f) { g_ltHash[g_ltN] = h; g_ltSec[g_ltN] = s; ++g_ltN; }
    fclose(f);
}

extern "C" float R0LoadTimeGet(unsigned hash, float dataSec)
{
    R0LoadTimeRead();
    float worst = 0.0f;
    for (int i = 0; i < g_ltN; ++i) {
        if (g_ltHash[i] == hash) return g_ltSec[i];
        if (g_ltSec[i] > worst) worst = g_ltSec[i];
    }
    return worst > 0.0f ? worst : dataSec * 2.0f;
}
extern "C" int R0WriteInPlace(const char* path, const char* text, unsigned size);
extern "C" void R0LoadTimePut(unsigned hash, float sec)
{
    if (!(sec > 0.5f && sec < 600.0f)) return;
    R0LoadTimeRead();
    int i = 0;
    while (i < g_ltN && g_ltHash[i] != hash) ++i;
    if (i == g_ltN) { if (g_ltN >= R0_LOADTIME_MAX) return; ++g_ltN; g_ltHash[i] = hash; }
    g_ltSec[i] = sec;
    static char s_txt[4096]; int n = 0;
    for (int k = 0; k < g_ltN && n < (int)sizeof(s_txt) - 32; ++k) n += snprintf(s_txt + n, sizeof(s_txt) - n, "%08x %.2f\n", g_ltHash[k], g_ltSec[k]);
    R0WriteInPlace(R0_LOADTIME_FILE, s_txt, 4096);
    Stage4Log("r0 loadbar: mission %08x load %.1f s (saved)", hash, sec);
}
