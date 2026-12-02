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

## State

| | State |
|---|---|
| Both executables recompile with no error left | **verified** |
| Both game libraries compile and link for arm64 (NDK 28.2) | **verified** |
| The app (`bo1Tu0Debug`) and the game package build | see the log of the round |
| Boot on the AYN Thor | **open** |
