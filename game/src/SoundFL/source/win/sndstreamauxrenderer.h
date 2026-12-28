#pragma once

#include <stddef.h>

#include "snddsbufferrenderer.h"

namespace Snd
{

class StreamFormat;

class StreamAuxRenderer : public DSBufferRenderer
{
public:
    StreamAuxRenderer();
    virtual ~StreamAuxRenderer();
    bool IsOpen() const { return mIsOpen; }
    bool Open(unsigned char ucDeviceIndex, StreamFormat const& cFormat,
              float fBufferMs);
    void Close();

private:
    virtual void UpdateObject();

public:
    bool mIsOpen;
    IDirectSound* mDevice;
};

}
