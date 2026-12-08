# Documentation Reorganization Design

## Intent

Give `engine` and `game_1` concise agent entry points and a navigable,
source-accurate documentation system without changing gameplay, engine
behavior, or milestone completion status.

## Goals

- Keep the engine reusable and gameplay-agnostic; keep game rules and content
  in `game_1`.
- Leave only essential agent instructions and human entry points at the
  repository roots; retain engine `PLAN.md` and `TODO.md` as status trackers.
- Group detailed references, development/audit material, decisions, QA,
  designs, and archives by responsibility.
- Preserve useful decisions, audit evidence, completed plans, and test
  checklists while making historical or proposed material unmistakable.
- Correct stale claims against current source and distinguish implemented,
  proposed, requested, and unverified behavior.
- Keep both repositories' Graphify guidance in their concise `AGENTS.md`.

## Non-goals and constraints

- No gameplay or engine feature changes and no source changes.
- Do not change project milestone or task completion status merely because
  documents move or are reorganized.
- Do not overwrite or discard pre-existing uncommitted changes, including the
  engine audit files, game decision additions, or deleted `need.md`.
- Do not turn historical design proposals into approved game rules.
- Do not claim manual testing that has not been performed.
- Move documents to their new homes without compatibility stubs at old paths;
  update every in-repository link instead. Markdown paths are not a public API,
  and stubs would preserve root clutter and create duplicate navigation.

## Approaches

1. **Minimal moves:** retain the current root files, add indexes, and shorten
   `AGENTS.md`. This minimizes link changes but leaves mixed-purpose and
   transient documents at the roots.
2. **Curated documentation structure (selected):** keep root instructions and
   entry points concise, group detailed documents under `docs/` by purpose,
   archive completed or dated handoffs, and update links and indexes. This
   directly addresses root clutter while preserving project knowledge.
3. **Archive-only cleanup:** move all non-agent root files into one archive.
   This reduces root clutter but fails to make active references and decisions
   easy to find.

## Proposed structure

### Engine

- Root: `AGENTS.md`, new `README.md`, `PLAN.md`, `TODO.md`.
- `docs/README.md`: documentation index and navigation by task.
- `docs/architecture/ARCHITECTURE.md`: authoritative engine ownership and
  public API boundary (move current root architecture document).
- `docs/development/IMPLEMENTATION_GUIDE.md`: scope-limited audit findings and
  verification procedures (move existing guide, retaining evidence and
  clearly labeling unresolved findings).
- `docs/decisions/ENGINE_DECISIONS.md`: recorded answers and the status of each
  requested behavior (move `QUESTIONS.md`; answers are not claims of
  implementation).

### Game

- Root: concise `AGENTS.md` and project `README.md`.
- `docs/README.md`: the sole detailed documentation index.
- `docs/architecture/ARCHITECTURE.md`.
- `docs/project/ROADMAP.md`, `TODO.md`, and `CHANGELOG.md` (status text and
  checkboxes retained unless a factual description must be corrected).
- `docs/reference/DATA_SCHEMAS.md`, `ENGINE_API.md`, and `TUNING.md`.
- Existing `docs/design/` proposals remain there, prominently labeled where
  they differ from current code or recorded user decisions.
- `docs/decisions/DECISIONS.md`: answered user questions, with implementation
  state separated from intent.
- `docs/development/IMPLEMENTATION_GUIDE.md`: detailed milestone workflow,
  reconciled with current code and later handoff evidence.
- `docs/qa/MANUAL_TESTS.md`: move `TEST.md`; unperformed checks remain open.
- `docs/archive/`: completed rooms redesign record, superseded UI options, and
  dated implementation handoff, preserving their historical context.

## Source-of-truth rules

- Source and tests establish what is implemented; architecture/reference docs
  describe that behavior.
- User answers in the decision registers establish intent, not implementation.
- Roadmaps and TODOs establish planned work and verification status, not proof
  that code exists.
- Design documents remain proposals unless separately approved.
- Where a current implementation differs from an earlier request, record both
  without silently changing code or presenting either as resolved.
- Graphify's current `.graphifyignore` files exclude Markdown. Refresh its
  existing code graphs after this audit because their reports identify older
  source revisions; do not change Graphify configuration.

## Unresolved matters

- Some older game decisions say enemy skills and battle saves are not to be
  implemented, while current code and the recent handoff describe partial
  implementations. Preserve this discrepancy as an explicit intent-versus-code
  note; do not infer a new design decision.
- Promotion-related fields and code exist although older design text frames
  promotions as deferred. Describe present code accurately and mark broader
  progression design as unsettled.
- Manual visual/playthrough checks remain unverified.
