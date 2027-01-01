// Battery of the wireless controller: a pad silhouette and five bars, at the left of the screen just under the
// game's message box. The pause menu, the Controls screen and the big map ask for it every frame they are open
// (R0PadBatteryShow), so it goes away with them. Nothing is drawn unless a controller is in use.

#include <stdlib.h>
#include <string.h>

#include "GameMemory.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Interface/RedBitmapElement.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "RedEngineFL/Memory/RedMemory.h"

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" unsigned R0FrameNo(void);
extern "C" unsigned char* R0ConUiLoad(const char* name, int* pw, int* ph);
// vita_pad.cpp: -1 no controller in use, 0-5 level, or one of the two below; and the last level seen
extern "C" int R0WpadBattery(void);
extern "C" int R0WpadLastLevel(void);

namespace
{
enum { BATT_BARS = 5, BATT_CHARGING = 0xEE, BATT_CHARGED = 0xEF };
enum { FRAMES_PER_BAR = 12 };

// Bars to show now and their colour. While charging they fill up from the last level seen, again and again.
int Bars(int iBattery, RedColor& color)
{
    if (iBattery > BATT_BARS)
    {
        color = RedColor(60, 140, 255, 255);
        if (iBattery != BATT_CHARGING) return BATT_BARS;
        const int iLast = R0WpadLastLevel();
        const int iFrom = iLast >= 0 && iLast < BATT_BARS ? iLast : 0;
        return iFrom + R0FrameNo() / FRAMES_PER_BAR % (BATT_BARS + 1 - iFrom);
    }
    color = iBattery >= 4 ? RedColor(30, 150, 50, 255) : iBattery >= 2 ? RedColor(230, 200, 30, 255) : RedColor(220, 40, 40, 255);
    return iBattery;
}

class PadBattery : public RedScreenGroupElement
{
public:
    PadBattery() : m_uiShown(0)
    {
        SetScreenRelativePos(0.0f, 0.30f);
        SetZOrder(20);
    }

    void Show()
    {
        if (R0WpadBattery() < 0 || !LoadPicture()) return;
        m_uiShown = R0FrameNo();
        AddToRedScreen(); // does nothing if it is already there
    }

    // The game calls this when it empties the screen between levels, before it frees their memory.
    virtual void Cleanup() { m_bitmap.Cleanup(); }

protected:
    virtual void RenderUsingContext(const PblMatrix& mContext, const RedColor&)
    {
        const int iBattery = R0WpadBattery();
        if (iBattery < 0 || R0FrameNo() - m_uiShown > 1) return;
        m_bitmap.SetTexture("r0_pad_icon");
        // the silhouette is in rows 12 to 52 of the 64x64 picture
        m_bitmap.SetTexCoords(0.0f, 12.0f / 64.0f, 1.0f, 52.0f / 64.0f, false);
        m_bitmap.Draw(mContext, 12, 8, 40, 25, RedColor::WHITE);
        // and a white square in its bottom left corner, for everything else
        m_bitmap.SetTexCoords(2.0f / 64.0f, 58.0f / 64.0f, 6.0f / 64.0f, 62.0f / 64.0f, false);
        const int x = 58, y = 13, w = 30, h = 14;
        m_bitmap.Draw(mContext, x, y, w, 2, RedColor::WHITE);
        m_bitmap.Draw(mContext, x, y + h - 2, w, 2, RedColor::WHITE);
        m_bitmap.Draw(mContext, x, y, 2, h, RedColor::WHITE);
        m_bitmap.Draw(mContext, x + w - 2, y, 2, h, RedColor::WHITE);
        m_bitmap.Draw(mContext, x + w, y + 4, 3, h - 8, RedColor::WHITE);
        RedColor color;
        const int iBars = Bars(iBattery, color);
        for (int i = 0; i < iBars; ++i) m_bitmap.Draw(mContext, x + 3 + i * 5, y + 3, 4, h - 6, color);
    }

private:
    struct Bitmap : public RedBitmapElement
    {
        void Draw(const PblMatrix& m, int x, int y, int w, int h, const RedColor& color)
        {
            SetRect((float)x, (float)y, (float)(x + w), (float)(y + h));
            RenderUsingContext(m, color);
        }
    };

    // The picture goes with each level's textures, so it is loaded again when it is missing.
    static bool LoadPicture()
    {
        static bool s_bFailed = false;
        const PblHash name("r0_pad_icon");
        if (s_bFailed || RedTexture::Find(name)) return !s_bFailed;
        s_bFailed = true;
        int w = 0, h = 0;
        unsigned char* px = R0ConUiLoad("r0_pad_icon", &w, &h);
        if (!px) return false;
        const int iOldHeap = RedSetCurrentHeap(GameMemory::RunTimeHeap);
        RedTexture* pTexture = new RedTexture(w, h, D3DFMT_A8R8G8B8, 1, 0, D3DPOOL_MANAGED, name);
        IDirect3DTexture9* pD3d = pTexture ? (IDirect3DTexture9*)pTexture->m_pTexture : 0;
        D3DLOCKED_RECT lr;
        if (pD3d && pD3d->LockRect(0, &lr, 0, 0) == D3D_OK)
        {
            for (int y = 0; y < h; ++y) memcpy((unsigned char*)lr.pBits + y * lr.Pitch, px + y * w * 4, w * 4);
            pD3d->UnlockRect(0);
            s_bFailed = false;
        }
        else delete pTexture;
        RedSetCurrentHeap(iOldHeap);
        free(px);
        Stage4Log("R0PADBATT picture %s, battery %d", s_bFailed ? "FAILED" : "ready", R0WpadBattery());
        return !s_bFailed;
    }

    Bitmap m_bitmap;
    unsigned m_uiShown;
};
}

extern "C" void R0PadBatteryShow(void)
{
    static PadBattery s_battery;
    s_battery.Show();
}
