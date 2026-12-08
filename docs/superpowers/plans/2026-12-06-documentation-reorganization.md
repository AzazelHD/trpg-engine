# Documentation Reorganization Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** Reorganize root documentation in `engine` and `game_1` into a concise, accurate, cross-linked documentation system.

**Architecture:** Keep concise agent instructions and project entry points at the roots. Group detailed references, decisions, development material, QA, and archives under each repository's `docs/`. Update factual descriptions from source without changing source behavior, milestones, or task completion status.

**Tech Stack:** Markdown, Git, Graphify CLI (`graphify update .`), Windows CMD/MSVC repository workflow (no build required for docs-only edits).

**Spec:** `docs/superpowers/specs/2026-12-06-documentation-reorganization-design.md`

## Global Constraints

- No gameplay or engine feature changes and no source changes.
- Do not change project milestone or task completion status merely because documents move or are reorganized.
- Do not overwrite or discard pre-existing uncommitted changes, including the engine audit files, game decision additions, or deleted `need.md`.
- Do not turn historical design proposals into approved game rules.
- Do not claim manual testing that has not been performed.
- Move documents without compatibility stubs at old paths; update every in-repository link instead.
- Graphify's current `.graphifyignore` files exclude Markdown. Refresh existing code graphs after the audit because their reports identify older source revisions; do not change Graphify configuration.

## Review Focus

- Existing internal links may break or resolve to the wrong relative path after moves; run a repository-wide Markdown-link check after each move batch.
- Statements of user intent may be mistaken for implemented behavior; preserve separate labels for requested, implemented, proposed, and unverified.
- Existing TODO and roadmap checkboxes may be unintentionally changed during factual editing; compare their status markers before and after.
- Existing manual QA checks may be mistaken for completed testing; preserve open status unless evidence proves otherwise.
- Graphify may capture generated docs or config accidentally; verify Markdown remains excluded and no Graphify configuration changes.

---

### Task 1: Engine documentation layout

**Files:**
- Move: `engine\ARCHITECTURE.md` → `engine\docs\architecture\ARCHITECTURE.md`
- Move: `engine\IMPLEMENTATION_GUIDE.md` → `engine\docs\development\IMPLEMENTATION_GUIDE.md`
- Move: `engine\QUESTIONS.md` → `engine\docs\decisions\ENGINE_DECISIONS.md`
- Create: `engine\README.md`
- Create: `engine\docs\README.md`
- Modify: `engine\AGENTS.md`, `engine\PLAN.md`

- [ ] **Step 1: Create an engine README and docs index** that describe the engine boundary and link to architecture, development audit, decision register, and the root status trackers.
- [ ] **Step 2: Move the three detailed engine root documents** to their assigned `docs/` locations; preserve the contents while updating local references.
- [ ] **Step 3: Rewrite engine `AGENTS.md` as concise instructions** covering purpose/boundary, public-header/source-registration rules, C++20 and `/W4 /WX`, build/test commands, Graphify refresh conditions, and when to consult README, architecture, development, decisions, PLAN, and TODO.
- [ ] **Step 4: Remove duplicated architecture detail from engine `PLAN.md` only where it duplicates the new architecture reference.** Preserve every status marker and correct the nonexistent `game_1/PLAN.md` reference to the current game roadmap.
- [ ] **Step 5: Confirm no engine-document links inside this repository still point at the old root paths.**

### Task 2: Engine implementation and decision accuracy

**Files:**
- Modify: `engine\docs\architecture\ARCHITECTURE.md`
- Modify: `engine\docs\development\IMPLEMENTATION_GUIDE.md`
- Create: `engine\docs\decisions\ENGINE_DECISIONS.md` (from moved `QUESTIONS.md`)
- Modify: `engine\docs\README.md`

- [ ] **Step 1: Record each answered engine question as a user requirement** and label current implementation status separately; do not present desired changes as implemented.
- [ ] **Step 2: Reconcile the audit guide with source and the current CMake configuration.** Retain verified defects and open risks, describe the existing audit test executable and opt-in cases accurately, and distinguish source evidence from reproduced behavior.
- [ ] **Step 3: Update the architecture's test and packaging sections** to match registered CMake targets and current build/install exports; retain known gaps without claiming unverified coverage.
- [ ] **Step 4: Confirm the decision index links to each detailed document and the engine README exposes the index.**

### Task 3: Game documentation layout

**Files:**
- Move: `game_1\docs\ARCHITECTURE.md` → `game_1\docs\architecture\ARCHITECTURE.md`
- Move: `game_1\docs\ROADMAP.md`, `TODO.md`, `CHANGELOG.md` → `game_1\docs\project\`
- Move: `game_1\docs\DATA_SCHEMAS.md`, `ENGINE_API.md`, `TUNING.md` → `game_1\docs\reference\`
- Move: `game_1\IMPLEMENTATION_GUIDE.md` → `game_1\docs\development\IMPLEMENTATION_GUIDE.md`
- Move: `game_1\QUESTIONS.md` → `game_1\docs\decisions\DECISIONS.md`
- Move: `game_1\TEST.md` → `game_1\docs\qa\MANUAL_TESTS.md`
- Move: `game_1\ROOMS_UI_PLAN.md` → `game_1\docs\archive\rooms-ui\ROOMS_UI_IMPLEMENTATION.md`
- Move: `game_1\UI_DESIGN_OPTIONS.md` → `game_1\docs\archive\design\UI_DESIGN_OPTIONS.md`
- Move: `game_1\CONTINUE_TOMORROW.md` → `game_1\docs\archive\handoffs\2026-12-06-implementation-handoff.md`
- Create: `game_1\docs\README.md`
- Modify: `game_1\README.md`, `game_1\AGENTS.md`, `game_1\docs\reference\ENGINE_API.md`
- Preserve existing `game_1\docs\design\` and `game_1\docs\archive\` records.

- [ ] **Step 1: Create the game docs index** organized by architecture, project status, reference, design proposals, decisions, development, QA, and archive.
- [ ] **Step 2: Move the existing root and flat `docs/` files** to the locations above, preserving completed plans, user answers, checklists, and dated handoff details.
- [ ] **Step 3: Update relative links in moved documents** and replace references to old root paths (`TEST.md`, `QUESTIONS.md`, `ROOMS_UI_PLAN.md`, `UI_DESIGN_OPTIONS.md`, and `CONTINUE_TOMORROW.md`) with their new locations.
- [ ] **Step 4: Update cross-repository engine links** in game README, AGENTS, and ENGINE_API to the moved engine architecture path.
- [ ] **Step 5: Shorten game `README.md`** to purpose, build entry point, docs index link, and user-data warning; remove the now-obsolete migration table and duplicate index.
- [ ] **Step 6: Verify all manual-test checkboxes and project status markers are unchanged by relocation.**

### Task 4: Game source accuracy and responsibility boundaries

**Files:**
- Modify: `game_1\AGENTS.md`
- Modify: `game_1\docs\architecture\ARCHITECTURE.md`
- Modify: `game_1\docs\project\ROADMAP.md`
- Modify: `game_1\docs\project\TODO.md`
- Modify: `game_1\docs\project\CHANGELOG.md`
- Modify: `game_1\docs\reference\DATA_SCHEMAS.md`
- Modify: `game_1\docs\reference\ENGINE_API.md`
- Modify: `game_1\docs\design\UNIT_PROGRESSION.md`, `RACES.md`, `FRAMED_LAYOUT.md`, `BATTLE_HUD_V2.md`
- Modify: `game_1\docs\development\IMPLEMENTATION_GUIDE.md`
- Modify: `game_1\docs\decisions\DECISIONS.md`

- [ ] **Step 1: Reconcile module ownership and state-flow text** against current game source; retain the engine/game boundary and distinguish architecture from implementation detail.
- [ ] **Step 2: Correct outdated status descriptions** for enemy skill planning/playback, battle-save serialization versus player-facing save/resume, turn previews, active-skill progression/promotion fields, and audio backend/asset status. Use source as implementation evidence and retain incomplete interactive checks as unverified.
- [ ] **Step 3: Reframe progression and race documents as proposals** wherever their shared-pool, race roster, aptitude, or promotion claims differ from current code or recorded user intent. Link to the decision register; do not silently make proposals authoritative.
- [ ] **Step 4: Preserve user answers verbatim in substance but label intent separately from code status.** Explicitly record unresolved intent/code conflicts for enemy skills, battle saves, and promotions without choosing new rules.
- [ ] **Step 5: Update stale roadmap/TODO descriptions and links** without changing completion checkboxes or claiming new manual verification.
- [ ] **Step 6: Review the changelog for duplicate or superseded current-state claims.** Keep historical entries but make the latest summary consistent with current source.

### Task 5: Concise agent instructions and Graphify guidance

**Files:**
- Modify: `engine\AGENTS.md`
- Modify: `game_1\AGENTS.md`
- Modify: `engine\README.md`, `engine\docs\README.md`
- Modify: `game_1\README.md`, `game_1\docs\README.md`

- [ ] **Step 1: Check both AGENTS files** for concise purpose/boundary, critical constraints, essential build/testing workflow, and explicit "consult this document when" navigation.
- [ ] **Step 2: Add Graphify guidance to both AGENTS files**: update the graph after significant source/architectural changes using `graphify update .`; note that prose is excluded and documentation-only wording changes do not need regeneration.
- [ ] **Step 3: Ensure README/index links are non-duplicative** and every detailed document has one clear owner.
- [ ] **Step 4: Preserve game tool-specific instruction-file references** while removing duplicated long-form conventions and architecture material from AGENTS.

### Task 6: Documentation and graph verification

**Files:**
- Verify: all Markdown files in `engine` and `game_1`
- Update generated outputs: `engine\graphify-out\`, `game_1\graphify-out\`

- [ ] **Step 1: Run a Markdown-link checker** against both repositories; verify relative file links and anchors after all moves. Fix only references affected by this task.
- [ ] **Step 2: Search for old filenames and root-relative documentation references** (`ARCHITECTURE.md`, `QUESTIONS.md`, `IMPLEMENTATION_GUIDE.md`, `TEST.md`, `ROOMS_UI_PLAN.md`, `UI_DESIGN_OPTIONS.md`, and `CONTINUE_TOMORROW.md`) and confirm remaining matches are intentional historical mentions.
- [ ] **Step 3: Compare status markers** in engine PLAN/TODO and game roadmap/TODO/archive against the pre-change baseline; ensure no task became complete solely due to the documentation reorganization.
- [ ] **Step 4: Run `graphify update .` from each repository root.** Confirm `.graphifyignore` still excludes Markdown and no Graphify configuration changed.
- [ ] **Step 5: Inspect `git diff --check`, both repository diffs, and Git status.** Confirm there are no source changes, no lost user edits, and the pre-existing deleted `game_1\need.md` remains untouched.

## Self-review

- **Spec coverage:** Root cleanup and indexes are covered by Tasks 1, 3, and 5; factual review by Tasks 2 and 4; link, status, and Graphify checks by Task 6.
- **Unresolved claims:** The engine behavior answers and game intent/code conflicts are recorded without changing implementation or inventing decisions.
- **Status safety:** Tasks 1, 3, 4, and 6 explicitly preserve all completion markers unless the source audit proves a current factual description needs correction; no status markers are to be changed.
- **Verification:** This is documentation-only, so no C++ build or test run is required. Link, diff, status-marker, and Graphify checks are required.
- **Proportion:** Tasks are grouped by repository and shared verification; implementation steps do not prescribe gameplay behavior or duplicate source documentation.
