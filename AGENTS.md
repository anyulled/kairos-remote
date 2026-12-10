# Agent Instructions

## Mandatory Git Preflight (Latest Repository Snapshot)
Before reading, editing, building, or flashing code, pull from `origin/main` into the checkout where the work will happen. This also applies to feature branches and worktrees.

1. Run `git fetch --all --prune`.
2. Run `git status`, `git branch -vv -a`, and `git log --all --oneline --graph -15`. Check open pull requests when applicable.
3. If the active branch tracks an upstream other than `origin/main`, update it with `git -c pull.rebase=false pull --ff-only`. If the branches have diverged, integrate the tracked upstream into the active branch while preserving both histories and local changes.
4. Run `git -c pull.rebase=false pull --ff-only origin main`. If the branches have diverged, integrate the fetched `origin/main` into the active branch while preserving local changes.
5. Confirm `git merge-base --is-ancestor origin/main HEAD` succeeds before proceeding.
