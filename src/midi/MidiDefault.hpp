#pragma once

#include "ZunResult.hpp"
#include "inttypes.hpp"

// The MIDI interface used if a specific platform MIDI API is not supported.
// On the Vita, MIDI is synthesized by vita/VitaMidi.cpp from the user's gm.dls
// (MidiOutput forwards Play/Stop/Fade there); this device produces no sound.

struct MidiDevice
{
  public:
    MidiDevice();
    ~MidiDevice();

    ZunResult Close();
    bool OpenDevice(u32 uDeviceId);
    bool SendShortMsg(u8 midiStatus, u8 firstByte, u8 secondByte);
    bool SendLongMsg(const u8 *buf, u32 len);
    bool Render(i16 *stereoBuffer, u32 frames);
    bool IsReady() const;

  private:
    bool printedWarning;
};
