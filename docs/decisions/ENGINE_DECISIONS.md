# Engine audit: questions for the next session

These are decisions, not statements that the engine currently implements the
proposed behavior. See the [implementation audit](../development/IMPLEMENTATION_GUIDE.md)
for evidence, priorities, and reproducers. No production fixes were made
during this audit.

## Current implementation status

These are source-audit findings, not new decisions. Requirements below record
user intent; implementation status records the inspected code separately.
The [implementation audit](../development/IMPLEMENTATION_GUIDE.md) describes
the evidence and test limits in more detail.

| # | Current implementation status |
|---|---|
| 1 | **Implemented:** `screenToTile` inverses zoom and render scale. Camera round-trip regressions pass in Debug and Release. |
| 2 | **Implemented:** fractional `tileToScreen` inputs follow the same logical rotation as integer inputs. Rotation regressions pass. |
| 3 | **Implemented:** finite zoom values clamp to 0.25–4.0; finite render scale clamps to a positive minimum; invalid dimensions and non-finite transform inputs are rejected without corrupting camera state. `camera-input-validation` covers these policies. |
| 4 | **Implemented:** callback-requested push/pop/replace operations are deferred and drained iteratively at safe points; callback exceptions propagate. The existing API has no `clear` operation, so none was added. Regression cases cover transitions from `onEnter` and `render`; broader lifecycle exception testing remains open. |
| 5 | **Implemented in source:** only one active `App` is allowed, failed startup rolls back initialized resources, and scenes are destroyed before their services. Dedicated startup-failure injection and real-window shutdown checks remain open. |
| 6 | **Implemented:** fixed steps must be finite and positive; catch-up updates are bounded and excess time is discarded with the fractional remainder preserved. The invalid-step regression passes. |
| 7 | **Implemented:** file notifications use a quiet-period debounce, coalesce changes to their final state, and log filesystem failures. Debounce and remove/recreate regressions pass. |
| 8 | **Implemented for finite maps:** orthogonal/isometric tile, object, group and image layers; external TSX; CSV/base64 with zlib/gzip; properties and GID transforms are supported. Unsupported or malformed data fails explicitly. Infinite maps remain deferred. Loader tests pass in Debug and Release. |
| 9 | **Implemented in source:** consuming applications configure role paths/sizes; role loads are transactional; reload preserves old manager-owned fonts until `clear`; failures are logged and can be retried explicitly. |
| 10 | **Implemented:** focus loss clears held keys/buttons and emits per-frame key and mouse-button release events. The regression checks multiple held mouse buttons. Multi-window and gamepad polling remain out of scope. |
| 11 | **Implemented:** disabled selection advances, all-disabled groups have no selection, and lifetime tokens let groups prune destroyed or moved controls. Callers must still rebuild after changing container membership. The regression passes. |
| 12 | **Implemented and verified:** the game Debug build consumes the build-tree package, and the game Release build consumes the refreshed install-tree package. Both consumer builds and test suites pass on Windows x64/MSVC. |
| 13 | **Partially complete:** the highest-priority camera, lifecycle and resource findings have been addressed and automated suites now cover the key regressions. This remains a risk-focused audit; full UI/rendering review, real-device visual checks and a broader playtest are not complete. |

1. **Camera space:** Should `screenToTile` always accept the same screen space
   returned by `tileToScreen`, including both zoom and render scale? The public
   comments describe a full transform, but callers should be checked for any
   compensating transforms before changing it.

A: sorry. i am not sure what u mean. issue could be that when zooming in. the pixel on screen could not the the same tile? in any case, if you find any potential issue, please fix it.

2. **Rotated interpolation:** The floating-point `tileToScreen` overload
   explicitly documents that it does not rotate. Should fractional positions be
   logical, unrotated map coordinates like the integer overload, or should that
   overload instead be renamed/documented as already-rotated coordinates?

A: please, choose the best approach. the cleanest and most flexible one. u know more about game engines than me.

3. **Camera limits:** What should happen for zero, negative, infinite, or NaN
   zoom, dimensions, and render scale: reject with an error, clamp, or preserve
   existing permissive behavior? Which call sites depend on current behavior?

A: i am not sure on which call sites depend on current behaviour... infinite zoom out (or in. Almost infinite) could be good for transition animations, but i am not sure. So please, decide on ur own

4. **Scene transitions:** May `onEnter`, `onExit`, and `render` request stack
   mutations? If so, when must they take effect and what is the exact order of
   lifecycle callbacks? What should happen when a callback throws?

Answer 4:

Please compare the previous proposal with your own findings and choose the cleanest, safest, and most maintainable design.

My preferences are:

- Scene callbacks (onEnter, onExit, handleInput, update, and render) may request scene transitions.
- Transitions must always be deferred. Never modify the scene stack while a callback is executing.
- Process queued transitions at clearly defined points in the game loop, never in the middle of rendering or updating.
- Use push, pop, replace, and clear if supported by the existing architecture.

Lifecycle behavior:

- push: Keep the previous scene in the stack. Do not call its onExit just because another scene was pushed over it. Call onEnter on the new scene.
- pop: Call onExit on the scene being removed, then remove it. Resume the previous scene without calling onEnter again.
- replace: Call onExit on the current scene, remove it, then call onEnter on the replacement.
- clear: Call onExit on every scene, from top to bottom, before removing them.

Do not introduce unnecessary lifecycle callbacks unless genuinely needed.

If a callback throws an exception, do not silently swallow it or continue processing transitions. Propagate the error to the application-level exception handler. Treat lifecycle failures, especially onExit failures, as fatal because the scene stack may be in an inconsistent state.

Transitions requested from onEnter must also be deferred and processed iteratively, never recursively. Prevent infinite transition loops.

Please inspect the actual implementation and choose the safest exception and rollback behavior rather than assuming rollback is always possible.

5. **Application lifetime:** Is exactly one live `App` required, and can it be
   constructed again after shutdown or a failed startup? May scene destructors
   access `App` services or fonts during shutdown?

Answer 5:

Allow only one active App instance at a time, but allow another App instance to be constructed after the previous one has been completely shut down, including after a failed startup.

Make startup and shutdown safe and deterministic. If startup fails halfway through, release everything that was successfully initialized.

Scene destructors must not access App services, fonts, renderer resources, or other systems that may already have been destroyed.

Ensure scenes are destroyed before the services and resources they depend on.

Please inspect the existing ownership and initialization order and implement the safest approach.

6. **Fixed timestep:** Should invalid step values be rejected at construction,
   and is a maximum update count per frame or dropped simulation time desired?
   `Timer::tick()` already caps individual frame deltas at 0.05 seconds.

Answer 6:

Yes. Reject invalid fixed timestep values at construction or initialization. The timestep must be finite and strictly greater than zero.

Use a bounded fixed-update loop to prevent the game from getting stuck trying to catch up when performance drops.

Keep the existing 0.05-second maximum frame delta unless there is a concrete reason to change it.

Set a reasonable maximum number of fixed updates per frame. If the limit is reached, discard excess accumulated simulation time while preserving the fractional remainder needed for interpolation.

Avoid unbounded catch-up loops and document the behavior clearly.

7. **File watching:** Is the documented quiet-period debounce intended, or is
   throttling notifications sufficient? For add/remove/recreate during the
   quiet period, should events be coalesced, and how should errors be surfaced?

Answer 7:

Use the documented quiet-period debounce rather than simple throttling.

When multiple filesystem events affect the same file during the debounce period, coalesce them into one final notification representing the file's resulting state.

Handle add, modify, remove, and recreate sequences correctly. For example, if a file is removed and recreated during the quiet period, the final result should be treated as an added or changed file, not simply removed.

Filesystem errors should be reported clearly through the existing logging or error-reporting system. They must not crash the application or silently disappear.

Keep the implementation simple and deterministic.

8. **Tiled support:** Which Tiled formats are required: infinite/chunked maps,
   base64/compressed layers, grouped/image layers, escaped or multiline TSX
   attributes, Tiled `class` fields, tile transforms, and relative image paths?
   Should unsupported formats fail explicitly instead of returning partial data?

Answer 8:

Prioritize reliable support for the Tiled features commonly needed by this engine and its isometric tactical RPG.

Required support:

- Finite maps.
- Orthogonal and isometric map orientations where compatible with the renderer.
- Tile layers and object layers.
- External TSX tilesets.
- CSV and base64-encoded tile data, including common compression formats.
- Group layers.
- Image layers if supported by the existing map architecture.
- Relative image and tileset paths.
- Escaped and multiline XML attributes.
- Tiled class fields and custom properties.
- Tile transformations and flipping.

Infinite/chunked maps are not currently a priority unless the existing architecture already supports them cleanly.

Unsupported or malformed formats must fail explicitly with useful error messages. Never silently return partially loaded map data and pretend loading succeeded.

Inspect the existing parser and its dependencies before deciding what can be supported safely.

9. **Fonts:** Should the consumer supply paths and role sizes instead of the
   built-in `assets/fonts/PixeloidSans.ttf`? Should partially failed role loads
   be retried automatically, and who owns cached font references across reload?

Answer 9:

Yes. The engine should allow the consuming game to provide its own font paths and font role sizes instead of depending on a hardcoded assets/fonts/PixeloidSans.ttf.

Keep the font system configurable and reusable by different games.

If loading any required font role fails, report the failure clearly. Do not silently leave the font system partially initialized.

Do not retry failed loads automatically every frame. Allow an explicit reload or retry when appropriate.

Cached font references must have clear ownership and remain valid while in use. Reloading fonts must not invalidate references that are still being used.

Inspect the existing FontManager and Font ownership model before deciding whether shared ownership or another approach is most appropriate.

10. **Input focus:** On focus loss should all held keys/buttons be cleared and
    release events emitted? Is support needed for multiple windows or gamepads
    beyond the current key vocabulary?

Answer 10:

When the application loses window focus, clear all held keyboard and mouse button states and generate the appropriate release events so that inputs cannot remain stuck.

When focus returns, inputs should start from a clean state.

For now, prioritize reliable single-window keyboard and mouse support, including the existing gamepad/input vocabulary where already implemented.

Multiple simultaneous windows and advanced multi-gamepad management are not current priorities. Keep the architecture extensible enough to support them later without unnecessarily complicating the current implementation.

11. **Focus ownership:** Must a `FocusGroup` survive item-container mutation,
    or should callers be required to rebuild it whenever items move or die?
    Should disabling the selected control automatically move selection?

Answer 11:

Prioritize safety and predictable behavior over automatically tracking arbitrary container mutations.

A FocusGroup should not retain invalid references when controls are moved, removed, or destroyed.

Require callers to rebuild or update the FocusGroup when its underlying controls change, unless the existing architecture already provides a safe and reliable way to track those changes.

If the currently selected control becomes disabled, automatically move focus to the next available enabled control.

If no enabled controls remain, the FocusGroup should have no selection and must handle that state safely.

Avoid dangling pointers and undefined behavior.

12. **Distribution:** Is install-tree `find_package(TRPGEngine)` a supported
    product today, or is the build-tree game integration the only supported
    workflow? Which platforms beyond Windows/MSVC are expected?

Answer 12:

For now, prioritize the existing Windows x64 / MSVC development and build workflow used by the game project.

However, maintain the engine as a genuinely reusable standalone C++ library, not something tightly coupled to game_1.

Keep the CMake structure clean and avoid hardcoded paths or game-specific dependencies.

Inspect the current CMake configuration and determine whether install-tree find_package(TRPGEngine) support is already implemented or can be added cleanly. If practical, support it; otherwise, document build-tree integration as the currently supported workflow.

Do not introduce unnecessary cross-platform complexity yet. Keep the architecture portable where reasonably possible, but Windows x64 / MSVC is the current target platform.

13. **Audit continuation:** Should the next pass prioritize the documented
    lifetime and camera reproducers, full UI/rendering inspection, or a broader
    integration/playtest campaign? None of those was completed exhaustively.

Answer 13:

Prioritize the next audit in this order:

1. Fix and verify the documented lifetime and camera issues first. These are potentially serious correctness problems.
2. Perform a thorough inspection of UI, rendering, resource ownership, and scene lifecycle behavior.
3. Run a broader integration and playtesting campaign after the critical issues have been addressed.

Do not make assumptions about unverified behavior. Use concrete reproducers and tests wherever possible.

For every issue found, explain its severity, root cause, and recommended fix. Fix confirmed bugs rather than merely documenting them.

Avoid unrelated refactoring and unnecessary architectural changes. Preserve existing functionality unless there is a clear reason to change it.
