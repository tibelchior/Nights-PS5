# NiGHTS into Dreams for PS5

The Steam (PC) release of NiGHTS into Dreams as a native PS5 homebrew title, by static recompilation: the game's
32-bit x86 program is translated to C and compiled for the console. Title ID `PPSA99821`.

The console build plays well: 60 fps, 4K, DualSense. The game has not been played through to the end.

No game data is included. You need your own Steam copy.

## Play (release zip)

1. Copy the `PPSA99821` folder from the zip to `/data/homebrew/PPSA99821` on the console.
2. Copy your `NiGHTS Into Dreams` folder, as Steam installed it, into `/data/homebrew/PPSA99821/`. Nothing in it
   needs changing: the title unwraps `Nights.exe` in memory.
3. Start the title.

Only this build of `Nights.exe` works (SHA-256 `6395ad7027cb4b606534f763d815a8c3b0cbcac442b230fb6541f432bca16c3e`).

## Controls

| DualSense | Game (as on an Xbox controller) |
| --- | --- |
| Left stick / D-pad | Left stick / D-pad: move |
| Right stick | Right stick |
| Cross | A |
| Circle | B |
| Square | X |
| Triangle | Y |
| L1 / R1 | LB / RB |
| L2 / R2 | LT / RT |
| L3 / R3 | Left / right stick click |
| Options | Start |
| Touch pad click | Back |
| L3 + R3 | Performance panel on / off |

Settings files are described in [tools/CONTROLS.txt](tools/CONTROLS.txt).

## Build

Needs Docker, CMake, Ninja, Python 3, and the Docker image and volume built by a DiRT 3 PS5 port (PS5 toolchain,
RADV, DXVK and SDL3; names in `build.sh`). That port is not part of this repository.

1. Put your `Nights.exe` in `game/`, and unwrap a copy of it with
   [Steamless](https://github.com/atom0s/Steamless) 3.1.0.5 to `game/Nights.unpacked.exe`
   (`tools/verify_unpack.py` shows that only `.text` differs).
2. Translate the game:

       cmake -S . -B build/tools -G Ninja -DCMAKE_BUILD_TYPE=Release
       cmake --build build/tools --target recomp
       tools/lift.sh

3. `./build.sh` builds `dist/PPSA99821`; `./build.sh package` also copies your Steam folder into it (set
   `GAME_DIR`). That folder then holds your game files: do not publish it.
4. `tools/package-release.sh 1.0.0` makes the release zip, without game data.

`tools/run-host.sh "<Steam game folder>"` runs the translated game on a Mac (needs the DiRT 3 tree's libraries in
`../dirt3-recomp-src`).

## Layout

| Path | What |
| --- | --- |
| `tools/recomp` | the recompiler, with MMX and three SSE2 instructions added |
| `runtime/` | guest memory, threads, x86 state, the SteamStub loader |
| `shims/` | Windows, Direct3D, DirectSound, input and Steam replacements |
| `platform/` | Mac and PS5 host code |
| `tools/nights-hooks.txt`, `tools/patch_lifted.py` | what is replaced or corrected in the translated game |

## Notes for other recompilations

The recompiler does not carry CPU flags out through `ret`. Two of the C runtime's helpers answer in the zero flag, so
`sqrt(4)` could return 4, and characters were drawn upside down. `tools/patch_lifted.py` corrects the two helpers for
this game.

`game/` and `generated/` hold SEGA's code and must stay private. See [LICENSING.md](LICENSING.md) and
[NOTICE.md](NOTICE.md).
