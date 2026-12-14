# Phase 6: Linux & Steam Deck

The owner has no Linux PC or Steam Deck at hand, and WSL is not installed on the dev PC (2026-12-13).
This phase therefore starts with what runs anywhere, and keeps the Linux code paths building.

## Milestone 1: Cross-platform XEX unpacker (`tools/xex_unpack.py`)

**What it does:** stands in for the Windows-only `XexTool -e u -c u`. It turns the player's
`default.xex` into `default_unpacked.xex`, so the port can be built on Linux and the Steam Deck.

**How:**
- Pure Python, standard library only. AES-128 is implemented in the file with decryption tables.
  The retail key is the one Xenia uses (`xex_module.cc`).
- The image is decrypted with AES-128-CBC. Its session key is the security info's key, decrypted
  with the retail key.
- Basic compression is kept as it is, as XexTool does ("compression stays 1", `docs/phase0.md`).
  `--image` also writes the loaded image, with the zero runs expanded.
- LZX ("normal") compression is refused with a message: Condemned 2 does not use it.

XexTool's header layout was found by diffing its output against the console file. The script
writes the same layout:
- 0x80 zero bytes after the optional-header table. The security info and the optional data right
  after it move 0x80 bytes later. The import libraries, which lie past a zero gap, stay where they
  are, and the gap gives up the 0x80 bytes.
- The RSA signature is zeroed.
- The file format info says encryption 0.
- The header digest at security info + 0x164 is computed again. It is the SHA-1 of
  [security info + 0x17C, end of header) followed by [0, security info + 8). That rule
  reproduces both the console file's digest and XexTool's.

**Verified** (dev PC, Python 3 `-I`):
- `py -I tools/xex_unpack.py source/game/default.xex build/p56/u.xex`: 10,137,600 bytes in
  about 5 s, SHA-256 `E56BC0089E9614A03D1BC9CA4AF14BF41B18ADC4F69C4EA8762AD5C92DADEDAA`.
- `cmp` against XexTool's `source/default_unpacked.xex`: identical.
- New ctests (host and main builds):
  - `xex_unpack_aes`: FIPS-197 C.1 and SP 800-38A F.2.1 vectors.
  - `xex_unpack_matches_xextool`: the output's SHA-256 against `docs/phase0.md`; exits 77
    (skipped) without the player's `default.xex`.

**Limits:**
- Title Update `.xexp` patching is not implemented. Phase 0 targets the base xex.
- LZX is not implemented.
- The launcher still calls XexTool on Windows. Switching it to this script on every OS is Phase 7
  launcher work.

## Milestone 2: Linux host-only build

**Where:** the coordinator's cloud container, since this PC has no Linux and no WSL. Ubuntu 24.04.5,
clang 18.1.3, cmake 3.28.3, ninja 1.11.1, at `9645bff`.

**Prerequisites:**
- `git submodule update --init --recursive` (XenosRecomp's `thirdparty/fmt` is otherwise missing).
- These packages for SDL3's configure (Ubuntu / Debian names): `libx11-dev libxext-dev
  libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev libwayland-dev
  libxkbcommon-dev wayland-protocols libdecor-0-dev libasound2-dev libpulse-dev
  libpipewire-0.3-dev libdrm-dev libgbm-dev libegl-dev libgl-dev libudev-dev libdbus-1-dev
  libvulkan-dev`.

**Command:**
```
cmake -B build-host -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCONDEMNED2_HOST_ONLY=ON
cmake --build build-host --parallel
ctest --test-dir build-host --output-on-failure
```

**First result:**
- 657 targets built with 0 errors and 0 warnings (55 s).
- ctest: 12 passed, 1 skipped (`xex_unpack_matches_xextool`, no game data), 1 failed: `vfs_mods`
  (5 checks).

**The failure:** `Vfs::Resolve` and `HasModFile` joined the guest path's remainder to the host
folder as one string, still with its `\` separators. On Linux `\` is an ordinary file-name
character, so the whole guest path became one file name. Linux file systems are also
case-sensitive, where the game expects Windows' case-insensitive lookup.

**The fix** (`runtime/kernel/vfs.cpp`, `Join`):
- Guest paths are split on `\` and `/`; empty and `.` parts are dropped and `..` is refused.
  They are joined one component at a time.
- Off Windows, each component takes the spelling of an existing entry that matches it ignoring
  ASCII case.
- Each directory's names are cached and read again when a name is missing (new save files).
- The mods, disc, save and content-package roots all go through it.

## Present-wait pacing (Vulkan)

Carried over from *Condemned* and checked on Windows (RTX 5090, `walk2.txt`, `VSync = on`,
`build\p56\vs_*`):
- The Vulkan log says "Vulkan swap chain: 1280x720, 3 images, format 37, FIFO (VSync), paced by
  present wait".
- Level walk: Vulkan 172.8 fps (1% low 131.2) against D3D12 174.4 fps (1% low 124.3).
- Neither backend was held to a refresh rate: both ran at ~173 fps with `VSync = on`. The
  NVIDIA display reports 60 Hz (3840x2160), but this PC also has a virtual display adapter
  (remote access). Which display the window was on was not checked.
- So this shows that present wait is set up and costs nothing. It does not show the VSync
  latency against D3D12. That check is left for a run on a known display (open item).

## Milestone 3: Linux build with the Vulkan backend

**Second cloud run** (at `cdc9218`):
- The host-only build had 0 errors and 0 warnings. ctest: 12 passed, 1 skipped; `vfs_mods` passes.
- With Vulkan-Headers, volk and VMA in place: "Vulkan backend: … found", 664 targets, 0 errors,
  0 warnings, 58 s, ctest 12 passed and 1 skipped.
- The executables built are the unit tests and `ArchExtract`. Host-only builds no game runner.

**Found and fixed:**
- **`tools/fetch_sdks.py` stopped on Linux.** DXC 1.10's zip stores names with `\`, and Python's
  `zipfile` turns those into `/` only on Windows, so `z.open('bin/x64/dxc.exe')` raised KeyError.
  - Archive entries are now looked up by their name with `/` separators (`members`).
  - A failed SDK or source tree no longer stops the rest.
  - The script ends with "N of M SDKs and source trees in place" and the names of any that are not.
- **Misleading configure messages off Windows.**
  - DXC now prints "DXC: 1.8 (the XenosRecomp submodule's Linux libdxcompiler.so; shader model 6.8
    and lower, RtSer stays off)".
  - FSR, XeSS and Streamline for Vulkan print "not available on this OS (… Windows binaries only)"
    instead of "run tools/fetch_sdks.py".
- **First-party names clang's `-Wall -Wextra` found unused** (report-only run):
  - removed: `source` in `RenderDraw`, three dead globals in `kernel_input.cpp`, two unused status
    constants in `kernel_objects.cpp`;
  - left as they are: members used only in NRD / Streamline builds (`rt_scene.h`,
    `vulkan_streamline.h`), and Vulkan's `-Wmissing-field-initializers` on `{sType}` initialisers.
    The project's warning set does not enable either.

**What a Linux build gets:**
- the Vulkan backend, DXC 1.8 (shader model ≤ 6.8, so no SER) and SDL audio;
- no DLSS, FSR, XeSS or NRD, because the pinned SDKs ship Windows binaries only;
- no NRC or NTC.

The full game executable needs the player's recompiled code, so it is built only on a machine with
the game data. No Linux machine with the game was available (owner, 2026-12-13).

**Limits:**
- The cloud container's network refuses GitHub archive URLs. The coordinator therefore placed the
  three Vulkan trees from the pinned commits with `git fetch` + `git archive`, which do not match
  the pinned zip hashes.
- A `git fetch` fallback in `fetch_sdks.py` is an open item.
