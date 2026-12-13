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
