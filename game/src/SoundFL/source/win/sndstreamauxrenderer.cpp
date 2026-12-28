#include <string.h>

#include "SoundFL/source/sndglobals.h"
#include "SoundFL/source/sndstreamnode.h"
#include "SoundFL/source/sndthreadupdate.h"
#include "snddsbufferrenderer.h"
#include "sndstreamauxrenderer.h"

#include "snddsdeviceenumerator.h"
#include "sndengine.h"
#include "sndsoftoutput.h"

namespace Snd
{

StreamAuxRenderer::StreamAuxRenderer()
    : mIsOpen(false),
      mDevice(0)
{

}

StreamAuxRenderer::~StreamAuxRenderer()
{

    if (IsOpen())
    {
        Close();
    }
}

void StreamAuxRenderer::Close()
{
    Engine::GetThreadUpdate()->Pause(false);

    SetFormat(SampleInfo::format_Unknown, 0, 0,
                     false, 200.0f, false, 0, 0, false);

    IDirectSound* const pDevice = mDevice;
    mIsOpen = false;

    if (pDevice != 0)
    {
        pDevice->Release();
        mDevice = 0;
    }

    Engine::GetThreadUpdate()->Resume();
}

bool StreamAuxRenderer::Open(unsigned char ucDeviceIndex,
                             StreamFormat const& cFormat, float fBufferMs)
{

    GUID cGuidDevice;
    bool bCreateDevice = true;

    switch (ucDeviceIndex)
    {
    case 0xFEu:

        mDevice = (IDirectSound*)Engine::smDirectSound;
        mDevice->AddRef();
        bCreateDevice = false;
        break;
    case 0xFFu:

        cGuidDevice = DSDEVID_DefaultVoicePlayback;
        break;
    default:
        {

            DSDeviceEnumerator cContext;

            if (!cContext.Enumerate(DSDeviceEnumerator::type_Render, false))
            {
                return false;
            }

            cGuidDevice = cContext.GetDeviceIDByIndex(ucDeviceIndex);

            GUID cNull;
            memset(&cNull, 0, sizeof(cNull));

            if (memcmp(&cGuidDevice, &DSDEVID_DefaultPlayback, sizeof(GUID)) == 0
                || memcmp(&cGuidDevice, &cNull, sizeof(GUID)) == 0)
            {

                if (Engine::smDirectSound != 0)
                {
                    return Open(0xFE, cFormat, fBufferMs);
                }
            }

        }
    }

    if (bCreateDevice)
    {
        IDirectSound** const ppDS = &mDevice;

        const HRESULT hr = DirectSoundCreate(&cGuidDevice, ppDS, 0);
        if (!Engine::Succeeded(hr, "source\\win\\sndstreamauxrenderer.cpp", 64))
        {
            return mIsOpen;
        }

        Engine::UpdateCooperativeLevel(*ppDS, true);
    }

    mIsOpen = SetFormat(cFormat.GetFormat(),
                        cFormat.GetNumChannels(),
                        cFormat.GetFrequency(),
                        false,
                        fBufferMs,
                        false,
                        mDevice,
                        0,
                        true);

    if (!mIsOpen)
    {

        mDevice->Release();
        mDevice = 0;
    }

    return mIsOpen;
}

void StreamAuxRenderer::UpdateObject()
{
    IDirectSound* const pDevice = mDevice;
    if (pDevice == 0)
    {
        return;
    }

    Engine::UpdateCooperativeLevel(pDevice, false);

    DSBufferRenderer::UpdateObject();
}

}
