// PC check only: the engine's FileSystem::FopenUTF8 on a POSIX host.
#include "FileSystem.hpp"
#include <cstdio>

FILE *FileSystem::FopenUTF8(const char *filepath, const char *mode)
{
    return std::fopen(filepath, mode);
}
