#include <string.h>

#include "lgLcd.h"
#include "RedEngineFL/Memory/engineAlloc.h"

int dword_1E2FD04;

lgLcdInterface* dword_1FAC3B0;

HMODULE hLibModule;

void* dword_1E2FBFC;

char* lpSubKey =
    "SOFTWARE\\Classes\\CLSID\\{FE750200-B72E-11d9-829B-0050DA1A72D3}\\ServerBinary";

char Data[0x104];

char ProcName[] = "GetInterface";

typedef lgLcdInterface* (WINAPI *GetInterfaceFn)(int iVersion);

BOOL sub_4012D4()
{
    BOOL bOk = FALSE;

    HKEY hKey;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, lpSubKey, 0, KEY_READ, &hKey) == ERROR_SUCCESS)
    {

        DWORD dwType;
        DWORD cbData = sizeof(Data);
        if (RegQueryValueExA(hKey, 0, 0, &dwType, (LPBYTE)Data, &cbData) == ERROR_SUCCESS)
        {
            hLibModule = LoadLibraryA(Data);
            if (hLibModule)
            {
                dword_1E2FBFC = GetProcAddress(hLibModule, ProcName);
                if (dword_1E2FBFC)
                {
                    dword_1FAC3B0 = ((GetInterfaceFn)dword_1E2FBFC)(1);
                    bOk = (dword_1FAC3B0 != 0);
                }

                if (!bOk)
                {
                    sub_40136C();
                }
            }
        }
        RegCloseKey(hKey);
    }

    return bOk;
}

BOOL sub_40136C()
{
    if (hLibModule)
    {
        FreeLibrary(hLibModule);
        hLibModule = 0;
    }
    dword_1FAC3B0 = 0;

    return TRUE;
}

DWORD WINAPI lgLcdInit()
{
    if (dword_1E2FD04)
    {
        return LGLCD_E_ALREADY_INITIALIZED;
    }

    if (!sub_4012D4())
    {
        return LGLCD_E_SERVER_UNAVAILABLE;
    }

    dword_1E2FD04 = 1;
    return dword_1FAC3B0->Init();
}

DWORD WINAPI lgLcdConnectA(lgLcdConnectContextA* pCtx)
{
    if (!dword_1E2FD04)
    {
        return LGLCD_E_SERVICE_NOT_ACTIVE;
    }
    return dword_1FAC3B0->Connect(pCtx);
}

DWORD WINAPI lgLcdEnumerate(int iConnection, int iIndex, lgLcdDeviceDesc* pDesc)
{
    if (!dword_1E2FD04)
    {
        return LGLCD_E_SERVICE_NOT_ACTIVE;
    }
    return dword_1FAC3B0->Enumerate(iConnection, iIndex, pDesc);
}

DWORD WINAPI lgLcdOpen(lgLcdOpenContext* pCtx)
{
    if (!dword_1E2FD04)
    {
        return LGLCD_E_SERVICE_NOT_ACTIVE;
    }
    return dword_1FAC3B0->Open(pCtx);
}

DWORD WINAPI lgLcdReadSoftButtons(int iDevice, DWORD* pdwButtons)
{
    if (!dword_1E2FD04)
    {
        return LGLCD_E_SERVICE_NOT_ACTIVE;
    }
    return dword_1FAC3B0->ReadSoftButtons(iDevice, pdwButtons);
}

DWORD WINAPI lgLcdUpdateBitmap(int iDevice, void const* pBitmap, DWORD dwPriority)
{
    if (!dword_1E2FD04)
    {
        return LGLCD_E_SERVICE_NOT_ACTIVE;
    }
    return dword_1FAC3B0->UpdateBitmap(iDevice, pBitmap, dwPriority);
}

DWORD WINAPI lgLcdDeInit()
{
    if (!dword_1E2FD04)
    {
        return 0;
    }
    DWORD dwResult = dword_1FAC3B0->DeInit();
    sub_40136C();
    dword_1E2FD04 = 0;
    return dwResult;
}

DWORD WINAPI lgLcdDisconnect(int iConnection)
{
    return dword_1E2FD04 ? dword_1FAC3B0->Disconnect(iConnection) : LGLCD_E_SERVICE_NOT_ACTIVE;
}

DWORD WINAPI lgLcdClose(int iDevice)
{
    typedef DWORD (WINAPI* CloseFn)(int);
    return dword_1E2FD04 ? ((CloseFn)dword_1FAC3B0->mUnknown001C)(iDevice) : LGLCD_E_SERVICE_NOT_ACTIVE;
}
