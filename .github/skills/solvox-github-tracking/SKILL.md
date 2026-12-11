---
name: solvox-github-tracking
description: Solvox GitHub Milestone, Issue, Label, and Cross-Pillar Handoff workflow for session orientation, just-in-time milestone issues, PR-to-issue linking, and cross-discipline contract handoffs in daleondev/Solvox.
---

# Solvox GitHub Tracking Skill

Standard GitHub Milestone, Issue, Label, and Cross-Pillar Handoff workflow for `daleondev/Solvox`.

> **Relationship to `solvox-gitflow`:** Use `solvox-github-tracking` for execution-state tracking (session orientation, milestones, issues, labels, cross-pillar handoffs) and `solvox-gitflow` for Git/PR mechanics (branches, commits, PRs, GraphQL review threads, merges, tagged releases).

> **Execution Ownership:** Pillar Leads (`tools: ['task', 'read', 'search']`) never run `gh` shell commands directly. They delegate read/write `gh` work via `task` to the shell-capable specialist in their pillar (`Software Developer`, `PCB Layouter`, or `CAD Drafter`), or return a ready-to-file issue/handoff draft to the human PM.

---

## 1. Source-of-Truth Separation

- **`docs/PROJECT_SPEC.md`** (plus `docs/protocol_spec.md`, `docs/desktop_api_spec.md`, and `docs/jetson_bringup.md`) is the **sole source of truth** for architecture, invariants, interfaces, deliverables, and exit criteria.
- **GitHub Milestones and Issues** track **execution state only** (what is open, blocked, in progress, or closed). Never duplicate specification tables, invariants, or full exit-criteria lists inside issue bodies—cite the authoritative `docs/PROJECT_SPEC.md` section instead.

---

## 2. Canonical Label Taxonomy

Preserve GitHub's default labels and maintain these 6 Solvox labels idempotently (`gh label create --force`):

| Label | Color | Meaning |
| :--- | :--- | :--- |
| `pillar:software` | `#1D76DB` | Owned by Software Pillar (`src/`, `yocto/meta-solvox/`, `tools/`, `scripts/`, `CMake*`, and software specifications). |
| `pillar:hardware` | `#D93F0B` | Owned by Hardware Pillar (`hardware/`, `docs/jetson_bringup.md`, and KiCad 4-layer carrier PCB). |
| `pillar:construction` | `#0E8A16` | Owned by Construction Pillar (`mechanical/`, Fusion 360 / 3D-printed CAD). |
| `handoff:cross-pillar` | `#5319E7` | Cross-pillar handoff or contract change request requiring human PM coordination. |
| `contract` | `#FBCA04` | Modifies a versioned cross-module or cross-pillar contract (`docs/PROJECT_SPEC.md` §4 / §8.3). |
| `blocked:hardware` | `#B60205` | Waiting on physical hardware access, PCB fab, 3D print, or bench measurement. |

Bootstrap idempotently; `--color` values omit the `#`:

```bash
gh label create "pillar:software" --description "Owned by Software Pillar" --color 1D76DB --force --repo daleondev/Solvox
gh label create "pillar:hardware" --description "Owned by Hardware Pillar" --color D93F0B --force --repo daleondev/Solvox
gh label create "pillar:construction" --description "Owned by Construction Pillar" --color 0E8A16 --force --repo daleondev/Solvox
gh label create "handoff:cross-pillar" --description "Cross-pillar handoff or contract change request requiring human PM coordination" --color 5319E7 --force --repo daleondev/Solvox
gh label create "contract" --description "Modifies a versioned cross-module or cross-pillar contract (docs/PROJECT_SPEC.md §4 / §8.3)" --color FBCA04 --force --repo daleondev/Solvox
gh label create "blocked:hardware" --description "Waiting on physical hardware access, PCB fab, 3D print, or bench measurement" --color B60205 --force --repo daleondev/Solvox
```

---

## 3. Session Orientation (Start of Every Session)

At the start of a work session, orient against live execution state before scoping new work:

```bash
# Active open milestones
gh api 'repos/daleondev/Solvox/milestones?state=open' \
  --jq '.[] | "#\(.number) \(.title) (open: \(.open_issues), closed: \(.closed_issues))"'

# All open issues (or filter by pillar / handoff)
gh issue list --repo daleondev/Solvox --state open --limit 50
gh issue list --repo daleondev/Solvox --state open --label "pillar:software"
gh issue list --repo daleondev/Solvox --state open --label "handoff:cross-pillar"
```

---

## 4. Just-in-Time Milestone & Issue Lifecycle

- **Milestones (`M1`–`M12`):** All 12 high-level milestones mirror `docs/PROJECT_SPEC.md` §7. The canonical title format is `M<N>: <Title>` (for example, `M1: Foundation & Tooling`) so idempotent lookups match live GitHub milestones. Keep milestone descriptions concise and pointing to `docs/PROJECT_SPEC.md` §7.
- **Just-in-Time Issues (Living Architecture Policy §8):**
  - Create actionable work-package issues **only for the currently active milestone**.
  - **Never pre-populate issues for future milestones**—internal implementation plans evolve as earlier milestones complete.
  - Check existing issues before creating new ones to remain idempotent (`gh issue list --state all --milestone "<title>" --repo daleondev/Solvox`).
- **Issue Format:**
  - Title: `[M<N>] <concise work package>`
  - Milestone: matching `M<N>: ...` milestone
  - Labels: owning `pillar:*` label(s), plus `contract` and/or `blocked:hardware` when applicable
  - Body template:

```markdown
## Scope
One- or two-sentence execution summary of this work package.

## Specification References (Source of Truth)
- `docs/PROJECT_SPEC.md` §7 (Milestone <N> — Exit Criteria ...)
- Additional contract/plan reference if applicable

## Completion Action
- Link closing PR with `Closes #<this-issue>` (or record hardware measurement path).
```

- **Closing a Milestone:** Close a GitHub Milestone only when all its issues are closed **and** every exit criterion in `docs/PROJECT_SPEC.md` §7 is satisfied by a named CI job, `ctest` label, or recorded measurement:

```bash
gh api -X PATCH repos/daleondev/Solvox/milestones/<MILESTONE_NUMBER> -f state=closed
```

---

## 5. PR-to-Issue Linking & State Transitions

- Every feature/fix PR that tracks an open issue must include `Closes #<id>` or `Refs #<id>` in the PR body:
  - `Closes #<ISSUE_NUMBER>` when the PR completes the work package.
  - `Refs #<ISSUE_NUMBER>` when the PR delivers partial progress toward a multi-PR work package.
- The repository default branch is `develop`, so `Closes #<id>` auto-closes the issue when the linked PR merges to `develop`.
- Add or remove `blocked:hardware` as physical hardware/fab/print dependencies begin or clear:

```bash
gh issue edit <ISSUE_NUMBER> --add-label "blocked:hardware" --repo daleondev/Solvox
gh issue edit <ISSUE_NUMBER> --remove-label "blocked:hardware" --repo daleondev/Solvox
```

---

## 6. Cross-Pillar Handoff Protocol

Pillar Leads never delegate across pillars. Whenever work in one pillar requires creating or revising a cross-discipline contract (`docs/PROJECT_SPEC.md` §4.5 & §8.3):

1. **Stop consumer modifications** on the stale contract.
2. **Create a handoff issue** (or present the ready-to-file request to the human PM when running in a read-only Lead context) with:
   - Title: `[Handoff] <Producer> -> <Consumer>: <contract artifact & change>`
   - Labels: `handoff:cross-pillar`, `contract`, plus both producer and consumer `pillar:*` labels
   - Milestone: the **active milestone**. Assign the dependent milestone only when the human PM explicitly schedules the handoff there; this is the sole allowed exception to the active-milestone-only JIT rule.
   - Body containing:
     - Affected exact `docs/PROJECT_SPEC.md` §4.5 contract path(s): `hardware/contracts/pinout_contract.md`; `hardware/exports/carrier_pcb.step` + `carrier_pcb_outline.dxf`; or `mechanical/contracts/kinematics_contract.json` + `mechanical/exports/*.stl` / `solvox_rig.step`; plus the required version bump (`docs/PROJECT_SPEC.md` §8.3)
     - Producer deliverables + same-PR `docs/PROJECT_SPEC.md` & §8.4 update
     - Downstream consumer tasks unblocked once the producer PR merges
3. **Human PM coordinates** the producer Pillar Lead to execute the contract-first PR (`Closes #<HANDOFF_ISSUE>`).
4. Once merged, the consumer Pillar Lead resumes work against the bumped contract revision.
