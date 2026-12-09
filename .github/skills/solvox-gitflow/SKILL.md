---
name: solvox-gitflow
description: Solvox GitFlow workflow for branch creation, conventional commits with Copilot co-authorship, opening PRs to develop, inspecting/replying/resolving Copilot Code Review threads via GraphQL, merging with cleanup, and cutting tagged releases to main in daleondev/Solvox.
---

# Solvox GitFlow Skill

Standard Git and GitHub CLI (`gh`) workflow for `daleondev/Solvox`.

## Repository & Ruleset Context

- **Repository:** `daleondev/Solvox`
- **Default integration branch:** `develop`
- **Production branch:** `main`
- **Active rulesets:**
  - Direct pushes to `main` and `develop` are blocked.
  - All changes require a Pull Request with `required_review_thread_resolution` enabled (every review thread must be resolved before merge).
  - Non-draft PRs automatically trigger **Copilot Code Review (Lite)**.
  - `main` enforces **`enforce-release-to-main`** (only `release/*` branches may be merged into `main`).
  - Release tags matching `v*` are protected against force-push and deletion.

---

## 1. Creating a Feature / Fix Branch

Always branch from an up-to-date `develop`:

```bash
git checkout develop && git pull --ff-only origin develop && git checkout -b feature/<name>
```

For bug fixes, use `fix/<name>`:

```bash
git checkout develop && git pull --ff-only origin develop && git checkout -b fix/<name>
```

---

## 2. Staging & Committing

1. Stage **explicit file paths** — never blindly run `git add -A` so local IDE noise (e.g., `.vscode/settings.json`) is excluded:

   ```bash
   git status
   git add <path/to/file1> <path/to/file2>
   ```

2. Use conventional commit prefixes (`feat:`, `fix:`, `docs:`, `chore:`, `ci:`, `test:`) and **always** append the Copilot co-author trailer:

   ```bash
   git commit -m "$(cat <<'EOF'
   feat(scope): short imperative summary

   Optional body explaining what and why.

   Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>
   EOF
   )"
   ```

---

## 3. Pushing & Opening a PR to `develop`

Push the branch with upstream tracking and open a non-draft PR targeting `develop`:

```bash
git push -u origin <branch>
gh pr create \
  --base develop \
  --head <branch> \
  --title "feat(scope): short summary" \
  --body "## Summary
- Bullet list of changes

## Verification
- Build/test/lint commands executed"
```

> **Note:** Copilot Code Review (Lite) runs automatically on non-draft PRs. Wait for the review to complete and check all review threads before merging.

---

## 4. Inspecting, Addressing, Replying to, and Resolving Review Threads

### Fetch all review threads on PR `<PR_NUMBER>`

```bash
gh api graphql \
  -F owner='daleondev' \
  -F repo='Solvox' \
  -F pr=<PR_NUMBER> \
  -f query='
query($owner: String!, $repo: String!, $pr: Int!) {
  repository(owner: $owner, name: $repo) {
    pullRequest(number: $pr) {
      reviewThreads(first: 50) {
        nodes {
          id
          isResolved
          path
          line
          comments(first: 20) {
            nodes {
              databaseId
              author { login }
              body
            }
          }
        }
      }
    }
  }
}'
```

### Triage and fix

For each unresolved thread (`isResolved == false`):

- **Genuine issue:** Implement the fix, verify builds/tests/linters, commit (with the `Co-authored-by` trailer), and push to the same branch (`git push`).
- **False positive / intentional design:** Verify against `docs/PROJECT_SPEC.md` and `.github/copilot-instructions.md` and prepare a concise, factual rationale.

### Reply to each review thread

Cite the fix commit SHA (for fixes) or explain the rationale (for false positives):

```bash
gh api graphql \
  -F threadId='<REVIEW_THREAD_ID>' \
  -F body='Fixed in <COMMIT_SHA> — <brief description of fix>.' \
  -f query='
mutation($threadId: ID!, $body: String!) {
  addPullRequestReviewThreadReply(input: {
    pullRequestReviewThreadId: $threadId
    body: $body
  }) {
    comment { id url }
  }
}'
```

### Resolve each review thread

Because `required_review_thread_resolution` is enforced, every addressed thread must be explicitly resolved:

```bash
gh api graphql \
  -F threadId='<REVIEW_THREAD_ID>' \
  -f query='
mutation($threadId: ID!) {
  resolveReviewThread(input: { threadId: $threadId }) {
    thread { id isResolved }
  }
}'
```

Re-run the `reviewThreads` query to confirm zero unresolved threads remain.

---

## 5. Merging & Local Cleanup

Once CI checks pass and all review threads are resolved, merge using the repository merge-commit convention and delete the remote branch:

```bash
gh pr merge <PR_NUMBER> --merge --delete-branch
```

Then return to `develop`, fast-forward, and remove the local feature branch if still present:

```bash
git checkout develop && git pull --ff-only origin develop
git branch -d <branch> 2>/dev/null || true
```

---

## 6. Cutting a Tagged Release to `main`

`main` is protected by `enforce-release-to-main`, so releases must come from a `release/vX.Y.Z` branch:

1. Create the release branch from an up-to-date `develop`:

   ```bash
   git checkout develop && git pull --ff-only origin develop
   git checkout -b release/vX.Y.Z
   ```

2. Apply any final release metadata/changelog bumps (commit with the `Co-authored-by` trailer if changed).

3. Create an annotated release tag and push both the branch and the tag (note `v*` tags are protected once pushed):

   ```bash
   git tag -a vX.Y.Z -m "Release vX.Y.Z"
   git push -u origin release/vX.Y.Z
   git push origin vX.Y.Z
   ```

4. Open the release PR targeting `main`:

   ```bash
   gh pr create \
     --base main \
     --head release/vX.Y.Z \
     --title "Release vX.Y.Z" \
     --body "Release vX.Y.Z from develop."
   ```

5. Address/resolve any review threads, wait for required checks, and merge into `main`:

   ```bash
   gh pr merge <RELEASE_PR_NUMBER> --merge
   ```

6. If release-only fixes were committed on `release/vX.Y.Z`, back-merge into `develop` via PR:

   ```bash
   gh pr create \
     --base develop \
     --head release/vX.Y.Z \
     --title "chore: back-merge release/vX.Y.Z into develop" \
     --body "Back-merge release fixes from release/vX.Y.Z into develop."
   ```

   Merge that PR with `gh pr merge <BACKMERGE_PR_NUMBER> --merge --delete-branch`, then sync local `develop`:

   ```bash
   git checkout develop && git pull --ff-only origin develop
   ```
