// Bots for Black Ops' multiplayer: MW2_BOTS=<n> (1..11), MW2_BOT_SKILL (0..3)
// and MW2_BOT_TEAMS=against, the launcher's Bots settings, in every match
// this copy hosts: split screen, System Link, any game mode
// (docs/BO1-BRINGUP.md, "Bots").
//
// Black Ops has bots of its own, Combat Training's: its script
// (maps\mp\bots\_bot.gsc, resident in every match) spawns them at a level's
// start with AddTestClient and drives them with the engine's bot think
// (SV_BotThink, the sv_bot* dvars), on the maps' own navigation. It does so
// only while xblive_basictraining is set, and makes bot_enemies enemies and
// bot_friends - party_playerCount friends, at bot_difficulty (easy, normal,
// hard, fu). Those three are lobby settings: the function that applies a
// lobby's settings to the dvars as its match starts (T_BO1_LobbyApply) writes
// them from the lobby's structure, which no menu of a split-screen or System
// Link lobby sets. So they are written again right after it, with the title's
// own Dvar_SetInt and Dvar_SetBool.
//
// Split screen keeps room for splitscreen_botCount bots beside the local
// players (sv_maxclients, T_BO1_SetMaxClients) and allocates its clients by
// the same dvar (T_BO1_AllocClients), which the engine registers with a
// maximum of 4. Its value is written in place before both, so the room is
// there for as many bots as were asked for.
#include <ppc_recomp_shared.h>
#include "title.h"
#include "env.h"
#include "log.h"
#include "bots.h"

#include <algorithm>
#include <atomic>
#include <strings.h>
#include <cstdlib>
#include <cstring>

#ifdef T_BO1_LobbyApply

namespace
{
    constexpr int kMostBots = 11;           // bot_enemies and bot_friends' own maximum
    constexpr uint32_t kDvarValue = 24;     // a dvar's current value

    // What the launcher's settings ask at the start of a run, and what the
    // in-game menu's Bots entry changes since (`bots <n>`, bots::ConsoleLine).
    std::atomic<int>& Wanted()
    {
        static std::atomic<int> count{ [] {
            const char* text = env::Text("MW2_BOTS");
            return text ? std::clamp(std::atoi(text), 0, kMostBots) : 0;
        }() };
        return count;
    }
    std::atomic<int>& WantedSkill()
    {
        static std::atomic<int> skill{ [] {
            const char* text = env::Text("MW2_BOT_SKILL");
            return text ? std::clamp(std::atoi(text), 0, 3) : 1;   // easy, normal, hard, fu
        }() };
        return skill;
    }
    int Count() { return Wanted().load(); }
    int Skill() { return WantedSkill().load(); }

    bool Against()
    {
        const char* text = env::Text("MW2_BOT_TEAMS");
        return text && std::strcmp(text, "against") == 0;
    }

    uint32_t Call(PPCContext& ctx, uint8_t* base, PPCFunc* function, uint32_t a, uint32_t b = 0)
    {
        const PPCContext saved = ctx;
        ctx.r1.u64 = saved.r1.u32 - 0x100;
        ctx.r3.u64 = a;
        ctx.r4.u64 = b;
        function(ctx, base);
        const uint32_t result = ctx.r3.u32;
        ctx = saved;
        return result;
    }

    void SetInt(PPCContext& ctx, uint8_t* base, uint32_t pointer, int value)
    {
        if (const uint32_t dvar = PPC_LOAD_U32(pointer)) Call(ctx, base, GUEST_FUNC(T_BO1_Dvar_SetInt), dvar, uint32_t(value));
    }

    // Room in split screen for the bots asked for.
    void SplitScreenRoom(uint8_t* base)
    {
        const int count = Count();
        if (!count) return;
        if (const uint32_t dvar = PPC_LOAD_U32(T_DATA_BO1_SplitscreenBotCount))
            if (int(PPC_LOAD_U32(dvar + kDvarValue)) < count) PPC_STORE_U32(dvar + kDvarValue, uint32_t(count));
    }
    // The bot dvars for the match about to start, from its game mode: called
    // after the lobby's settings are applied and again as the server makes
    // room for its clients, when the mode is the match's (a lobby entered in
    // Team Deathmatch and switched to Free-for-all is applied before the
    // switch).
    void Apply(PPCContext& ctx, uint8_t* base)
    {
        const int count = Count();
        if (!count) return;
        // Free-for-all has no friends: every bot is an opponent.
        const uint32_t gametype = Call(ctx, base, GUEST_FUNC(T_BO1_Dvar_GetString), T_DATA_BO1_GametypeName);
        const bool freeForAll = gametype && std::strcmp(reinterpret_cast<const char*>(base + gametype), "dm") == 0;
        // The script makes bot_enemies enemies (all of them in free-for-all)
        // and bot_friends less the party friends; one player on a side and
        // the bots shared so the sides are even, the extra one against him.
        const int humans = 1;
        const int enemies = Against() || freeForAll ? count : (count + humans + 1) / 2;
        const int friends = freeForAll ? 0 : count - enemies;
        static int told = -1;
        const int state = enemies << 8 | friends << 4 | Skill();
        if (state != told)
        {
            told = state;
            static const char* const kSkills[] = { "easy", "normal", "hard", "fu" };
            LOGI("bots: %d (%d against, %d with the player%s), %s", count, enemies, friends,
                 freeForAll ? ", free-for-all" : "", kSkills[Skill()]);
        }
        // Combat Training keeps stats apart from the others and checks which
        // a match uses; with basicTrainingFatal set, finding the player's own
        // made the match end ("Online Ranked Stats used during a Basic
        // Training game"). Off, it is a line in the console and the match
        // goes on.
        if (const uint32_t dvar = PPC_LOAD_U32(T_DATA_BO1_BasicTrainingFatal))
            Call(ctx, base, GUEST_FUNC(T_BO1_Dvar_SetBool), dvar, 0);
        if (const uint32_t dvar = PPC_LOAD_U32(T_DATA_BO1_BasicTraining))
            Call(ctx, base, GUEST_FUNC(T_BO1_Dvar_SetBool), dvar, 1);
        SetInt(ctx, base, T_DATA_BO1_BotEnemies, enemies);
        SetInt(ctx, base, T_DATA_BO1_BotFriends, friends + humans);
        SetInt(ctx, base, T_DATA_BO1_BotDifficulty, Skill());
        SplitScreenRoom(base);
    }
}

// `bots <n>`, `bots +`, `bots -`, `bots skill <0-3>`: the in-game menu's Bots
// entry. The next match the copy hosts has them (the dvars are written as it
// starts); a match under way keeps the bots it began with.
bool bots::ConsoleLine(const char* text)
{
    while (*text == ' ' || *text == '\t') ++text;
    if (strncasecmp(text, "bots", 4) != 0) return false;
    const char* rest = text + 4;
    if (*rest && *rest != ' ' && *rest != '\t' && *rest != '\n' && *rest != '\r') return false;
    while (*rest == ' ' || *rest == '\t') ++rest;
    if (!strncasecmp(rest, "skill", 5)) WantedSkill() = std::clamp(int(std::strtol(rest + 5, nullptr, 10)), 0, 3);
    else if (*rest == '+') Wanted() = std::min(Count() + 1, kMostBots);
    else if (*rest == '-') Wanted() = std::max(Count() - 1, 0);
    else if (*rest >= '0' && *rest <= '9') Wanted() = std::clamp(int(std::strtol(rest, nullptr, 10)), 0, kMostBots);
    LOGI("bots: %d wanted for the next match", Count());
    return true;
}

GUEST_HOOK(T_BO1_AllocClients)
{
    Apply(ctx, base);
    GUEST_ORIG(T_BO1_AllocClients)(ctx, base);
}

GUEST_HOOK(T_BO1_SetMaxClients)
{
    Apply(ctx, base);
    GUEST_ORIG(T_BO1_SetMaxClients)(ctx, base);
}

GUEST_HOOK(T_BO1_LobbyApply)
{
    GUEST_ORIG(T_BO1_LobbyApply)(ctx, base);
    Apply(ctx, base);
}

#endif
