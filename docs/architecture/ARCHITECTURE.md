# TRPG Engine Architecture

## Purpose

`engine` is a reusable static library that provides runtime loop, rendering, input, UI primitives, and map/data support for multiple games.

The engine must stay gameplay-agnostic. Game-specific rules, scene behavior, AI, and content logic belong to `game_1`.

## High-Level Layering

1. Runtime and loop: `core/`
2. Input and math: `input/`, `math/`
3. Rendering and effects: `renderer/`, `effects/`
4. Animation: `animation/`
5. Scene stack and flow: `scene/`, `statemachine/`
6. UI primitives and layout: `ui/`
7. Data and hot reload: `data/`, `assets/`

## Component Responsibilities

### Core (`include/engine/core`)

- `App`: owns SDL lifetime, `Window`, main loop, and scene stack dispatch.
- `Window`: manages native window and renderer initialization/presentation.
- `Timer`: frame timing source.
- `Log`: runtime logging and diagnostics wrappers.

### Input (`include/engine/input`)

- `Input`: singleton polling SDL events and exposing keyboard and mouse-button
  state. Focus loss clears held inputs and emits per-frame release events.
- `KeyCode`, `GamepadCode`: stable game-facing key vocabulary.

### Math (`include/engine/math`)

- `Vec2`, `Rect`: shared numeric geometry types.
- `MathUtils`: interpolation, clamps, distance helpers, and utility transforms.

### Rendering (`include/engine/renderer`)

- `Renderer`: SDL abstraction for drawing, text, textures, and logical/native pass boundaries. `drawTexture()` accepts a per-draw RGB tint and `BlendMode{None, Blend, Add, Mod}` override for recolours/effects. Text rendering and measurement share resolution-aware font scaling through a common scale calculation, keeping layout measurements consistent with rendered text. Text APIs accept an optional scale factor (default `1.0f`) for dynamic font-size changes while preserving the existing default sizing behavior.
- `Camera`: tile/screen transforms, follow/tracking, zoom, rotation, and clamping (`clampToBounds`, `getPanAxes` for which axes can pan).
- `Texture`, `Font`, `FontManager`: texture/font asset interfaces.
- `SpriteBatch`: queued sprite draw submission utility; forwards a per-command tint/blend through to `Renderer::drawTexture()`.
- `TileLayer`: tile-layer rendering helper.
- `DebugRenderer`: optional debug draw support.
- `Color`, `FColor`: 8-bit and float RGBA color types shared by every renderer/UI API.
- `Aligment.h`: `HorizontalAlign` / `VerticalAlign` enums (filename spelling is historical).

Camera margin migration: `setMapBoundsMargin` now takes `Vec2f` screen pixels
and `getMapBoundsMargin` returns `Vec2f`. Replace a scalar margin `p` with
`Vec2f{p, p}` to retain the previous symmetric behavior; the axes can now be
configured independently.

Font loading migration: replace `FontManager::loadAll(renderer)` with
`FontManager::loadAll(renderer, configuration)`. Supply one path and point size
per `FontRole` through `FontConfiguration`; the engine no longer assumes a
game-owned font asset path. Use `reload(renderer, configuration)` for an
explicit retry or replacement.

`Camera::screenToTile` applies the inverse zoom and render scale. Non-finite or
out-of-range transforms log a warning and return `{0, 0}` because the existing
public API has no failure-result type.

### Scene and state flow (`include/engine/scene`, `include/engine/statemachine`)

- `Scene`: base lifecycle contract (`onEnter`, `handleInput`, `update`, `render`, `onExit`).
- `StateMachine<T>`: push/pop/replace stack; mutations are deferred during
  callbacks and processed iteratively at safe points after input/update. A
  transition requested during rendering waits for the next input/update safe
  point. Requests from `onEnter`/`onExit` are queued rather than applied
  recursively. See the [implementation audit](../development/IMPLEMENTATION_GUIDE.md)
  for remaining lifecycle and exception-test limits.

### UI primitives and layout (`include/engine/ui`)

- Widgets: `Button`, `Slider`, `TextLabel`, `MenuPanel`.
- Settings/menu controls: `ButtonControl`, `SliderControl`, `ValueControl`, all
  implementing `IRowControl` (an `IFocusable` that can measure its width and
  render into an arbitrary rect, so heterogeneous rows share one focus list).
- `UIAnimation` / `UIAnimationTrack`: minimal start/update/isFinished animation
  interface plus a track that owns and updates running animations.
- Focus and layout: `FocusGroup` (wrap toggle via `setWrap`), `IFocusable`, `HorizontalLayout`, `VerticalLayout`, `Insets`.
- Text layout: `TextWrap` (word-wrap text to a max width); `TextBlock`
  (measure, anchor, and draw a stacked block of wrapped text rows — composed
  on `TextWrap` + `VerticalLayout`, with nine-way anchor semantics where
  content grows away from the anchored edge).

### Data and content (`include/engine/data`)

- `TileMapData`: runtime map schema for tilesets/layers/objects/properties.
- `TiledJsonLoader`: parser from Tiled JSON (`.tmj`) into runtime map data.
- `PropertyId`, `PropertyRegistry`, `TileClass`: map metadata and classification conventions.

### Hot reload (`include/engine/assets`)

- `FileWatcher`: polled filesystem watcher with debounce.
- `HotReloadBus`: thread-safe asset change event bus.

### Effects (`include/engine/effects`)

- `ScreenTransition`: shared scene transition animation helper.

### Animation (`include/engine/animation`)

- `Tween<T>`: single-value interpolation over a fixed duration with a
  MathUtils easing function. Works for scalars and `Vec2<T>`.
- `AnimationState`: playback-behavior interface (enter/update/exit/finished).
- `TimedState`: concrete one-shot state that plays one duration then reports
  finished — the exit-time leaf for timed effects; exposes eased `progress()`.
- `Animator`: Unity-style named-state machine — trigger and exit-time
  transitions between states. Gameplay-agnostic; the game decides when to
  `play()`/`trigger()`, how states sample sprites, and what facing to use
  (`IsoDirection` in `MathUtils`). Movable, so it can live in STL containers.

### Tests (`tests/`)

- `engine_tests` (`tests/TiledJsonLoaderTests.cpp`): framework-free executable
  covering `TiledJsonLoader` and property decoding, with fixtures in
  `tests/data/`. Built only when the engine is the top-level CMake project and
  registered with CTest.
- `engine_audit_tests` (`tests/EngineAuditTests.cpp`): focused baseline checks
  for camera transforms and input, scene transitions, focus lifetime, file
  watching, and fixed-step validation. CTest registers the baseline and named
  regression cases. Together with `engine_tests`, these provide focused
  regression coverage, not exhaustive engine validation.

## Runtime Flow

1. Consumer constructs `App` with scene factory.
2. `App` creates `Window` and renderer wrapper.
3. Main loop:
   - process input/events
   - fixed-step `update(dt)`
   - interpolated `render(alpha)`
4. Scene stack dispatches to active scene.

## Public API Boundary

Only headers under `include/engine` are supported integration points.

Rules:

- Game code should not include SDL headers directly for normal runtime usage.
- Engine implementation details in `src/engine` are internal and may change.
- Any breaking change in `include/engine` should be accompanied by migration notes.

## Build and Packaging Contract

- Build target: `engine` (static library).
- Export alias: `TRPG::engine`.
- CMake generates both build-tree and install-tree target exports and the
  `TRPGEngineConfig.cmake` package configuration for `find_package(TRPGEngine)`.
  The configuration declares dependencies on SDL3, SDL3_image, SDL3_mixer,
  SDL3_ttf, and nlohmann_json. SDL3 and SDL3_image are public link
  dependencies; the remaining three are private link dependencies.
- The game Debug build verifies build-tree consumption; the game Release build
  verifies install-tree consumption. Repeat both consumer checks after public
  API or packaging changes.

## Current Known Gaps

1. Automated coverage is focused on loader behavior and selected audit
   regressions; it is not a substitute for broad UI/rendering review or
   real-device visual testing.
2. Hot reload integration depends on consumer-side wiring patterns.
3. Some debug/release behavior expectations rely on convention and should be
   codified by tests.
