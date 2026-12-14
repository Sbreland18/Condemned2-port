# Phase 6 wrap-up: Linux & Steam Deck

Details, commands and results are in `docs/phase6-linux.md`.

| CLAUDE.md §10 item | State | Where |
|---|---|---|
| Cross-platform XEX unpacker (`tools/xex_unpack.py`) | Done. Pure Python, no dependencies, byte-identical to XexTool's `-e u -c u` (SHA-256 E56BC008…). ctests `xex_unpack_aes` and `xex_unpack_matches_xextool` (77 without game data) | milestone 1 |
| Linux host layer (threads, files, memfd guest memory, crash handler) | Builds clean on Linux. Guest paths now join per component and look names up case-insensitively (`vfs_mods` passed on Linux after the fix). Not run with the game | milestones 2–3 |
| SDL audio, SDL Vulkan surface | Built on Linux (`sdl_output.cpp`, Vulkan backend with Vulkan-Headers / volk / VMA) | milestone 3 |
| Present-wait pacing | Done. The Vulkan log says "FIFO (VSync), paced by present wait". The VSync latency comparison with D3D12 is open: VSync did not cap in scripted runs on this PC | milestone 2 section "Present wait" |
| Steam Deck preset | Done. Auto on the Deck APU or `SteamDeck=1`. Off Windows it draws at native 1280x800, because there is no FSR build for Linux | milestone 4 |
| Linux upscalers | Not available: the pinned SDKs ship Windows binaries only | milestone 5 |
| NRD without `dxc.exe` | Done: SPIR-V-only NRD built with XenosRecomp's `dxc-linux` (through an `LD_LIBRARY_PATH` wrapper); needs CMake 3.30+ (NRD's own minimum), otherwise left out with a message | milestone 4 |
| HDR on Linux | Done in code (HDR10 when the compositor offers it). Untested on hardware | milestone 5 |
| Vulkan frame generation | Not available: same Windows-only SDKs | milestone 5 |
| macOS | Not attempted | milestone 5 |
| `fetch_sdks.py` on Linux | Fixed: `\` archive names, per-SDK errors, a summary, Windows-only CUDA skipped | milestone 3 |

**Verified:**
- Windows (RTX 5090): every commit built with 0 warnings on `build\main` and `build\host`; ctest
  host 13/13, main 21/21.
- Linux (the coordinator's cloud container, Ubuntu 24.04.5, clang 18.1.3): host-only build with the
  Vulkan backend, 664 targets, 0 errors, 0 warnings, ctest 12 passed and 1 skipped (no game data).

**Not done, and why:**
- **A Linux or Steam Deck game run.** The owner has no Linux machine with the game and no Deck
  (2026-12-13), and WSL is not installed.
- **The Linux / Deck runtime is unproven beyond builds and unit tests:** threads, memfd guest
  memory, signals, SDL audio, the Vulkan swap chain under gamescope, HDR.
- **Linux upscalers and Vulkan frame generation:** need Linux builds of SDKs that ship Windows
  binaries only.
- **macOS:** no Mac, and MoltenVK has no transform feedback.
- **`fetch_sdks.py` fallback to `git fetch`** where GitHub archive URLs are blocked: open item.
- **SM 6.10 developer driver** (LinAlg self-test): deferred by the owner.

**Questions for the owner:**
1. If you get a Linux PC or a Steam Deck with the game, a first run there is the main thing left
   from this phase. Should I write a step-by-step test script for it?
2. Phase 7 (the launcher) is starting now, as you asked. Tags, releases, hosting the download page,
   code signing and the Steam shortcut test still need you.
