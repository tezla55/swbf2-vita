extern "C" int R0PadEnabled(void);
#include "pcRedInputManager.h"

#include "PebbleFL/Common/PblJournal.h"
#include "PebbleFL/Common/PblValues.h"
#include "Battlefront2/Source/NetSetup.h"
#include "lglcd/lgLcd.h"

extern HINSTANCE hGlobalInstance;

ULONG FakeDirectInput::AddRef()
{
    ++refCount;
    return 0;
}

ULONG FakeInputDevice::AddRef()
{
    ++refCount;
    return 0;
}

ULONG FakeDirectInput::Release()
{
    if (--refCount <= 0)
    {
        delete this;
    }
    return 0;
}

ULONG FakeInputDevice::Release()
{
    if (--refCount <= 0)
    {
        delete this;
    }
    return 0;
}

HRESULT FakeDirectInput::CreateDevice(REFGUID, LPDIRECTINPUTDEVICE8A* lplpDirectInputDevice, LPUNKNOWN)
{
    *lplpDirectInputDevice = new FakeInputDevice;
    return DI_OK;
}

HRESULT FakeDirectInput::QueryInterface(REFIID, LPVOID*) { return DI_OK; }

HRESULT FakeDirectInput::EnumDevices(DWORD, LPDIENUMDEVICESCALLBACKA, LPVOID, DWORD) { return DI_OK; }

HRESULT FakeDirectInput::GetDeviceStatus(REFGUID) { return DI_OK; }

HRESULT FakeDirectInput::RunControlPanel(HWND, DWORD) { return DI_OK; }

HRESULT FakeDirectInput::Initialize(HINSTANCE, DWORD) { return DI_OK; }

HRESULT FakeDirectInput::FindDevice(REFGUID, LPCSTR, LPGUID) { return DI_OK; }

HRESULT FakeDirectInput::EnumDevicesBySemantics(LPCSTR, LPDIACTIONFORMATA, LPDIENUMDEVICESBYSEMANTICSCBA, LPVOID, DWORD) { return DI_OK; }

HRESULT FakeDirectInput::ConfigureDevices(LPDICONFIGUREDEVICESCALLBACK, LPDICONFIGUREDEVICESPARAMSA, DWORD, LPVOID) { return DI_OK; }

HRESULT FakeInputDevice::QueryInterface(REFIID, LPVOID*) { return DI_OK; }

HRESULT FakeInputDevice::GetCapabilities(LPDIDEVCAPS) { return DI_OK; }

HRESULT FakeInputDevice::EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA, LPVOID, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::GetProperty(REFGUID, LPDIPROPHEADER) { return DI_OK; }

HRESULT FakeInputDevice::SetProperty(REFGUID, LPCDIPROPHEADER) { return DI_OK; }

HRESULT FakeInputDevice::Acquire() { return DI_OK; }

HRESULT FakeInputDevice::Unacquire() { return DI_OK; }

HRESULT FakeInputDevice::GetDeviceState(DWORD, LPVOID) { return DI_OK; }

HRESULT FakeInputDevice::GetDeviceData(DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::SetDataFormat(LPCDIDATAFORMAT) { return DI_OK; }

HRESULT FakeInputDevice::SetEventNotification(HANDLE) { return DI_OK; }

HRESULT FakeInputDevice::SetCooperativeLevel(HWND, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA, DWORD, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::GetDeviceInfo(LPDIDEVICEINSTANCEA) { return DI_OK; }

HRESULT FakeInputDevice::RunControlPanel(HWND, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::Initialize(HINSTANCE, DWORD, REFGUID) { return DI_OK; }

HRESULT FakeInputDevice::CreateEffect(REFGUID, LPCDIEFFECT, LPDIRECTINPUTEFFECT*, LPUNKNOWN) { return DI_OK; }

HRESULT FakeInputDevice::EnumEffects(LPDIENUMEFFECTSCALLBACKA, LPVOID, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::GetEffectInfo(LPDIEFFECTINFOA, REFGUID) { return DI_OK; }

HRESULT FakeInputDevice::GetForceFeedbackState(LPDWORD) { return DI_OK; }

HRESULT FakeInputDevice::SendForceFeedbackCommand(DWORD) { return DI_OK; }

HRESULT FakeInputDevice::EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK, LPVOID, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::Escape(LPDIEFFESCAPE) { return DI_OK; }

HRESULT FakeInputDevice::Poll() { return DI_OK; }

HRESULT FakeInputDevice::SendDeviceData(DWORD, LPCDIDEVICEOBJECTDATA, LPDWORD, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::EnumEffectsInFile(LPCSTR, LPDIENUMEFFECTSINFILECALLBACK, LPVOID, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::WriteEffectToFile(LPCSTR, DWORD, LPDIFILEEFFECT, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::BuildActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::SetActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) { return DI_OK; }

HRESULT FakeInputDevice::GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA) { return DI_OK; }

static IDirectInput8A* CreateFakeInput()
{
    return new FakeDirectInput;
}

namespace RedInputManager
{

bool isReadingJournal;
IDirectInput8A* m_pDI;
unsigned int m_numJoysticks;

RedKeyboard m_keyboards[1];

RedMouse m_mouses[1];

RedJoystick m_joysticks[10];

RedMouse* GetMouse(unsigned char ucPort)
{
    return &m_mouses[ucPort];
}

void Init()
{
    PblValues::Record('i', PVT_FULL);

    isReadingJournal = (PblJournal::Get(PJT_FULL)->mMode == PJM_READING);

    if (!g_bNoRender || R0PadEnabled())
    {
        if (!isReadingJournal)
        {
            DirectInput8Create(hGlobalInstance, DIRECTINPUT_VERSION, IID_IDirectInput8A,
                               (void**)&m_pDI, 0);
        }
    }
    else
    {
        m_pDI = 0;
    }

    if (!m_pDI)
    {
        m_pDI = CreateFakeInput();
    }

    for (unsigned char ucPort = 0; ucPort < 10; ++ucPort)
    {
        m_joysticks[ucPort].Init(ucPort);
    }

    if (!gDisableLCD)
    {
        gLCDPanels[0].ConnectLCDPanel(0);
        gLCDPanels[0].OpenLCDPanel();
    }

    RedKeyboard::StaticInit();
    m_keyboards[0].Init(0);
    m_keyboards[0].Insert();
    m_mouses[0].Init(0);
    m_mouses[0].Insert();

    m_numJoysticks = 0;
    if (!isReadingJournal)
    {
        m_pDI->EnumDevices(DI8DEVCLASS_GAMECTRL, pcEnumJoystickDevice, 0,
                           DIEDFL_ATTACHEDONLY);
    }
    else
    {
        bool bMoreJoysticks = false;
        while (bMoreJoysticks)
        {
            if (m_joysticks[m_numJoysticks].pcCreateDevice(0))
            {
                ++m_numJoysticks;
            }
        }
    }
}

IDirectInput8A* pcGetDIInterface()
{
    return m_pDI;
}

BOOL CALLBACK pcEnumJoystickDevice(DIDEVICEINSTANCEA const* pInstance, void*  )
{

    if (m_joysticks[m_numJoysticks].pcCreateDevice(pInstance))
    {
        ++m_numJoysticks;
    }

    return m_numJoysticks < 10 ? DIENUM_CONTINUE : DIENUM_STOP;
}

unsigned int GetNumJoystickPorts()
{
    return m_numJoysticks;
}

RedJoystick* GetJoystick(unsigned char ucPort)
{
    return &m_joysticks[ucPort];
}

RedKeyboard* GetKeyboard(unsigned char ucPort)
{
    return &m_keyboards[ucPort];
}

RedLogitechLCD* GetLCDPanel(unsigned char ucPort)
{
    if (gDisableLCD)
    {
        return 0;
    }

    return &gLCDPanels[ucPort];
}

void Cleanup()
{
    for (int iPort = 0; iPort < 10; ++iPort)
    {
        m_joysticks[iPort].Remove();
        m_joysticks[iPort].Cleanup();
    }

    m_keyboards[0].Remove();
    m_keyboards[0].Cleanup();
    m_mouses[0].Remove();
    m_mouses[0].Cleanup();

    if (!gDisableLCD)
    {
        gLCDPanels[0].CloseLCDPanel();
        gLCDPanels[0].DisconnectLCDPanel();
    }

    m_numJoysticks = 0;
    if (m_pDI)
    {
        if (!isReadingJournal)
        {
            m_pDI->Release();
        }
        m_pDI = 0;
    }
}

unsigned int GetNumKeybaordPorts()
{
    return 1;
}

unsigned int GetNumLCDPorts()
{
    return 1;
}

unsigned int GetNumMousePorts()
{
    return 1;
}

}

bool gDisableLCD;

void RedInputManager::Update(float fDeltaTime)
{
    for (int i = 0; i < 10; i++)
    {
        m_joysticks[i].Update(fDeltaTime);
    }
    m_keyboards[0].Update(fDeltaTime);
    m_mouses[0].Update(fDeltaTime);
    if (!gDisableLCD)
    {
        gLCDPanels[0].UpdateLCDPanel(fDeltaTime);
    }
}
