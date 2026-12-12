# Project instructions

- Document only context that would be durable over time: setup, workflows, and architectural decisions. Avoid transient details, revision diaries, and unverified claims.
- The README sells the value in short tables; longer explanations go in `docs/` and are linked from it.
- Ask the user when a brief answer or simple action on their part would avoid medium to substantial investigation or a complicated workaround.
- Write first, check once: complete the whole code change first then if needed run tests, checks, lint, and validate at the end.
- Prototype first: add long-lived tests once behavior settles.
- Write tests to catch realistic regressions in durable behavior, not to maximize test count or coverage.
- Until version 1.0 backwards compatibility is not needed; Warn before performing destructive changes.
- Do not use em dashes.
- Prefer the Go standard library and existing system libraries. Add a dependency only when it saves substantial implementation or maintenance work. Weigh its transitive dependencies, startup cost and memory footprint.
- Keep hard constraints and performance budgets in docs/requirements.md. Record durable architectural trade-offs in docs/adr/. Keep implementation order in docs/plan.md.
- Use a `justfile` for project workflows. Its default recipe runs `just --list`.

# Git

- Use scoped commit titles: `<scope>: <description>`. Follow the `scoped-commits` skill.
- Prefer fewer, larger commits that each tell a coherent story. Make a new commit only for a change that stands on its own.
- Amend local commits before creating new commits if the changes are related.
- Do not add `Co-Authored-By` trailers that name an AI model to commit messages.
- Avoid merge and revert commits. Squash liberally when two commits relate.
- Skip PRs: we rebase and fast-forward locally instead.
- Worktrees are created upon user request, not by default.

# Validation

- By default, focus on implementing the requested change and hand visual validation over to the user.
