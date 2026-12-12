# Recompilation status (burn-down)

Base `default_unpacked.xex` (SHA-256 E56BC008...DEDAA).

| Date | Step | Functions | Unsupported instr. | Switch errors | Missed tables | Split functions | `// ERROR` lines | Undecodable | Lib errors / warnings |
|---|---|---|---|---|---|---|---|---|---|
| 2026-12-11 | XenonAnalyse: 455 switch tables | | | | | | | | |
| 2026-12-11 | First recompile hung in analysis (fork 7bcf82c) | — | — | — | — | — | — | — | — |
| 2026-12-11 | Fork 71405e8 (bc below base leaves the function), no setjmp/longjmp | 40,264 (0 `sub_0`) | 10 (dcbst ×4, frsqrte ×2, bdnzt ×2, vslo128 ×2) | 62 (1 table, bctr 0x8271376C) | 1 (0x8275535C) | 17 | 119 | 82 (from 0x828C8FB0, data after the import thunks) | not built |

## The hang (fixed in the fork)
The gap pass analysed 0x8255A948, inside a 9.3 KB region with no `.pdata` (0x82559110-0x8255B5A0, just
before `__savegprlr_14`). Its `bgt cr6,0x8255A808` (0x8255A894) branches below the function base;
the conditional-branch path pushed that block again on every pass (2.8 M blocks after 50 M steps).
