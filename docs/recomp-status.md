# Recompilation status (burn-down)

Base `default_unpacked.xex` (SHA-256 E56BC008...DEDAA). Fork `Sbreland18/XenonRecomp` branch `condemned2`.
Counts from `tools/recomp.ps1`, `switch_report.py`, `find_missed_tables.py`, `find_split_functions.py`,
measured on the dev PC (RTX 5090 box, 24 logical cores).

| Fork | Functions | Unsupported | Switch errors | Missed tables | Splits | `// ERROR` | Undecodable | Library |
|---|---|---|---|---|---|---|---|---|
| 7bcf82c (from `condemned`) | — analysis never ended | | | | | | | |
| 71405e8 bc below base | 40,264 | 10 (dcbst 4, frsqrte 2, bdnzt 2, vslo128 2) | 62 (1 table) | 1 | 17 | 119 | 82 | — |
| bc462b8 + 4 instructions | 40,264 | 0 | 62 | 1 → added | 17 | 119 | 82 | — |
| eceb758 dead `b` gaps | 40,214 | 0 | 0 | 0 | 4 | 10 | 82 | 0 errors / 0 warnings, 18 s |
| 31319e0 rlwimi. + short gaps | 40,207 | 0 | 0 | 0 | 0 | 0 | 82 | (lost 3 vtable thunks) |
| **c67a8d4 gaps with a branch kept** | **40,210** | **0** | **0** | **0** | **0** | **0** | 82 | **0 errors / 0 warnings, 19 s** |

The 82 undecodable words start at 0x828C8FB0: data after the import thunks, not code.

## Fork changes for Condemned 2 (all generic)
1. **71405e8** A conditional branch below the function base leaves the function (endless analysis of the
   no-`.pdata` zlib region 0x82559110-0x8255B5A0: `bgt cr6` at 0x8255A894). `SearchBlock` gets an address
   for the conditional bclr/bcctr fallthrough.
2. **bc462b8** `dcbst` (no-op), `frsqrte`, `bdnzt` (tests the BI bit), `vslo128` (shares `vslo`).
3. **eceb758** A gap made only of unconditional non-link `b` between reachable blocks is dead code inside
   the function (unoptimised zlib, switch epilogues): fixed 13 splits and the bctr 0x8271376C table.
4. **31319e0** `rlwimi.` sets cr0 (0x821370DC feeds `bne cr0`). A gap of <= 2 instructions that an earlier
   `b` jumps over is dead (unreachable `li r3,0` before a shared `blr`, 4 functions).
5. **c67a8d4** That short gap must hold no branch: paired this-adjust thunks (`addi r3,r3,-N; b f`,
   reached only through vtables at 0x825A5198, 0x82640D48, 0x8276BA80) stay their own functions.
6. **27e7a30** (Phase 2) Jump tables switch on the register's low 32 bits. `rlwinm` computes
   `rotl64(x | x << 32)` & mask, so the upper half can be set; with `switch (u64)` and
   `default: __builtin_unreachable()` clang jumped off the table (sub_8222F860 at 0x8222F88C, the
   first-run Video Options "Continue").

## Audit: code addresses stored in data (`tools/find_data_code_refs.py`)
192 distinct hits (first run included .reloc; the tool now skips it): 150 `.rdata` exception scope
records (`count, begin, end, handler, target`: begin/end/target land mid-function at __try/__except
boundaries; handlers are already function starts), 10 import-thunk records after `bctr` in the thunk area,
1 coincidental `.data` value, 1 BINKDATA table value, 30 `.reloc` coincidences. **No absorbed entry point.**
Phase 1 note: `__C_specific_handler` must resume at the scope-table target addresses (mid-function labels).
