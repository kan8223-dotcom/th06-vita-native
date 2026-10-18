#include "MidiBuildGame.hpp"

#include "pbg3/Pbg3Archive.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace th06midi
{

bool BuildGameBlob(const char *mdPath, const u8 *dls, u32 dlsBytes, const u8 dlsSha256[32],
                   const BuildAllocator &allocator, BuildResult &out, u32 *songCount, BuildProgress progress,
                   void *progressUser)
{
    std::memset(&out, 0, sizeof(out));
    if (songCount)
        *songCount = 0;
    if (progress)
        progress("MIDI READ", progressUser);
    Pbg3Archive *archive = new (std::nothrow) Pbg3Archive();
    if (!archive || !archive->Load(mdPath))
    {
        delete archive;
        out.error = "MD.DAT is not readable";
        return false;
    }
    BuildFile files[32];
    char names[32][16];
    u8 *songData[32] = {};
    u32 count = 0;
    for (u32 n = 1; n <= 32 && count < 32; ++n)
    {
        std::snprintf(names[count], sizeof(names[count]), "th06_%02u.mid", static_cast<unsigned>(n));
        const i32 entry = archive->FindEntry(names[count]);
        if (entry < 0)
            continue;
        songData[count] = archive->ReadDecompressEntry(static_cast<u32>(entry), names[count]);
        if (!songData[count])
            continue;
        files[count].name = names[count];
        files[count].data = songData[count];
        files[count].size = archive->GetEntrySize(static_cast<u32>(entry));
        ++count;
    }
    delete archive;
    if (songCount)
        *songCount = count;
    bool ok = false;
    if (count == 0)
        out.error = "no songs in MD.DAT";
    else
        ok = BuildBlob(dls, dlsBytes, dlsSha256, files, count, "th06", kGameRule, allocator, out, progress,
                       progressUser);
    for (u32 i = 0; i < count; ++i)
        std::free(songData[i]);
    return ok;
}

} // namespace th06midi
