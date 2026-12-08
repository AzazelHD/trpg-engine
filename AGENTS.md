# Engine Agent Instructions

## Purpose and boundary

`engine` is a reusable, gameplay-agnostic C++20 library. Game rules, scenes,
and content belong in `game_1`; do not add game-specific dependencies to the
engine. Public headers must not expose SDL types.

## Critical rules

- Supported public API is under `include/engine/`; implementation under
  `src/engine/` is private.
- Register each engine source explicitly in `CMakeLists.txt`; do not use
  source globbing.
- Keep public headers self-contained and compatible with the real C++20
  toolchain. Build with `/W4 /WX`.
- Preserve the existing engine/game boundary and document public API
  migrations.

## Build and verification

From the engine root, use `tools\build_debug.bat` and
`tools\build_release.bat` for Debug and Release respectively; choose the
configuration needed for the change rather than automatically building both.
Run `ctest --test-dir build -C Debug
--output-on-failure` when the engine is configured as the top-level CMake
project. After source or public-header changes, rebuild the engine and its
`game_1` consumer. Sync changed headers under `install/include/engine/` only
when using the install flow.

Avoid redundant builds, including in autopilot mode: batch related edits, use
incremental builds and the smallest relevant test selection, and reuse results
when the tested files and build inputs have not changed. Do not restart a
running build; wait for its result. Run another build or broader suite only
when subsequent changes or a specific verification need justify it. Report
checks that were not performed.

## Documentation navigation

- [README.md](README.md) — project entry point and build overview.
- [docs/README.md](docs/README.md) — documentation index.
- Consult [architecture](docs/architecture/ARCHITECTURE.md) for ownership,
  public API, and packaging contracts.
- Consult [development audit](docs/development/IMPLEMENTATION_GUIDE.md) for
  audit evidence, risks, and verification procedures.
- Consult [decisions](docs/decisions/ENGINE_DECISIONS.md) for user
  requirements and unresolved intent; do not treat requirements as implemented
  behavior.
- Consult [PLAN.md](PLAN.md) for milestone status and remaining work, and
  [TODO.md](TODO.md) for task checklists. Do not change completion status
  without the required implementation and verification.

Refresh Graphify with `graphify update .` after significant source,
architectural, or documentation-structure changes; trivial wording changes do
not require regeneration. Markdown remains excluded from the graph, so this
refresh updates the code graph rather than indexing prose. Do not change
Graphify configuration solely to include documentation.
