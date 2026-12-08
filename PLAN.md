# TRPG Engine - Development Plan

## Mission

Maintain a reusable static library (`engine`) that provides runtime, rendering, input, UI primitives, and content-loading utilities with no game-specific logic.

## Scope

This plan covers only `engine/`:

- Public API: `include/engine/`
- Private implementation: `src/engine/`
- Build and package contracts: `CMakeLists.txt`, install/export targets

Gameplay and content behavior belongs to `game_1/` and is tracked in the
game_1 [roadmap](../game_1/docs/project/ROADMAP.md).

## Current Architecture Ownership

See the engine [architecture reference](docs/architecture/ARCHITECTURE.md)
for authoritative module ownership and public API responsibilities.

## Milestone Status

1. Build and package contract: done
2. Core runtime and input: done
3. Renderer/camera pipeline: done
4. Scene stack and UI primitives: done
5. Tiled data pipeline and hot-reload foundation: done
6. Animation primitives (`Tween`, `Animator` FSM): done
7. Text and layout helpers (`TextBlock` anchored stack): done
8. Resolution-aware dynamic text scaling: implemented; build and visual behavior verified
9. Remaining integration validation: in progress

## Remaining Work

1. Validate full save-reload loop for map edits against a live consumer scene.
2. Keep public headers stable while game-side systems evolve.

Completed verification:

- Focused tests for `TiledJsonLoader` and property decoding edge cases.
- Release-stripping expectations for debug and logging paths.
  - `Log.h`: all `LOG_*` macros collapse to `((void)0)` when MSVC `_DEBUG` is undefined (Release), so call-site arguments are never evaluated.
  - `DebugRenderer`: bodies are `#ifndef NDEBUG`-scoped with Release no-op definitions and `[[maybe_unused]]` parameters; the public header drops storage; all public methods remain defined so consumers link in both configurations.
  - Debug and Release builds verified clean at `/W4 /WX`; `engine_tests` verified in both configurations.

## Verification Checklist

- Debug and Release both build as a static library
- Install/export config is consumable through `find_package(TRPGEngine)`
- Logical/native render pass behavior remains deterministic
- Scene transitions and UI controls remain input-safe
- Content load failures degrade safely with clear logs
- `engine_tests` passes in Debug and Release (loader + property decode edge cases)
- Text rendering and measurement use consistent resolution-aware scaling
- Default text scale preserves existing sizing behavior; custom scale values support dynamic font-size changes

## Non-Negotiables

- No game headers or gameplay concepts in engine source
- Public API remains under `include/engine/` only
- Game code interacts through engine abstractions, not SDL types directly
- Changes to public contracts require explicit migration notes
