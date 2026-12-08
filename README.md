# TRPG Engine

`engine` is a reusable C++20 library for runtime, rendering, input, UI
primitives, and data tooling. It is gameplay-agnostic; game rules and content
belong in `game_1`.

## Build

From this directory, run `tools\build_debug.bat` or
`tools\build_release.bat`. When configuring the engine as the top-level CMake
project, run `ctest --test-dir build -C Debug --output-on-failure`.

## Documentation

- [Documentation index](docs/README.md)
- [Architecture and public API boundary](docs/architecture/ARCHITECTURE.md)
- [Implementation audit and verification guide](docs/development/IMPLEMENTATION_GUIDE.md)
- [Engine decisions and user requirements](docs/decisions/ENGINE_DECISIONS.md)
- [Development plan](PLAN.md) and [checklist](TODO.md)
