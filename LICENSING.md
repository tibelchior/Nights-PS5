# Licences

## Read this first: part of this code has no licence

The recompiler (`tools/recomp`), the runtime (`runtime/`), and much of `shims/` and `platform/` come from
[XITRIX/Dirt-2-Recomp](https://github.com/XITRIX/Dirt-2-Recomp), by way of a DiRT 3 port and an Interstate '76 port.
**That repository has no licence file**, so its code is not licensed for copying or redistribution, and nothing here
can grant a licence to it. Ask its author before redistributing those files or a built title.

## What this repository contains

| Path | Is | Terms |
| --- | --- | --- |
| `tools/recomp`, `runtime/`, `shims/`, `platform/` | Derived from Dirt-2-Recomp, with this port's changes | Upstream: none (see above) |
| `platform/ps5/perf_panel.h` | Performance panel | MIT, see below |
| `build.sh`, `tools/` (other than `tools/recomp`), `tests/`, `ps5/` | Build scripts and title code of this port and earlier PS5 ports | GPL-3.0 (`LICENSE`) |
| `art/`, the icon and pictures in a built title | NiGHTS into Dreams artwork | Belongs to SEGA; not covered by any licence here |

## What the build uses

| Part | Project | Licence |
| --- | --- | --- |
| x86 decoder (recompiler only) | [Zydis](https://github.com/zyantific/zydis) 4.1.1 | MIT |
| Direct3D 9 on Vulkan | DXVK | zlib |
| Window, input | SDL3 | zlib |
| Vulkan driver | RADV from [PS5_Mesa](https://github.com/mihawk-99/PS5_Mesa), linked by [PS5_Vulkan](https://github.com/mihawk-99/PS5_Vulkan) | MIT (Mesa); the stack's tools GPL-3.0 |
| Platform layer and SDK | [PS5_PayloadSDK](https://github.com/mihawk-99/PS5_PayloadSDK) | GPL-3.0 |

## A built title

`eboot.bin`, as built and as released, holds the game's own program translated from `Nights.exe`. That part belongs to
SEGA and no licence here covers it. The release holds no game data. If a rights holder objects, the release is
withdrawn.

## Performance panel (outrun2-decomp)

The performance panel (L3+R3), in `platform/ps5/perf_panel.h`, takes its look and its 10-second history from the performance overlay of
[r4dius/outrun2-decomp](https://github.com/r4dius/outrun2-decomp) (commit 260995b) by r4dius and contributors. Its
README releases it under the MIT License and asks that reuse keeps a reference to the project and its contributors.
The `LICENSE` file that README mentions was not in the repository at that commit, so the standard MIT text follows.

Copyright (c) r4dius and contributors (outrun2-decomp)

> Permission is hereby granted, free of charge, to any person obtaining a copy of this
> software and associated documentation files (the "Software"), to deal in the Software
> without restriction, including without limitation the rights to use, copy, modify,
> merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
> permit persons to whom the Software is furnished to do so, subject to the following
> conditions:
>
> The above copyright notice and this permission notice shall be included in all copies
> or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
> INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
> PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
> HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
> CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
> OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
