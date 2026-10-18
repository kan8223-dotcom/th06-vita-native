// TH06 Vita: MIDI BGM synthesized from the user's own gm.dls (Microsoft GS
// Wavetable Synth instruments).
//
// The game's MidiOutput keeps reading and parsing files exactly as before and
// forwards its Play/Stop/Fade calls here.  touhou_dls_common's ZunMidiPlayer
// runs ZunSequencer (written from TH06/TH07/TH08 MidiOutput) on the audio
// mixer thread and renders 22,050 Hz PCM, each sample repeated twice into the
// 44.1 kHz s16 stereo mix.
//
// Instruments: midi-th06.tdsb in ux0:data/th06 (TDSB v1 subset of the user's
// gm.dls for the TH06 songs, built by vita/Startup.cpp).  Without it the MIDI
// setting plays the WAV soundtrack (EffectiveMusicMode in Supervisor.hpp).
#include "tdls/zun_seq.hpp"

#include <pthread.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
using namespace tdls;

Synth gSynth;
ZunSequencer gSequencer;
ZunCommandQueue gQueue;
ZunMidiPlayer gPlayer;
u8 *gBlob;
u8 *gArena;
u32 gBlobSize;
u32 gArenaSize;
volatile int gReady;
pthread_mutex_t gPushLock = PTHREAD_MUTEX_INITIALIZER;

// Songs handed to the player: copies, because the game frees or reloads its
// file buffers while the audio thread may still read the playing song.  The
// player lets go of a song when the next PLAY is applied (1 ms later at most),
// so a ring of 8 never overwrites a song still in use.
enum { kSongSlots = 8 };
u8 *gSongs[kSongSlots];
u32 gSongCapacity[kSongSlots];
u32 gSongSize[kSongSlots];
int gNextSong;
int gParsedSong = -1;

enum { kRenderFrames = 1024 };
s16 gRender[2 * kRenderFrames];
// TH06's mixer asks for any number of 44.1 kHz frames, odd ones included.
// When it does, the second copy of the last 22.05 kHz frame is kept here and
// written first on the next call, so no sample is dropped or repeated.
s16 gCarry[2];
bool gHasCarry;

void Push(u32 type, u32 arg, const u8 *data, u32 size)
{
    if (!gReady) return;
    ZunCommand command = {type, arg, data, size};
    pthread_mutex_lock(&gPushLock);
    gQueue.push(command);
    pthread_mutex_unlock(&gPushLock);
}

inline short Saturate(int value)
{
    return static_cast<short>(value > 32767 ? 32767 : value < -32768 ? -32768 : value);
}

inline void AddFrame(short *output, const s16 *frame)
{
    output[0] = Saturate(output[0] + frame[0]);
    output[1] = Saturate(output[1] + frame[1]);
}
} // namespace

// Call once before the audio device starts.  Returns 1 when the synthesizer is
// ready (blob read and valid), 0 otherwise (MIDI then behaves as before).
extern "C" int th06_vita_midi_init(const char *blobPath)
{
    if (gReady) return 1;
    FILE *file = fopen(blobPath, "rb");
    if (file == NULL) return 0;
    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    gBlob = size > 0 ? static_cast<u8 *>(malloc(static_cast<size_t>(size))) : NULL;
    const bool read = gBlob != NULL && fread(gBlob, 1, static_cast<size_t>(size), file) == static_cast<size_t>(size);
    fclose(file);
    TdsbView view;
    if (!read || tdsbOpen(gBlob, static_cast<u32>(size), view) != TDSB_OK) return 0;
    gBlobSize = static_cast<u32>(size);
    SynthConfig config;
    synthDefaultConfig(config);
    // 96 voices instead of MSGS's 32+8: MSGS steals the newest notes on
    // ch11-16 when busy, cutting e.g. the TH08 Eirin trumpet (20%) and the
    // TH06 U.N. Owen lead; the songs were written for the 64-voice SC-88Pro.
    // 96 removes every steal in all TH06/TH08 songs (田中さん 10-18 "途切れない").
    config.voices = 96;
    const u32 arenaBytes = Synth::memoryNeeded(view, config);
    gArena = static_cast<u8 *>(malloc(arenaBytes));
    if (gArena == NULL) return 0;
    gArenaSize = arenaBytes;
    Arena arena;
    arena.init(gArena, arenaBytes);
    if (!gSynth.init(view, config, arena)) return 0;
    if (!gPlayer.init(&gSynth, &gSequencer, &gQueue)) return 0;
    // 1 ms event timing (the TH06 PSP product default; the 10 ms MSGS
    // quantization moved drums by up to 9 ms).
    gReady = 1;
    return 1;
}

extern "C" int th06_vita_midi_ready(void) { return gReady; }

extern "C" void th06_vita_midi_sizes(unsigned int *blobBytes, unsigned int *arenaBytes)
{
    if (blobBytes) *blobBytes = gBlobSize;
    if (arenaBytes) *arenaBytes = gArenaSize;
}

// MidiOutput::ParseFile succeeded on `size` bytes of SMF at `data`.
extern "C" void th06_vita_midi_parsed(const unsigned char *data, unsigned int size)
{
    if (!gReady || data == NULL || size == 0) return;
    const int slot = gNextSong;
    gNextSong = (gNextSong + 1) % kSongSlots;
    if (gSongCapacity[slot] < size)
    {
        free(gSongs[slot]);
        gSongs[slot] = static_cast<u8 *>(malloc(size));
        gSongCapacity[slot] = gSongs[slot] != NULL ? size : 0;
        if (gSongs[slot] == NULL) { gParsedSong = -1; return; }
    }
    memcpy(gSongs[slot], data, size);
    gSongSize[slot] = size;
    gParsedSong = slot;
}

extern "C" void th06_vita_midi_play(void)
{
    if (gParsedSong >= 0) Push(ZUN_CMD_PLAY, 0, gSongs[gParsedSong], gSongSize[gParsedSong]);
}

extern "C" void th06_vita_midi_stop(void) { Push(ZUN_CMD_STOP, 0, NULL, 0); }

extern "C" void th06_vita_midi_fade(unsigned int ms) { Push(ZUN_CMD_FADE, ms, NULL, 0); }

// Audio mixer thread only: add `frames` stereo 44.1 kHz frames of MIDI into
// `output` (interleaved s16, saturating).  Any frame count is accepted.
extern "C" void th06_vita_midi_mix(short *output, int frames)
{
    if (!gReady || output == NULL || frames <= 0) return;
    if (gHasCarry)
    {
        AddFrame(output, gCarry);
        output += 2;
        --frames;
        gHasCarry = false;
    }
    while (frames > 0)
    {
        // ceil(frames / 2) source frames; an odd tail leaves one copy over.
        const int wanted = (frames + 1) / 2;
        const int half = wanted > kRenderFrames ? kRenderFrames : wanted;
        gPlayer.render(gRender, static_cast<u32>(half));
        for (int i = 0; i < half; ++i)
        {
            const s16 *frame = gRender + 2 * i;
            AddFrame(output, frame);
            output += 2;
            --frames;
            if (frames == 0)
            {
                // Only possible on the last source frame of an odd request.
                gCarry[0] = frame[0];
                gCarry[1] = frame[1];
                gHasCarry = true;
                break;
            }
            AddFrame(output, frame);
            output += 2;
            --frames;
        }
    }
}
