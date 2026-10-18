#include "MidiDefault.hpp"

MidiDevice::MidiDevice() : printedWarning(false)
{
}

MidiDevice::~MidiDevice()
{
}

bool MidiDevice::OpenDevice(u32 uDeviceId)
{
    (void)uDeviceId;
    return false;
}

ZunResult MidiDevice::Close()
{
    return ZUN_SUCCESS;
}

bool MidiDevice::SendLongMsg(const u8 *buf, u32 len)
{
    (void)buf;
    (void)len;
    return false;
}

bool MidiDevice::SendShortMsg(u8 midiStatus, u8 firstByte, u8 secondByte)
{
    (void)midiStatus;
    (void)firstByte;
    (void)secondByte;
    return false;
}

bool MidiDevice::Render(i16 *stereoBuffer, u32 frames)
{
    (void)stereoBuffer;
    (void)frames;
    return false;
}

bool MidiDevice::IsReady() const
{
    return false;
}
