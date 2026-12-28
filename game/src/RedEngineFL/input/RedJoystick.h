#pragma once

#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#include <stddef.h>

class RedJoystick
{
public:

    RedJoystick();

    virtual ~RedJoystick();

    void Init(unsigned char ucPortNum);
    bool pcCreateDevice(DIDEVICEINSTANCEA const* pInstance);

    void SetDeadZoneScale(float fScale);

    unsigned __int64 GetDownButtons() const { return m_uiDownButtons; }
    float GetAxis(int iAxis) const { return m_fAxis[iAxis]; }

    void Insert();
    void Remove();
    void Cleanup();
    void Update(float fDeltaTime);
    void SetHeavyEngine(float f);
    void SetLightEngine(float f);

    unsigned char m_portNum;
    bool m_connected;
    float m_fAxis[8];
    float m_fAnalogButtons[48];
    int m_iHeavyEngine;
    int m_iLightEngine;
    unsigned __int64 m_uiDownButtons;
    unsigned __int64 m_uiPressedButtons;
    unsigned __int64 m_uiReleasedButtons;
    IDirectInputDevice8A* pc_device;
    DIJOYSTATE2 pc_state;

    float mPreviousAxisX;
    float mPreviousAxisY;

    float mDeadZoneScale;
};
