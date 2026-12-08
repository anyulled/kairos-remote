# Agent Instructions

## Mandatory Git Preflight (Latest Repository Snapshot)
- **ALWAYS work on the latest repository snapshot.**
- Before reading, editing, building, or flashing anything in this repository, ALWAYS execute:
  1. `git fetch --all --prune`
  2. `git status` and `git branch -vv -a`
  3. `git log --all --oneline --graph -15` (and check open PRs if applicable) to verify which branch holds the latest work
  4. `git pull --ff-only` on the active branch so local state is never behind remote commits.
