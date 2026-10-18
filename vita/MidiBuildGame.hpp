// TH06: collect the game's songs (th06_01.mid .. th06_32.mid in 紅魔郷MD.DAT,
// name order) through the engine's Pbg3Archive and build the gm.dls subset
// blob with MidiBuild.  Platform independent; the PC check compiles the same file.
#pragma once

#include "MidiBuild.hpp"

namespace th06midi
{

// The rule and voice count used by this port: bank rule C (strict LSB), as the
// TH06 PSP port.
constexpr tdls::MapRule kGameRule = tdls::MAP_C_STRICT_LSB;

// mdPath is opened through FileSystem::FopenUTF8 (relative paths resolve to the
// game directory on the Vita).  dls/dlsSha256 are the whole gm.dls and its hash.
// On success out.blob is owned by the caller (release with allocator).
bool BuildGameBlob(const char *mdPath, const u8 *dls, u32 dlsBytes, const u8 dlsSha256[32],
                   const BuildAllocator &allocator, BuildResult &out, u32 *songCount, BuildProgress progress,
                   void *progressUser);

} // namespace th06midi
