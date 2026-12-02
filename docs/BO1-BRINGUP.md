# Call of Duty: Black Ops (Xbox 360, title 41560855): bring-up

The sixth title on this runtime, after Modern Warfare 2 and 3, Call of Duty 4,
Advanced Warfare and Black Ops III: the USA/Europe disc of 2010, Treyarch's T5
engine (a descendant of IW3 through World at War). Titles `bo1`
(`default.xex`: the campaign and the zombies) and `bo1mp` (`default_mp.xex`:
the multiplayer). Built on the same terms as Call of Duty 4: `BO1_TITLE`
(`BO1_TITLE_MP`) beside `MW3_TITLE`, `MW2_IS_BO1` in CMake, the `bo1` app
flavour (`com.bo1.recomp`, game package `com.bo1.recomp.game`).

A statement here is **verified** (run, with what was seen), **derived** (read
out of the executable, not run), or **open**.

Nothing from the disc is in the repository: `bo/`, `ppc_bo1/`, `ppc_bo1_mp/`
and the switch tables are git-ignored.

## The disc

`Call of Duty - Black Ops (USA, Europe).iso`, 7,838,695,424 bytes, XDVDFS at
`0xFD90000`, 99 entries, 7.27 GB: the root's fastfiles (`code_post_gfx`,
`common`, `common_mp`, `common_zombie`, `frontend`, `ui_mp`, 15 campaign
levels, 14 multiplayer maps, 3 zombie maps and Dead Ops Arcade), `images.pak`
(2.2 GB), `images_low.pak`, `snd.all.pak`, `snd.english.pak` and the Bink
movies. No sub-folder but `$SystemUpdate/`.

| | `default.xex` | `default_mp.xex` |
|---|---|---|
| Original name | `CoD.exe` | |
| SHA-256 | `6027bd4fa4edc750fc60f544ef51feca766290f8a2785e91ebdda6368f281851` | `b76de77a5b29994579f01d8bfd1f14bc902505dff366ced150851a0c8a7b17f5` |
| Title id, version | `41560855`, 3 (base 3) | the same |
| Image | `82000000` + `2070000` (34 MB) | `82000000` + about `25E4000` |
| Entry point | `824DBDB8` | `82536390` |
| `.text` | `82120000`, `4F2CC0` bytes | `82130000`, `555340` bytes |
| Static libraries | XDK 2.0.11626: D3D9, D3DX9, XGRAPHC, XAUDIO2, XAUD, XMCORE, XHV2, XPARTY, XMP, XNET, XONLINE, LIBCPMT | the same |

`tools/bo1/` has what was written for this title (macOS host: Apple silicon,
Homebrew's LLVM, Python 3.15, the NDK 28.2).

## Recompiling (`tools/bo1/recomp.sh`)

| | campaign | multiplayer |
|---|---|---|
| `.pdata` functions | 14,122 | 15,578 |
| Jump tables | 190 (189 + 1 from `intext_switch_tables.py`) | 207 (206 + 1) |
| Files written by the recompiler | 116 | 125 |
| Switch-case errors, first run / now | 561 / 0 | 570 / 0 |
| Leaf-function extents (`fixbounds.py`) | 27 | 26 |
| Instructions hooked (`extra_instructions.py`) | 8: `lvehx` 4, `bdnzt` 2, `vaddsws` 2 | the same |

- **The helpers** were found by their instruction patterns, each once
  (`tools/bo1/find_helpers.py`; no Modern Warfare 2 executable was at hand for
  `tools/port_hooks.py`): `__savegprlr_14` is `std r14,-0x98(r1)`, and so on.
  `setjmp` is the leaf at `825FB3A0` (`B5CE00` in the multiplayer) that saves
  f14-f31, r13-r31 and v-registers into `[r3]` after a hook pointer test;
  `longjmp` (`825FB7A0`, `8266D1D0`) reads them back from `[r7]`.
- **Exception handlers**: as Black Ops III, two code words stand eight bytes
  before the functions with a handler (166 and 43 times in the campaign, 232
  and 43 in the multiplayer); they are `invalid_instructions`.

## The title blocks (`runtime/title.h`)

| Entry | Campaign | Multiplayer | Found by |
|---|---|---|---|
| `T_D3D_Present` | `824B4F60` | `82145CC8` | the one caller of `VdSwap` |
| `T_D3D_ArenaWait` | `824A5938` | `82135BA8` | (device, position, sequence); first load `[device+10896]`; the wait between two calls (the multiplayer builds the wait's record inline) |
| `T_DEV_PresentInterval` | 13808 | 13808 | the flip packet writer (`824B4B30`) reads 10900, 13808, 12028, 10900, 10941 in MW2's order; 13808 holds 0/1, 2 or 4 for one, two or three blanks |
| `T_DEV_ProgressBlock` | 10896 | 10896 | the arena wait's first load |
| `T_Com_Error` | `82332180` | `8234B680` | the function with the most callers (644, 641) of the three that leave by `longjmp`; (code, format, ...) as IW3's |
| `T_Cbuf_AddText` | `8232EA30` | `823481C0` | the "p<digit> " prefix parse (112, 80, 48..52, 32); 101 callers |
| import records | `820007C4`, `8200099C`, `820007A8` | `820007D4`, `820009A0`, `820007B8` | `000100AD`, `00010059`, `00010193`, each once |

`R_VideoSizes` (the one caller of `XGetVideoMode`: `8257A310`, `825DE828`)
writes a global of 16-bit sizes, not MW2's structure in `r3`; it is not
hooked, so `MW2_SCENE` does not apply to this title yet (**open**).

## What the runtime does for it

- The guest heap starts at `86000000` (the multiplayer image and its function
  table end near `8508E000`).
- **XAudio2's render callback** starts with `lwz r3,0(r3)` (`8251AEA8`), as
  Advanced Warfare's and Black Ops III's: it is handed the address of a word
  holding its context (`apu/audio.cpp`). Handed the context, the mixer would
  wait for ever.
- The kernel's variables, the 64 KB reservation granularity, the package
  root listing and the physical pool's protection memory of Call of Duty 4
  are on for this title too.
- New imports (`kernel/bo1_imports.cpp`): `ExAllocatePool*`, `ExFreePool`,
  `XeCryptRandom`, `XeCryptHmacSha*`, `NetDll_WSACloseEvent`,
  `NetDll_WSAResetEvent`. The other stubs (the `Io*` and `Stfs*` device
  calls, `XexLoadImageHeaders`, the marketplace UI) log once when reached.
- The title's own limiter is not used (`kTitleLimits` off, as Call of Duty
  4's); `com_maxfps`, `r_vsync` and `sm_enable` are in both images.

## Android

The `bo1` flavour is Modern Warfare 2's app: the same screens, icons and
options, with the wordmark `BLACK OPS` / `BO1 RECOMPILED`. The disc image is
found by its title id anywhere on the device (`DiscImage.search`), and the
game code is built either on a PC/Mac (`tools/bo1/build_android.sh`) or on the
device from the image (the `bo1` build kit, `GameBuild.kt`).

## The streamed images' moves

The first level drew every texture streamed in after the first as noise
(coloured static on the characters and the walls, and on the menu room).
Black Ops queues its moves: a ring of 2048 records {source, destination,
size} at `83FCEF08` (`8453CFA8` in the multiplayer), write index at +24592,
read index at +24596, and one function (`825D0700`, `826342C0`: the one place
`lis r9,0x4B02` stands) empties it with a memory-export draw a record, 64
bytes a vertex. `T_Image_FlushMoveQueue` (`image_move.cpp`) asks for every
record still queued before the title's flush writes its draws, as
`T_Image_FlushMove` does for the other titles' one move a call. **Verified**:
the bar in Cuba, the menu room and Array whole.

## Building on a Mac

XenonRecomp writes each function's weak symbol as an alias except when it is
itself built on Apple (`XenonRecomp/CMakeLists.txt`: Mach-O has no aliases),
where it writes a wrapper. The code is for Android either way, and a tree
made on a Mac differed from the one the phone's build kit makes: the app
refused the phone's build ("generated-code differs"). `tools/bo1/build_android.sh`
builds the recompiler with `-DXENON_RECOMP_USE_ALIAS`; the trees are then the
same to the byte, and so are the recorded statements.

## Create a Class: empty custom classes (multiplayer)

A new profile's custom classes showed one leftover primary and "Select
Equipment" in every other slot; a weapon appeared once the player picked it.
Not a drawing fault: Reset To Default drew every icon. The multiplayer keeps
its stats, the classes among them, in the profile's title blobs, and a profile
without them got stats whose classes were empty. The title's `resetStats`
fills all five with their default loadouts. `bo1_stats.cpp` sends it once for
each profile file, 12 s after the profile is read, and leaves
`profile.bin.classes` beside it; the title answers with its notice "Your
online stats have been reset", once. **Verified** on a new profile: Custom 2
Olympia, M1911, Frag, Willy Pete, Lightweight, Hardened, Tactical Mask.

## Bots (multiplayer, `bo1_bots.cpp`)

Black Ops' own Combat Training bots, in every match this copy hosts: the
script (`maps\mp\bots\_bot.gsc`, resident; its text was read out of guest
memory, where the fastfiles leave the scripts zlib-compressed) spawns them at
a level's start with `AddTestClient` when `xblive_basictraining` is set:
`bot_enemies` enemies and `bot_friends` less the party friends, at
`bot_difficulty` (easy, normal, hard, fu). The engine thinks for them
(`SV_BotThink`, `sv_bot*`), on the maps' navigation.

- The lobby's settings are applied to those dvars as a match starts
  (`82403D30`); after it, and as the server makes room for its clients
  (`822536E8`, `8236E868`), the runtime writes them from `MW2_BOTS`,
  `MW2_BOT_SKILL` and `MW2_BOT_TEAMS` (the launcher's Bots entry, up to 11)
  with the title's `Dvar_SetInt`/`SetBool`. Teams are evened with the player
  (11: 6 against 5 and the player), all against the player with
  `MW2_BOT_TEAMS=against`, all opponents in free-for-all (`g_gametype dm`).
- `basicTrainingFatal` is cleared: on, Combat Training's check of which
  stats a match uses ended the match ("Online Ranked Stats used during a
  Basic Training game").
- Split screen allocates and counts its clients by `splitscreen_botCount`,
  registered with a maximum of 4: its value is written in place first.
- The in-game menu's "Bots in my matches" sends `bots <n>`, answered by
  `bots::ConsoleLine` here; the next match has them.

**Verified** on the Thor, split screen on Array: Team Deathmatch with 11
(6 v 6, 106.9 frames a second over 120 s), free-for-all with 11 (12 players,
107.9 over 180 s), 3 from the in-game menu (2 v 2).

### Game modes with bots

- With `xblive_basictraining` set, a lobby's Change Game Mode lists Team
  Deathmatch and Free-for-all alone. So it stays off while a lobby's
  settings are applied (`82403D30`) and is set only as the server starts
  (`822536E8`, `8236E868`): every lobby mode keeps its bots (Domination,
  Search and Destroy, Headquarters, Capture the Flag...).
- The wager modes (Gun Game `gun`, One in the Chamber `oic`, Sharpshooter
  `shrp`, Sticks and Stones `hlnd`) are not in the local lobbies' lists, but
  their scripts are in every match's zone. `MW2_BO1_MODE` (the launcher's
  "Game mode" in the Bots window) or `bo1mode <name|off>` (the in-game
  menu's "Game mode") writes `g_gametype` as the server starts, in place of
  the lobby's mode. Bots in them are all opponents, as in free-for-all.

**Verified** on the Thor: System Link Domination with 7 bots (4 v 4); Gun
Game on Nuketown with 7 bots (8 players climbing the tiers, 120 frames a
second); Sticks and Stones on Firing Range with 7 bots (crossbows,
hatchets). One in the Chamber, Sharpshooter and System Link between two
devices not run.

## State (AYN Thor, Snapdragon 8 Gen 2, Android 13, 120 Hz; 2 December 2026)

App `com.bo1.recomp` (debug), `MW2_REPORT=1`, the player walking and firing.
"Performance" lines of the runtime's report; FPS held to 120.

| | Driver | FPS (average) | slowest 2 s | slowest 1% | GPU ms |
|---|---|---|---|---|---|
| Cuba (campaign), bar fight, 120 s | Turnip v27 R2 (bundled) | 114.1 (60 s) | 84.4 | 39.2 | 4.9 |
| Cuba, 120 s | Turnip T30 (Mr_Purple, imported) | 111.8 | 84.1 | 52.6 | 3.4 |
| Kino der Toten (zombies), 181 s | Turnip T30 | 114.3 | 79.1 | 39.4 | 2.5 |
| Array, Team Deathmatch (multiplayer), 120 s | Turnip T30 | 111.7 | 79.3 | 45.6 | 3.2 |
| Cuba, game code built on the phone, 120 s | Turnip T30 | 110.6 | 81.9 | 49.9 | 3.1 |

The frames wait for the processor, never for the graphics chip. The first
visit to a level has no world frame for 8 to 47 s while it loads from the
disc image and its shaders are compiled (the runtime's STALL lines, each
over by itself).

| | State |
|---|---|
| Both executables recompile with no error left | **verified** |
| The app finds the disc image by its title id and plays from it | **verified** |
| The game code built on the phone from the image (Create the game: 251 s, 239 files) | **verified** |
| Logos, title screen, first-run settings, main menu | **verified** |
| Campaign: New Game, Cuba | **verified** |
| Zombies: Kino der Toten | **verified** |
| Multiplayer (the second executable, from the menu): split-screen Team Deathmatch on Array | **verified** |
| Audio | open (AAudio opens and frames are mixed; not listened to) |
| Xbox LIVE, System Link between two devices, Dead Ops Arcade, other levels | open |
| `R_VideoSizes` (the scene's own size) | open |
