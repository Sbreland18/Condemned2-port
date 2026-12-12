# Project notes

CLAUDE.md is the master spec. This file keeps local decisions the spec doesn't spell out.

## Origin
Scaffolded from `Sbreland18/Condemned-port` @ 8a6058c without `patches/`, `docs/`, `recomp/generated/`,
`source/`, `tools/config.toml` and `tools/switch_tables.toml` (spec §3). Targets renamed `Condemned*` →
`Condemned2*`, macros `CONDEMNED_*` → `CONDEMNED2_*`. `patches/` is globbed by CMake and starts empty
(only `patches_anchor.cpp`).

## Forks
`tools/XenonRecomp` → `Sbreland18/XenonRecomp` branch `condemned2` (created from `condemned` @ 7bcf82c).
`tools/XenosRecomp` → `Sbreland18/XenosRecomp` branch `condemned2` (created from `condemned` @ b7693eb).

## Game data
Downloaded dump lives in `source\god\` on the dev PC (`C:\Users\sbrel\Documents\Condemned 2`). Never committed.

## Phase 0 target
Base `default.xex` (no Title Update supplied).

## Build trees after ee2f38a (indirect_call.h in the recomp PCH)
CMake rewrote `Condemned2Recomp.dir/cmake_pch.hxx` without changing its mtime, so an existing
build tree reused the stale PCH and rebuilt 0 of the generated TUs. After pulling ee2f38a or later,
touch that file or reconfigure into a fresh tree (this includes the launcher's build folder). Later
edits to `indirect_call.h` are tracked by the PCH's own dependency file.
