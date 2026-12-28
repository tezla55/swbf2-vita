
#include <windows.h>
#include <d3d9.h>
#include <dsound.h>
#include <dinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

extern "C" void Stage4Log(const char* fmt, ...);

static bool s_quit = false;
static HWND s_wnd = (HWND)(uintptr_t)1;

extern "C" {

ATOM WINAPI RegisterClassA(const WNDCLASSA*) { return 1; }
ATOM WINAPI RegisterClassW(const WNDCLASSW*) { return 1; }
HWND WINAPI CreateWindowExA(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU,
                            HINSTANCE, LPVOID)
{
    return s_wnd;
}
HWND WINAPI CreateWindowExW(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU,
                            HINSTANCE, LPVOID)
{
    return s_wnd;
}
BOOL WINAPI DestroyWindow(HWND) { return TRUE; }
BOOL WINAPI DestroyMenu(HMENU) { return TRUE; }
BOOL WINAPI ShowWindow(HWND, int) { return TRUE; }
LRESULT WINAPI DefWindowProcA(HWND, UINT, WPARAM, LPARAM) { return 0; }
LRESULT WINAPI DefWindowProcW(HWND, UINT, WPARAM, LPARAM) { return 0; }

BOOL WINAPI PeekMessageA(LPMSG msg, HWND, UINT, UINT, UINT remove)
{
    if (!msg)
        return FALSE;
    if (s_quit)
    {
        memset(msg, 0, sizeof(*msg));
        msg->message = WM_QUIT;
        if (remove & PM_REMOVE)
            s_quit = false;
        return TRUE;
    }
    return FALSE;
}
BOOL WINAPI PeekMessageW(LPMSG msg, HWND, UINT, UINT, UINT) { (void)msg; return FALSE; }
BOOL WINAPI TranslateMessage(const MSG*) { return TRUE; }
LRESULT WINAPI DispatchMessageA(const MSG*) { return 0; }
BOOL WINAPI PostMessageA(HWND, UINT m, WPARAM, LPARAM)
{
    if (m == WM_QUIT || m == WM_CLOSE)
        s_quit = true;
    return TRUE;
}
BOOL WINAPI PostMessageW(HWND, UINT m, WPARAM, LPARAM)
{
    if (m == WM_QUIT || m == WM_CLOSE)
        s_quit = true;
    return TRUE;
}
void WINAPI PostQuitMessage(int) { s_quit = true; }
LRESULT WINAPI SendMessageA(HWND, UINT m, WPARAM, LPARAM)
{

    if (m == WM_CLOSE || m == WM_QUIT)
        s_quit = true;
    return 0;
}
LRESULT WINAPI SendMessageW(HWND, UINT m, WPARAM, LPARAM) { (void)m; return 0; }
HDC WINAPI GetDC(HWND) { return (HDC)(uintptr_t)1; }
int WINAPI ReleaseDC(HWND, HDC) { return 1; }
HCURSOR WINAPI SetCursor(HCURSOR c) { return c; }
BOOL WINAPI GetCursorPos(LPPOINT p) { if (p) { p->x = 0; p->y = 0; } return TRUE; }
BOOL WINAPI SetCursorPos(int, int) { return TRUE; }
HCURSOR WINAPI LoadCursorA(HINSTANCE, LPCSTR) { return (HCURSOR)(uintptr_t)1; }
HICON WINAPI LoadIconA(HINSTANCE, LPCSTR) { return (HICON)(uintptr_t)1; }
SHORT WINAPI GetKeyState(int) { return 0; }
BOOL WINAPI GetKeyboardState(PBYTE p) { if (p) memset(p, 0, 256); return TRUE; }
UINT WINAPI MapVirtualKeyA(UINT, UINT) { return 0; }
int WINAPI ToAscii(UINT, UINT, const BYTE*, LPWORD, UINT) { return 0; }
int WINAPI ToUnicode(UINT, UINT, const BYTE*, LPWSTR, int, UINT) { return 0; }
BOOL WINAPI SetRect(LPRECT r, int l, int t, int rt, int b)
{
    if (!r) return FALSE;
    r->left = l; r->top = t; r->right = rt; r->bottom = b;
    return TRUE;
}
int WINAPI FillRect(HDC, const RECT*, HBRUSH) { return 1; }
int WINAPI DrawTextA(HDC, LPCSTR, int, LPRECT, UINT) { return 0; }
int WINAPI DrawTextW(HDC, LPCWSTR, int, LPRECT, UINT) { return 0; }
BOOL WINAPI GetClientRect(HWND, LPRECT r)
{
    if (r) { r->left = 0; r->top = 0; r->right = 960; r->bottom = 544; }
    return TRUE;
}
HWND WINAPI GetDesktopWindow(void) { return s_wnd; }
HWND WINAPI GetDlgItem(HWND, int) { return 0; }
INT_PTR WINAPI DialogBoxParamA(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM) { return -1; }
BOOL WINAPI EndDialog(HWND, INT_PTR) { return TRUE; }
HWND WINAPI GetFocus(void) { return 0; }

int g_r0NoLoadScr = 0;
HWND WINAPI GetForegroundWindow(void) { return g_r0NoLoadScr ? 0 : s_wnd; }
HMENU WINAPI GetMenu(HWND) { return 0; }
BOOL WINAPI GetWindowPlacement(HWND, WINDOWPLACEMENT*) { return FALSE; }
BOOL WINAPI SetWindowPos(HWND, HWND, int, int, int, int, UINT) { return TRUE; }
BOOL WINAPI SetWindowTextA(HWND, LPCSTR) { return TRUE; }
HWND WINAPI FindWindowA(LPCSTR, LPCSTR) { return 0; }
BOOL WINAPI SystemParametersInfoA(UINT, UINT, PVOID, UINT) { return TRUE; }
BOOL WINAPI AdjustWindowRect(LPRECT, DWORD, BOOL) { return TRUE; }

HDC WINAPI CreateCompatibleDC(HDC) { return (HDC)(uintptr_t)1; }
HBITMAP WINAPI CreateDIBSection(HDC, const BITMAPINFO*, UINT, void**, HANDLE, DWORD) { return 0; }
HFONT WINAPI CreateFontIndirectA(const LOGFONTA*) { return 0; }
BOOL WINAPI DeleteDC(HDC) { return TRUE; }
BOOL WINAPI DeleteObject(HGDIOBJ) { return TRUE; }
BOOL WINAPI GdiFlush(void) { return TRUE; }
BOOL WINAPI GetDeviceGammaRamp(HDC, LPVOID) { return FALSE; }
int WINAPI GetObjectA(HANDLE, int, LPVOID) { return 0; }
HGDIOBJ WINAPI GetStockObject(int) { return (HGDIOBJ)(uintptr_t)1; }
BOOL WINAPI LineTo(HDC, int, int) { return TRUE; }
BOOL WINAPI MoveToEx(HDC, int, int, LPPOINT) { return TRUE; }
HGDIOBJ WINAPI SelectObject(HDC, HGDIOBJ h) { return h; }
COLORREF WINAPI SetBkColor(HDC, COLORREF c) { return c; }
int WINAPI SetBkMode(HDC, int m) { return m; }
int WINAPI SetICMMode(HDC, int) { return 0; }
int WINAPI SetMapMode(HDC, int) { return 0; }
COLORREF WINAPI SetTextColor(HDC, COLORREF c) { return c; }
BOOL WINAPI TextOutA(HDC, int, int, LPCSTR, int) { return TRUE; }
BOOL WINAPI TextOutW(HDC, int, int, LPCWSTR, int) { return TRUE; }

LONG WINAPI RegCloseKey(HKEY) { return 0; }
LONG WINAPI RegCreateKeyExA(HKEY, LPCSTR, DWORD, LPSTR, DWORD, REGSAM, LPSECURITY_ATTRIBUTES,
                            PHKEY out, LPDWORD disp)
{
    (void)out; (void)disp;
    return 2;
}
LONG WINAPI RegOpenKeyExA(HKEY, LPCSTR, DWORD, REGSAM, PHKEY out)
{
    (void)out;
    return 2;
}
LONG WINAPI RegQueryValueExA(HKEY, LPCSTR, LPDWORD, LPDWORD type, LPBYTE, LPDWORD)
{
    (void)type;
    return 2;
}

HRESULT WINAPI CoInitialize(LPVOID) { return 0; }
void WINAPI CoUninitialize(void) {}
HRESULT WINAPI CoCreateInstance(const GUID& rclsid, LPUNKNOWN pUnkOuter, DWORD dwClsContext,
                                const GUID& riid, LPVOID* ppv)
{
    (void)rclsid; (void)pUnkOuter; (void)dwClsContext; (void)riid;
    if (ppv) *ppv = 0;
    return 0x80040111;
}

DWORD WINAPI timeGetTime(void) { return GetTickCount(); }

extern "C" int R0PadEnabled(void);
extern "C" void* R0PadCreateDI(void);
HRESULT WINAPI DirectInput8Create(HINSTANCE, DWORD, const IID&, LPVOID* out, LPUNKNOWN)
{

    if (R0PadEnabled()) { if (out) *out = R0PadCreateDI(); return 0; }
    if (out) *out = 0;
    return 0x80004005;
}

extern "C" HRESULT FakeDirectSoundCreate8(const GUID*, LPDIRECTSOUND8*, LPUNKNOWN);
HRESULT WINAPI DirectSoundCreate(const GUID* guid, LPDIRECTSOUND* out, LPUNKNOWN unk)
{

    LPDIRECTSOUND8 d8 = 0;
    HRESULT hr = FakeDirectSoundCreate8(guid, out ? &d8 : 0, unk);
    if (out) *out = reinterpret_cast<LPDIRECTSOUND>(d8);
    return hr;
}
HRESULT WINAPI DirectSoundCreate8(const GUID* guid, LPDIRECTSOUND8* out, LPUNKNOWN unk)
{
    return FakeDirectSoundCreate8(guid, out, unk);
}
HRESULT WINAPI DirectSoundCaptureCreate8(const GUID*, LPDIRECTSOUNDCAPTURE8* out, LPUNKNOWN)
{
    if (out) *out = 0;
    return 0x80004005;
}
HRESULT WINAPI DirectSoundEnumerateA(LPDSENUMCALLBACKA, LPVOID) { return 0; }
HRESULT WINAPI DirectSoundCaptureEnumerateA(LPDSENUMCALLBACKA, LPVOID) { return 0; }
HRESULT WINAPI GetDeviceID(LPCGUID, LPGUID out)
{
    (void)out;
    return 0x80004005;
}

IDirect3D9* WINAPI Direct3DCreate9(UINT)
{

    return 0;
}

HRESULT WINAPI D3DXCheckTextureRequirements(LPDIRECT3DDEVICE9, UINT* w, UINT* h, UINT* levels,
                                            DWORD* format, DWORD, D3DPOOL)
{

    (void)w; (void)h; (void)levels; (void)format;
    return 0;
}

}
