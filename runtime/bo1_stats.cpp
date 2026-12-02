// Black Ops' multiplayer: the custom classes of a profile that has never been
// reset (docs/BO1-BRINGUP.md, "Create a Class").
//
// The multiplayer keeps its stats -- the custom classes among them -- in the
// profile's title blobs (kernel/profile.cpp). A profile with none of them yet
// got stats in which the five custom classes are empty: Create a Class showed
// one leftover primary and the "Select Equipment" mark in every other slot,
// and each weapon appeared only once the player had picked it. The title's
// own resetStats fills every class with its default loadout (Custom 1 the SMG
// class, Custom 2 CQB, and so on), as Reset To Default does for one class.
// So it is run once for each profile file, some seconds after the profile is
// read, when the stats are there to be reset; a marker beside the profile
// says it was, and a class the player builds afterwards is never touched.
// The title answers the reset with its message MENU_RESETCUSTOMCLASSES
// through Com_Error, which drops nothing at the menus.
#include <ppc_recomp_shared.h>
#include "title.h"
#include "bo1_stats.h"
#include "console.h"
#include "log.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <thread>

void bo1_stats::ProfileRead([[maybe_unused]] const std::filesystem::path& profileFile)
{
#if defined(BO1_TITLE_MP)
    static bool asked = false;
    if (asked) return;
    asked = true;
    const std::filesystem::path marker = profileFile.parent_path() / (profileFile.filename().string() + ".classes");
    std::error_code error;
    if (std::filesystem::exists(marker, error)) return;
    LOGI("stats: %s has not had its custom classes set; resetStats in 12 s", profileFile.string().c_str());
    std::thread([marker] {
        std::this_thread::sleep_for(std::chrono::seconds(12));
        console::RunNow("resetStats");
        if (std::FILE* f = std::fopen(marker.string().c_str(), "wb"))
        {
            std::fputs("resetStats sent once: the custom classes have their default loadouts\n", f);
            std::fclose(f);
        }
    }).detach();
#endif
}
