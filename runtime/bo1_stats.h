#pragma once
#include <filesystem>

// Black Ops' multiplayer: the default loadouts of a new profile's custom
// classes (bo1_stats.cpp). Called when the first controller's profile is read.
namespace bo1_stats
{
    void ProfileRead(const std::filesystem::path& profileFile);
}
