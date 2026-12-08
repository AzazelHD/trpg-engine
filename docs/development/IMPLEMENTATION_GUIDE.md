# Engine audit and implementation handoff

## Status and scope

This guide records a risk-focused audit, **not an exhaustive review** of every
branch, public header, platform, GPU backend, or game interaction. Confirmed
defects from the original audit have since been addressed; the dated findings
below are retained as historical evidence and must not be read as current
behavior. See the [engine decisions](../decisions/ENGINE_DECISIONS.md) for the
current implementation status and unresolved verification work.

Reviewed: project/module and CMake configuration; application/window lifetime,
fixed loop, state stack, input polling; camera transforms and representative
rendering/resource ownership; file watcher and hot-reload bus; loader layer and
tileset paths; representative animation, transition, focus and menu behavior.
Not fully reviewed: all renderer drawing operations, all UI widgets/layout edge
cases, all animation paths, loader schemas/fixtures, all public header
self-containment, install-tree consumption, concurrency, and real-device visual
behavior. No exhaustive playthrough or sanitizer run was performed.

## Evidence conventions

- **Source evidence** identifies behavior visible in the reviewed
  implementation; it does not by itself prove a runtime failure.
- **Reproduced behavior** is tied to a named executable test and observed
  result below.
- **Open risk** means a plausible failure mode that has not been reproduced.
  Do not promote it to a confirmed defect without a focused test.

## Historical audit build results and reproducers

When the engine is the top-level CMake project, CTest registers the loader
suite and focused cases from `tests/EngineAuditTests.cpp`. At the original
documentation audit, before the implementation work, the existing Debug
binaries reported `PASS - 113/113 checks` for `engine_tests`, passed the audit
baseline, and failed the four reproducers below:

```cmd
build\Debug\engine_audit_tests.exe camera-zoom
build\Debug\engine_audit_tests.exe camera-scale
build\Debug\engine_audit_tests.exe rotation-270
build\Debug\engine_audit_tests.exe watcher-debounce
```

`camera-zoom` and
`camera-scale` are two conditions of the same inverse-transform defect.
`rotation-270` establishes a separate inverse-rotation defect on a rectangular
map. `watcher-debounce` establishes that the documented quiet period is not
observed on the first detected modification. Its test creates a uniquely named
temporary directory, adjusts only its own file timestamp, and removes that
file and directory. Once a defect is fixed, register its regression case with
CTest; do not make a passing assertion that merely codifies the broken result.
Run cases individually so shell exit status does not hide earlier failures.
These results describe the pre-implementation Debug binaries only. Current
build and regression results are maintained in the decision status table.

## Current automated verification

On 2026-12-07, the engine Debug and Release builds completed and their CTest
suites passed 14/14 in each configuration. This includes the camera transform
and input-validation regressions, deferred scene transitions, focus lifetime,
file-watcher debounce/coalescing, input focus loss, and fixed-step validation.
The game consumer also built and passed CTest 7/7 in Debug (build-tree package)
and Release (installed package). These automated checks do not replace the
real-device visual and broader playtesting work listed below.

## Historical findings from the pre-implementation audit

The priority sections below preserve the original source evidence and proposed
investigation sequence. They are historical, not a list of current defects.
Use the decision status table for the implemented behavior and remaining gaps.

## Priority 1: lifetime and startup safety (source evidence, impact unverified)

**Evidence:** `src/engine/core/App.cpp` calls `TTF_Quit()` and `SDL_Quit()` in
the destructor body; owned scene stack and window members are destroyed only
after that body. `src/engine/core/Window.cpp` destroys its SDL renderer in the
destructor body, whereas its `Renderer` member's destructor runs later;
`Renderer::~Renderer()` destroys its logical target texture. SDL may itself
destroy child resources during renderer teardown, so the exact symptoms and
validity of later destroys must be verified against the installed SDL version,
not assumed. Scenes may also own textures/fonts. The global service pointers
are cleared before scene destruction. Constructor failures after SDL/TTF init
can bypass `App::~App`, and failures after publishing service pointers can
leave dangling pointers. `Window` constructor itself explicitly cleans up some
failed creation paths.

**Implementation sequence:**

1. Decide singleton/reentrancy and service-availability contracts (questions
   4-5). Inspect `App.h` member declaration order and all game scene destructors.
2. Add isolated-process tests with SDL's dummy video driver if it supports the
   required renderer/vsync; otherwise use a normal test window. Probe a scene
   destructor that records SDL/TTF initialization and service availability.
   Inject exceptions via window configuration and scene factories, including
   null-return and throw, then verify globals and subsystem initialization
   return to their prior state. Avoid affecting other users' SDL processes.
3. Establish SDL ownership precisely, including renderer-owned textures and
   external `Texture`/`Font` objects; verify SDL documentation and use a
   sanitizer/debug runtime where available. Do not double-destroy SDL handles.
4. Implement deterministic teardown: destroy scenes while their dependencies
   are valid, release scene and font resources before SDL/TTF shutdown, release
   logical target before raw renderer/window, then clear globals at the
   documented point. Prefer RAII guards for constructor failure and subsystems.
5. Verify failed startup, ordinary shutdown, repeated startup/shutdown, and
   callbacks that inspect services. Run engine/game Debug and Release builds
   and a real-window smoke test. Update public lifecycle/migration notes if
   contracts change.

## Priority 2: camera transform correctness (reproduced)

**Evidence:** `Camera::tileToScreen(Vec2i)` computes
`(iso - offset) * (zoom * renderScale)`. `screenToTile` calls `safeInv` but
that helper returns the nonzero input rather than its reciprocal, so it
multiplies by the combined scale. `Camera::unrotateTile(R270)` is not the
inverse of `rotateTile(R270)`; on a 20x12 map logical `(7,4)` rotates to
`(4,12)` and unrotates to `(-1,15)`.

1. Inventory all engine and game callers of `screenToTile`, zoom,
   render-scale and rotation; identify compensating conversions before changing
   behavior. Keep the coordinate-space convention explicit.
2. Run the three red reproducers above. Add table-driven cases for all four
   rotations, rectangular and square maps, nonzero offsets, zoom below/above
   one, render scale, and tile centers. Independently calculate expected logical
   tiles, rather than deriving both sides from one faulty helper.
3. Correct the inverse transform and R270 inverse, using a clear policy for
   invalid/near-zero scale rather than silently producing nonsense. Verify
   `safeInv`'s other callers before modifying the helper globally.
4. Resolve question 2 before changing the floating-point overload: its header
   explicitly says it does not rotate, even though its comment also describes
   extending the integer projection. Search game movement/render paths for
   pre-rotation. Test fractional positions at tile endpoints and halfway for
   each rotation if semantics change.
5. Register passing reproducers in CTest; test actual picking, unit movement,
   targeting, camera bounds and pixel-aligned drawing in game. Record migration
   notes for any semantic public API changes.

## Priority 3: file-watcher debounce and filesystem errors (one reproduced)

**Evidence:** `FileWatcher::isDebounceReady` compares against the last
*notification*, not the last detected change. A newly modified watched file
can notify immediately, reproduced by `watcher-debounce`. Directory enumeration
and `exists` error handling can treat inaccessible paths or incomplete
snapshots as removals; directory iterator increments can throw. The latter
failure modes are source risks, not experimentally confirmed here.

1. Decide quiet-period semantics, add/remove coalescing, error reporting,
   symlinks, and watched-directory behavior (question 7).
2. Test continuous writes with deterministic timestamps and controlled polling;
   include a change immediately before the old deadline, deletion/recreation,
   multiple files with independent deadlines, callback reentrancy, and error
   paths. Use a controllable clock if necessary; avoid flaky wall-clock sleeps.
3. Track observed state and last-change time separately from last-emitted
   state, per file. Only emit once stable for the agreed interval; preserve
   pending changes until emitted. Keep snapshot changes atomic on enumeration
   errors and surface failures through a documented channel.
4. Test unwatched/cleared entries and destruction; check whether clients depend
   on throttle behavior before migration. Register the fixed reproducer.

## Priority 4: scene stack lifecycle and fixed-step policy (source risks)

`StateMachine::update` and `handleInput` defer changes, but `onEnter` runs
before its new state is pushed, and `onExit` runs while its old state is still
top. A callback that directly mutates the stack may change ordering or recurse;
render is not guarded. `update` does not guard reentrant update or restore its
flag on exceptions. These are risks pending a supported-callback contract.

1. Specify the ordering/ownership/exception contract for push, pop, replace,
   nested lifecycle callbacks, input, update, and render.
2. Write small recording states that request mutations from each callback.
   Assert exact event ordering, current state, object lifetime and exception
   recovery, including operations queued while pending operations are applied.
3. Implement a safe operation queue and callback guard only after the tests
   define semantics. Avoid invalidating an iterated pending vector, destroying
   a currently executing state, and accidental infinite self-enqueue loops.
4. Test invalid `App` fixed steps in an isolated process with a timeout.
   Zero/negative steps can prevent the accumulator loop from terminating;
   reject or otherwise handle nonfinite and nonpositive values explicitly.
   `Timer` caps frame deltas to 0.05 s, but tiny valid steps can still create
   many updates. Decide catch-up policy separately from input handling.

## Priority 5: loader data integrity and font ownership (source risks)

The loader uses a temporary map and commits only on success, which protects
the output from ordinary parse failures. `parseLayer` treats any non-object
layer type as tile data and accepts missing data; it does not validate tile
count against layer dimensions. TSX uses a line-based attribute extractor;
support for valid XML variants and modern class metadata needs fixtures before
being declared broken. Unsupported Tiled features and semantics require a
product decision.

1. Document the accepted Tiled subset and add representative `.tmj`/`.tsx`
   fixtures under `tests/data`, including malformed data, unsupported features,
   XML quoting/escaping/multiline and Tiled versions actually exported by game.
2. For unsupported inputs prefer descriptive failures rather than silently
   loading partial maps, if that matches compatibility requirements. Validate
   dimensions and lengths with overflow-safe arithmetic and retain transactional
   output behavior. Consider a proper XML parser only after checking existing
   dependencies and agreeing supported formats.
3. `FontManager::loadAll` hardcodes a relative game-specific font path and sets
   `m_loaded` even when individual loads fail; failures are logged. Define
   configurable role resources and retry/ownership behavior, then test missing
   assets, partial failures, retries, `clear`, and stable font lifetimes.

## Further review backlog

- Input: inject focus-loss and key/button events to check stuck input and
  invalid button values; define single vs multi-window behavior.
- UI: test `FocusGroup` with disabled controls, mutation and pointer lifetime;
  review rendering state restoration, layout clipping, scrolling, and callbacks.
- Animation/effects: test reentrancy and ownership of animation callbacks,
  timing endpoints, zero/negative dt, and transition render state.
- Rendering: inspect every resource lifetime, resize/letterbox path, blend and
  scale state, atlas bounds and culling. Smoke-test high DPI, resizing, fullscreen,
  fractional camera motion and SDL renderer backends on actual hardware.
- Packaging: build a small consumer via both build-tree and install-tree
  `find_package`, compile each public header with actual toolchain flags, and
  verify transitive dependencies and Debug/Release installation separately.
- Input, rendering, state machine and watcher have far less automated coverage
  than the loader; add behavior-focused tests as contracts are defined.

## Remaining review and verification

- UI/rendering: review layout clipping, scrolling, callbacks, render-state
  restoration, resource lifetime, high-DPI/fullscreen behavior and real-device
  backends; automated focus lifetime coverage does not replace visual checks.
- Packaging: build-tree and install-tree consumers passed through the game
  Debug and Release presets; repeat these checks after future public API changes.
- Broader game playtesting and a sanitizer run have not been completed.

## Verification commands

Use the repository's VS environment wrapper within the same CMD process:

```cmd
call tools\vsenv.bat cmake --build build --config Debug --parallel 4
ctest --test-dir build -C Debug --output-on-failure
call tools\vsenv.bat cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

The camera, state-transition, focus, watcher, input and fixed-step regression
cases are registered with CTest and should pass. When modifying engine source
or headers, also rebuild the game consumer in both configurations and perform
relevant manual tests. Do not tick repository milestone checklists until their
actual scope is complete and verified.
