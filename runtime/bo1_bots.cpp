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
#include "kernel/kernel.h"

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
    // The wager modes, by their g_gametype: Gun Game, One in the Chamber,
    // Sharpshooter, Sticks and Stones.
    constexpr const char* kModes[5] = { "", "gun", "oic", "shrp", "hlnd" };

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
    // A mode of the Xbox LIVE wager matches the local lobbies do not list,
    // played in the next match this copy hosts in place of the lobby's:
    // MW2_BO1_MODE (the launcher's "Game mode") or `bo1mode <name>`. Their
    // scripts are in every match's zone (maps\mp\gametypes\gun.gsc and so
    // on); empty is the lobby's own choice.
    std::atomic<int>& WantedMode()
    {
        static std::atomic<int> mode{ [] {
            const char* text = env::Text("MW2_BO1_MODE");
            if (!text) return 0;
            for (int i = 1; i < 5; i++)
                if (!strcasecmp(text, kModes[i])) return i;
            return 0;
        }() };
        return mode;
    }

    bool EveryoneForHimself(const char* gametype)
    {
        for (const char* mode : { "dm", "gun", "oic", "shrp", "hlnd" })
            if (!std::strcmp(gametype, mode)) return true;
        return false;
    }

    void SetBool(PPCContext& ctx, uint8_t* base, uint32_t pointer, bool value)
    {
        if (const uint32_t dvar = PPC_LOAD_U32(pointer)) Call(ctx, base, GUEST_FUNC(T_BO1_Dvar_SetBool), dvar, value ? 1 : 0);
    }

    // The dvars for the match about to start. In a lobby (after its settings
    // are applied) Combat Training stays off: on, the lobby's Change Game Mode
    // lists Team Deathmatch and Free-for-all alone. As the server starts
    // (when it makes room for its clients), the wager mode asked for replaces
    // the lobby's, Combat Training is switched on and the bots are counted
    // from the match's own mode.
    void Apply(PPCContext& ctx, uint8_t* base, bool serverStart)
    {
        const int count = Count();
        if (!serverStart)
        {
            SetBool(ctx, base, T_DATA_BO1_BasicTraining, false);
            return;
        }
        if (const int mode = WantedMode())
            if (const uint32_t dvar = PPC_LOAD_U32(T_DATA_BO1_Gametype))
            {
                static const uint32_t text = kernel::AllocateGuest(16, 16);
                std::strncpy(reinterpret_cast<char*>(base + text), kModes[mode], 15);
                Call(ctx, base, GUEST_FUNC(T_BO1_Dvar_SetString), dvar, text);
            }
        if (!count)
        {
            SetBool(ctx, base, T_DATA_BO1_BasicTraining, false);
            return;
        }
        const uint32_t gametype = Call(ctx, base, GUEST_FUNC(T_BO1_Dvar_GetString), T_DATA_BO1_GametypeName);
        const char* name = gametype ? reinterpret_cast<const char*>(base + gametype) : "";
        const bool freeForAll = EveryoneForHimself(name);
        // The script makes bot_enemies enemies (all of them when every player
        // is for himself) and bot_friends less the party friends; one player
        // on a side and the bots shared so the sides are even, the extra one
        // against him.
        const int humans = 1;
        const int enemies = Against() || freeForAll ? count : (count + humans + 1) / 2;
        const int friends = freeForAll ? 0 : count - enemies;
        static int told = -1;
        const int state = enemies << 8 | friends << 4 | Skill();
        if (state != told)
        {
            told = state;
            static const char* const kSkills[] = { "easy", "normal", "hard", "fu" };
            LOGI("bots: %d in %s (%d against, %d with the player), %s", count, name, enemies, friends, kSkills[Skill()]);
        }
        // Combat Training keeps stats apart from the others and checks which
        // a match uses; with basicTrainingFatal set, finding the player's own
        // made the match end ("Online Ranked Stats used during a Basic
        // Training game"). Off, it is a line in the console and the match
        // goes on.
        SetBool(ctx, base, T_DATA_BO1_BasicTrainingFatal, false);
        SetBool(ctx, base, T_DATA_BO1_BasicTraining, true);
        SetInt(ctx, base, T_DATA_BO1_BotEnemies, enemies);
        SetInt(ctx, base, T_DATA_BO1_BotFriends, friends + humans);
        SetInt(ctx, base, T_DATA_BO1_BotDifficulty, Skill());
        SplitScreenRoom(base);
    }
}

// `bots <n>`, `bots +`, `bots -`, `bots skill <0-3>`: the in-game menu's Bots
// entry; `bo1mode <gun|oic|shrp|hlnd|off>`: its Game mode entry. The next
// match the copy hosts has them (the dvars are written as it starts); a match
// under way keeps what it began with.
bool bots::ConsoleLine(const char* text)
{
    while (*text == ' ' || *text == '\t') ++text;
    if (!strncasecmp(text, "bo1mode", 7))
    {
        const char* rest = text + 7;
        while (*rest == ' ' || *rest == '\t') ++rest;
        int mode = 0;
        for (int i = 1; i < 5; i++)
            if (!strncasecmp(rest, kModes[i], std::strlen(kModes[i]))) mode = i;
        WantedMode() = mode;
        LOGI("mode: %s for the next match", mode ? kModes[mode] : "the lobby's");
        return true;
    }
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
    LOGI("bots: the server allocates its clients");
    Apply(ctx, base, true);
    GUEST_ORIG(T_BO1_AllocClients)(ctx, base);
}

GUEST_HOOK(T_BO1_SetMaxClients)
{
    LOGI("bots: the server sets its client count");
    Apply(ctx, base, true);
    GUEST_ORIG(T_BO1_SetMaxClients)(ctx, base);
}

GUEST_HOOK(T_BO1_LobbyApply)
{
    GUEST_ORIG(T_BO1_LobbyApply)(ctx, base);
    LOGI("bots: a lobby's settings applied");
    Apply(ctx, base, false);
}

#endif
